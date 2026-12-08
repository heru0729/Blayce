# NEXUS PowerShell installer.
# Installs the CLI build into %LOCALAPPDATA%\Programs\NEXUS without admin rights.
[CmdletBinding()]
param(
    [string]$InstallDir = (Join-Path $env:LOCALAPPDATA "Programs\NEXUS"),
    [string]$ArchivePath = "",
    [string]$ChecksumsPath = "",
    [string]$ReleaseApi = "https://api.github.com/repos/heru0729/Blayce/releases/latest",
    [switch]$NoPath,
    [switch]$NoDoctor,
    [switch]$NoShortcut,
    [switch]$NoRegistry,
    [switch]$NoLaunch,
    [switch]$AllowUnsupported,
    [string]$Mode = "Standard",
    [string]$Models = "",
    [string]$ModelsDir = "",
    [switch]$DownloadAllModels,
    [switch]$Yes
)

$ErrorActionPreference = "Stop"
$script:WorkRoot = $null
$script:Backup = $null
$script:BinaryName = "NEXUS-windows-x64.zip"
$script:ChecksumName = "checksums.txt"
$script:DistributionMarker = "# NEXUS distribution: unified-cli"
$script:DistributionFormat = "# package-format: 2"
$script:DistributionSuspended = (
    "NEXUS distribution is suspended: the public package is a legacy TUI " +
    "build and cannot be installed. No files were changed. Wait for an " +
    "approved unified-CLI release.")
$script:LegacyHashes = @{
    "24fdc1b02e067f121d57193df9c35174d9e0de7a0b9a299b0f6eadccaf05681a" = (
        "legacy v1.0.0 TUI package")
}

# Verified model catalog for installer downloads. Every entry below was
# checked against the Hugging Face repository file listing on 2026-12-08:
# file name, byte size, and the LFS oid (SHA-256) are recorded exactly.
# cpu/vulkan describe the NEXUS Runtime architecture support, not a
# guarantee about answer quality or speed on this machine.
$script:ModelCatalog = @(
    @{
        id = "qwen2.5-0.5b-instruct-q4km"
        name = "Qwen2.5-0.5B-Instruct"
        developer = "Alibaba Cloud"
        family = "Qwen2"
        params = "0.49B"
        quant = "Q4_K_M"
        size = 491400032
        context = 32768
        license = "Apache-2.0"
        source_url = "https://huggingface.co/Qwen/Qwen2.5-0.5B-Instruct-GGUF"
        url = "https://huggingface.co/Qwen/Qwen2.5-0.5B-Instruct-GGUF/resolve/main/qwen2.5-0.5b-instruct-q4_k_m.gguf"
        sha256 = "74a4da8c9fdbcd15bd1f6d01d621410d31c6fc00986f5eb687824e7b93d7a9db"
        cpu = $true
        vulkan = $true
        note = "Lightweight Qwen2.5 entry point."
    }
    @{
        id = "qwen2.5-1.5b-instruct-q4km"
        name = "Qwen2.5-1.5B-Instruct"
        developer = "Alibaba Cloud"
        family = "Qwen2"
        params = "1.54B"
        quant = "Q4_K_M"
        size = 1117320736
        context = 32768
        license = "Apache-2.0"
        source_url = "https://huggingface.co/Qwen/Qwen2.5-1.5B-Instruct-GGUF"
        url = "https://huggingface.co/Qwen/Qwen2.5-1.5B-Instruct-GGUF/resolve/main/qwen2.5-1.5b-instruct-q4_k_m.gguf"
        sha256 = "6a1a2eb6d15622bf3c96857206351ba97e1af16c30d7a74ee38970e434e9407e"
        cpu = $true
        vulkan = $true
        note = "Qwen2.5 family validated on CPU and Vulkan for this size class."
    }
    @{
        id = "tinyllama-1.1b-chat-v1.0-q4km"
        name = "TinyLlama-1.1B-Chat-v1.0"
        developer = "TinyLlama"
        family = "Llama"
        params = "1.10B"
        quant = "Q4_K_M"
        size = 668788096
        context = 2048
        license = "Apache-2.0"
        source_url = "https://huggingface.co/TheBloke/TinyLlama-1.1B-Chat-v1.0-GGUF"
        url = "https://huggingface.co/TheBloke/TinyLlama-1.1B-Chat-v1.0-GGUF/resolve/main/tinyllama-1.1b-chat-v1.0.Q4_K_M.gguf"
        sha256 = "9fecc3b3cd76bba89d504f29b616eedf7da85b96540e490ca5824d3f7d2776a0"
        cpu = $true
        vulkan = $true
        note = "Compact English-focused Llama model."
    }
    @{
        id = "llama-3.2-3b-instruct-q4km"
        name = "Llama-3.2-3B-Instruct"
        developer = "Meta"
        family = "Llama"
        params = "3.21B"
        quant = "Q4_K_M"
        size = 2019377696
        context = 131072
        license = "Llama 3.2 Community License"
        source_url = "https://huggingface.co/bartowski/Llama-3.2-3B-Instruct-GGUF"
        url = "https://huggingface.co/bartowski/Llama-3.2-3B-Instruct-GGUF/resolve/main/Llama-3.2-3B-Instruct-Q4_K_M.gguf"
        sha256 = "6c1a2b41161032677be168d354123594c0e6e67d2b9227c84f296ad037c728ff"
        cpu = $true
        vulkan = $true
        note = "Llama-family GGUF; NEXUS loads llama-family models."
    }
    @{
        id = "mistral-7b-instruct-v0.3-q4km"
        name = "Mistral-7B-Instruct-v0.3"
        developer = "Mistral AI"
        family = "Mistral"
        params = "7.25B"
        quant = "Q4_K_M"
        size = 4372812000
        context = 32768
        license = "Apache-2.0"
        source_url = "https://huggingface.co/bartowski/Mistral-7B-Instruct-v0.3-GGUF"
        url = "https://huggingface.co/bartowski/Mistral-7B-Instruct-v0.3-GGUF/resolve/main/Mistral-7B-Instruct-v0.3-Q4_K_M.gguf"
        sha256 = "1270d22c0fbb3d092fb725d4d96c457b7b687a5f5a715abe1e818da303e562b6"
        cpu = $true
        vulkan = $true
        note = "Llama-family GGUF; needs ample RAM or GPU offload."
    }
    @{
        id = "qwen2.5-7b-instruct-q4km"
        name = "Qwen2.5-7B-Instruct"
        developer = "Alibaba Cloud"
        family = "Qwen2"
        params = "7.61B"
        quant = "Q4_K_M"
        size = 4683074240
        context = 32768
        license = "Apache-2.0"
        source_url = "https://huggingface.co/bartowski/Qwen2.5-7B-Instruct-GGUF"
        url = "https://huggingface.co/bartowski/Qwen2.5-7B-Instruct-GGUF/resolve/main/Qwen2.5-7B-Instruct-Q4_K_M.gguf"
        sha256 = "65b8fcd92af6b4fefa935c625d1ac27ea29dcb6ee14589c55a8f115ceaaa1423"
        cpu = $true
        vulkan = $true
        note = "Single-file Q4_K_M build of the official model."
    }
    @{
        id = "qwen2.5-coder-7b-instruct-q4km"
        name = "Qwen2.5-Coder-7B-Instruct"
        developer = "Alibaba Cloud"
        family = "Qwen2"
        params = "7.61B"
        quant = "Q4_K_M"
        size = 4683073536
        context = 32768
        license = "Apache-2.0"
        source_url = "https://huggingface.co/Qwen/Qwen2.5-Coder-7B-Instruct-GGUF"
        url = "https://huggingface.co/Qwen/Qwen2.5-Coder-7B-Instruct-GGUF/resolve/main/qwen2.5-coder-7b-instruct-q4_k_m.gguf"
        sha256 = "509287f78cb4d4cf6b3843734733b914b2c158e43e22a7f4bf5e963800894d3c"
        cpu = $true
        vulkan = $true
        note = "Code-focused Qwen2.5; needs ample RAM or GPU offload."
    }
    @{
        id = "deepseek-r1-distill-qwen-7b-q4km"
        name = "DeepSeek-R1-Distill-Qwen-7B"
        developer = "DeepSeek"
        family = "DeepSeek"
        params = "7.62B"
        quant = "Q4_K_M"
        size = 4683073504
        context = 131072
        license = "MIT"
        source_url = "https://huggingface.co/bartowski/DeepSeek-R1-Distill-Qwen-7B-GGUF"
        url = "https://huggingface.co/bartowski/DeepSeek-R1-Distill-Qwen-7B-GGUF/resolve/main/DeepSeek-R1-Distill-Qwen-7B-Q4_K_M.gguf"
        sha256 = "731ece8d06dc7eda6f6572997feb9ee1258db0784827e642909d9b565641937b"
        cpu = $true
        vulkan = $true
        note = "Qwen2-based reasoning distill; needs ample RAM or GPU offload."
    }
)

function Write-Step([string]$Text) {
    Write-Host ""
    Write-Host "==> $Text" -ForegroundColor Cyan
}

function Fail([string]$Text) {
    throw "NEXUS install failed: $Text"
}

function Test-Prerequisites {
    if ($PSVersionTable.PSVersion.Major -lt 5) {
        Fail "PowerShell 5.1 or newer is required."
    }
    if (-not [Environment]::Is64BitOperatingSystem) {
        Fail "Windows x64 is required."
    }
    $arch = $env:PROCESSOR_ARCHITECTURE
    if ($env:PROCESSOR_ARCHITEW6432) { $arch = $env:PROCESSOR_ARCHITEW6432 }
    if ($arch -ne "AMD64") {
        Fail "This package is for Windows x64 (detected $arch)."
    }
    $build = [Environment]::OSVersion.Version.Build
    if ($build -lt 22000 -and -not $AllowUnsupported) {
        Fail "Windows 11 (build 22000 or newer) is required; detected build $build. Use -AllowUnsupported to override."
    }
    try {
        [Net.ServicePointManager]::SecurityProtocol =
            [Net.ServicePointManager]::SecurityProtocol -bor
            [Net.SecurityProtocolType]::Tls12
    } catch {
        Write-Warning "Could not enable TLS 1.2 explicitly; continuing."
    }
}

function Get-LatestRelease {
    try {
        $safeApi = Assert-HttpsUrl $ReleaseApi
        $release = Invoke-RestMethod -Uri $safeApi -UseBasicParsing `
            -Headers @{ "User-Agent" = "NEXUS-PowerShell-Installer" }
    } catch {
        Fail ("No public NEXUS release is available yet, or GitHub could not " +
              "be reached. This install URL becomes usable after an approved " +
              "release assets publish. Details: " + $_.Exception.Message)
    }
    if ($release.draft -or $release.prerelease) {
        Fail "The latest GitHub release is not a stable public release."
    }
    $tag = [string]$release.tag_name
    if ($tag -match "(?i)(dev|rc|alpha|beta|preview)") {
        Fail "The latest GitHub release is a pre-release ($tag). Stable NEXUS installation is blocked."
    }
    return $release
}

function Get-ReleaseAssetUrl($Release, [string]$Name) {
    if ($null -eq $Release -or $null -eq $Release.assets) {
        Fail "The release does not list any assets."
    }
    foreach ($asset in $Release.assets) {
        if ($asset.name -eq $Name) {
            return [string]$asset.browser_download_url
        }
    }
    Fail "Release asset '$Name' was not found."
}

function Assert-HttpsUrl([string]$Url) {
    $uri = $null
    if (-not [Uri]::TryCreate($Url, [UriKind]::Absolute, [ref]$uri)) {
        Fail "Invalid download URL: $Url"
    }
    if ($uri.Scheme -ne "https") {
        Fail "Only HTTPS downloads are allowed (got $($uri.Scheme))."
    }
    return $uri.AbsoluteUri
}

function Save-HttpsFile([string]$Url, [string]$Path) {
    $safe = Assert-HttpsUrl $Url
    Invoke-WebRequest -Uri $safe -OutFile $Path -UseBasicParsing
    if (-not (Test-Path $Path)) {
        Fail "Download did not create $Path"
    }
}

function Assert-DistributionChecksums([string]$ChecksumsFile) {
    if (-not (Test-Path -LiteralPath $ChecksumsFile)) {
        Fail "Checksum file not found: $ChecksumsFile"
    }
    $lines = @(Get-Content -LiteralPath $ChecksumsFile |
        ForEach-Object { $_.Trim() })
    if ($lines -notcontains $script:DistributionMarker -or
        $lines -notcontains $script:DistributionFormat) {
        Fail ($script:DistributionSuspended + " The checksum file is not " +
              "marked as an approved unified-CLI package.")
    }
}

function Get-ExpectedHash([string]$ChecksumsFile, [string]$AssetName) {
    if (-not (Test-Path $ChecksumsFile)) {
        Fail "Checksum file not found: $ChecksumsFile"
    }
    foreach ($line in Get-Content -LiteralPath $ChecksumsFile) {
        $trimmed = $line.Trim()
        if (-not $trimmed -or $trimmed.StartsWith("#")) { continue }
        $parts = $trimmed -split "\s+", 2
        if ($parts.Count -ne 2) { continue }
        $name = $parts[1].Trim()
        if ($name.StartsWith("*")) { $name = $name.Substring(1) }
        if ($name -eq $AssetName) {
            if ($parts[0] -notmatch "^[0-9a-fA-F]{64}$") {
                Fail "Malformed SHA-256 for $AssetName."
            }
            return $parts[0].ToLowerInvariant()
        }
    }
    Fail "No SHA-256 entry for $AssetName in $ChecksumsFile"
}

function Assert-Hash([string]$Path, [string]$Expected) {
    $actual = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actual -ne $Expected.ToLowerInvariant()) {
        Fail "SHA-256 mismatch for $(Split-Path $Path -Leaf). Expected $Expected, got $actual."
    }
    Write-Host "SHA-256 verified: $actual" -ForegroundColor Green
}

function Get-SafeRelativePath([string]$EntryName) {
    $relative = $EntryName.Replace("\", "/")
    if ($relative.StartsWith("/") -or $relative -match "^[A-Za-z]:") {
        Fail "ZIP contains an absolute path: $EntryName"
    }
    $segments = $relative -split "/"
    foreach ($segment in $segments) {
        if ($segment -eq "..") {
            Fail "ZIP path traversal is not allowed: $EntryName"
        }
    }
    return $relative
}

function Expand-ZipSafely([string]$ZipPath, [string]$Destination) {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    try {
        $zip = [System.IO.Compression.ZipFile]::OpenRead($ZipPath)
    } catch {
        Fail ("The downloaded ZIP is corrupt or unreadable: " +
              $_.Exception.Message)
    }
    try {
        $root = [IO.Path]::GetFullPath($Destination)
        if (-not $root.EndsWith([IO.Path]::DirectorySeparatorChar)) {
            $root += [IO.Path]::DirectorySeparatorChar
        }
        foreach ($entry in $zip.Entries) {
            $relative = Get-SafeRelativePath $entry.FullName
            if ($relative.EndsWith("/")) {
                $directory = [IO.Path]::GetFullPath((Join-Path $root $relative))
                if (-not $directory.StartsWith($root, [StringComparison]::OrdinalIgnoreCase)) {
                    Fail "ZIP entry escapes the destination: $($entry.FullName)"
                }
                New-Item -ItemType Directory -Force -Path $directory | Out-Null
                continue
            }
            $target = [IO.Path]::GetFullPath((Join-Path $root $relative))
            if (-not $target.StartsWith($root, [StringComparison]::OrdinalIgnoreCase)) {
                Fail "ZIP entry escapes the destination: $($entry.FullName)"
            }
            $parent = Split-Path -Parent $target
            if ($parent) { New-Item -ItemType Directory -Force -Path $parent | Out-Null }
            $input = $entry.Open()
            try {
                $output = [IO.File]::Open($target, [IO.FileMode]::Create,
                                          [IO.FileAccess]::Write, [IO.FileShare]::None)
                try { $input.CopyTo($output) } finally { $output.Dispose() }
            } finally {
                $input.Dispose()
            }
        }
    } finally {
        $zip.Dispose()
    }
}

function Test-PackageTree([string]$Root) {
    $required = @(
        "bin\nexus.exe",
        "bin\nexus-server.exe",
        "bin\libstdc++-6.dll",
        "bin\libgcc_s_seh-1.dll",
        "bin\libwinpthread-1.dll",
        "VERSION",
        "README.md",
        "LICENSE",
        "LICENSES.md",
        "update.ps1",
        "uninstall.ps1",
        "install.ps1",
        "verify-offline.ps1"
    )
    foreach ($relative in $required) {
        if (-not (Test-Path (Join-Path $Root $relative))) {
            Fail "Package is missing $relative"
        }
    }
    $manifest = Join-Path $Root "DISTRIBUTION"
    if (-not (Test-Path -LiteralPath $manifest)) {
        Fail ($script:DistributionSuspended + " The package has no " +
              "DISTRIBUTION manifest.")
    }
    $values = @{}
    foreach ($line in Get-Content -LiteralPath $manifest) {
        $trimmed = $line.Trim()
        if (-not $trimmed -or $trimmed.StartsWith("#")) { continue }
        $parts = $trimmed -split "=", 2
        if ($parts.Count -eq 2) {
            $values[$parts[0].Trim()] = $parts[1].Trim()
        }
    }
    if ($values["format"] -ne "2" -or
        $values["interface"] -ne "unified-cli") {
        Fail ($script:DistributionSuspended + " The package manifest is not " +
              "an approved unified-CLI manifest.")
    }
    if (Test-Path -LiteralPath (Join-Path $Root "docs\TUI.md")) {
        Fail ($script:DistributionSuspended + " The package contains legacy " +
              "TUI documentation.")
    }
    if (-not (Test-Path -LiteralPath (Join-Path $Root "docs\CLI.md"))) {
        Fail ($script:DistributionSuspended + " The package does not contain " +
              "the unified CLI documentation.")
    }
    $nexus = Join-Path $Root "bin\nexus.exe"
    $help = (& $nexus --plain --help 2>&1 | Out-String)
    $helpExit = $LASTEXITCODE
    if ($helpExit -ne 0 -or $help -notmatch "/copy" -or
        $help -match "(?m)^\s*tui \[options\]") {
        Fail ($script:DistributionSuspended + " The packaged executable is " +
              "not the unified CLI build.")
    }
    $gui = Get-ChildItem -LiteralPath $Root -Recurse -File -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -ieq "NEXUSHub.exe" }
    if ($gui) { Fail "Package contains legacy GUI executable: $($gui[0].FullName)" }
}

function Remove-LegacyGuiArtifacts([string]$Root) {
    Get-ChildItem -LiteralPath $Root -Recurse -File -Filter "NEXUSHub.exe" `
        -ErrorAction SilentlyContinue | ForEach-Object {
            Remove-Item -LiteralPath $_.FullName -Force -ErrorAction SilentlyContinue
        }
    $shortcutDirs = @(
        (Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\NEXUS"),
        [Environment]::GetFolderPath("Desktop"),
        (Join-Path $env:PUBLIC "Desktop")
    )
    foreach ($directory in $shortcutDirs) {
        if (-not $directory -or -not (Test-Path $directory)) { continue }
        foreach ($name in @("NEXUS Hub.lnk", "NEXUS TUI.lnk", "NEXUS CLI.lnk",
                            "Uninstall NEXUS.lnk")) {
            Remove-Item -LiteralPath (Join-Path $directory $name) -Force `
                -ErrorAction SilentlyContinue
        }
    }
}

function Normalize-PathEntry([string]$Value) {
    if ($null -eq $Value) { return "" }
    return $Value.Trim().TrimEnd("\")
}

function Set-UserPath([string]$Root) {
    $bin = Join-Path $Root "bin"
    $current = [Environment]::GetEnvironmentVariable("Path", "User")
    $parts = @()
    if ($current) {
        $parts = @($current -split ";" | Where-Object { $_.Trim() })
    }
    $wanted = Normalize-PathEntry $bin
    $oldRoot = Normalize-PathEntry $Root
    $seen = @{}
    $result = New-Object System.Collections.Generic.List[string]
    $result.Add($bin)
    $seen[$wanted.ToLowerInvariant()] = $true
    foreach ($part in $parts) {
        $normalized = Normalize-PathEntry $part
        $key = $normalized.ToLowerInvariant()
        if (-not $normalized) { continue }
        if ($key -eq $wanted -or $key -eq $oldRoot.ToLowerInvariant()) { continue }
        if ($seen.ContainsKey($key)) { continue }
        $seen[$key] = $true
        $result.Add($part)
    }
    [Environment]::SetEnvironmentVariable("Path", ($result -join ";"), "User")
    $env:Path = "$bin;$env:Path"
}

function Register-UninstallEntry([string]$Root) {
    $version = (Get-Content -LiteralPath (Join-Path $Root "VERSION") -Raw).Trim()
    $key = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS"
    New-Item -Path $key -Force | Out-Null
    $powershell = Join-Path $env:SystemRoot "System32\WindowsPowerShell\v1.0\powershell.exe"
    $uninstall = Join-Path $Root "uninstall.ps1"
    Set-ItemProperty -Path $key -Name "DisplayName" -Value "NEXUS"
    Set-ItemProperty -Path $key -Name "DisplayVersion" -Value $version
    Set-ItemProperty -Path $key -Name "Publisher" -Value "BLAYCE"
    Set-ItemProperty -Path $key -Name "InstallLocation" -Value $Root
    Set-ItemProperty -Path $key -Name "DisplayIcon" -Value (Join-Path $Root "bin\nexus.exe")
    Set-ItemProperty -Path $key -Name "UninstallString" `
        -Value ('"' + $powershell + '" -NoProfile -ExecutionPolicy Bypass -File "' + $uninstall + '"')
    Set-ItemProperty -Path $key -Name "NoModify" -Value 1 -Type DWord
    Set-ItemProperty -Path $key -Name "NoRepair" -Value 1 -Type DWord
}

function Create-StartMenuShortcut([string]$Root) {
    $programs = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\NEXUS"
    New-Item -ItemType Directory -Force -Path $programs | Out-Null
    $shell = New-Object -ComObject WScript.Shell
    $link = $shell.CreateShortcut((Join-Path $programs "NEXUS CLI.lnk"))
    $link.TargetPath = Join-Path $Root "bin\nexus.exe"
    $link.Arguments = ""
    $link.WorkingDirectory = $Root
    $link.Description = "NEXUS CLI"
    $link.Save()
}

function Invoke-Doctor([string]$Root) {
    $nexus = Join-Path $Root "bin\nexus.exe"
    Write-Step "Running nexus doctor"
    $stdout = Join-Path $env:TEMP ("nexus-doctor-" + [guid]::NewGuid().ToString("N") + ".out")
    $stderr = Join-Path $env:TEMP ("nexus-doctor-" + [guid]::NewGuid().ToString("N") + ".err")
    try {
        $process = Start-Process -FilePath $nexus -ArgumentList @("doctor") `
            -NoNewWindow -PassThru -RedirectStandardOutput $stdout `
            -RedirectStandardError $stderr
        if (-not $process.WaitForExit(90000)) {
            Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
            Write-Warning "nexus doctor did not finish within 90 seconds. Run 'nexus doctor' manually."
            return
        }
        $process.WaitForExit()
        if (Test-Path -LiteralPath $stdout) {
            Get-Content -LiteralPath $stdout | Write-Host
        }
        if (Test-Path -LiteralPath $stderr) {
            $errors = Get-Content -LiteralPath $stderr
            if ($errors) { $errors | Write-Host }
        }
        $exitCode = $process.ExitCode
        if ($null -eq $exitCode) { $exitCode = 0 }
        if ($exitCode -ne 0) {
            Fail "nexus doctor returned exit code $exitCode after installation."
        }
    } finally {
        Remove-Item -LiteralPath $stdout, $stderr -Force -ErrorAction SilentlyContinue
    }
}

function Format-Bytes([double]$Bytes) {
    $kib = 1024.0
    $mib = $kib * 1024.0
    $gib = $mib * 1024.0
    if ($Bytes -ge $gib) {
        return ("{0:N2} GiB" -f ($Bytes / $gib))
    }
    if ($Bytes -ge $mib) {
        return ("{0:N2} MiB" -f ($Bytes / $mib))
    }
    if ($Bytes -ge $kib) {
        return ("{0:N2} KiB" -f ($Bytes / $kib))
    }
    return ("{0} B" -f $Bytes)
}

function Get-ModelById([string]$Id) {
    foreach ($model in $script:ModelCatalog) {
        if ($model.id -ieq $Id) { return $model }
    }
    return $null
}

function Get-HardwareSummary([string]$PackageRoot) {
    $summary = @{
        cpu = "unknown"
        cores = 0
        ram_bytes = 0
        gpu = @()
        vram_bytes = 0
        os = [Environment]::OSVersion.VersionString
        disk_free_bytes = 0
        vulkan = "unknown"
        vulkan_detail = ""
    }
    try {
        $cpuInfo = Get-CimInstance -ClassName Win32_Processor |
            Select-Object -First 1
        if ($cpuInfo) {
            $summary.cpu = [string]$cpuInfo.Name
            $summary.cores = [int]$cpuInfo.NumberOfLogicalProcessors
        }
    } catch {}
    try {
        $osInfo = Get-CimInstance -ClassName Win32_OperatingSystem
        if ($osInfo) {
            $summary.ram_bytes = [uint64]($osInfo.TotalVisibleMemorySize * 1KB)
        }
    } catch {}
    try {
        foreach ($gpuInfo in (Get-CimInstance -ClassName Win32_VideoController)) {
            $name = [string]$gpuInfo.Name
            if ($name) { $summary.gpu += $name }
            $vram = [uint64]$gpuInfo.AdapterRAM
            if ($vram -gt $summary.vram_bytes) { $summary.vram_bytes = $vram }
        }
    } catch {}
    try {
        $root = [IO.Path]::GetPathRoot(([IO.Path]::GetFullPath($InstallDir)))
        $drive = New-Object IO.DriveInfo($root)
        $summary.disk_free_bytes = [uint64]$drive.AvailableFreeSpace
    } catch {}
    $probe = Join-Path $PackageRoot "bin\nexus.exe"
    if (Test-Path -LiteralPath $probe) {
        $output = (& $probe gpu info 2>&1 | Out-String)
        $summary.vulkan = "no"
        $summary.vulkan_detail = $output.Trim()
        if ($output -match "Vulkan: (.+)") {
            $summary.vulkan = "yes"
            $summary.vulkan_detail = $Matches[1].Trim()
        }
    }
    return $summary
}

function Show-HardwareSummary($Summary) {
    Write-Step "Hardware detection"
    Write-Host ("  CPU:    {0} ({1} logical cores)" -f $Summary.cpu, $Summary.cores)
    if ($Summary.ram_bytes -gt 0) {
        Write-Host ("  RAM:    {0}" -f (Format-Bytes $Summary.ram_bytes))
    } else {
        Write-Host "  RAM:    N/A"
    }
    if ($Summary.gpu.Count -gt 0) {
        foreach ($name in $Summary.gpu) { Write-Host ("  GPU:    {0}" -f $name) }
        if ($Summary.vram_bytes -gt 0) {
            Write-Host ("  VRAM:   {0} (reported)" -f (Format-Bytes $Summary.vram_bytes))
        }
    } else {
        Write-Host "  GPU:    none detected"
    }
    if ($Summary.disk_free_bytes -gt 0) {
        Write-Host ("  Disk free: {0}" -f (Format-Bytes $Summary.disk_free_bytes))
    }
    Write-Host ("  Vulkan: {0} {1}" -f $Summary.vulkan, $Summary.vulkan_detail)
    Write-Host "  Backends: the package ships CPU and Vulkan in one binary; Vulkan"
    Write-Host "  runs only where the driver reports support. CPU works everywhere."
}

function Select-Models($Hardware) {
    if ($Models -ieq "none") { return @() }
    if ($Models -like "http://127.0.0.1*") {
        return @($Models)
    }
    $chosen = @()
    foreach ($token in ($Models -split ",")) {
        $id = $token.Trim()
        if (-not $id) { continue }
        $model = Get-ModelById $id
        if ($null -eq $model) {
            Fail (("Unknown model id '{0}'. Use -Models with ids from the " +
                  "selection list, 'none', or omit -Models to choose " +
                  "interactively.") -f $id)
        }
        $chosen += $id
    }
    if ($chosen.Count -gt 0) { return $chosen }
    if ($DownloadAllModels) {
        if (-not $Yes -and [Environment]::UserInteractive) {
            $total = 0
            foreach ($model in $script:ModelCatalog) { $total += $model.size }
            Write-Host ""
            Write-Host "All installable models:" -ForegroundColor Yellow
            foreach ($model in $script:ModelCatalog) {
                Write-Host ("  {0} | {1} | {2} | {3}" -f
                    $model.id, $model.quant,
                    (Format-Bytes $model.size), $model.license)
            }
            Write-Host ("Total download: {0}" -f (Format-Bytes $total))
            $answer = Read-Host "Download all models? Type yes to confirm"
            if ($answer -ne "yes") {
                Write-Host "Model download skipped."
                return @()
            }
        }
        foreach ($model in $script:ModelCatalog) { $chosen += $model.id }
        return $chosen
    }
    if (-not [Environment]::UserInteractive) {
        return @()
    }
    Write-Host ""
    Write-Host "Model selection" -ForegroundColor Yellow
    Write-Host "Enter model numbers separated by commas, or press Enter for none."
    foreach ($index in 0..($script:ModelCatalog.Count - 1)) {
        $model = $script:ModelCatalog[$index]
        $ram = $Hardware.ram_bytes
        $vram = $Hardware.vram_bytes
        $needed = $model.size + 1GB
        $fits = "fits"
        if ($needed -gt ($ram + $vram)) {
            $fits = "memory warning"
        }
        Write-Host ("  [{0}] {1} | {2} | {3} | {4} | {5} | {6} | CPU={7} Vulkan={8} | {9} | {10}" -f
            ($index + 1), $model.name, $model.developer, $model.params,
            $model.quant, (Format-Bytes $model.size), $model.license,
            $model.cpu, $model.vulkan, $fits, $model.note)
    }
    $selection = Read-Host "Models (e.g. 1,3)"
    if (-not $selection) { return @() }
    foreach ($token in ($selection -split ",")) {
        $number = $token.Trim()
        if ($number -match '^\d+$') {
            $index = [int]$number - 1
            if ($index -ge 0 -and $index -lt $script:ModelCatalog.Count) {
                $chosen += $script:ModelCatalog[$index].id
            } else {
                Fail "Model number {0} is out of range." -f $number
            }
        }
    }
    return $chosen
}

function Download-NexusModel($ModelId, [string]$Destination, [string]$TestSha) {
    $model = Get-ModelById $ModelId
    $url = $null
    $expectedSize = 0
    $expectedSha = ""
    if ($null -ne $model) {
        $url = $model.url
        $expectedSize = [uint64]$model.size
        $expectedSha = $model.sha256
    } elseif ($ModelId -like "http://127.0.0.1*") {
        if (-not $TestSha) {
            Fail "Loopback test download requires NEXUS_TEST_MODEL_SHA256."
        }
        $url = $ModelId
        $expectedSha = $TestSha
    } else {
        Fail ("Unknown model id '{0}'." -f $ModelId)
    }
    $uri = $null
    if (-not [Uri]::TryCreate($url, [UriKind]::Absolute, [ref]$uri)) {
        Fail ("Invalid model URL: {0}" -f $url)
    }
    if ($uri.Scheme -ne "https" -and
        -not ($uri.Scheme -eq "http" -and
              ($uri.Host -eq "127.0.0.1" -or $uri.Host -eq "localhost"))) {
        Fail (("Model downloads require HTTPS (got {0}). Loopback HTTP is " +
              "allowed only for the local test harness.") -f $uri.Scheme)
    }
    $file = Split-Path -Path $uri.AbsolutePath -Leaf
    if (-not $file -or $file -notmatch '\.gguf$') {
        Fail ("Model URL does not point to a .gguf file: {0}" -f $url)
    }
    $target = Join-Path $Destination $file
    $part = "$target.part"
    if (Test-Path -LiteralPath $target) {
        $existing = (Get-FileHash -LiteralPath $target -Algorithm SHA256).
            Hash.ToLowerInvariant()
        if ($existing -eq $expectedSha.ToLowerInvariant()) {
            Write-Host ("  {0}: already present and verified." -f $file)
            return
        }
        Fail (("{0} exists but its SHA-256 does not match the verified " +
              "catalog entry. Remove or rename it, then retry.") -f $file)
    }
    New-Item -ItemType Directory -Force -Path $Destination | Out-Null
    $startFrom = 0
    if (Test-Path -LiteralPath $part) {
        $partInfo = Get-Item -LiteralPath $part
        $startFrom = $partInfo.Length
        if ($expectedSize -gt 0 -and $startFrom -ge $expectedSize) {
            Remove-Item -LiteralPath $part -Force
            $startFrom = 0
        }
    }
    $resumed = $false
    try {
        if ($startFrom -gt 0) {
            $request = [Net.HttpWebRequest]::Create($url)
            $request.UserAgent = "NEXUS-PowerShell-Installer"
            $request.AddRange([int64]$startFrom)
            $response = $request.GetResponse()
            try {
                if ([int]$response.StatusCode -eq 206) {
                    $output = [IO.File]::Open($part, [IO.FileMode]::Append)
                    try {
                        $response.GetResponseStream().CopyTo($output)
                    } finally {
                        $output.Dispose()
                    }
                    $resumed = $true
                    Write-Host ("  Resumed {0} from {1}." -f $file,
                        (Format-Bytes $startFrom))
                } else {
                    Remove-Item -LiteralPath $part -Force `
                        -ErrorAction SilentlyContinue
                    $startFrom = 0
                }
            } finally {
                $response.Close()
            }
        }
        if ($startFrom -eq 0) {
            Write-Host ("  Downloading {0} ({1})..." -f $file,
                $(if ($expectedSize -gt 0) {
                    Format-Bytes $expectedSize } else { "unknown size" }))
            $before = Get-Date
            Invoke-WebRequest -Uri $url `
                -Headers @{ "User-Agent" = "NEXUS-PowerShell-Installer" } `
                -OutFile $part -UseBasicParsing -MaximumRedirection 10
            $elapsed = ((Get-Date) - $before).TotalSeconds
            if (Test-Path -LiteralPath $part) {
                $got = (Get-Item -LiteralPath $part).Length
                Write-Host ("  Downloaded {0} in {1:N1}s" -f
                    (Format-Bytes $got), $elapsed)
            }
        }
    } catch {
        Write-Warning ("Download failed; keeping the partial file for a safe " +
                       "retry: {0}" -f $part)
        Write-Warning ("Details: {0}" -f $_.Exception.Message)
        throw
    }
    if (-not (Test-Path -LiteralPath $part)) {
        Fail ("Download did not create {0}" -f $part)
    }
    if ($expectedSize -gt 0) {
        $got = (Get-Item -LiteralPath $part).Length
        if ($got -ne $expectedSize) {
            Fail ("{0} size mismatch: expected {1}, got {2}. The partial " +
                  "file is kept for retry." -f $file,
                  (Format-Bytes $expectedSize), (Format-Bytes $got))
        }
    }
    $actual = (Get-FileHash -LiteralPath $part -Algorithm SHA256).
        Hash.ToLowerInvariant()
    if ($actual -ne $expectedSha.ToLowerInvariant()) {
        Fail ("{0} SHA-256 verification failed. Expected {1}, got {2}. " +
              "The partial file is kept for a clean retry; it is never " +
              "registered as a model." -f $file,
              $expectedSha.ToLowerInvariant(), $actual)
    }
    Move-Item -LiteralPath $part -Destination $target -Force
    Write-Host ("  Verified {0}: SHA-256 {1}" -f $file, $actual)
}

function Invoke-Install {
    Test-Prerequisites
    $modeName = $Mode.Trim()
    if ($modeName -ieq "standard" -or $modeName -eq "") { $modeName = "Standard" }
    elseif ($modeName -ieq "all") { $modeName = "All" }
    elseif ($modeName -ieq "portable") { $modeName = "Portable" }
    else {
        Fail ("Unknown install mode '{0}'. Use Standard, All, or Portable." -f $Mode)
    }
    if ($modeName -ieq "Portable") {
        $NoPath = $true
        $NoShortcut = $true
        $NoRegistry = $true
    }
    Write-Step ("Install mode: {0}" -f $modeName)
    $root = [IO.Path]::GetFullPath($InstallDir)
    if ($root -eq [IO.Path]::GetPathRoot($root)) {
        Fail "Refusing to install directly into a drive root: $root"
    }
    $userData = [IO.Path]::GetFullPath((Join-Path $env:LOCALAPPDATA "NEXUS"))
    if ($root -eq $userData -or
        $root.StartsWith($userData + [IO.Path]::DirectorySeparatorChar,
                         [StringComparison]::OrdinalIgnoreCase)) {
        Fail "Refusing to install inside the user-data directory: $userData"
    }
    $parent = Split-Path -Parent $root
    if (-not $parent) { Fail "Invalid install directory: $InstallDir" }
    New-Item -ItemType Directory -Force -Path $parent | Out-Null

    $archive = $ArchivePath
    $checksums = $ChecksumsPath
    $release = $null
    if (-not $archive -or -not $checksums) {
        Write-Step "Looking up the latest GitHub release"
        $release = Get-LatestRelease
        Write-Host ("Release: {0}" -f $release.tag_name)
        if (-not $archive) {
            $archive = Join-Path $env:TEMP ("nexus-" + [guid]::NewGuid().ToString("N") + ".zip")
            Save-HttpsFile (Get-ReleaseAssetUrl $release $script:BinaryName) $archive
        }
        if (-not $checksums) {
            $checksums = Join-Path $env:TEMP ("nexus-checksums-" + [guid]::NewGuid().ToString("N") + ".txt")
            Save-HttpsFile (Get-ReleaseAssetUrl $release $script:ChecksumName) $checksums
        }
    }
    if (-not (Test-Path -LiteralPath $archive)) { Fail "Archive not found: $archive" }
    if (-not (Test-Path -LiteralPath $checksums)) { Fail "Checksums not found: $checksums" }

    Write-Step "Verifying distribution identity"
    Assert-DistributionChecksums $checksums
    Write-Step "Verifying SHA-256"
    $expected = Get-ExpectedHash $checksums $script:BinaryName
    Assert-Hash $archive $expected
    $archiveHash = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($script:LegacyHashes.ContainsKey($archiveHash)) {
        Fail ($script:DistributionSuspended + " Matched " +
              $script:LegacyHashes[$archiveHash] + " SHA-256 " + $archiveHash + ".")
    }

    $script:WorkRoot = Join-Path $env:TEMP ("nexus-install-" + [guid]::NewGuid().ToString("N"))
    $extract = Join-Path $script:WorkRoot "extract"
    New-Item -ItemType Directory -Force -Path $extract | Out-Null
    Write-Step "Extracting package safely"
    Expand-ZipSafely $archive $extract
    $package = Join-Path $extract "NEXUS"
    Test-PackageTree $package
    $newVersion = (Get-Content -LiteralPath (Join-Path $package "VERSION") -Raw).Trim()
    $hardware = Get-HardwareSummary $package
    Show-HardwareSummary $hardware

    $backup = $null
    if (Test-Path -LiteralPath $root) {
        $backup = Join-Path $parent ("NEXUS.backup-" + [guid]::NewGuid().ToString("N"))
        Write-Step "Backing up the existing installation"
        Move-Item -LiteralPath $root -Destination $backup
    }
    try {
        Write-Step "Installing NEXUS $newVersion"
        Move-Item -LiteralPath $package -Destination $root
        Remove-LegacyGuiArtifacts $root
        if ($modeName -ieq "All") {
            $dev = Join-Path $root "dev"
            if (Test-Path -LiteralPath $dev) {
                $components = Get-ChildItem -LiteralPath $dev -Directory |
                    ForEach-Object { $_.Name }
                Write-Host ("  Developer components: {0}" -f ($components -join ", "))
                Write-Host "  The single binary already contains CPU and Vulkan"
                Write-Host "  backends; SDK and MCP sources are installed as-is."
            } else {
                Write-Host "  This package does not bundle SDK/MCP sources;"
                Write-Host "  the application components were installed."
            }
        }
        if ($modeName -ieq "Portable") {
            Set-Content -LiteralPath (Join-Path $root "PORTABLE") `
                -Value "portable" -Encoding ASCII
            $launcher = Join-Path $root "nexus-portable.cmd"
            Set-Content -LiteralPath $launcher -Encoding ASCII -Value @(
                "@echo off",
                "set NEXUS_DATA_DIR=%~dp0data",
                "set NEXUS_MODELS_DIR=%~dp0models",
                '"%~dp0bin\nexus.exe" %*'
            )
            Write-Host "  Portable launcher: $launcher"
            Write-Host "  Data and models stay inside the install directory."
        }
        if (-not $NoShortcut) { Create-StartMenuShortcut $root }
        if (-not $NoRegistry) { Register-UninstallEntry $root }
        if (-not $NoPath) { Set-UserPath $root }
        if (-not $NoDoctor) { Invoke-Doctor $root }
        if ($backup) {
            Remove-Item -LiteralPath $backup -Recurse -Force -ErrorAction SilentlyContinue
            $backup = $null
        }
    } catch {
        Write-Warning ("Installation failed; restoring the previous version. " +
                       $_.Exception.Message)
        if (Test-Path -LiteralPath $root) {
            Remove-Item -LiteralPath $root -Recurse -Force -ErrorAction SilentlyContinue
        }
        if ($backup -and (Test-Path -LiteralPath $backup)) {
            Move-Item -LiteralPath $backup -Destination $root
        }
        throw
    } finally {
        if ($script:WorkRoot -and (Test-Path -LiteralPath $script:WorkRoot)) {
            Remove-Item -LiteralPath $script:WorkRoot -Recurse -Force -ErrorAction SilentlyContinue
        }
    }

    $installed = Join-Path $root "bin\nexus.exe"
    Write-Host ""
    Write-Host "NEXUS $newVersion installed successfully." -ForegroundColor Green
    Write-Host "  Install: $root"
    Write-Host "  Run:     nexus"
    Write-Host "  Doctor:  nexus doctor"
    if ($NoPath) { Write-Host "  PATH was not changed (-NoPath)." }
    if ($modeName -ieq "Portable") {
        Write-Host "  Portable: run nexus-portable.cmd inside the install directory."
    }
    Write-Host "  User data under $env:LOCALAPPDATA\NEXUS was not modified."

    $modelsRoot = $ModelsDir
    if (-not $modelsRoot) {
        if ($modeName -ieq "Portable") {
            $modelsRoot = Join-Path $root "models"
        } else {
            $modelsRoot = Join-Path $env:LOCALAPPDATA "NEXUS\models"
        }
    }
    $chosen = Select-Models $hardware
    if ($chosen.Count -gt 0) {
        Write-Step "Downloading selected models"
        Write-Host ("  Destination: {0}" -f $modelsRoot)
        $disk = $hardware.disk_free_bytes
        $total = 0
        foreach ($id in $chosen) {
            $model = Get-ModelById $id
            if ($null -ne $model) { $total += $model.size }
        }
        if ($disk -gt 0 -and $total -gt $disk) {
            Fail ("Not enough free disk space: models need {0}, only {1} " +
                  "is free." -f (Format-Bytes $total), (Format-Bytes $disk))
        }
        foreach ($id in $chosen) {
            if ($id -like "http://127.0.0.1*") {
                Download-NexusModel $id $modelsRoot `
                    $env:NEXUS_TEST_MODEL_SHA256
            } else {
                Download-NexusModel $id $modelsRoot ""
            }
        }
        Write-Host "  NEXUS registers models by scanning the directory; the"
        Write-Host "  downloaded files are verified before they are moved in."
    } else {
        Write-Host ""
        Write-Host "  No model was selected. NEXUS will guide you to /model on"
        Write-Host "  first start; inference cannot run without a GGUF model."
        Write-Host "  Re-run the installer with -Models <id,...> to add models,"
        Write-Host "  or import one with 'nexus models import <file.gguf>'."
    }

    $suppressLaunch = $NoLaunch -or $env:NEXUS_INSTALL_NO_LAUNCH -eq "1"
    if (-not $suppressLaunch -and [Environment]::UserInteractive) {
        Write-Host ""
        Write-Host "Starting NEXUS..." -ForegroundColor Green
        & $installed
        if ($LASTEXITCODE -ne 0) {
            Write-Warning "NEXUS exited with code $LASTEXITCODE. Run 'nexus' to retry."
        }
    }
}

try {
    Invoke-Install
    exit 0
} catch {
    Write-Host ""
    Write-Host "NEXUS INSTALL FAILED" -ForegroundColor Red
    Write-Host $_.Exception.Message -ForegroundColor Red
    exit 1
}
