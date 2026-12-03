param(
    [Parameter(Mandatory = $true)][string]$Setup,
    [Parameter(Mandatory = $true)][string]$ModelPath,
    [string]$WorkDirectory = "$env:TEMP\nexus-isolated-profile"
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

$script:shellBackup = Join-Path $env:TEMP ("nexus-shell-backup-" +
    [guid]::NewGuid().ToString("N"))
$script:startMenu = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\NEXUS"
$script:startMenuBackup = Join-Path $script:shellBackup "StartMenuNEXUS"
$script:desktopShortcut = Join-Path ([Environment]::GetFolderPath("Desktop")) "NEXUS Hub.lnk"
$script:desktopBackup = Join-Path $script:shellBackup "NEXUS Hub.lnk"
$script:softwareKey = "HKCU\Software\NEXUS"
$script:softwareBackup = Join-Path $script:shellBackup "software-nexus.reg"
$script:uninstallKey = "HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS"
$script:uninstallBackup = Join-Path $script:shellBackup "uninstall-nexus.reg"
$script:hadStartMenu = $false
$script:hadDesktop = $false
$script:hadSoftwareKey = $false
$script:hadUninstallKey = $false

function Backup-NexusShellState {
    New-Item -ItemType Directory -Force $script:shellBackup | Out-Null
    if (Test-Path $script:startMenu) {
        Copy-Item $script:startMenu $script:startMenuBackup -Recurse -Force
        $script:hadStartMenu = $true
    }
    if (Test-Path $script:desktopShortcut) {
        Copy-Item $script:desktopShortcut $script:desktopBackup -Force
        $script:hadDesktop = $true
    }
    if (Test-Path "Registry::$script:softwareKey") {
        & reg.exe export $script:softwareKey $script:softwareBackup /y | Out-Null
        $script:hadSoftwareKey = $true
    }
    if (Test-Path "Registry::$script:uninstallKey") {
        & reg.exe export $script:uninstallKey $script:uninstallBackup /y | Out-Null
        $script:hadUninstallKey = $true
    }
}

function Restore-NexusShellState {
    Remove-Item $script:startMenu -Recurse -Force -ErrorAction SilentlyContinue
    if ($script:hadStartMenu -and (Test-Path $script:startMenuBackup)) {
        Copy-Item $script:startMenuBackup $script:startMenu -Recurse -Force
    }
    Remove-Item $script:desktopShortcut -Force -ErrorAction SilentlyContinue
    if ($script:hadDesktop -and (Test-Path $script:desktopBackup)) {
        Copy-Item $script:desktopBackup $script:desktopShortcut -Force
    }
    Remove-Item "Registry::$script:softwareKey" -Recurse -Force -ErrorAction SilentlyContinue
    if ($script:hadSoftwareKey -and (Test-Path $script:softwareBackup)) {
        & reg.exe import $script:softwareBackup | Out-Null
    }
    Remove-Item "Registry::$script:uninstallKey" -Recurse -Force -ErrorAction SilentlyContinue
    if ($script:hadUninstallKey -and (Test-Path $script:uninstallBackup)) {
        & reg.exe import $script:uninstallBackup | Out-Null
    }
    Remove-Item $script:shellBackup -Recurse -Force -ErrorAction SilentlyContinue
}

Backup-NexusShellState
trap {
    Restore-NexusShellState
    Write-Host "FAIL  unexpected error: $_"
    exit 1
}

function Get-TreeFingerprint([string]$Path) {
    if (-not (Test-Path $Path)) {
        return "absent"
    }
    $lines = Get-ChildItem -Path $Path -Recurse -File -ErrorAction SilentlyContinue |
        Sort-Object FullName |
        ForEach-Object {
            $relative = $_.FullName.Substring($Path.Length).TrimStart('\')
            "$relative|$($_.Length)|$($_.LastWriteTimeUtc.Ticks)"
        }
    $text = ($lines -join "`n")
    $sha = [System.Security.Cryptography.SHA256]::Create()
    $bytes = [System.Text.Encoding]::UTF8.GetBytes($text)
    return (($sha.ComputeHash($bytes) | ForEach-Object {
        $_.ToString("x2")
    }) -join "")
}

function Stop-Hub($Process) {
    if ($Process -ne $null -and -not $Process.HasExited) {
        Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class NexusIsolatedNative {
    [DllImport("user32.dll")]
    public static extern bool PostMessage(IntPtr hWnd, uint msg, IntPtr wParam,
                                          IntPtr lParam);
}
'@ -ErrorAction SilentlyContinue
        [NexusIsolatedNative]::PostMessage(
            $Process.MainWindowHandle, 0x0010, [IntPtr]::Zero,
            [IntPtr]::Zero) | Out-Null
        if (-not $Process.WaitForExit(5000)) {
            Stop-Process -Id $Process.Id -Force -ErrorAction SilentlyContinue
        }
    }
}

$realData = Join-Path $env:LOCALAPPDATA "NEXUS"
$realBefore = Get-TreeFingerprint $realData
$realExisted = Test-Path $realData

if (Test-Path $WorkDirectory) {
    Remove-Item -Recurse -Force $WorkDirectory
}
$profile = Join-Path $WorkDirectory "profile"
$install = Join-Path $WorkDirectory "install 日本"
$appData = Join-Path $profile "AppData"
$localAppData = Join-Path $appData "Local"
$roamingAppData = Join-Path $appData "Roaming"
$temp = Join-Path $profile "Temp"
foreach ($dir in @($localAppData, $roamingAppData, $temp,
                   (Join-Path $profile "Desktop"),
                   (Join-Path $profile "Documents"))) {
    New-Item -ItemType Directory -Force $dir | Out-Null
}
$root = [System.IO.Path]::GetPathRoot($profile)
$homePath = $profile.Substring($root.Length - 1)

$old = @{}
foreach ($name in @("USERPROFILE", "LOCALAPPDATA", "APPDATA", "TEMP", "TMP",
                    "HOMEDRIVE", "HOMEPATH", "NEXUS_HUB_DATA_DIR",
                    "NEXUS_HUB_SKIP_WELCOME", "NEXUS_HUB_DEBUG")) {
    $old[$name] = [Environment]::GetEnvironmentVariable($name, "Process")
}
$env:USERPROFILE = $profile
$env:LOCALAPPDATA = $localAppData
$env:APPDATA = $roamingAppData
$env:TEMP = $temp
$env:TMP = $temp
$env:HOMEDRIVE = $root.TrimEnd('\')
$env:HOMEPATH = $homePath
Remove-Item Env:NEXUS_HUB_DATA_DIR -ErrorAction SilentlyContinue
$env:NEXUS_HUB_SKIP_WELCOME = "1"
$env:NEXUS_HUB_DEBUG = "1"

$hubProcess = $null
try {
    $installer = Start-Process -FilePath $Setup `
        -ArgumentList @("/S", "/D=$install") -Wait -PassThru
    Check "isolated install exit 0" ($installer.ExitCode -eq 0)
    $cli = Join-Path $install "nexus.exe"
    $server = Join-Path $install "nexus-server.exe"
    $hub = Join-Path $install "NEXUSHub.exe"
    Check "isolated install has CLI/Hub/server" `
        ((Test-Path $cli) -and (Test-Path $hub) -and (Test-Path $server))

    & $cli --version | Out-Null
    Check "isolated CLI version" ($LASTEXITCODE -eq 0)
    $configInfo = & $cli config 2>&1 | Out-String
    Check "isolated CLI data directory uses temp profile" `
        ($configInfo -match [regex]::Escape($localAppData))
    $previousErrorAction = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    & $cli generate $ModelPath --prompt "Once upon a time" `
        --max-new-tokens 2 --temperature 0 --threads 2 --context 128 `
        --backend cpu 2>&1 | Out-Null
    $ErrorActionPreference = $previousErrorAction
    Check "isolated CLI CPU generation" ($LASTEXITCODE -eq 0)

    $envErrorAction = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    $invalidOutput = & $cli generate (Join-Path $WorkDirectory "missing.gguf") `
        --prompt "test" --max-new-tokens 1 --threads 1 --context 64 `
        --backend cpu 2>&1 | Out-String
    $invalidExit = $LASTEXITCODE
    $ErrorActionPreference = $envErrorAction
    Check "invalid model path fails cleanly" `
        (($invalidExit -ne 0) -and
         ($invalidOutput -match "error|failed|not found|load"))

    $hubProcess = Start-Process -FilePath $hub -PassThru
    $deadline = (Get-Date).AddSeconds(20)
    while ((Get-Date) -lt $deadline -and
           $hubProcess.MainWindowHandle -eq [IntPtr]::Zero -and
           -not $hubProcess.HasExited) {
        Start-Sleep -Milliseconds 200
        $hubProcess.Refresh()
    }
    Check "isolated Hub starts" `
        ((-not $hubProcess.HasExited) -and
         ($hubProcess.MainWindowHandle -ne [IntPtr]::Zero))
    $isolatedData = Join-Path $localAppData "NEXUS"
    Check "Hub uses isolated LOCALAPPDATA" (Test-Path $isolatedData)
    Check "Hub startup log under isolated profile" `
        (Test-Path (Join-Path $isolatedData "hub-startup.log"))
    Check "real LOCALAPPDATA NEXUS unchanged" `
        ((Get-TreeFingerprint $realData) -eq $realBefore)
    Stop-Hub $hubProcess
    $hubProcess = $null

    $settings = Join-Path $isolatedData "settings.ini"
    Set-Content -Path $settings -Value "first_run=not-a-number`nmodels_dir=Z:\missing" `
        -Encoding ASCII
    $hubProcess = Start-Process -FilePath $hub -PassThru
    Start-Sleep -Seconds 3
    Check "Hub recovers from corrupted settings" (-not $hubProcess.HasExited)
    $logText = Get-Content (Join-Path $isolatedData "hub-startup.log") `
        -Raw -ErrorAction SilentlyContinue
    Check "Hub reaches controls after corrupted settings" `
        ([bool]($logText -match "controls: ok"))
    Stop-Hub $hubProcess
    $hubProcess = $null

    $port = 18330
    $apiLog = Join-Path $WorkDirectory "server.log"
    $api = Start-Process -FilePath $server `
        -ArgumentList @("--model", $ModelPath, "--host", "127.0.0.1",
                        "--port", "$port", "--backend", "cpu",
                        "--threads", "2", "--api-key", "isolated-key",
                        "--rate-limit", "0", "--request-timeout-ms", "60000") `
        -RedirectStandardOutput $apiLog `
        -RedirectStandardError "$apiLog.err" -PassThru
    try {
        $healthy = $false
        $oldErrorAction = $ErrorActionPreference
        $ErrorActionPreference = "Continue"
        for ($i = 0; $i -lt 40; $i++) {
            $code = & curl.exe -sS --max-time 2 -o NUL -w "%{http_code}" `
                "http://127.0.0.1:$port/health" 2>$null
            if ($code -eq "200") {
                $healthy = $true
                break
            }
            Start-Sleep -Milliseconds 250
        }
        $ErrorActionPreference = $oldErrorAction
        Check "isolated API health" $healthy
        Check "isolated API no-key 401" `
            ((& curl.exe -sS --max-time 10 -o NUL -w "%{http_code}" `
                "http://127.0.0.1:$port/v1/models") -eq "401")
        Check "isolated API key 200" `
            ((& curl.exe -sS --max-time 10 -H "Authorization: Bearer isolated-key" `
                -o NUL -w "%{http_code}" "http://127.0.0.1:$port/v1/models") -eq "200")
        $body = Join-Path $WorkDirectory "completion.json"
        Set-Content -Path $body -NoNewline -Encoding ASCII `
            -Value '{"prompt":"Once upon a time","max_tokens":2,"temperature":0}'
        Check "isolated API generation" `
            ((& curl.exe -sS --max-time 60 `
                -H "Authorization: Bearer isolated-key" `
                -H "Content-Type: application/json" `
                --data-binary "@$body" -o NUL -w "%{http_code}" `
                "http://127.0.0.1:$port/v1/completions") -eq "200")
    } finally {
        Stop-Process -Id $api.Id -Force -ErrorAction SilentlyContinue
    }

    $invalidServerLog = Join-Path $WorkDirectory "invalid-server.log"
    $invalidServer = Start-Process -FilePath $server `
        -ArgumentList @("--model", (Join-Path $WorkDirectory "missing.gguf"),
                        "--host", "127.0.0.1", "--port", "18331",
                        "--backend", "cpu", "--api-key", "x") `
        -RedirectStandardOutput $invalidServerLog `
        -RedirectStandardError "$invalidServerLog.err" -Wait -PassThru
    Check "invalid model server exits nonzero" `
        ($invalidServer.ExitCode -ne 0)

    $uninstall = Start-Process -FilePath (Join-Path $install "Uninstall.exe") `
        -ArgumentList @("/S") -Wait -PassThru
    Check "isolated uninstall exit 0" ($uninstall.ExitCode -eq 0)
    Check "isolated install removed" (-not (Test-Path $install))
    Check "isolated profile data preserved" (Test-Path $isolatedData)
    Check "real LOCALAPPDATA NEXUS still unchanged" `
        ((Get-TreeFingerprint $realData) -eq $realBefore)

    $reinstall = Start-Process -FilePath $Setup `
        -ArgumentList @("/S", "/D=$install") -Wait -PassThru
    Check "isolated reinstall exit 0" ($reinstall.ExitCode -eq 0)
    Check "reinstalled Hub exists" (Test-Path (Join-Path $install "NEXUSHub.exe"))
    $uninstall2 = Start-Process -FilePath (Join-Path $install "Uninstall.exe") `
        -ArgumentList @("/S") -Wait -PassThru
    Check "second isolated uninstall exit 0" ($uninstall2.ExitCode -eq 0)
    Check "real profile data unchanged after full cycle" `
        ((Get-TreeFingerprint $realData) -eq $realBefore)
    if ($realExisted) {
        Write-Host "INFO  existing real LOCALAPPDATA NEXUS was fingerprinted and left untouched"
    } else {
        Check "no real LOCALAPPDATA NEXUS was created" (-not (Test-Path $realData))
    }
}
catch {
    Write-Host "ERROR $($_.Exception.Message)"
    $script:failures += 1
}
finally {
    if ($hubProcess -ne $null) {
        Stop-Hub $hubProcess
    }
    foreach ($name in $old.Keys) {
        if ($old[$name] -eq $null) {
            [Environment]::SetEnvironmentVariable($name, $null, "Process")
        } else {
            [Environment]::SetEnvironmentVariable($name, $old[$name], "Process")
        }
    }
}

Restore-NexusShellState
if ($failures -ne 0) {
    Write-Host "ISOLATED PROFILE VERIFICATION FAILED ($failures)"
    exit 1
}
Write-Host "ISOLATED PROFILE VERIFICATION PASSED (same OS/user; temporary profile environment)"
exit 0
