param(
    [string]$BuildDirectory = "build",
    [string]$Configuration = "Release"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root $BuildDirectory
$stage = Join-Path $root "dist\stage"
$cli = Join-Path $build "cli\nexus.exe"
$server = Join-Path $build "server\nexus-server.exe"
$icon = Join-Path $root "hub\nexus.ico"

if (-not (Test-Path $cli) -or -not (Test-Path $server)) {
    Write-Host "Build artifacts are missing. Building..."
    cmake --build $build --config $Configuration
}
if (-not (Test-Path $cli)) {
    throw "Required CLI binary not found: $cli"
}
if (-not (Test-Path $server)) {
    throw "Required API server binary not found: $server"
}
if (-not (Test-Path $icon)) {
    throw "Required NEXUS icon not found: $icon"
}

Write-Host "Staging NEXUS files..."
if (Test-Path $stage) {
    Remove-Item -Recurse -Force $stage
}
New-Item -ItemType Directory -Force $stage | Out-Null
New-Item -ItemType Directory -Force (Join-Path $stage "docs") | Out-Null

Copy-Item $cli $stage
Copy-Item $server $stage
Copy-Item $icon (Join-Path $stage "nexus.ico")
$runtime_dirs = @()
$gxx = Get-Command g++.exe -ErrorAction SilentlyContinue
if (-not $gxx) {
    $gxx = Get-Command g++ -ErrorAction SilentlyContinue
}
if ($gxx) {
    $runtime_dirs += (Split-Path $gxx.Source -Parent)
}
foreach ($entry in ($env:PATH -split ';')) {
    if ($entry -and ($runtime_dirs -notcontains $entry)) {
        $runtime_dirs += $entry
    }
}
if ($runtime_dirs -notcontains "C:\msys64\mingw64\bin") {
    $runtime_dirs += "C:\msys64\mingw64\bin"
}
foreach ($dll in @("libstdc++-6.dll", "libgcc_s_seh-1.dll", "libwinpthread-1.dll")) {
    $source = $null
    foreach ($directory in $runtime_dirs) {
        $candidate = Join-Path $directory $dll
        if (Test-Path $candidate) {
            $source = $candidate
            break
        }
    }
    if ($null -eq $source) {
        throw "Required MinGW runtime DLL not found: $dll (searched: $($runtime_dirs -join ', '))"
    }
    Copy-Item $source $stage
}
Copy-Item (Join-Path $root "README.md") $stage
Copy-Item (Join-Path $root "LICENSE") $stage
Copy-Item (Join-Path $root "docs\LICENSES.md") (Join-Path $stage "LICENSES.md")
Copy-Item (Join-Path $root "docs\*") (Join-Path $stage "docs") -Recurse
Copy-Item (Join-Path $root "scripts\verify-offline.ps1") $stage

$makensis = "C:\msys64\mingw64\bin\makensis.exe"
if (-not (Test-Path $makensis)) {
    $found = Get-Command makensis -ErrorAction SilentlyContinue
    if ($found) {
        $makensis = $found.Source
    } else {
        throw "makensis was not found. Install NSIS or add it to PATH."
    }
}

Write-Host "Building installer..."
& $makensis -V2 (Join-Path $root "installer\nexus.nsi")
if ($LASTEXITCODE -ne 0) {
    throw "makensis failed with exit code $LASTEXITCODE"
}

$setup = Join-Path $root "dist\NEXUS-1.0.0-rc.9-Setup.exe"
if (-not (Test-Path $setup)) {
    throw "Installer output was not created: $setup"
}
$hash = (Get-FileHash $setup -Algorithm SHA256).Hash.ToLower()
$size = [Math]::Round((Get-Item $setup).Length / 1MB, 2)
Write-Host "Installer: $setup"
Write-Host "Size: $size MiB"
Write-Host "SHA-256: $hash"
