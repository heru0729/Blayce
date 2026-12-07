param(
    [Parameter(Mandatory = $true)][string]$BuildDirectory,
    [string]$OutputDirectory = "dist-sdk"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$versionFile = Join-Path $root "engine\include\nexus\runtime\version.h"
$versionText = Get-Content $versionFile -Raw
if ($versionText -notmatch 'kVersionString\s*=\s*"([^"]+)"') {
    throw "Cannot read kVersionString from $versionFile"
}
$version = $Matches[1]
$runtime = Join-Path $BuildDirectory "engine\libnexus_runtime.a"
$volk = Join-Path $BuildDirectory "engine\libnexus_volk.a"
if (-not (Test-Path $runtime)) {
    throw "Missing SDK runtime library: $runtime"
}
$hasVolk = Test-Path $volk
$stage = Join-Path $env:TEMP ("nexus-sdk-stage-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force "$stage\include\nexus\runtime" | Out-Null
New-Item -ItemType Directory -Force "$stage\lib" | Out-Null
Copy-Item (Join-Path $root "engine\include\nexus\runtime\*.h") `
    "$stage\include\nexus\runtime\"
Copy-Item $runtime "$stage\lib\"
if ($hasVolk) {
    Copy-Item $volk "$stage\lib\"
}
Copy-Item (Join-Path $root "LICENSE") "$stage\LICENSE"
Copy-Item (Join-Path $root "docs\LICENSES.md") "$stage\LICENSES.md"
$readme = @"
NEXUS Runtime SDK $version
========================

Contents:
- include/nexus/runtime/*.h : public Runtime API
- lib/libnexus_runtime.a    : static Runtime library (MinGW-w64)
- lib/libnexus_volk.a       : Vulkan loader (Vulkan builds only)
- LICENSE                   : MIT for NEXUS original code
- LICENSES.md               : third-party/model license notes

Includes the TUI/CLI surface, API Server management, paged/trimmed Vulkan KV,
process-wide GPU reservations, SSE API, and UTF-8 path conversion. Not an
official 1.0.0 release.
Built with MinGW-w64 GCC 15.2.0 for Windows x64.
Link requirements: libnexus_runtime.a [libnexus_volk.a for Vulkan] -lpsapi -ldxgi -lole32
For CPU-only, build the Runtime with -DNEXUS_ENABLE_VULKAN=OFF.
Model files are not included.
"@
if (-not $hasVolk) {
    $readme = $readme.Replace(
        "- lib/libnexus_volk.a       : Vulkan loader (Vulkan builds only)`n",
        "")
}
Set-Content -Path "$stage\README-SDK.txt" -Value $readme -Encoding UTF8
$outputRoot = Join-Path $root $OutputDirectory
New-Item -ItemType Directory -Force $outputRoot | Out-Null
$zip = Join-Path $outputRoot "NEXUS-$version-SDK.zip"
if (Test-Path $zip) { Remove-Item $zip -Force }
Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::CreateFromDirectory(
    $stage, $zip, [IO.Compression.CompressionLevel]::Optimal, $false)
Remove-Item -Recurse -Force $stage
$hash = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
Write-Host "SDK: $zip"
Write-Host "SHA-256: $hash"
