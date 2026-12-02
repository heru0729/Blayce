param(
    [Parameter(Mandatory = $true)][string]$Server,
    [Parameter(Mandatory = $true)][string]$Model,
    [Parameter(Mandatory = $true)][string]$Caddy,
    [string]$ApiKey = "caddy-test-key",
    [int]$UpstreamPort = 18096,
    [int]$ProxyPort = 18446,
    [string]$WorkDirectory = "$env:TEMP\nexus-caddy-verify"
)

$ErrorActionPreference = "Stop"
$failures = 0
function Check([string]$Name, [bool]$Condition) {
    if ($Condition) { Write-Host "PASS  $Name" }
    else { Write-Host "FAIL  $Name"; $script:failures += 1 }
}

if (-not (Test-Path $Caddy)) {
    Write-Host "FAIL  Caddy executable is missing: $Caddy"
    exit 1
}
if (Test-Path $WorkDirectory) { Remove-Item -Recurse -Force $WorkDirectory }
New-Item -ItemType Directory -Force $WorkDirectory | Out-Null
$cert = Join-Path $WorkDirectory "cert.pem"
$key = Join-Path $WorkDirectory "key.pem"
$openssl = "C:\msys64\mingw64\bin\openssl.exe"
if (-not (Test-Path $openssl)) { $openssl = "openssl" }
$oldErrorAction = $ErrorActionPreference
$ErrorActionPreference = "Continue"
& $openssl req -x509 -newkey rsa:2048 -keyout $key -out $cert `
    -days 1 -nodes -subj "/CN=localhost" `
    -addext "subjectAltName=DNS:localhost,IP:127.0.0.1" 2>$null | Out-Null
$ErrorActionPreference = $oldErrorAction
Check "self-signed certificate" ((Test-Path $cert) -and (Test-Path $key))

$caddyCert = $cert.Replace("\", "/")
$caddyKey = $key.Replace("\", "/")
$caddyfile = Join-Path $WorkDirectory "Caddyfile"
@"
{
    admin off
    auto_https off
    skip_install_trust
}
https://127.0.0.1:$ProxyPort {
    tls "$caddyCert" "$caddyKey"
    reverse_proxy 127.0.0.1:$UpstreamPort {
        flush_interval -1
    }
    header X-NEXUS-TLS-Proxy 1
    log {
        output file "$($WorkDirectory.Replace('\','/'))/caddy-access.log"
        format console
    }
}
"@ | Set-Content -Path $caddyfile -Encoding ASCII

$serverLog = Join-Path $WorkDirectory "server.log"
$caddyLog = Join-Path $WorkDirectory "caddy.log"
$serverProcess = $null
$caddyProcess = $null
try {
    $serverProcess = Start-Process -FilePath $Server `
        -ArgumentList @("--model", $Model, "--host", "127.0.0.1",
                        "--port", $UpstreamPort, "--backend", "cpu",
                        "--threads", "2", "--api-key", $ApiKey,
                        "--rate-limit", "0", "--request-timeout-ms", "60000") `
        -RedirectStandardOutput $serverLog `
        -RedirectStandardError "$serverLog.err" -PassThru
    Start-Sleep -Seconds 2
    $caddyProcess = Start-Process -FilePath $Caddy `
        -ArgumentList @("run", "--config", $caddyfile, "--adapter",
                        "caddyfile") `
        -RedirectStandardOutput $caddyLog `
        -RedirectStandardError "$caddyLog.err" -PassThru
    $base = "https://127.0.0.1:$ProxyPort"
    $up = $false
    for ($i = 0; $i -lt 40 -and -not $up; $i++) {
        Start-Sleep -Milliseconds 250
        $up = (& curl.exe -sk --max-time 2 -o NUL -w "%{http_code}" `
            "$base/health") -eq "200"
    }
    Check "Caddy started" $up
    if ($up) {
        $headers = Join-Path $WorkDirectory "headers.txt"
        $health = & curl.exe -sk --max-time 10 -D $headers -o NUL `
            -w "%{http_code}" "$base/health"
        Check "Caddy health 200" ($health -eq "200")
        Check "Caddy proxy header" `
            ((Get-Content $headers -Raw) -match "X-NEXUS-TLS-Proxy: 1")
        $noauth = & curl.exe -sk --max-time 10 -o NUL -w "%{http_code}" `
            "$base/v1/models"
        Check "Caddy no-key 401" ($noauth -eq "401")
        $auth = & curl.exe -sk --max-time 10 -o NUL -w "%{http_code}" `
            -H "Authorization: Bearer $ApiKey" "$base/v1/models"
        Check "Caddy key 200" ($auth -eq "200")

        $jsonFile = Join-Path $WorkDirectory "completion.json"
        $jsonOut = Join-Path $WorkDirectory "completion.out"
        Set-Content -Path $jsonFile -NoNewline -Encoding ASCII `
            -Value '{"prompt":"Once upon a time","max_tokens":2,"temperature":0}'
        $completion = & curl.exe -sk --max-time 60 -o $jsonOut `
            -w "%{http_code}" -H "Authorization: Bearer $ApiKey" `
            -H "Content-Type: application/json" `
            --data-binary "@$jsonFile" "$base/v1/completions"
        Check "Caddy generation 200" ($completion -eq "200")
        Check "Caddy generation body" `
            ((Get-Content $jsonOut -Raw) -match '"choices"')

        $sseFile = Join-Path $WorkDirectory "sse.json"
        Set-Content -Path $sseFile -NoNewline -Encoding ASCII `
            -Value '{"prompt":"Once upon a time","max_tokens":2,"temperature":0,"stream":true}'
        $sse = & curl.exe -skN --max-time 30 `
            -H "Authorization: Bearer $ApiKey" `
            -H "Content-Type: application/json" `
            --data-binary "@$sseFile" "$base/v1/completions"
        Check "Caddy SSE data" ([bool]($sse -match "data:"))
        Check "Caddy SSE DONE" ([bool]($sse -match "\[DONE\]"))

        $tcp = [System.Net.Sockets.TcpClient]::new()
        $tcp.Connect("127.0.0.1", $ProxyPort)
        $validation = [System.Net.Security.RemoteCertificateValidationCallback]{
            param($sender, $certificate, $chain, $errors)
            return $true
        }
        $ssl = [System.Net.Security.SslStream]::new(
            $tcp.GetStream(), $false, $validation)
        $ssl.AuthenticateAsClient("localhost")
        $body = '{"prompt":"Once upon a time","max_tokens":64,"temperature":0}'
        $request = "POST /v1/completions HTTP/1.1`r`nHost: localhost`r`n" +
            "Authorization: Bearer $ApiKey`r`n" +
            "Content-Type: application/json`r`n" +
            "Content-Length: $($body.Length)`r`n`r`n" + $body
        $bytes = [System.Text.Encoding]::UTF8.GetBytes($request)
        $ssl.Write($bytes, 0, $bytes.Length)
        $ssl.Flush()
        Start-Sleep -Milliseconds 300
        $ssl.Dispose()
        $tcp.Close()
        Start-Sleep -Seconds 2
        $after = & curl.exe -sk --max-time 10 -o NUL -w "%{http_code}" `
            "$base/health"
        Check "Caddy health after disconnect" ($after -eq "200")
    }
} finally {
    if ($caddyProcess -ne $null) {
        Stop-Process -Id $caddyProcess.Id -Force -ErrorAction SilentlyContinue
    }
    if ($serverProcess -ne $null) {
        Stop-Process -Id $serverProcess.Id -Force -ErrorAction SilentlyContinue
    }
}
if ($failures -ne 0) {
    Write-Host "CADDY VERIFICATION FAILED ($failures)"
    exit 1
}
Write-Host "CADDY VERIFICATION PASSED (TLS termination, auth, SSE, disconnect)"
exit 0
