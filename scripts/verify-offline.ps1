param(
    [string]$InstallDir = "$env:LOCALAPPDATA\Programs\NEXUS"
)

$ErrorActionPreference = "Stop"
$bin = Join-Path $InstallDir "bin"
if (-not (Test-Path (Join-Path $bin "nexus.exe"))) {
    $bin = $InstallDir
}
$cli = Join-Path $bin "nexus.exe"
$server = Join-Path $bin "nexus-server.exe"
$tray = Join-Path $bin "nexus-tray.exe"
$docs = Join-Path $InstallDir "docs"
$failures = 0

function Check([string]$Name, [bool]$Condition) {
    if ($Condition) {
        Write-Host "PASS  $Name"
    } else {
        Write-Host "FAIL  $Name"
        $script:failures += 1
    }
}

Write-Host "NEXUS offline verification"
Write-Host "Install directory: $InstallDir"
Check "nexus.exe (CLI)" (Test-Path $cli)
Check "nexus-server.exe" (Test-Path $server)
# Presence only: the tray is a resident GUI process and must not be
# executed by an offline verification run.
Check "nexus-tray.exe (tray resident)" (Test-Path $tray)
Check "no unexpected executables" `
    (-not (Get-ChildItem -LiteralPath $InstallDir -Recurse -File -Filter "*.exe" `
        -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -notin @("nexus.exe", "nexus-server.exe",
                                        "nexus-tray.exe") }))
Check "runtime DLLs" ((Test-Path (Join-Path $bin 'libstdc++-6.dll')) -and
                      (Test-Path (Join-Path $bin 'libgcc_s_seh-1.dll')) -and
                      (Test-Path (Join-Path $bin 'libwinpthread-1.dll')))
Check "documentation" (Test-Path $docs)
Check "CLI documentation" (Test-Path (Join-Path $docs 'CLI.md'))
Check "Web GUI files" ((Test-Path (Join-Path $bin 'gui\index.html')) -and
    (Test-Path (Join-Path $bin 'gui\app.js')) -and
    (Test-Path (Join-Path $bin 'gui\styles.css')))
Check "distribution manifest" (Test-Path (Join-Path $InstallDir 'DISTRIBUTION'))
Check "README" (Test-Path (Join-Path $InstallDir 'README.md'))
Check "licenses" ((Test-Path (Join-Path $InstallDir 'LICENSES.md')) -and
                      (Test-Path (Join-Path $InstallDir 'LICENSE')))

if (Test-Path $cli) {
    & $cli --version | Out-Host
    & $cli status | Out-Host
    Check "CLI status" ($LASTEXITCODE -eq 0)
    & $cli doctor | Out-Host
    Check "CLI doctor (warnings allowed)" ($LASTEXITCODE -eq 0)
    & $cli --help | Out-Host
    Check "CLI help" ($LASTEXITCODE -eq 0)
    & $cli runtime info | Out-Host
    Check "runtime info" ($LASTEXITCODE -eq 0)
    & $cli runtime selftest --threads 4 | Out-Host
    Check "runtime selftest" ($LASTEXITCODE -eq 0)
    & $cli gpu info | Out-Host
    Write-Host "GPU info exit code: $LASTEXITCODE (CPU-only is valid)"
}

if (Test-Path $server) {
    & $server --version | Out-Host
    Check "API server version" ($LASTEXITCODE -eq 0)
}

if ($failures -ne 0) {
    Write-Host "OFFLINE VERIFICATION FAILED ($failures check(s))"
    exit 1
}
Write-Host "OFFLINE VERIFICATION PASSED"
Write-Host "The checks above do not require a network connection or a model file."
exit 0
