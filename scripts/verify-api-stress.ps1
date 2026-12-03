param(
    [Parameter(Mandatory = $true)][string]$Server,
    [Parameter(Mandatory = $true)][string]$Model,
    [int]$Minutes = 30,
    [int]$Port = 18340,
    [int]$Clients = 4,
    [int]$IntervalMs = 500,
    [string]$ApiKey = "api-stress-key",
    [string]$WorkDirectory = "$env:TEMP\nexus-api-stress"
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

if (Test-Path $WorkDirectory) {
    Remove-Item -Recurse -Force $WorkDirectory
}
New-Item -ItemType Directory -Force $WorkDirectory | Out-Null
$log = Join-Path $WorkDirectory "server.log"
$csv = Join-Path $WorkDirectory "stress.csv"
$serverProcess = Start-Process -FilePath $Server `
    -ArgumentList @("--model", $Model, "--host", "127.0.0.1",
                    "--port", "$Port", "--backend", "cpu", "--threads", "4",
                    "--api-key", $ApiKey, "--workers", "8",
                    "--max-queue", "24", "--rate-limit", "0",
                    "--request-timeout-ms", "60000") `
    -RedirectStandardOutput $log -RedirectStandardError "$log.err" -PassThru

try {
    $healthy = $false
    $oldErrorAction = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    $deadline = (Get-Date).AddSeconds(30)
    while ((Get-Date) -lt $deadline) {
        $code = & curl.exe -sS --max-time 2 -o NUL -w "%{http_code}" `
            "http://127.0.0.1:$Port/health" 2>$null
        if ($code -eq "200") {
            $healthy = $true
            break
        }
        Start-Sleep -Milliseconds 250
    }
    $ErrorActionPreference = $oldErrorAction
    Check "stress server starts" $healthy
    if (-not $healthy) {
        throw "server did not become healthy"
    }

    Add-Type -AssemblyName System.Net.Http
    $client = [System.Net.Http.HttpClient]::new()
    $client.DefaultRequestHeaders.Authorization =
        [System.Net.Http.Headers.AuthenticationHeaderValue]::new(
            "Bearer", $ApiKey)
    "timestamp,elapsed_s,health_ok,health_fail,generation_ok,generation_fail,rss_bytes,private_bytes" |
        Set-Content -Path $csv -Encoding ASCII
    $start = Get-Date
    $end = $start.AddMinutes($Minutes)
    $healthOk = 0
    $healthFail = 0
    $generationOk = 0
    $generationFail = 0
    $generationCounter = 0
    $rssMin = [long]::MaxValue
    $rssMax = 0
    $iteration = 0
    while ((Get-Date) -lt $end -and -not $serverProcess.HasExited) {
        $tasks = @()
        for ($i = 0; $i -lt $Clients; $i++) {
            $tasks += $client.GetAsync(
                "http://127.0.0.1:$Port/health")
        }
        try {
            [System.Threading.Tasks.Task]::WaitAll(
                [System.Threading.Tasks.Task[]]$tasks)
        } catch {
        }
        foreach ($task in $tasks) {
            if (($task.Status -eq
                    [System.Threading.Tasks.TaskStatus]::RanToCompletion) -and
                ([int]$task.Result.StatusCode -eq 200)) {
                $healthOk += 1
            } else {
                $healthFail += 1
            }
        }
        if (($iteration % 10) -eq 0) {
            $body = '{"prompt":"Once upon a time","max_tokens":2,"temperature":0}'
            try {
                $content = [System.Net.Http.StringContent]::new(
                    $body, [System.Text.Encoding]::UTF8, "application/json")
                $response = $client.PostAsync(
                    "http://127.0.0.1:$Port/v1/completions",
                    $content).GetAwaiter().GetResult()
                if ([int]$response.StatusCode -eq 200) {
                    $generationOk += 1
                } else {
                    $generationFail += 1
                }
                $response.Dispose()
                $content.Dispose()
            } catch {
                $generationFail += 1
            }
            $generationCounter += 1
        }
        if (($iteration % 20) -eq 0) {
            $serverProcess.Refresh()
            $rss = $serverProcess.WorkingSet64
            $privateBytes = $serverProcess.PrivateMemorySize64
            $rssMin = [Math]::Min($rssMin, $rss)
            $rssMax = [Math]::Max($rssMax, $rss)
            $elapsed = [Math]::Round(((Get-Date) - $start).TotalSeconds, 1)
            $csvLine = "$(Get-Date -Format o),$elapsed,$healthOk," +
                "$healthFail,$generationOk,$generationFail,$rss," +
                "$privateBytes"
            Add-Content -Path $csv -Value $csvLine -Encoding ASCII
        }
        $iteration += 1
        Start-Sleep -Milliseconds $IntervalMs
    }
    $client.Dispose()
    $serverProcess.Refresh()
    $alive = -not $serverProcess.HasExited
    Check "server survives stress duration" $alive
    Check "no health request failures" ($healthFail -eq 0)
    Check "no generation failures" ($generationFail -eq 0)
    Check "at least one generation completed" ($generationOk -gt 0)
    Check "server RSS tracked" ($rssMax -gt 0)
    $elapsed = [Math]::Round(((Get-Date) - $start).TotalSeconds, 1)
    Write-Host "INFO  elapsed_seconds=$elapsed health_ok=$healthOk health_fail=$healthFail generation_ok=$generationOk generation_fail=$generationFail"
    Write-Host "INFO  rss_min=$rssMin rss_max=$rssMax csv=$csv"
    if ($alive) {
        $oldErrorAction = $ErrorActionPreference
        $ErrorActionPreference = "Continue"
        $final = & curl.exe -sS --max-time 5 -o NUL -w "%{http_code}" `
            "http://127.0.0.1:$Port/health" 2>$null
        $ErrorActionPreference = $oldErrorAction
        Check "final health 200" ($final -eq "200")
    }
}
catch {
    Write-Host "ERROR $($_.Exception.Message)"
    $script:failures += 1
}
finally {
    if (-not $serverProcess.HasExited) {
        Stop-Process -Id $serverProcess.Id -Force -ErrorAction SilentlyContinue
    }
}

if ($failures -ne 0) {
    Write-Host "API STRESS FAILED ($failures)"
    exit 1
}
Write-Host "API STRESS PASSED"
exit 0
