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
$oldPath = $env:PATH
$env:PATH = "$InstallDirectory;C:\Windows\System32;C:\Windows\System32\WindowsPowerShell\v1.0;C:\Windows"
& $cli --version
Check "CLI version exit 0" ($LASTEXITCODE -eq 0)
& $server --version
Check "server version exit 0" ($LASTEXITCODE -eq 0)
& powershell.exe -ExecutionPolicy Bypass -File `
    (Join-Path $InstallDirectory "verify-offline.ps1") `
    -InstallDir $InstallDirectory
Check "offline verification" ($LASTEXITCODE -eq 0)
if ($ModelPath -ne "" -and (Test-Path $ModelPath)) {
    & $cli models info $ModelPath | Out-Null
    Check "Unicode/space model path" ($LASTEXITCODE -eq 0)
}
$env:PATH = $oldPath
$uninstall = Start-Process -FilePath (Join-Path $InstallDirectory "Uninstall.exe") `
    -ArgumentList @("/S") -Wait -PassThru
Check "uninstaller exit 0" ($uninstall.ExitCode -eq 0)
Start-Sleep -Seconds 1
Check "install directory removed" (-not (Test-Path $InstallDirectory))
if ($failures -ne 0) {
    Write-Host "INSTALLER VERIFICATION FAILED ($failures)"
    exit 1
}
Write-Host "INSTALLER VERIFICATION PASSED"
exit 0
