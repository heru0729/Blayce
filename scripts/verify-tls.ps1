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
$tunnel = Join-Path $PSScriptRoot "tls_tunnel.py"
$oldErrorAction = $ErrorActionPreference
$ErrorActionPreference = "Continue"
& $openssl req -x509 -newkey rsa:2048 -keyout $key -out $cert `
    -days 1 -nodes -subj "/CN=localhost" `
    -addext "subjectAltName=DNS:localhost,IP:127.0.0.1" 2>$null | Out-Null
$ErrorActionPreference = $oldErrorAction
Check "self-signed certificate" ((Test-Path $cert) -and (Test-Path $key))

$serverLog = Join-Path $WorkDirectory "server.log"
$proxyLog = Join-Path $WorkDirectory "proxy.log"
$serverProcess = $null
$proxyProcess = $null
try {
    $serverProcess = Start-Process -FilePath $Server `
        -ArgumentList @("--model", $Model, "--host", "127.0.0.1",
                        "--port", $UpstreamPort, "--backend", "cpu",
                        "--threads", "2", "--api-key", $ApiKey) `
        -RedirectStandardOutput $serverLog `
        -RedirectStandardError "$serverLog.err" -PassThru
    Start-Sleep -Seconds 2
    $proxyProcess = Start-Process -FilePath $python `
        -ArgumentList @($tunnel, $cert, $key, $ProxyPort, $UpstreamPort) `
        -RedirectStandardOutput $proxyLog `
        -RedirectStandardError "$proxyLog.err" -PassThru
    Start-Sleep -Seconds 2

    $base = "https://127.0.0.1:$ProxyPort"
    $health = & curl.exe -sk --max-time 10 -o NUL -w "%{http_code}" "$base/health"
    Check "TLS health 200" ($health -eq "200")
    $noauth = & curl.exe -sk --max-time 10 -o NUL -w "%{http_code}" "$base/v1/models"
    Check "TLS no-key 401" ($noauth -eq "401")
    $auth = & curl.exe -sk --max-time 10 -o NUL -w "%{http_code}" `
        -H "Authorization: Bearer $ApiKey" "$base/v1/models"
    Check "TLS key 200" ($auth -eq "200")

    $bodyFile = Join-Path $WorkDirectory "sse.json"
    Set-Content -Path $bodyFile -NoNewline -Encoding ASCII `
        -Value '{"prompt":"Once upon a time","max_tokens":2,"temperature":0,"stream":true}'
    $sse = & curl.exe -skN --max-time 30 `
        -H "Authorization: Bearer $ApiKey" `
        -H "Content-Type: application/json" `
        --data-binary "@$bodyFile" "$base/v1/completions"
    Check "TLS SSE data" ([bool]($sse -match "data:"))
    Check "TLS SSE DONE" ([bool]($sse -match "\[DONE\]"))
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
Write-Host "TLS VERIFICATION PASSED (self-signed tunnel; certificate policy is manual)"
exit 0
