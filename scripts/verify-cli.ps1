param(
    [Parameter(Mandatory = $true)][string]$Nexus,
    [string]$ModelPath = ""
)

$ErrorActionPreference = "Stop"
$failures = 0

function Check([string]$Name, [scriptblock]$Action) {
    Write-Host "== $Name"
    & $Action
    if ($LASTEXITCODE -ne 0) {
        Write-Host "FAIL  $Name (exit $LASTEXITCODE)"
        $script:failures += 1
    } else {
        Write-Host "PASS  $Name"
    }
}

Check "version" { & $Nexus --version }
Check "help" { & $Nexus --help }
Check "runtime info" { & $Nexus runtime info }
Check "runtime selftest" { & $Nexus runtime selftest --threads 4 }
Check "server command" { & $Nexus server --version }
Check "config" { & $Nexus config }

if ($ModelPath -ne "") {
    if (-not (Test-Path $ModelPath)) {
        Write-Host "FAIL  model path does not exist: $ModelPath"
        $failures += 1
    } else {
        Check "models info" { & $Nexus models info $ModelPath }
        Check "generate" {
            & $Nexus generate $ModelPath --prompt "Once upon a time" `
                --max-new-tokens 2 --threads 4 --context 0 --backend cpu
        }
    }
}

if ($failures -ne 0) {
    Write-Host "CLI VERIFICATION FAILED ($failures check(s))"
    exit 1
}
Write-Host "CLI VERIFICATION PASSED"
exit 0
