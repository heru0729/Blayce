param(
    [Parameter(Mandatory = $true)][string]$Server,
    [Parameter(Mandatory = $true)][string]$Model,
    [int]$Port = 18095,
    [string]$ApiKey = "load-test-key",
    [int]$HealthClients = 24,
    [int]$GenerationClients = 4
)

$ErrorActionPreference = "Stop"
$failures = 0
function Check([string]$Name, [bool]$Condition) {
    if ($Condition) { Write-Host "PASS  $Name" }
    else { Write-Host "FAIL  $Name"; $script:failures += 1 }
}

$log = Join-Path $env:TEMP "nexus-api-load.log"
$process = Start-Process -FilePath $Server `
    -ArgumentList @("--model", $Model, "--host", "127.0.0.1",
                    "--port", $Port, "--backend", "cpu", "--threads", "4",
                    "--api-key", $ApiKey, "--workers", "8",
                    "--max-queue", "24", "--rate-limit", "0") `
    -RedirectStandardOutput $log -RedirectStandardError "$log.err" -PassThru
try {
    Start-Sleep -Seconds 2
    Add-Type -AssemblyName System.Net.Http
    $client = [System.Net.Http.HttpClient]::new()
    $client.DefaultRequestHeaders.Authorization =
        [System.Net.Http.Headers.AuthenticationHeaderValue]::new("Bearer", $ApiKey)
    $base = "http://127.0.0.1:$Port"
    $healthTasks = @()
    for ($i = 0; $i -lt $HealthClients; $i++) {
        $healthTasks += $client.GetAsync("$base/health")
    }
    [System.Threading.Tasks.Task]::WaitAll([System.Threading.Tasks.Task[]]$healthTasks)
    $healthOk = ($healthTasks | Where-Object { [int]$_.Result.StatusCode -ne 200 }).Count -eq 0
    Check "$HealthClients concurrent health requests" $healthOk

    $generationTasks = @()
    for ($i = 0; $i -lt $GenerationClients; $i++) {
        $body = '{"prompt":"Once upon a time","max_tokens":2,"temperature":0}'
        $content = [System.Net.Http.StringContent]::new(
            $body, [System.Text.Encoding]::UTF8, "application/json")
        $generationTasks += $client.PostAsync("$base/v1/completions", $content)
    }
    [System.Threading.Tasks.Task]::WaitAll([System.Threading.Tasks.Task[]]$generationTasks)
    $generationOk = ($generationTasks | Where-Object { [int]$_.Result.StatusCode -ne 200 }).Count -eq 0
    Check "$GenerationClients concurrent generation requests" $generationOk
    $client.Dispose()
} finally {
    Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
}
if ($failures -ne 0) {
    Write-Host "API LOAD VERIFICATION FAILED ($failures)"
    exit 1
}
Write-Host "API LOAD VERIFICATION PASSED"
exit 0
