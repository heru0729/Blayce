param(
    [Parameter(Mandatory = $true)][string]$Nexus,
    [Parameter(Mandatory = $true)][string]$TinyLlama,
    [Parameter(Mandatory = $true)][string]$Mistral,
    [string]$OutputDirectory = "$env:TEMP\nexus-japanese-quality",
    [int]$MaxTokens = 64
)

$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = New-Object System.Text.UTF8Encoding($false)
$OutputEncoding = [Console]::OutputEncoding
$script:failures = 0
if (Test-Path $OutputDirectory) { Remove-Item -Recurse -Force $OutputDirectory }
New-Item -ItemType Directory -Force $OutputDirectory | Out-Null

$prompts = @(
    @{ id = "intro"; text = "自己紹介をしてください。"; tokens = 64 },
    @{ id = "seasons"; text = "日本の四季について、それぞれ一言で説明してください。"; tokens = 64 },
    @{ id = "translate"; text = "「猫が机の上で眠っています」を英語に翻訳してください。"; tokens = 64 },
    @{ id = "code"; text = "Pythonで1から10までを足す関数を書いてください。"; tokens = 96 },
    @{ id = "summary"; text = "次の文章を一文で要約してください：NEXUSはローカル環境で大規模言語モデルを実行するためのアプリケーションです。"; tokens = 64 },
    @{ id = "chat"; text = "こんにちは。今日は何を手伝えますか？"; tokens = 64 },
    @{ id = "keigo"; text = "上司への業務報告メールを、丁寧な敬語で書いてください。"; tokens = 96 },
    @{ id = "long"; text = "NEXUSの特徴と、ローカルLLMを使う利点を200字程度で説明してください。"; tokens = 128 }
)

function Extract-Generated([string[]]$Lines) {
    $start = -1
    for ($i = 0; $i -lt $Lines.Count; $i++) {
        if ($Lines[$i] -match '^RAM estimate:') { $start = $i + 1 }
    }
    if ($start -lt 0) { return ($Lines -join "`n") }
    $end = $Lines.Count
    for ($i = $start; $i -lt $Lines.Count; $i++) {
        if ($Lines[$i] -match '^finish:') { $end = $i; break }
    }
    return (($Lines[$start..($end - 1)]) -join "`n").Trim()
}

function Quote([string]$Value) {
    return '"' + $Value.Replace('"', '\"') + '"'
}

function Test-Run([string]$Model, [string]$Backend, [int]$Context,
                  [string]$Template, [string]$Prompt, [string]$Id,
                  [int]$Tokens = $MaxTokens) {
    $stdout = Join-Path $OutputDirectory "$Id.stdout.txt"
    $stderr = Join-Path $OutputDirectory "$Id.stderr.txt"
    $arguments =
        "generate " + (Quote $Model) + " --prompt " + (Quote $Prompt) +
        " --chat --chat-template " + $Template +
        " --max-new-tokens $Tokens --temperature 0 --threads 8" +
        " --context $Context --backend $Backend"
    $process = Start-Process -FilePath $Nexus -ArgumentList $arguments `
        -RedirectStandardOutput $stdout -RedirectStandardError $stderr `
        -Wait -PassThru -WindowStyle Hidden
    if ($process.ExitCode -ne 0) {
        Write-Host "FAIL  generation exit $($process.ExitCode): $Id"
        $script:failures += 1
    }
    $lines = [IO.File]::ReadAllText($stdout, [Text.Encoding]::UTF8) -split "`r?`n"
    $text = Extract-Generated $lines
    if ($text.Length -eq 0) {
        Write-Host "FAIL  empty output: $Id"
        $script:failures += 1
    }
    $file = Join-Path $OutputDirectory "$Id.txt"
    [IO.File]::WriteAllText($file, $text,
        (New-Object System.Text.UTF8Encoding($false)))
    $replacements = ([regex]::Matches($text, [char]0xFFFD)).Count
    if ($replacements -ne 0) {
        Write-Host "FAIL  U+FFFD replacement characters: $Id"
        $script:failures += 1
    }
    $japanese = ([regex]::Matches($text, "[\u3040-\u30ff\u3400-\u9fff]")).Count
    $nonSpace = ([regex]::Matches($text, "\S")).Count
    [pscustomobject]@{
        Model = (Split-Path $Model -Leaf)
        Prompt = $Id
        Chars = $text.Length
        Japanese = $japanese
        NonSpace = $nonSpace
        Replacement = $replacements
        Text = $text
    }
}

$results = @()
foreach ($prompt in $prompts) {
    $results += Test-Run $TinyLlama "cpu" 1024 "chatml" $prompt.text $prompt.id $prompt.tokens
}
foreach ($prompt in $prompts) {
    $results += Test-Run $Mistral "vulkan" 2048 "mistral" $prompt.text $prompt.id $prompt.tokens
}

$results | ForEach-Object {
    "{0}|{1}|chars={2}|japanese={3}|nonspace={4}|replacement={5}" -f `
        $_.Model, $_.Prompt, $_.Chars, $_.Japanese, $_.NonSpace, `
        $_.Replacement
}
$summary = Join-Path $OutputDirectory "summary.json"
$results | Select-Object Model, Prompt, Chars, Japanese, NonSpace,
    Replacement, Text | ConvertTo-Json -Depth 4 |
    Set-Content -Path $summary -Encoding UTF8
Write-Host "JAPANESE QUALITY RUN COMPLETE"
Write-Host "Raw outputs: $OutputDirectory"
if ($script:failures -ne 0) {
    Write-Host "JAPANESE QUALITY VERIFICATION FAILED ($script:failures)"
    exit 1
}
Write-Host "JAPANESE QUALITY VERIFICATION PASSED (encoding/non-empty)"
exit 0
