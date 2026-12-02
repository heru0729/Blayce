param(
    [Parameter(Mandatory = $true)][string]$OldSetup,
    [Parameter(Mandatory = $true)][string]$NewSetup,
    [Parameter(Mandatory = $true)][string]$InstallDirectory
)

$ErrorActionPreference = "Stop"
$failures = 0
function Check([string]$Name, [bool]$Condition) {
    if ($Condition) { Write-Host "PASS  $Name" }
    else { Write-Host "FAIL  $Name"; $script:failures += 1 }
}

if (Test-Path $InstallDirectory) {
    Remove-Item -Recurse -Force $InstallDirectory
}
$old = Start-Process -FilePath $OldSetup `
    -ArgumentList @("/S", "/D=$InstallDirectory") -Wait -PassThru
Check "old install exit 0" ($old.ExitCode -eq 0)
$cli = Join-Path $InstallDirectory "nexus.exe"
Check "old CLI exists" (Test-Path $cli)
$oldVersion = (& $cli --version 2>$null | Out-String)
Check "old version is rc.8" ($oldVersion -match "1\.0\.0-rc\.8")

$data = Join-Path $env:TEMP ("nexus-upgrade-data-" +
    [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force "$data\conversations" | Out-Null
Set-Content -Path (Join-Path $data "settings.ini") -Encoding ASCII `
    -Value "theme=light`nfirst_run=1`n"
Set-Content -Path (Join-Path $data "conversations\keep.txt") -Encoding ASCII `
    -Value "upgrade retention"
$env:NEXUS_HUB_DATA_DIR = $data

$new = Start-Process -FilePath $NewSetup `
    -ArgumentList @("/S", "/D=$InstallDirectory") -Wait -PassThru
Check "upgrade install exit 0" ($new.ExitCode -eq 0)
$newVersion = (& $cli --version 2>$null | Out-String)
Check "new version is rc.9" ($newVersion -match "1\.0\.0-rc\.9")
Check "upgraded Hub exists" (Test-Path (Join-Path $InstallDirectory "NEXUSHub.exe"))
Check "upgraded server exists" (Test-Path (Join-Path $InstallDirectory "nexus-server.exe"))
Check "user settings retained" `
    ((Test-Path (Join-Path $data "settings.ini")) -and
     ((Get-Content (Join-Path $data "settings.ini") -Raw) -match "theme=light"))
Check "user conversation retained" `
    ((Get-Content (Join-Path $data "conversations\keep.txt") -Raw) -match "upgrade retention")

$uninstall = Start-Process -FilePath (Join-Path $InstallDirectory "Uninstall.exe") `
    -ArgumentList @("/S") -Wait -PassThru
Check "upgraded uninstall exit 0" ($uninstall.ExitCode -eq 0)
Start-Sleep -Seconds 1
Check "upgraded install removed" (-not (Test-Path $InstallDirectory))
Check "user data retained after uninstall" `
    (Test-Path (Join-Path $data "settings.ini"))
Remove-Item -Recurse -Force $data -ErrorAction SilentlyContinue

if ($failures -ne 0) {
    Write-Host "UPGRADE VERIFICATION FAILED ($failures)"
    exit 1
}
Write-Host "UPGRADE VERIFICATION PASSED"
exit 0
