# Prepare the four public GitHub Release assets (ZIP, installer,
# checksums, release notes).
[CmdletBinding()]
param(
    [string]$BuildDirectory = "build",
    [string]$OutputDirectory = "dist"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$dist = Join-Path $root $OutputDirectory
$zip = Join-Path $dist "NEXUS-windows-x64.zip"
$setup = Join-Path $dist "NEXUS-Setup.exe"
$checksums = Join-Path $dist "checksums.txt"
$notesSource = Join-Path $root "docs\RELEASE_NOTES_GUI.md"
$assets = Join-Path $dist "general-release"

if (-not (Test-Path -LiteralPath $zip) -or
    -not (Test-Path -LiteralPath $checksums)) {
    & powershell.exe -NoProfile -ExecutionPolicy Bypass `
        -File (Join-Path $root "scripts\package-release.ps1") `
        -BuildDirectory $BuildDirectory -OutputDirectory $OutputDirectory
    if ($LASTEXITCODE -ne 0) { throw "package-release.ps1 failed." }
}
if (-not (Test-Path -LiteralPath $setup)) {
    throw ("Missing installer: $setup. Run " +
        "scripts/build-installer.ps1 after package-release.ps1 " +
        "(CI does this) so NEXUS-Setup.exe is part of the release.")
}
if (-not (Test-Path -LiteralPath $notesSource)) {
    throw "Missing release notes: $notesSource"
}

if (Test-Path -LiteralPath $assets) {
    Remove-Item -LiteralPath $assets -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $assets | Out-Null
Copy-Item -LiteralPath $zip -Destination $assets
Copy-Item -LiteralPath $setup -Destination $assets
Copy-Item -LiteralPath $checksums -Destination $assets
Copy-Item -LiteralPath $notesSource -Destination (Join-Path $assets "RELEASE_NOTES.md")

$files = Get-ChildItem -LiteralPath $assets -File | Sort-Object Name
$expected = @("checksums.txt", "NEXUS-Setup.exe", "NEXUS-windows-x64.zip",
              "RELEASE_NOTES.md")
if (($files.Name -join ",") -ne ($expected -join ",")) {
    throw "Unexpected release assets: $($files.Name -join ', ')"
}

$checksumsText = Get-Content -LiteralPath (Join-Path $assets "checksums.txt") -Raw
if ($checksumsText -notmatch "(?m)^# NEXUS distribution: unified-cli\s*$" -or
    $checksumsText -notmatch "(?m)^# package-format: 2\s*$") {
    throw "checksums.txt is not marked as an approved unified-CLI package"
}
if ($checksumsText -notmatch "(?m)^([0-9a-fA-F]{64})\s+NEXUS-windows-x64\.zip\s*$") {
    throw "Malformed checksums.txt"
}
$expectedHash = $Matches[1].ToLowerInvariant()
$actualHash = (Get-FileHash -LiteralPath (Join-Path $assets "NEXUS-windows-x64.zip") `
    -Algorithm SHA256).Hash.ToLowerInvariant()
if ($actualHash -ne $expectedHash) {
    throw "Release ZIP SHA-256 does not match checksums.txt"
}

if ($checksumsText -notmatch "(?m)^([0-9a-fA-F]{64})\s+NEXUS-Setup\.exe\s*$") {
    throw ("checksums.txt has no NEXUS-Setup.exe entry. Re-run " +
        "scripts/build-installer.ps1; it appends the installer hash.")
}
$expectedSetupHash = $Matches[1].ToLowerInvariant()
$actualSetupHash = (Get-FileHash `
    -LiteralPath (Join-Path $assets "NEXUS-Setup.exe") `
    -Algorithm SHA256).Hash.ToLowerInvariant()
if ($actualSetupHash -ne $expectedSetupHash) {
    throw "NEXUS-Setup.exe SHA-256 does not match checksums.txt"
}


Write-Host "General release assets: $assets"
Get-ChildItem -LiteralPath $assets -File |
    Select-Object Name, @{ Name = "MiB"; Expression = {
        [Math]::Round($_.Length / 1MB, 2)
    } } |
    Format-Table -AutoSize
Write-Host "ZIP SHA-256: $actualHash"
Write-Host "Installer SHA-256: $actualSetupHash"
