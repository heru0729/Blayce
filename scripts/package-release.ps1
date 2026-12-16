# Build the portable NEXUS Windows x64 release ZIP and checksums.
[CmdletBinding()]
param(
    [string]$BuildDirectory = "build",
    [string]$OutputDirectory = "dist",
    [switch]$SkipPortableTest
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root $BuildDirectory
$output = Join-Path $root $OutputDirectory
$work = Join-Path $output "package"
$packageRoot = Join-Path $work "NEXUS"
$bin = Join-Path $packageRoot "bin"
$docs = Join-Path $packageRoot "docs"
$zipPath = Join-Path $output "NEXUS-windows-x64.zip"
$checksumsPath = Join-Path $output "checksums.txt"

function Require([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path)) {
        throw "Required file is missing: $Path"
    }
}

$cli = Join-Path $build "cli\nexus.exe"
$server = Join-Path $build "server\nexus-server.exe"
Require $cli
Require $server
# Tray resident (bin\nexus-tray.exe): the Start Menu shortcut, logon
# autostart and NEXUS-Setup.exe all launch it, so it is a required part
# of the package. Its CMake target lives in the parallel tray branch and
# its build-output directory is not fixed here, so locate the built
# executable anywhere under the build tree.
$tray = Get-ChildItem -LiteralPath $build -Recurse -File `
    -Filter "nexus-tray.exe" -ErrorAction SilentlyContinue |
    Select-Object -First 1
if (-not $tray) {
    throw ("Required file is missing: nexus-tray.exe under $build. " +
        "The tray resident is built by the parallel tray branch; " +
        "without it the package, shortcuts and installer cannot be " +
        "produced. Merge the tray work and rebuild.")
}
Require (Join-Path $root "scripts\install.ps1")
Require (Join-Path $root "scripts\update.ps1")
Require (Join-Path $root "scripts\uninstall.ps1")
Require (Join-Path $root "scripts\verify-offline.ps1")
Require (Join-Path $root "gui\index.html")
Require (Join-Path $root "gui\app.js")
Require (Join-Path $root "gui\styles.css")

$versionFile = Join-Path $root "engine\include\nexus\runtime\version.h"
$versionText = Get-Content -LiteralPath $versionFile -Raw
if ($versionText -notmatch 'kVersionString\s*=\s*"([^"]+)"') {
    throw "Cannot read kVersionString from $versionFile"
}
$version = $Matches[1]

if (Test-Path -LiteralPath $work) {
    Remove-Item -LiteralPath $work -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $bin | Out-Null
New-Item -ItemType Directory -Force -Path $docs | Out-Null

Copy-Item -LiteralPath $cli -Destination $bin
Copy-Item -LiteralPath $server -Destination $bin
Copy-Item -LiteralPath $tray.FullName -Destination $bin

# Web GUI static files. They go next to nexus-server.exe (bin\gui) so the
# server's default GUI detection (exe-dir/gui) enables serving without
# --gui-dir. The GUI is plain HTML/CSS/JS; no build step or extra runtime.
$guiDest = Join-Path $bin "gui"
New-Item -ItemType Directory -Force -Path $guiDest | Out-Null
Copy-Item -Path (Join-Path $root "gui\*") -Destination $guiDest -Recurse

$runtimeDirs = @()
$gxx = Get-Command g++.exe -ErrorAction SilentlyContinue
if (-not $gxx) { $gxx = Get-Command g++ -ErrorAction SilentlyContinue }
if ($gxx) { $runtimeDirs += (Split-Path $gxx.Source -Parent) }
foreach ($entry in ($env:PATH -split ";")) {
    if ($entry -and ($runtimeDirs -notcontains $entry)) {
        $runtimeDirs += $entry
    }
}
if ($runtimeDirs -notcontains "C:\msys64\mingw64\bin") {
    $runtimeDirs += "C:\msys64\mingw64\bin"
}
foreach ($dll in @("libstdc++-6.dll", "libgcc_s_seh-1.dll",
                   "libwinpthread-1.dll")) {
    $source = $null
    foreach ($directory in $runtimeDirs) {
        $candidate = Join-Path $directory $dll
        if (Test-Path -LiteralPath $candidate) {
            $source = $candidate
            break
        }
    }
    if ($null -eq $source) {
        throw "Required MinGW runtime DLL not found: $dll"
    }
    Copy-Item -LiteralPath $source -Destination $bin
}

Copy-Item -LiteralPath (Join-Path $root "README.md") -Destination $packageRoot
Copy-Item -LiteralPath (Join-Path $root "LICENSE") -Destination $packageRoot
Copy-Item -LiteralPath (Join-Path $root "docs\LICENSES.md") `
    -Destination (Join-Path $packageRoot "LICENSES.md")
$docFiles = @(
    "INSTALL.md", "QUICKSTART.md", "CLI.md", "CLI_REFERENCE.md",
    "API_SERVER.md", "API_ERRORS.md", "API_SERVER_SECURITY.md",
    "LIMITATIONS.md", "COMPATIBILITY.md", "LICENSES.md", "FAQ.md",
    "SUPPORT_MATRIX.md", "ARCHITECTURE.md", "BUILD.md", "CHANGELOG.md",
    "SDK.md", "DEVELOPER_PLATFORM.md", "VULKAN_BACKEND.md",
    "RELEASE_NOTES_GUI.md"
)
foreach ($doc in $docFiles) {
    $source = Join-Path $root ("docs\" + $doc)
    Require $source
    Copy-Item -LiteralPath $source -Destination $docs
}
if (Test-Path (Join-Path $root "docs\assets")) {
    Copy-Item -Path (Join-Path $root "docs\assets\*") `
        -Destination (Join-Path $docs "assets") -Recurse
}
Copy-Item -LiteralPath (Join-Path $root "scripts\update.ps1") -Destination $packageRoot
Copy-Item -LiteralPath (Join-Path $root "scripts\uninstall.ps1") -Destination $packageRoot
Copy-Item -LiteralPath (Join-Path $root "scripts\install.ps1") -Destination $packageRoot
Copy-Item -LiteralPath (Join-Path $root "scripts\verify-offline.ps1") -Destination $packageRoot

# Developer components for the All install mode. They are sources/tools, not
# additional binaries: the single nexus.exe already contains both backends.
$devRoot = Join-Path $packageRoot "dev"
New-Item -ItemType Directory -Force -Path $devRoot | Out-Null
foreach ($pair in @(
        @("sdk\python", "sdk-python"),
        @("sdk\typescript", "sdk-typescript"),
        @("sdk\cpp", "sdk-cpp"),
        @("mcp", "mcp"))) {
    $source = Join-Path $root $pair[0]
    $target = Join-Path $devRoot $pair[1]
    if (Test-Path -LiteralPath $source) {
        New-Item -ItemType Directory -Force -Path $target | Out-Null
        Copy-Item -Path (Join-Path $source "*") -Destination $target -Recurse
    }
}
Set-Content -LiteralPath (Join-Path $devRoot "DEV-COMPONENTS.txt") `
    -Encoding ASCII -Value @(
    "NEXUS $version developer components",
    "- sdk-python   : Python client for the local API (sdk/python)",
    "- sdk-typescript: TypeScript client for the local API (sdk/typescript)",
    "- sdk-cpp      : C++20 client sources and examples (sdk/cpp)",
    "- mcp          : dependency-free MCP server/client/agent (mcp)",
    "The runtime binary already includes the CPU and Vulkan backends.",
    "Components are copied as-is by the All install mode; Standard and",
    "Portable installs leave them inside the ZIP only."
)
Set-Content -LiteralPath (Join-Path $packageRoot "VERSION") -Value $version `
    -Encoding ASCII
# Distribution identity stays format=2/unified-cli for now so existing
# installers/updaters keep accepting the package; renaming the identity
# (e.g. interface=web-gui, format=3) is a release-policy decision that
# must be coordinated with update.ps1 in already-installed versions.
Set-Content -LiteralPath (Join-Path $packageRoot "DISTRIBUTION") -Value @(
    "format=2",
    "interface=unified-cli",
    "gui=web",
    "channel=stable"
) -Encoding ASCII

$unexpectedExe = Get-ChildItem -LiteralPath $packageRoot -Recurse -File -Filter "*.exe" |
    Where-Object { $_.Name -notin @("nexus.exe", "nexus-server.exe",
                                    "nexus-tray.exe") }
if ($unexpectedExe) {
    throw "Unexpected executable must not be packaged: $($unexpectedExe[0].FullName)"
}
foreach ($required in @("bin\nexus.exe", "bin\nexus-server.exe",
                        "bin\nexus-tray.exe",
                        "bin\gui\index.html", "bin\gui\app.js",
                        "bin\gui\styles.css", "bin\libstdc++-6.dll",
                        "bin\libgcc_s_seh-1.dll", "bin\libwinpthread-1.dll",
                        "VERSION", "DISTRIBUTION", "update.ps1", "uninstall.ps1",
                        "install.ps1", "verify-offline.ps1", "docs\CLI.md",
                        "docs\INSTALL.md")) {
    Require (Join-Path $packageRoot $required)
}

if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory(
    $work, $zipPath, [System.IO.Compression.CompressionLevel]::Optimal, $false)
if (-not (Test-Path -LiteralPath $zipPath)) {
    throw "ZIP was not created: $zipPath"
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [System.IO.Compression.ZipFile]::OpenRead($zipPath)
try {
    foreach ($entry in $zip.Entries) {
        $name = $entry.FullName.Replace("\", "/")
        if (-not $name.StartsWith("NEXUS/")) {
            throw "ZIP entry is not under NEXUS/: $name"
        }
        if ($name -match "(^|/)\.\.(/|$)") {
            throw "ZIP contains a traversal entry: $name"
        }
        if ($name -match "(?i)\.exe$" -and
            $name -notin @("NEXUS/bin/nexus.exe", "NEXUS/bin/nexus-server.exe",
                           "NEXUS/bin/nexus-tray.exe")) {
            throw "ZIP contains an unexpected executable: $name"
        }
    }
} finally {
    $zip.Dispose()
}

$hash = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
$checksumLines = @(
    "# NEXUS distribution: unified-cli",
    "# package-format: 2",
    "$hash  NEXUS-windows-x64.zip"
)
Set-Content -LiteralPath $checksumsPath -Value $checksumLines -Encoding ASCII

if (-not $SkipPortableTest) {
    $testRoot = Join-Path $env:TEMP ("nexus-portable-" + [guid]::NewGuid().ToString("N"))
    try {
        New-Item -ItemType Directory -Force -Path $testRoot | Out-Null
        Expand-Archive -LiteralPath $zipPath -DestinationPath $testRoot -Force
        $portable = Join-Path $testRoot "NEXUS"
        $portableCli = Join-Path $portable "bin\nexus.exe"
        if (-not (Test-Path -LiteralPath $portableCli)) {
            throw "Portable ZIP does not contain bin\nexus.exe"
        }
        $env:PATH = "$(Join-Path $portable 'bin');$env:PATH"
        & $portableCli version | Out-Host
        if ($LASTEXITCODE -ne 0) { throw "Portable nexus version failed" }
        & $portableCli status | Out-Host
        if ($LASTEXITCODE -ne 0) { throw "Portable nexus status failed" }
        & $portableCli doctor | Out-Host
        if ($LASTEXITCODE -ne 0) { throw "Portable nexus doctor failed" }
        & $portableCli --help | Out-Host
        if ($LASTEXITCODE -ne 0) { throw "Portable CLI help failed" }
        $helpText = (& $portableCli --help 2>&1 | Out-String)
        if ($helpText -notmatch "Web GUI") {
            throw "Portable package is not the GUI-first build (missing Web GUI guidance)"
        }
        foreach ($guiFile in @("bin\gui\index.html", "bin\gui\app.js",
                               "bin\gui\styles.css")) {
            if (-not (Test-Path -LiteralPath (Join-Path $portable $guiFile))) {
                throw "Portable package is missing Web GUI file: $guiFile"
            }
        }
        # The tray is a resident GUI process; never execute it in the
        # portable test (it would keep running). Presence is checked.
        if (-not (Test-Path -LiteralPath (Join-Path $portable "bin\nexus-tray.exe"))) {
            throw "Portable package is missing bin\nexus-tray.exe"
        }
        $serverHelp = (& (Join-Path $portable "bin\nexus-server.exe") --help 2>&1 | Out-String)
        if ($serverHelp -notmatch "--gui-dir") {
            throw "Portable nexus-server does not support Web GUI serving"
        }
        $distribution = Get-Content -LiteralPath (Join-Path $portable "DISTRIBUTION") -Raw
        if ($distribution -notmatch "(?m)^format=2\s*$" -or
            $distribution -notmatch "(?m)^interface=unified-cli\s*$") {
            throw "Portable package distribution manifest is invalid"
        }
        & $portableCli runtime selftest --threads 2 | Out-Host
        if ($LASTEXITCODE -ne 0) { throw "Portable runtime selftest failed" }
    } finally {
        Remove-Item -LiteralPath $testRoot -Recurse -Force -ErrorAction SilentlyContinue
    }
}

Write-Host "Release package: $zipPath"
Write-Host "Size: $([Math]::Round((Get-Item $zipPath).Length / 1MB, 2)) MiB"
Write-Host "SHA-256: $hash"
Write-Host "Checksums: $checksumsPath"
