param(
    [Parameter(Mandatory = $true)][string]$Setup,
    [string]$WorkDirectory = "$env:TEMP\nexus-installer-recovery"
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
    $sha = [System.Security.Cryptography.SHA256]::Create()
    $bytes = [System.Text.Encoding]::UTF8.GetBytes(($lines -join "`n"))
    return (($sha.ComputeHash($bytes) | ForEach-Object {
        $_.ToString("x2")
    }) -join "")
}

function Run-Installer([string]$Target) {
    return Start-Process -FilePath $Setup `
        -ArgumentList @("/S", "/D=$Target") -Wait -PassThru
}

$realData = Join-Path $env:LOCALAPPDATA "NEXUS"
$realBefore = Get-TreeFingerprint $realData
$realExisted = Test-Path $realData

if (Test-Path $WorkDirectory) {
    Remove-Item -Recurse -Force $WorkDirectory
}
$profile = Join-Path $WorkDirectory "profile"
$localAppData = Join-Path $profile "AppData\Local"
$roamingAppData = Join-Path $profile "AppData\Roaming"
$temp = Join-Path $profile "Temp"
foreach ($dir in @($localAppData, $roamingAppData, $temp)) {
    New-Item -ItemType Directory -Force $dir | Out-Null
}
$root = [System.IO.Path]::GetPathRoot($profile)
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
$env:HOMEPATH = $profile.Substring($root.Length - 1)
Remove-Item Env:NEXUS_HUB_DATA_DIR -ErrorAction SilentlyContinue
$env:NEXUS_HUB_SKIP_WELCOME = "1"
$env:NEXUS_HUB_DEBUG = "1"

try {
    $good = Join-Path $WorkDirectory "good install"
    $install = Run-Installer $good
    Check "baseline install exit 0" ($install.ExitCode -eq 0)
    $server = Join-Path $good "nexus-server.exe"
    $dll = Join-Path $good "libstdc++-6.dll"
    Check "baseline server and DLL exist" `
        ((Test-Path $server) -and (Test-Path $dll))
    $serverSize = (Get-Item $server).Length
    $dllSize = (Get-Item $dll).Length

    Set-Content -Path $server -Value "truncated" -Encoding ASCII
    Remove-Item $dll -Force
    $repair = Run-Installer $good
    Check "repair install exit 0" ($repair.ExitCode -eq 0)
    Check "repair restores server" `
        ((Test-Path $server) -and ((Get-Item $server).Length -eq $serverSize))
    Check "repair restores DLL" `
        ((Test-Path $dll) -and ((Get-Item $dll).Length -eq $dllSize))

    $interrupted = Join-Path $WorkDirectory "interrupted install"
    $interruptedProcess = Start-Process -FilePath $Setup `
        -ArgumentList @("/S", "/D=$interrupted") -PassThru
    Start-Sleep -Milliseconds 40
    $wasInterrupted = -not $interruptedProcess.HasExited
    if ($wasInterrupted) {
        Stop-Process -Id $interruptedProcess.Id -Force `
            -ErrorAction SilentlyContinue
        $interruptedProcess.WaitForExit(5000) | Out-Null
    }
    Write-Host "INFO  install interruption attempted: $wasInterrupted"
    $resume = Run-Installer $interrupted
    Check "install resumes after interruption" `
        (($resume.ExitCode -eq 0) -and
         (Test-Path (Join-Path $interrupted "NEXUSHub.exe")))

    $bulk = Join-Path $interrupted "bulk"
    New-Item -ItemType Directory -Force $bulk | Out-Null
    for ($i = 0; $i -lt 500; $i++) {
        Set-Content -Path (Join-Path $bulk "f$i.txt") -Value "x" `
            -Encoding ASCII
    }
    $uninstaller = Join-Path $interrupted "Uninstall.exe"
    $uninstallProcess = Start-Process -FilePath $uninstaller `
        -ArgumentList @("/S") -PassThru
    Start-Sleep -Milliseconds 30
    $uninstallInterrupted = -not $uninstallProcess.HasExited
    if ($uninstallInterrupted) {
        Stop-Process -Id $uninstallProcess.Id -Force `
            -ErrorAction SilentlyContinue
        $uninstallProcess.WaitForExit(5000) | Out-Null
    }
    Write-Host "INFO  uninstall interruption attempted: $uninstallInterrupted"
    Remove-Item -Recurse -Force $bulk -ErrorAction SilentlyContinue
    $uninstallRetry = Start-Process -FilePath $uninstaller `
        -ArgumentList @("/S") -Wait -PassThru
    Check "uninstall recovers after interruption" `
        (($uninstallRetry.ExitCode -eq 0) -and
         (-not (Test-Path $interrupted)))

    $blocker = Join-Path $WorkDirectory "blocked-target"
    Set-Content -Path $blocker -Value "not a directory" -Encoding ASCII
    $invalid = Start-Process -FilePath $Setup `
        -ArgumentList @("/S", "/D=$blocker\child") -PassThru
    $invalid.WaitForExit(20000) | Out-Null
    if (-not $invalid.HasExited) {
        Stop-Process -Id $invalid.Id -Force -ErrorAction SilentlyContinue
    }
    Check "invalid install path does not create a tree" `
        (-not (Test-Path (Join-Path $blocker "child")))

    $denied = Join-Path $WorkDirectory "permission-denied"
    New-Item -ItemType Directory -Force $denied | Out-Null
    $acl = Get-Acl $denied
    $denyRule = New-Object System.Security.AccessControl.FileSystemAccessRule(
        $env:USERNAME, "Write", "Deny")
    $acl.AddAccessRule($denyRule)
    Set-Acl $denied $acl
    $permissionProcess = Start-Process -FilePath $Setup `
        -ArgumentList @("/S", "/D=$denied\install") -PassThru
    $permissionProcess.WaitForExit(20000) | Out-Null
    $permissionTerminated = $permissionProcess.HasExited
    if (-not $permissionTerminated) {
        Stop-Process -Id $permissionProcess.Id -Force `
            -ErrorAction SilentlyContinue
    }
    Check "permission-denied installer terminates" $permissionTerminated
    Check "permission-denied install creates no tree" `
        (-not (Test-Path (Join-Path $denied "install")))
    $acl = Get-Acl $denied
    $acl.RemoveAccessRule($denyRule) | Out-Null
    Set-Acl $denied $acl
    Remove-Item -Recurse -Force $denied -ErrorAction SilentlyContinue

    $finalUninstall = Start-Process -FilePath (Join-Path $good "Uninstall.exe") `
        -ArgumentList @("/S") -Wait -PassThru
    Check "baseline uninstall exit 0" ($finalUninstall.ExitCode -eq 0)
    Check "baseline directory removed" (-not (Test-Path $good))
    Check "real profile data unchanged" `
        ((Get-TreeFingerprint $realData) -eq $realBefore)
    if ($realExisted) {
        Write-Host "INFO  existing real LOCALAPPDATA NEXUS was left untouched"
    } else {
        Check "no real LOCALAPPDATA NEXUS was created" `
            (-not (Test-Path $realData))
    }
}
catch {
    Write-Host "ERROR $($_.Exception.Message)"
    $script:failures += 1
}
finally {
    foreach ($name in $old.Keys) {
        if ($old[$name] -eq $null) {
            [Environment]::SetEnvironmentVariable($name, $null, "Process")
        } else {
            [Environment]::SetEnvironmentVariable($name, $old[$name], "Process")
        }
    }
}

if ($failures -ne 0) {
    Write-Host "INSTALLER RECOVERY VERIFICATION FAILED ($failures)"
    exit 1
}
Write-Host "INSTALLER RECOVERY VERIFICATION PASSED (isolated install/data tree)"
exit 0
