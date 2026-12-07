param(
    [Parameter(Mandatory = $true)][string]$SdkZip,
    [string]$WorkDirectory = "$env:TEMP\nexus-sdk-verify",
    [string]$Compiler = ""
)

$ErrorActionPreference = "Stop"
if (-not $Compiler -or -not (Test-Path $Compiler)) {
    $found = Get-Command g++.exe -ErrorAction SilentlyContinue
    if (-not $found) {
        $found = Get-Command g++ -ErrorAction SilentlyContinue
    }
    if (-not $found) {
        throw "g++ was not found; pass -Compiler with the MinGW g++ path"
    }
    $Compiler = $found.Source
}
if (Test-Path $WorkDirectory) {
    Remove-Item -Recurse -Force $WorkDirectory
}
New-Item -ItemType Directory -Force $WorkDirectory | Out-Null
Expand-Archive -Path $SdkZip -DestinationPath $WorkDirectory
$source = Join-Path $WorkDirectory "probe.cpp"
@'
#include "nexus/runtime/path.h"
#include "nexus/runtime/system.h"
#include "nexus/runtime/version.h"
#include <iostream>
int main() {
    const auto path = nexus::runtime::path_from_utf8("日本語 モデル/test.gguf");
    const auto budget = nexus::runtime::query_gpu_memory_budget();
    std::cout << nexus::runtime::kVersionString << " "
              << nexus::runtime::path_to_utf8(path) << " "
              << (budget.available ? budget.local_budget_bytes : 0) << "\n";
    return path.empty() ? 1 : 0;
}
'@ | Set-Content -Path $source -Encoding UTF8
$library = Join-Path $WorkDirectory "lib\libnexus_runtime.a"
$volk = Join-Path $WorkDirectory "lib\libnexus_volk.a"
$exe = Join-Path $WorkDirectory "probe.exe"
$linkInputs = @($library)
if (Test-Path $volk) {
    $linkInputs += $volk
}
& $Compiler -std=c++20 -I (Join-Path $WorkDirectory "include") $source `
    @linkInputs -lpsapi -ldxgi -lole32 -o $exe
if ($LASTEXITCODE -ne 0) {
    Write-Host "SDK LINK FAILED"
    exit 1
}
& $exe
if ($LASTEXITCODE -ne 0) {
    Write-Host "SDK RUN FAILED"
    exit 1
}
Write-Host "SDK VERIFICATION PASSED"
exit 0
