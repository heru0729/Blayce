param(
    [Parameter(Mandatory = $true)][string]$Nexus,
    [Parameter(Mandatory = $true)][string]$ModelPath,
    [string]$WorkDirectory = "$env:TEMP\nexus-cli-tui-verify"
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

function Quote-Argument([string]$Value) {
    if ($Value -match '[\s"]') {
        return '"' + $Value.Replace('"', '\"') + '"'
    }
    return $Value
}

function Invoke-Tui([string[]]$Lines, [string[]]$Arguments,
                    [string]$OutFile) {
    $inputFile = Join-Path $WorkDirectory "input.txt"
    $text = ($Lines -join "`n") + "`n"
    [IO.File]::WriteAllText($inputFile, $text,
                            (New-Object Text.UTF8Encoding($false)))
    $argumentLine = ($Arguments | ForEach-Object { Quote-Argument $_ }) -join " "
    $command = "cd /d `"$WorkDirectory`" && `"$Nexus`" $argumentLine " +
               "< `"$inputFile`" > `"$OutFile`" 2>&1"
    & cmd.exe /c $command | Out-Null
    $exit = $LASTEXITCODE
    $output = [IO.File]::ReadAllText($OutFile,
                                     (New-Object Text.UTF8Encoding($false)))
    return @{ ExitCode = $exit; Output = $output }
}

function Invoke-Nexus([string[]]$Arguments, [string]$OutFile,
                      [string]$ErrorFile = "") {
    $argumentLine = ($Arguments | ForEach-Object { Quote-Argument $_ }) -join " "
    $errorRedirect = if ($ErrorFile -eq "") { "2>&1" } else {
        "2> `"$ErrorFile`""
    }
    $command = "cd /d `"$WorkDirectory`" && `"$Nexus`" $argumentLine " +
               "> `"$OutFile`" $errorRedirect"
    & cmd.exe /c $command | Out-Null
    $exit = $LASTEXITCODE
    $output = [IO.File]::ReadAllText($OutFile,
                                     (New-Object Text.UTF8Encoding($false)))
    return @{ ExitCode = $exit; Output = $output }
}

if (Test-Path $WorkDirectory) {
    Remove-Item -Recurse -Force $WorkDirectory
}
New-Item -ItemType Directory -Force $WorkDirectory | Out-Null
$models = Join-Path $WorkDirectory "models with space"
$data = Join-Path $WorkDirectory "data"
New-Item -ItemType Directory -Force $models, $data | Out-Null
$modelCopy = Join-Path $models "テスト モデル.gguf"
Copy-Item -Path $ModelPath -Destination $modelCopy
$baseArgs = @("--plain", "--no-color", "--data-dir", $data,
              "--models-dir", $models, "--model", $modelCopy,
              "--max-tokens", "2", "--backend", "cpu")
$helpOut = Join-Path $WorkDirectory "help.txt"

$result = Invoke-Nexus @("--plain", "--help") $helpOut
Check "CLI help exit 0" ($result.ExitCode -eq 0)
Check "CLI help describes commands" `
    ($result.Output -match "/help" -and $result.Output -match "/sessions")

$result = Invoke-Nexus @("version") (Join-Path $WorkDirectory "version.txt")
Check "CLI version is 1.0.0" ($result.Output -match "nexus 1\.0\.0")

$result = Invoke-Nexus @("tui", "--help") `
    (Join-Path $WorkDirectory "removed-tui.txt")
Check "tui command removed" (($result.ExitCode -ne 0) -and
    ($result.Output -match "Unknown or incomplete command"))
$result = Invoke-Nexus @("chat", "--help") `
    (Join-Path $WorkDirectory "removed-chat.txt")
Check "chat command removed" (($result.ExitCode -ne 0) -and
    ($result.Output -match "Unknown or incomplete command"))

$result = Invoke-Tui @("/help", "/exit") $baseArgs `
    (Join-Path $WorkDirectory "plain-help.txt")
Check "CLI plain startup exit 0" ($result.ExitCode -eq 0)
Check "CLI plain header" ($result.Output -match "NEXUS .* CLI")
Check "CLI plain help" ($result.Output -match "/model /copy /session")
Check "CLI plain ANSI-free with no-color" `
    (-not $result.Output.Contains([char]27))

$result = Invoke-Tui @("/not-a-command", "/exit") $baseArgs `
    (Join-Path $WorkDirectory "bad-command.txt")
Check "unknown CLI command is reported" `
    ($result.Output -match "unknown command")

$result = Invoke-Tui @("/model", "/model 1", "/stats", "/exit") `
    $baseArgs (Join-Path $WorkDirectory "models.txt")
Check "CLI lists Japanese model" `
    ($result.Output.Contains("テスト モデル.gguf"))
Check "CLI loads model by index" ($result.Output -match "Model ready")
Check "CLI reports backend after load" `
    ($result.Output -match "Backend: NEXUS")

$result = Invoke-Tui @("Once upon a time", "/stats", "/session save demo",
                       "/exit") $baseArgs `
    (Join-Path $WorkDirectory "generation.txt")
Check "CLI generation streams completion" `
    ($result.Output -match "NEXUS>" -and $result.Output -match "\[finish\]")
Check "CLI session saved" ($result.Output -match "Saved demo.txt")
Check "CLI session file exists" `
    (Test-Path (Join-Path $data "conversations\demo.txt"))

$result = Invoke-Tui @("/session open demo", "/history", "/exit") `
    $baseArgs (Join-Path $WorkDirectory "session-open.txt")
Check "CLI session open" ($result.Output -match "Opened demo")
Check "CLI session history contains prompt" `
    ($result.Output -match "You: Once upon a time")

$result = Invoke-Tui @("/session open demo", "/session rename renamed",
                       "/sessions", "/session delete renamed", "/sessions",
                       "/clear", "/history", "/backend", "/settings",
                       "/hardware", "/benchmark", "/quit") $baseArgs `
    (Join-Path $WorkDirectory "commands.txt")
Check "CLI session rename" ($result.Output -match "Renamed to renamed")
Check "CLI session delete" ($result.Output -match "Deleted renamed")
Check "CLI session list" ($result.Output -match "Saved sessions:")
Check "CLI clear/history" `
    ($result.Output -match "Conversation cleared" -and
     $result.Output -match "No conversation history")
Check "CLI backend command" ($result.Output -match "Current backend:")
Check "CLI settings command" ($result.Output -match "data: " -and
    $result.Output -match "max_tokens:")
Check "CLI hardware command" ($result.Output -match "CPU: " -and
    $result.Output -match "RAM: ")
Check "CLI benchmark command" ($result.Output -match "TTFT ")

$result = Invoke-Tui @("こんにちは", "/stats", "/exit") $baseArgs `
    (Join-Path $WorkDirectory "japanese.txt")
Check "CLI Japanese prompt is accepted" `
    ($result.Output.Contains("You> こんにちは"))
Check "CLI Japanese output has no replacement char" `
    (-not $result.Output.Contains([char]0xfffd))

$result = Invoke-Tui @("Once upon a time", "/exit") `
    ($baseArgs + @("--cancel-after-first-token")) `
    (Join-Path $WorkDirectory "cancel.txt")
Check "CLI cancellation path" ($result.Output -match "cancelled")

$jsonOut = Join-Path $WorkDirectory "json.txt"
$jsonError = Join-Path $WorkDirectory "json.err"
$result = Invoke-Nexus @("generate", $ModelPath, "--prompt",
                        "Once upon a time", "--max-new-tokens", "2",
                        "--temperature", "0", "--threads", "2",
                        "--context", "128", "--backend", "cpu", "--json") `
    $jsonOut $jsonError
Check "JSON generation exit 0" ($result.ExitCode -eq 0)
try {
    $json = $result.Output | ConvertFrom-Json
    Check "JSON has generated text" ($json.text.Length -ge 0)
    Check "JSON reports finish reason" ($json.finish_reason -eq "max_tokens")
    Check "JSON reports generated tokens" ($json.generated_tokens -eq 2)
} catch {
    Check "JSON is parseable" $false
}

$stdinOut = Join-Path $WorkDirectory "stdin-json.txt"
$stdinError = Join-Path $WorkDirectory "stdin-json.err"
$stdinIn = Join-Path $WorkDirectory "stdin-prompt.txt"
[IO.File]::WriteAllText($stdinIn, "Once upon a time",
                        (New-Object Text.UTF8Encoding($false)))
$argumentLine = (@("generate", $ModelPath, "--prompt", "-",
                   "--max-new-tokens", "2", "--temperature", "0",
                   "--threads", "2", "--context", "128",
                   "--backend", "cpu", "--json") |
    ForEach-Object { Quote-Argument $_ }) -join " "
$command = "cd /d `"$WorkDirectory`" && `"$Nexus`" $argumentLine " +
           "< `"$stdinIn`" > `"$stdinOut`" 2> `"$stdinError`""
& cmd.exe /c $command | Out-Null
$stdinExit = $LASTEXITCODE
$stdinText = [IO.File]::ReadAllText($stdinOut,
                                    (New-Object Text.UTF8Encoding($false)))
Check "stdin prompt generation exit 0" ($stdinExit -eq 0)
try {
    $stdinJson = $stdinText | ConvertFrom-Json
    Check "stdin JSON generated tokens" ($stdinJson.generated_tokens -eq 2)
} catch {
    Check "stdin JSON is parseable" $false
}

$invalidOut = Join-Path $WorkDirectory "invalid.txt"
$result = Invoke-Nexus @("generate", $ModelPath, "--not-an-option") `
    $invalidOut
Check "invalid generate option exits nonzero" ($result.ExitCode -ne 0)

$bareOut = Join-Path $WorkDirectory "bare.txt"
$result = Invoke-Nexus -Arguments @() -OutFile $bareOut
Check "bare nexus keeps non-interactive usage" `
    ($result.ExitCode -eq 0 -and $result.Output -match "Usage: nexus")

if ($failures -ne 0) {
    Write-Host "CLI VERIFICATION FAILED ($failures)"
    exit 1
}
Write-Host "CLI VERIFICATION PASSED"
exit 0
