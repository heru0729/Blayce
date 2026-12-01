param(
    [switch]$NoTests,
    [string]$BuildDir = "",
    [string]$Configuration = "Release"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

if (-not $BuildDir) {
    $BuildDir = Join-Path $root "build"
}

$ninja = Get-Command ninja.exe -ErrorAction SilentlyContinue
if (-not $ninja) {
    $localNinja = Join-Path $root "tools\ninja.exe"
    if (Test-Path $localNinja) {
        $ninja = $localNinja
    }
}
if (-not $ninja) {
    throw "Ninja not found. Install Ninja or place ninja.exe in tools\."
}

$gxx = Get-Command g++.exe -ErrorAction SilentlyContinue
if (-not $gxx) {
    $msys = "C:\msys64\mingw64\bin"
    if (Test-Path (Join-Path $msys "g++.exe")) {
        $env:PATH = "$msys;$env:PATH"
        $gxx = Get-Command g++.exe
    }
}
if (-not $gxx) {
    throw "g++.exe not found. Add MinGW-w64 to PATH (for example C:\msys64\mingw64\bin)."
}

$tools = Join-Path $root "tools"
if (Test-Path (Join-Path $tools "ninja.exe")) {
    $env:PATH = "$tools;$env:PATH"
}

$testsValue = if ($NoTests) { "OFF" } else { "ON" }
Write-Host "Configuring NEXUS ($Configuration, tests=$testsValue)" -ForegroundColor Cyan
& cmake -S $root -B $BuildDir -G Ninja `
    "-DCMAKE_BUILD_TYPE=$Configuration" `
    "-DNEXUS_BUILD_TESTS=$testsValue" `
    "-DCMAKE_CXX_COMPILER=$($gxx.Source)"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Building NEXUS" -ForegroundColor Cyan
& cmake --build $BuildDir
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if (-not $NoTests) {
    Write-Host "Running tests" -ForegroundColor Cyan
    & ctest --test-dir $BuildDir --output-on-failure
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

Write-Host "Build complete: $BuildDir" -ForegroundColor Green
