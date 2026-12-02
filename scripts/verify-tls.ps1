param(
    [Parameter(Mandatory = $true)][string]$Server,
    [Parameter(Mandatory = $true)][string]$Model,
    [string]$ApiKey = "tls-test-key",
    [int]$UpstreamPort = 18094,
    [int]$ProxyPort = 18445,
    [string]$WorkDirectory = "$env:TEMP\nexus-tls-verify"
)

$ErrorActionPreference = "Stop"
$failures = 0
function Check([string]$Name, [bool]$Condition) {
    if ($Condition) { Write-Host "PASS  $Name" }
    else { Write-Host "FAIL  $Name"; $script:failures += 1 }
}

if (Test-Path $WorkDirectory) { Remove-Item -Recurse -Force $WorkDirectory }
New-Item -ItemType Directory -Force $WorkDirectory | Out-Null
$cert = Join-Path $WorkDirectory "cert.pem"
$key = Join-Path $WorkDirectory "key.pem"
$openssl = "C:\msys64\mingw64\bin\openssl.exe"
if (-not (Test-Path $openssl)) { $openssl = "openssl" }
$python = "C:\Users\user\AppData\Local\Programs\Python\Python312\python.exe"
if (-not (Test-Path $python)) { $python = "python" }
$proxy = Join-Path $PSScriptRoot "tls_reverse_proxy.py"
$oldErrorAction = $ErrorActionPreference
$ErrorActionPreference = "Continue"
& $openssl req -x509 -newkey rsa:2048 -keyout $key -out $cert `
    -days 1 -nodes -subj "/CN=localhost" `
    -addext "subjectAltName=DNS:localhost,IP:127.0.0.1" 2>$null | Out-Null
$ErrorActionPreference = $oldErrorAction
Check "self-signed certificate" ((Test-Path $cert) -and (Test-Path $key))
if ((Test-Path $cert) -and (Test-Path $openssl)) {
    $san = & $openssl x509 -in $cert -noout -text 2>$null |
        Select-String "DNS:localhost"
    Check "certificate SAN contains localhost" ([bool]$san)
}

$serverLog = Join-Path $WorkDirectory "server.log"
$proxyLog = Join-Path $WorkDirectory "proxy.log"
$serverProcess = $null
$proxyProcess = $null
try {
    $serverProcess = Start-Process -FilePath $Server `
        -ArgumentList @("--model", $Model, "--host", "127.0.0.1",
                        "--port", $UpstreamPort, "--backend", "cpu",
                        "--threads", "2", "--api-key", $ApiKey,
                        "--rate-limit", "0", "--request-timeout-ms", "60000") `
        -RedirectStandardOutput $serverLog `
        -RedirectStandardError "$serverLog.err" -PassThru
    Start-Sleep -Seconds 2
    $proxyProcess = Start-Process -FilePath $python `
        -ArgumentList @($proxy, $cert, $key, $ProxyPort, $UpstreamPort) `
        -RedirectStandardOutput $proxyLog `
        -RedirectStandardError "$proxyLog.err" -PassThru
    Start-Sleep -Seconds 2

    $base = "https://127.0.0.1:$ProxyPort"
    $headers = Join-Path $WorkDirectory "headers.txt"
    $health = & curl.exe -sk --max-time 10 -D $headers -o NUL `
        -w "%{http_code}" "$base/health"
    Check "TLS health 200" ($health -eq "200")
    Check "TLS proxy header" ((Get-Content $headers -Raw) -match "X-NEXUS-TLS-Proxy: 1")
    $noauth = & curl.exe -sk --max-time 10 -o NUL -w "%{http_code}" "$base/v1/models"
    Check "TLS no-key 401" ($noauth -eq "401")
    $auth = & curl.exe -sk --max-time 10 -o NUL -w "%{http_code}" `
        -H "Authorization: Bearer $ApiKey" "$base/v1/models"
    Check "TLS key 200" ($auth -eq "200")

    $jsonFile = Join-Path $WorkDirectory "completion.json"
    $jsonOut = Join-Path $WorkDirectory "completion.out"
    Set-Content -Path $jsonFile -NoNewline -Encoding ASCII `
        -Value '{"prompt":"Once upon a time","max_tokens":2,"temperature":0}'
    $completion = & curl.exe -sk --max-time 60 -o $jsonOut -w "%{http_code}" `
        -H "Authorization: Bearer $ApiKey" `
        -H "Content-Type: application/json" `
        --data-binary "@$jsonFile" "$base/v1/completions"
    Check "TLS generation 200" ($completion -eq "200")
    Check "TLS generation body" ((Get-Content $jsonOut -Raw) -match '"choices"')

    $bodyFile = Join-Path $WorkDirectory "sse.json"
    Set-Content -Path $bodyFile -NoNewline -Encoding ASCII `
        -Value '{"prompt":"Once upon a time","max_tokens":2,"temperature":0,"stream":true}'
    $sse = & curl.exe -skN --max-time 30 `
        -H "Authorization: Bearer $ApiKey" `
        -H "Content-Type: application/json" `
        --data-binary "@$bodyFile" "$base/v1/completions"
    Check "TLS SSE data" ([bool]($sse -match "data:"))
    Check "TLS SSE DONE" ([bool]($sse -match "\[DONE\]"))

    $tcp = [System.Net.Sockets.TcpClient]::new()
    $tcp.Connect("127.0.0.1", $ProxyPort)
    $validation = [System.Net.Security.RemoteCertificateValidationCallback]{
        param($sender, $certificate, $chain, $errors)
        return $true
    }
    $ssl = [System.Net.Security.SslStream]::new(
        $tcp.GetStream(), $false, $validation)
    $ssl.AuthenticateAsClient("localhost")
    $disconnectBody =
        '{"prompt":"Once upon a time","max_tokens":64,"temperature":0}'
    $disconnectRequest =
        "POST /v1/completions HTTP/1.1`r`nHost: localhost`r`n" +
        "Authorization: Bearer $ApiKey`r`n" +
        "Content-Type: application/json`r`n" +
        "Content-Length: $($disconnectBody.Length)`r`n`r`n" +
        $disconnectBody
    $disconnectBytes = [System.Text.Encoding]::UTF8.GetBytes($disconnectRequest)
    $ssl.Write($disconnectBytes, 0, $disconnectBytes.Length)
    $ssl.Flush()
    Start-Sleep -Milliseconds 300
    $ssl.Dispose()
    $tcp.Close()
    Start-Sleep -Seconds 2
    $healthAfter = & curl.exe -sk --max-time 10 -o NUL -w "%{http_code}" `
        "$base/health"
    Check "TLS client disconnect sent" $true
    Check "TLS health after disconnect" ($healthAfter -eq "200")
    $proxyText = Get-Content $proxyLog -Raw -ErrorAction SilentlyContinue
    Check "TLS proxy forwarded requests" ([bool]($proxyText -match "POST /v1/completions"))
} finally {
    if ($proxyProcess -ne $null) {
        Stop-Process -Id $proxyProcess.Id -Force -ErrorAction SilentlyContinue
    }
    if ($serverProcess -ne $null) {
        Stop-Process -Id $serverProcess.Id -Force -ErrorAction SilentlyContinue
    }
}

if ($failures -ne 0) {
    Write-Host "TLS VERIFICATION FAILED ($failures)"
    exit 1
}
Write-Host "TLS VERIFICATION PASSED (self-signed reverse proxy; certificate policy is manual)"
exit 0
