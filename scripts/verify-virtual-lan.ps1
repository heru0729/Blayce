param(
    [Parameter(Mandatory = $true)][string]$Server,
    [Parameter(Mandatory = $true)][string]$Model,
    [string]$WorkDirectory = "$env:TEMP\nexus-virtual-lan"
)

$ErrorActionPreference = "Stop"
$failures = 0
function Check([string]$Name, [bool]$Condition) {
    if ($Condition) {
        Write-Host "PASS  $Name"
    } else {
        Write-Host "FAIL  $Name"
        $script:failures += 1
    }
}

function Get-HostOnlyAddress {
    $adapters = Get-NetAdapter | Where-Object {
        $_.Status -eq "Up" -and
        ($_.InterfaceDescription -match "VirtualBox Host-Only" -or
         $_.InterfaceDescription -match "VMware Virtual Ethernet Adapter")
    }
    foreach ($adapter in $adapters) {
        $address = Get-NetIPAddress -InterfaceIndex $adapter.ifIndex `
            -AddressFamily IPv4 -ErrorAction SilentlyContinue |
            Where-Object { $_.IPAddress -notlike "127.*" -and
                           $_.IPAddress -notlike "169.254.*" } |
            Select-Object -First 1
        if ($address -ne $null) {
            return $address.IPAddress
        }
    }
    return $null
}

function Wait-Health([string]$Address, [int]$Port, [int]$Seconds = 30) {
    $deadline = (Get-Date).AddSeconds($Seconds)
    while ((Get-Date) -lt $deadline) {
        $code = & curl.exe -sS --max-time 2 -o NUL -w "%{http_code}" `
            "http://${Address}:${Port}/health" 2>$null
        if ($code -eq "200") {
            return $true
        }
        Start-Sleep -Milliseconds 250
    }
    return $false
}

function Start-NexusServer([string]$Address, [int]$Port, [string[]]$Extra) {
    $arguments = @(
        "--model", $Model, "--host", $Address, "--port", "$Port",
        "--backend", "cpu", "--threads", "2", "--api-key", $ApiKey
    ) + $Extra
    $log = Join-Path $WorkDirectory "server-$Port.log"
    $process = Start-Process -FilePath $Server -ArgumentList $arguments `
        -RedirectStandardOutput $log -RedirectStandardError "$log.err" `
        -PassThru
    if (-not (Wait-Health $Address $Port)) {
        throw "server on port $Port did not become healthy"
    }
    return $process
}

function Stop-NexusServer($Process) {
    if ($Process -ne $null) {
        Stop-Process -Id $Process.Id -Force -ErrorAction SilentlyContinue
        Start-Sleep -Milliseconds 500
    }
}

function Invoke-CurlCode([string]$Url, [string]$Key = "", [string]$Method = "GET",
                         [string]$BodyFile = "") {
    $arguments = @("-sS", "--max-time", "60", "-o", "NUL", "-w", "%{http_code}")
    if ($Key -ne "") {
        $arguments += @("-H", "Authorization: Bearer $Key")
    }
    if ($Method -ne "GET") {
        $arguments += @("-X", $Method)
    }
    if ($BodyFile -ne "") {
        $arguments += @("-H", "Content-Type: application/json",
                        "--data-binary", "@$BodyFile")
    }
    $arguments += $Url
    return (& curl.exe @arguments)
}

$ApiKey = "virtual-lan-key"
$bindAddress = Get-HostOnlyAddress
if ($bindAddress -eq $null) {
    Write-Host "SKIP  no host-only virtual adapter is available"
    exit 2
}
Write-Host "INFO  host-only virtual address: $bindAddress"

if (Test-Path $WorkDirectory) {
    Remove-Item -Recurse -Force $WorkDirectory
}
New-Item -ItemType Directory -Force $WorkDirectory | Out-Null
$python = "C:\Users\user\AppData\Local\Programs\Python\Python312\python.exe"
if (-not (Test-Path $python)) {
    $python = "python"
}
$openssl = "C:\msys64\mingw64\bin\openssl.exe"
if (-not (Test-Path $openssl)) {
    $openssl = "openssl"
}

$lanServer = $null
$rateServer = $null
$queueServer = $null
$timeoutServer = $null
$proxy = $null
try {
    $lanServer = Start-NexusServer $bindAddress 18310 `
        @("--rate-limit", "0", "--workers", "8", "--max-queue", "16",
          "--request-timeout-ms", "60000")
    Check "virtual LAN health 200" `
        ((Invoke-CurlCode "http://${bindAddress}:18310/health") -eq "200")
    Check "virtual LAN no-key 401" `
        ((Invoke-CurlCode "http://${bindAddress}:18310/v1/models") -eq "401")
    Check "virtual LAN key 200" `
        ((Invoke-CurlCode "http://${bindAddress}:18310/v1/models" $ApiKey) -eq "200")

    $body = Join-Path $WorkDirectory "completion.json"
    Set-Content -Path $body -NoNewline -Encoding ASCII `
        -Value '{"prompt":"Once upon a time","max_tokens":2,"temperature":0}'
    Check "virtual LAN generation 200" `
        ((Invoke-CurlCode "http://${bindAddress}:18310/v1/completions" `
            $ApiKey "POST" $body) -eq "200")

    $sseBody = Join-Path $WorkDirectory "sse.json"
    Set-Content -Path $sseBody -NoNewline -Encoding ASCII `
        -Value '{"prompt":"Once upon a time","max_tokens":2,"temperature":0,"stream":true}'
    $sse = & curl.exe -sSN --max-time 30 `
        -H "Authorization: Bearer $ApiKey" `
        -H "Content-Type: application/json" `
        --data-binary "@$sseBody" "http://${bindAddress}:18310/v1/completions"
    Check "virtual LAN SSE data" ([bool]($sse -match "data:"))
    Check "virtual LAN SSE DONE" ([bool]($sse -match "\[DONE\]"))

    Add-Type -AssemblyName System.Net.Http
    $client = [System.Net.Http.HttpClient]::new()
    $client.DefaultRequestHeaders.Authorization =
        [System.Net.Http.Headers.AuthenticationHeaderValue]::new("Bearer", $ApiKey)
    $healthTasks = @()
    for ($i = 0; $i -lt 16; $i++) {
        $healthTasks += $client.GetAsync(
            "http://${bindAddress}:18310/health")
    }
    [System.Threading.Tasks.Task]::WaitAll(
        [System.Threading.Tasks.Task[]]$healthTasks)
    $healthOk = ($healthTasks |
        Where-Object { [int]$_.Result.StatusCode -ne 200 }).Count -eq 0
    Check "16 concurrent virtual LAN clients" $healthOk
    $generationTasks = @()
    for ($i = 0; $i -lt 4; $i++) {
        $content = [System.Net.Http.StringContent]::new(
            '{"prompt":"Once upon a time","max_tokens":2,"temperature":0}',
            [System.Text.Encoding]::UTF8, "application/json")
        $generationTasks += $client.PostAsync(
            "http://${bindAddress}:18310/v1/completions", $content)
    }
    [System.Threading.Tasks.Task]::WaitAll(
        [System.Threading.Tasks.Task[]]$generationTasks)
    $generationOk = ($generationTasks |
        Where-Object { [int]$_.Result.StatusCode -ne 200 }).Count -eq 0
    Check "4 concurrent virtual LAN generations" $generationOk
    $client.Dispose()

    $processOk = $true
    for ($i = 0; $i -lt 4; $i++) {
        $curlOut = Join-Path $WorkDirectory "curl-$i.out"
        $curlProcess = Start-Process -FilePath "curl.exe" `
            -ArgumentList @("-sS", "-f", "--max-time", "10", "-o", "NUL",
                            "http://${bindAddress}:18310/health") `
            -RedirectStandardOutput $curlOut `
            -RedirectStandardError "$curlOut.err" -Wait -PassThru
        if ($curlProcess.ExitCode -ne 0) {
            $processOk = $false
        }
    }
    Check "4 separate client processes" $processOk

    $tcp = [System.Net.Sockets.TcpClient]::new()
    $tcp.Connect($bindAddress, 18310)
    $stream = $tcp.GetStream()
    $disconnectBody =
        '{"prompt":"Once upon a time","max_tokens":128,"temperature":0}'
    $disconnectRequest =
        "POST /v1/completions HTTP/1.1`r`nHost: $bindAddress`r`n" +
        "Authorization: Bearer $ApiKey`r`n" +
        "Content-Type: application/json`r`n" +
        "Content-Length: $($disconnectBody.Length)`r`n`r`n" +
        $disconnectBody
    $disconnectBytes = [System.Text.Encoding]::UTF8.GetBytes($disconnectRequest)
    $stream.Write($disconnectBytes, 0, $disconnectBytes.Length)
    $stream.Flush()
    Start-Sleep -Milliseconds 300
    $tcp.Close()
    Start-Sleep -Seconds 2
    Check "client disconnect keeps server healthy" `
        ((Invoke-CurlCode "http://${bindAddress}:18310/health") -eq "200")
    Check "client reconnect works" `
        ((Invoke-CurlCode "http://${bindAddress}:18310/v1/models" $ApiKey) -eq "200")

    $rateServer = Start-NexusServer $bindAddress 18311 `
        @("--rate-limit", "1", "--workers", "4", "--max-queue", "8")
    $rateSockets = @()
    for ($i = 0; $i -lt 10; $i++) {
        $socket = [System.Net.Sockets.TcpClient]::new()
        $socket.Connect($bindAddress, 18311)
        $request = "GET /health HTTP/1.1`r`nHost: $bindAddress`r`n" +
                   "Connection: close`r`n`r`n"
        $bytes = [System.Text.Encoding]::ASCII.GetBytes($request)
        $socket.GetStream().Write($bytes, 0, $bytes.Length)
        $rateSockets += $socket
    }
    $codes = @()
    foreach ($socket in $rateSockets) {
        try {
            $socket.ReceiveTimeout = 3000
            $reader = New-Object System.IO.StreamReader($socket.GetStream())
            $text = $reader.ReadToEnd()
            if ($text -match "^HTTP/1\.1 (\d+)") {
                $codes += [int]$Matches[1]
            }
        } catch {
        }
        $socket.Close()
    }
    Check "rate limit produces 429" ([bool]($codes -contains 429))
    Start-Sleep -Milliseconds 1200
    Check "rate limit refills after one second" `
        ((Invoke-CurlCode "http://${bindAddress}:18311/health") -eq "200")

    $queueServer = Start-NexusServer $bindAddress 18312 `
        @("--rate-limit", "0", "--workers", "1", "--max-queue", "1")
    $sockets = @()
    for ($i = 0; $i -lt 3; $i++) {
        $socket = [System.Net.Sockets.TcpClient]::new()
        $socket.Connect($bindAddress, 18312)
        $sockets += $socket
    }
    Start-Sleep -Seconds 1
    $backpressure = $false
    foreach ($socket in $sockets) {
        try {
            $socket.ReceiveTimeout = 1500
            $bytes = New-Object byte[] 4096
            $read = $socket.GetStream().Read($bytes, 0, $bytes.Length)
            if ($read -gt 0) {
                $text = [System.Text.Encoding]::ASCII.GetString(
                    $bytes, 0, $read)
                if ($text -match "503") {
                    $backpressure = $true
                }
            }
        } catch {
        }
    }
    foreach ($socket in $sockets) {
        $socket.Close()
    }
    Check "queue backpressure returns 503" $backpressure
    Start-Sleep -Seconds 1
    Check "server recovers after backpressure" `
        ((Invoke-CurlCode "http://${bindAddress}:18312/health") -eq "200")

    $timeoutServer = Start-NexusServer $bindAddress 18313 `
        @("--rate-limit", "0", "--workers", "1",
          "--request-timeout-ms", "500")
    $timeoutSocket = [System.Net.Sockets.TcpClient]::new()
    $timeoutSocket.Connect($bindAddress, 18313)
    $partial = "GET /health HTTP/1.1`r`nHost: $bindAddress`r`n"
    $partialBytes = [System.Text.Encoding]::ASCII.GetBytes($partial)
    $timeoutSocket.GetStream().Write($partialBytes, 0, $partialBytes.Length)
    Start-Sleep -Seconds 2
    $timeoutSocket.ReceiveTimeout = 2000
    $closed = $false
    try {
        $buffer = New-Object byte[] 1024
        $read = $timeoutSocket.GetStream().Read($buffer, 0, $buffer.Length)
        if ($read -eq 0) {
            $closed = $true
        } else {
            $text = [System.Text.Encoding]::ASCII.GetString($buffer, 0, $read)
            $readAgain = $timeoutSocket.GetStream().Read($buffer, 0,
                                                         $buffer.Length)
            $closed = ($readAgain -eq 0) -and
                      ([bool]($text -match "^HTTP/1\.1 (400|408)"))
        }
    } catch {
        $closed = $true
    }
    $timeoutSocket.Close()
    Check "socket timeout closes partial request" $closed
    Check "server survives request timeout" `
        ((Invoke-CurlCode "http://${bindAddress}:18313/health") -eq "200")

    $cert = Join-Path $WorkDirectory "server.pem"
    $key = Join-Path $WorkDirectory "server.key"
    $opensslOut = Join-Path $WorkDirectory "openssl.out"
    $opensslErr = Join-Path $WorkDirectory "openssl.err"
    $opensslProcess = Start-Process -FilePath $openssl `
        -ArgumentList @("req", "-x509", "-newkey", "rsa:2048",
                        "-keyout", $key, "-out", $cert, "-days", "1",
                        "-nodes", "-subj", "/CN=nexus-vlan.test",
                        "-addext",
                        "subjectAltName=IP:$bindAddress,DNS:nexus-vlan.test") `
        -RedirectStandardOutput $opensslOut `
        -RedirectStandardError $opensslErr -Wait -PassThru
    $opensslExit = $opensslProcess.ExitCode
    Check "TLS self-signed certificate created" `
        (($opensslExit -eq 0) -and (Test-Path $cert) -and (Test-Path $key))
    $proxyScript = Join-Path $PSScriptRoot "tls_reverse_proxy.py"
    $proxyLog = Join-Path $WorkDirectory "proxy.log"
    $proxy = Start-Process -FilePath $python `
        -ArgumentList @($proxyScript, $cert, $key, "18314", "18310",
                        "--bind", $bindAddress,
                        "--upstream-host", $bindAddress) `
        -RedirectStandardOutput $proxyLog `
        -RedirectStandardError "$proxyLog.err" -PassThru
    $tlsBase = "https://${bindAddress}:18314"
    $tlsDeadline = (Get-Date).AddSeconds(30)
    $tlsReady = $false
    while ((Get-Date) -lt $tlsDeadline) {
        $tlsCode = & curl.exe -sS --max-time 2 --cacert $cert `
            -o NUL -w "%{http_code}" "$tlsBase/health" 2>$null
        if ($tlsCode -eq "200") {
            $tlsReady = $true
            break
        }
        Start-Sleep -Milliseconds 250
    }
    Check "TLS health 200 with verified certificate" $tlsReady
    Check "TLS no-key 401" `
        ((& curl.exe -sS --max-time 10 --cacert $cert -o NUL -w "%{http_code}" `
            "$tlsBase/v1/models") -eq "401")
    Check "TLS key 200" `
        ((& curl.exe -sS --max-time 10 --cacert $cert `
            -H "Authorization: Bearer $ApiKey" -o NUL -w "%{http_code}" `
            "$tlsBase/v1/models") -eq "200")
    $tlsSse = & curl.exe -sSN --max-time 30 --cacert $cert `
        -H "Authorization: Bearer $ApiKey" `
        -H "Content-Type: application/json" `
        --data-binary "@$sseBody" "$tlsBase/v1/completions"
    Check "TLS SSE data" ([bool]($tlsSse -match "data:"))
    Check "TLS SSE DONE" ([bool]($tlsSse -match "\[DONE\]"))
    $oldErrorAction = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    $invalid = & curl.exe -sS --max-time 10 -o NUL -w "%{http_code}" `
        "$tlsBase/health" 2>$null
    $invalidExit = $LASTEXITCODE
    $wrong = & curl.exe -sS --max-time 10 --cacert $cert `
        --resolve "wrong.nexus.test:18314:$bindAddress" `
        -o NUL -w "%{http_code}" "https://wrong.nexus.test:18314/health" 2>$null
    $wrongExit = $LASTEXITCODE
    $ErrorActionPreference = $oldErrorAction
    Check "untrusted certificate is rejected" ($invalidExit -ne 0)
    Check "wrong hostname is rejected" ($wrongExit -ne 0)

    $tlsTcp = [System.Net.Sockets.TcpClient]::new()
    $tlsTcp.Connect($bindAddress, 18314)
    $validation = [System.Net.Security.RemoteCertificateValidationCallback]{
        param($sender, $certificate, $chain, $errors)
        return $true
    }
    $ssl = [System.Net.Security.SslStream]::new(
        $tlsTcp.GetStream(), $false, $validation)
    $ssl.AuthenticateAsClient("nexus-vlan.test")
    $tlsBody =
        '{"prompt":"Once upon a time","max_tokens":128,"temperature":0}'
    $tlsRequest =
        "POST /v1/completions HTTP/1.1`r`nHost: nexus-vlan.test`r`n" +
        "Authorization: Bearer $ApiKey`r`n" +
        "Content-Type: application/json`r`n" +
        "Content-Length: $($tlsBody.Length)`r`n`r`n" + $tlsBody
    $tlsBytes = [System.Text.Encoding]::UTF8.GetBytes($tlsRequest)
    $ssl.Write($tlsBytes, 0, $tlsBytes.Length)
    $ssl.Flush()
    Start-Sleep -Milliseconds 300
    $ssl.Dispose()
    $tlsTcp.Close()
    Start-Sleep -Seconds 2
    Check "TLS disconnect keeps proxy healthy" `
        ((& curl.exe -sS --max-time 10 --cacert $cert -o NUL -w "%{http_code}" `
            "$tlsBase/health") -eq "200")
    $proxyText = Get-Content $proxyLog -Raw -ErrorAction SilentlyContinue
    Check "TLS proxy forwarded generation" `
        ([bool]($proxyText -match "POST /v1/completions"))
}
catch {
    Write-Host "ERROR $($_.Exception.Message)"
    $script:failures += 1
}
finally {
    Stop-NexusServer $proxy
    Stop-NexusServer $timeoutServer
    Stop-NexusServer $queueServer
    Stop-NexusServer $rateServer
    Stop-NexusServer $lanServer
}

if ($failures -ne 0) {
    Write-Host "VIRTUAL LAN VERIFICATION FAILED ($failures)"
    exit 1
}
Write-Host "VIRTUAL LAN VERIFICATION PASSED (host-only virtual adapter; real LAN/public CA not tested)"
exit 0
