param(
    [Parameter(Mandatory = $true)][string]$Setup,
    [string]$InstallDirectory = "$env:TEMP\nexus-verify-install",
    [string]$ModelPath = ""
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

if (Test-Path $InstallDirectory) {
    Remove-Item -Recurse -Force $InstallDirectory
}
$install = Start-Process -FilePath $Setup `
    -ArgumentList @("/S", "/D=$InstallDirectory") -Wait -PassThru
Check "installer exit 0" ($install.ExitCode -eq 0)
Check "install directory" (Test-Path $InstallDirectory)
foreach ($name in @("NEXUSHub.exe", "nexus.exe", "nexus-server.exe",
                    "Uninstall.exe", "README.md", "LICENSE", "LICENSES.md")) {
    Check $name (Test-Path (Join-Path $InstallDirectory $name))
}
foreach ($dll in @("libstdc++-6.dll", "libgcc_s_seh-1.dll",
                   "libwinpthread-1.dll")) {
    Check $dll (Test-Path (Join-Path $InstallDirectory $dll))
}
$cli = Join-Path $InstallDirectory "nexus.exe"
$server = Join-Path $InstallDirectory "nexus-server.exe"
$hub = Join-Path $InstallDirectory "NEXUSHub.exe"
$oldPath = $env:PATH
$env:PATH = "$InstallDirectory;C:\Windows\System32;C:\Windows\System32\WindowsPowerShell\v1.0;C:\Windows"
& $cli --version
Check "CLI version exit 0" ($LASTEXITCODE -eq 0)
& $server --version
Check "server version exit 0" ($LASTEXITCODE -eq 0)
& $cli runtime info | Out-Null
Check "runtime info exit 0" ($LASTEXITCODE -eq 0)
& $cli runtime selftest --threads 2 | Out-Null
Check "runtime selftest exit 0" ($LASTEXITCODE -eq 0)
& powershell.exe -ExecutionPolicy Bypass -File `
    (Join-Path $InstallDirectory "verify-offline.ps1") `
    -InstallDir $InstallDirectory
Check "offline verification" ($LASTEXITCODE -eq 0)
& powershell.exe -ExecutionPolicy Bypass -File `
    (Join-Path $PSScriptRoot "verify-hub-smoke.ps1") `
    -Hub $hub -DataDirectory "$InstallDirectory\..\hub-smoke-data"
Check "Hub first launch/smoke" ($LASTEXITCODE -eq 0)
if ($ModelPath -ne "" -and (Test-Path $ModelPath)) {
    & $cli models info $ModelPath | Out-Null
    Check "Unicode/space model path" ($LASTEXITCODE -eq 0)

    $previousErrorAction = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    & $cli generate $ModelPath --prompt "Once upon a time" `
        --max-new-tokens 2 --temperature 0 --threads 2 --context 128 `
        --backend cpu 2>&1 | Out-Null
    $ErrorActionPreference = $previousErrorAction
    Check "CLI CPU inference" ($LASTEXITCODE -eq 0)

    $gpuInfo = (& $cli gpu info 2>&1 | Out-String)
    Check "GPU info runs" ($LASTEXITCODE -eq 0)
    if ($gpuInfo -match "Compute queue: yes") {
        $previousErrorAction = $ErrorActionPreference
        $ErrorActionPreference = "Continue"
        & $cli generate $ModelPath --prompt "Once upon a time" `
            --max-new-tokens 2 --temperature 0 --threads 2 --context 128 `
            --backend vulkan 2>&1 | Out-Null
        $ErrorActionPreference = $previousErrorAction
        Check "CLI Vulkan inference" ($LASTEXITCODE -eq 0)
    } else {
        Write-Host "SKIP  CLI Vulkan inference (no compute device)"
    }

    $port = 18126
    $apiLog = Join-Path $env:TEMP "nexus-installer-api.log"
    $apiArguments =
        "--model `"$ModelPath`" --host 127.0.0.1 --port $port " +
        "--backend cpu --threads 2 --api-key installer-test-key " +
        "--rate-limit 0 --request-timeout-ms 60000"
    $api = Start-Process -FilePath $server -ArgumentList $apiArguments `
        -RedirectStandardOutput $apiLog `
        -RedirectStandardError "$apiLog.err" -PassThru
    try {
        Start-Sleep -Seconds 3
        $health = & curl.exe -s --max-time 10 -o NUL -w "%{http_code}" `
            "http://127.0.0.1:$port/health"
        Check "installed API health" ($health -eq "200")
        $denied = & curl.exe -s --max-time 10 -o NUL -w "%{http_code}" `
            "http://127.0.0.1:$port/v1/models"
        Check "installed API requires key" ($denied -eq "401")
        $allowed = & curl.exe -s --max-time 10 -o NUL -w "%{http_code}" `
            -H "Authorization: Bearer installer-test-key" `
            "http://127.0.0.1:$port/v1/models"
        Check "installed API accepts key" ($allowed -eq "200")
        $body = Join-Path $env:TEMP "nexus-installer-completion.json"
        Set-Content -Path $body -NoNewline -Encoding ASCII `
            -Value '{"prompt":"Once upon a time","max_tokens":2,"temperature":0}'
        $completion = & curl.exe -s --max-time 60 -o NUL -w "%{http_code}" `
            -H "Authorization: Bearer installer-test-key" `
            -H "Content-Type: application/json" `
            --data-binary "@$body" "http://127.0.0.1:$port/v1/completions"
        Check "installed API generation" ($completion -eq "200")
        Remove-Item $body -Force -ErrorAction SilentlyContinue
        Check "installed API stayed alive" (-not $api.HasExited)
    } finally {
        Stop-Process -Id $api.Id -Force -ErrorAction SilentlyContinue
    }
}
$env:PATH = $oldPath
$retention = Join-Path $env:TEMP ("nexus-installer-retention-" +
    [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force "$retention\conversations" | Out-Null
$retentionSettings = Join-Path $retention "settings.ini"
$retentionMarker = Join-Path $retention "conversations\keep.txt"
Set-Content -Path $retentionSettings -Encoding ASCII `
    -Value "theme=light`nfirst_run=1`n"
Set-Content -Path $retentionMarker -Value "preserved conversation" -Encoding ASCII
& powershell.exe -ExecutionPolicy Bypass -File `
    (Join-Path $PSScriptRoot "verify-hub-smoke.ps1") `
    -Hub $hub -DataDirectory $retention -KeepData
Check "Hub user-data startup" ($LASTEXITCODE -eq 0)
Check "Hub wrote startup log" (Test-Path (Join-Path $retention "hub-startup.log"))

$uninstall = Start-Process -FilePath (Join-Path $InstallDirectory "Uninstall.exe") `
    -ArgumentList @("/S") -Wait -PassThru
Check "uninstaller exit 0" ($uninstall.ExitCode -eq 0)
Start-Sleep -Seconds 1
Check "install directory removed" (-not (Test-Path $InstallDirectory))
Check "external user data preserved" `
    ((Test-Path $retentionMarker) -and
     ((Get-Content $retentionSettings -Raw) -match "theme=light"))
Check "external conversation preserved" `
    ((Get-Content $retentionMarker -Raw) -match "preserved conversation")

# Reinstall over the cleaned location and verify it can be removed again.
$reinstall = Start-Process -FilePath $Setup `
    -ArgumentList @("/S", "/D=$InstallDirectory") -Wait -PassThru
Check "reinstall exit 0" ($reinstall.ExitCode -eq 0)
Check "reinstalled Hub" (Test-Path (Join-Path $InstallDirectory "NEXUSHub.exe"))
$uninstall2 = Start-Process -FilePath (Join-Path $InstallDirectory "Uninstall.exe") `
    -ArgumentList @("/S") -Wait -PassThru
Check "second uninstaller exit 0" ($uninstall2.ExitCode -eq 0)
Start-Sleep -Seconds 1
Check "second install directory removed" (-not (Test-Path $InstallDirectory))
Check "user data survives reinstall" (Test-Path $retentionMarker)
Remove-Item -Recurse -Force $retention -ErrorAction SilentlyContinue

if ($failures -ne 0) {
    Write-Host "INSTALLER VERIFICATION FAILED ($failures)"
    exit 1
}
Write-Host "INSTALLER VERIFICATION PASSED"
exit 0
