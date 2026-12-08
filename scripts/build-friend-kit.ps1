# Build a self-contained friend acceptance test kit.
[CmdletBinding()]
param(
    [string]$BuildDirectory = "build",
    [string]$OutputDirectory = "dist"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$output = Join-Path $root $OutputDirectory
$packageZip = Join-Path $output "NEXUS-windows-x64.zip"
$packageChecksums = Join-Path $output "checksums.txt"

if (-not (Test-Path -LiteralPath $packageZip) -or
    -not (Test-Path -LiteralPath $packageChecksums)) {
    & powershell.exe -NoProfile -ExecutionPolicy Bypass `
        -File (Join-Path $root "scripts\package-release.ps1") `
        -BuildDirectory $BuildDirectory -OutputDirectory $OutputDirectory
    if ($LASTEXITCODE -ne 0) { throw "package-release.ps1 failed." }
}

$version = "unknown"
$packageDir = Join-Path $output "package\NEXUS"
if (Test-Path (Join-Path $packageDir "VERSION")) {
    $version = (Get-Content -LiteralPath (Join-Path $packageDir "VERSION") -Raw).Trim()
} else {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [IO.Compression.ZipFile]::OpenRead($packageZip)
    try {
        $entry = $zip.Entries | Where-Object {
            $_.FullName.Replace("\", "/") -eq "NEXUS/VERSION"
        }
        if ($entry) {
            $reader = New-Object IO.StreamReader($entry.Open())
            try { $version = $reader.ReadToEnd().Trim() }
            finally { $reader.Dispose() }
        }
    } finally { $zip.Dispose() }
}
if ($version -eq "unknown") { throw "Cannot determine package VERSION." }

$stageRoot = Join-Path $output "friend-kit"
$stage = Join-Path $stageRoot "NEXUS-friend-test-kit"
if (Test-Path -LiteralPath $stageRoot) {
    Remove-Item -LiteralPath $stageRoot -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $stage | Out-Null

Copy-Item -LiteralPath $packageZip -Destination $stage
Copy-Item -LiteralPath $packageChecksums -Destination $stage
foreach ($file in @("README.md", "FRIEND_TEST_GUIDE.md", "REPORT_TEMPLATE.md",
                    "INSTALL.md", "RELEASE_NOTES.md")) {
    $source = Join-Path $root ("release-test\" + $file)
    if (-not (Test-Path -LiteralPath $source)) {
        throw "Missing friend-kit document: $source"
    }
    Copy-Item -LiteralPath $source -Destination $stage
}
foreach ($script in @("install.ps1", "update.ps1", "uninstall.ps1")) {
    Copy-Item -LiteralPath (Join-Path $root ("scripts\" + $script)) -Destination $stage
}

$startHere = @"
NEXUS $version - Friend Acceptance Test Kit

1. Read FRIEND_TEST_GUIDE.md.
2. Verify NEXUS-windows-x64.zip against checksums.txt.
3. Run install.ps1 with the local ZIP.
4. Fill in REPORT_TEMPLATE.md.
5. Send the completed report and logs back.

No build environment is required. Models are not bundled.
Do not use --purge-user-data on a profile containing real data.
"@
Set-Content -LiteralPath (Join-Path $stage "START_HERE.txt") -Value $startHere -Encoding ASCII

$kitZip = Join-Path $output ("NEXUS-" + $version + "-friend-test-kit.zip")
if (Test-Path -LiteralPath $kitZip) { Remove-Item -LiteralPath $kitZip -Force }
Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::CreateFromDirectory(
    $stageRoot, $kitZip, [IO.Compression.CompressionLevel]::Optimal, $false)

Add-Type -AssemblyName System.IO.Compression.FileSystem
$kit = [IO.Compression.ZipFile]::OpenRead($kitZip)
try {
    $names = $kit.Entries | ForEach-Object { $_.FullName.Replace("\", "/") }
    foreach ($required in @(
        "NEXUS-friend-test-kit/NEXUS-windows-x64.zip",
        "NEXUS-friend-test-kit/checksums.txt",
        "NEXUS-friend-test-kit/FRIEND_TEST_GUIDE.md",
        "NEXUS-friend-test-kit/REPORT_TEMPLATE.md",
        "NEXUS-friend-test-kit/INSTALL.md",
        "NEXUS-friend-test-kit/RELEASE_NOTES.md",
        "NEXUS-friend-test-kit/install.ps1")) {
        if (-not ($names -contains $required)) {
            throw "Friend kit is missing $required"
        }
    }
} finally { $kit.Dispose() }

$hash = (Get-FileHash -LiteralPath $kitZip -Algorithm SHA256).Hash.ToLowerInvariant()
$hashFile = [IO.Path]::ChangeExtension($kitZip, ".sha256")
Set-Content -LiteralPath $hashFile -Value "$hash  $([IO.Path]::GetFileName($kitZip))" -Encoding ASCII

Write-Host "Friend kit: $kitZip"
Write-Host "Version: $version"
Write-Host "Size: $([Math]::Round((Get-Item $kitZip).Length / 1MB, 2)) MiB"
Write-Host "SHA-256: $hash"
Write-Host "SHA-256 file: $hashFile"
