# NEXUS PowerShell installer.
# Installs NEXUS into %LOCALAPPDATA%\Programs\NEXUS without admin rights.
# The Start Menu shortcut and logon autostart launch bin\nexus-tray.exe
# (tray resident; opens the Web GUI). Autostart is on by default;
# pass -NoAutoStart to skip it (or -AutoStart to force it on).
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
    [switch]$AutoStart,
    [switch]$NoAutoStart,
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
    "NEXUS installation is suspended: the available package is not an " +
    "approved GUI release package and cannot be installed. No files " +
    "were changed.")
$script:BlockedHashes = @{
    "24fdc1b02e067f121d57193df9c35174d9e0de7a0b9a299b0f6eadccaf05681a" = (
        "unsupported package")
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
              "marked as an approved release package.")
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

function Expand-ZipSafely([string]$ZipPath, [string]$Destination,
                          [scriptblock]$Progress = $null) {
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
        $totalBytes = [uint64]0
        foreach ($entry in $zip.Entries) {
            $totalBytes += [uint64]$entry.Length
        }
        $doneBytes = [uint64]0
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
            $doneBytes += [uint64]$entry.Length
            if ($null -ne $Progress) {
                & $Progress $doneBytes $totalBytes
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
        "bin\nexus-tray.exe",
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
              "an approved release manifest.")
    }
    if (-not (Test-Path -LiteralPath (Join-Path $Root "docs\CLI.md"))) {
        Fail ($script:DistributionSuspended + " The package does not contain " +
              "the CLI documentation.")
    }
    foreach ($guiFile in @("bin\gui\index.html", "bin\gui\app.js",
                           "bin\gui\styles.css")) {
        if (-not (Test-Path -LiteralPath (Join-Path $Root $guiFile))) {
            Fail ($script:DistributionSuspended + " The package is missing " +
                  "the Web GUI file $guiFile.")
        }
    }
    $nexus = Join-Path $Root "bin\nexus.exe"
    $help = (& $nexus --help 2>&1 | Out-String)
    $helpExit = $LASTEXITCODE
    if ($helpExit -ne 0 -or $help -notmatch "Web GUI") {
        Fail ($script:DistributionSuspended + " The packaged executable is " +
              "not the GUI-first build.")
    }
    $unexpectedExe = Get-ChildItem -LiteralPath $Root -Recurse -File -Filter "*.exe" -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -notin @("nexus.exe", "nexus-server.exe",
                                        "nexus-tray.exe") }
    if ($unexpectedExe) {
        Fail "Package contains an unexpected executable: $($unexpectedExe[0].FullName)"
    }
}

function Remove-StaleShortcuts([string]$Root) {
    $shortcutDirs = @(
        (Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\NEXUS"),
        [Environment]::GetFolderPath("Desktop"),
        (Join-Path $env:PUBLIC "Desktop")
    )
    foreach ($directory in $shortcutDirs) {
        if (-not $directory -or -not (Test-Path $directory)) { continue }
        # The current shortcut is "NEXUS.lnk" (no space, so the wildcard
        # below never matches it); legacy names such as "NEXUS CLI.lnk"
        # are removed here. "Uninstall NEXUS.lnk" is always kept.
        Get-ChildItem -LiteralPath $directory -File -Filter "NEXUS *.lnk" `
            -ErrorAction SilentlyContinue |
            Where-Object { $_.Name -notin @("NEXUS.lnk", "Uninstall NEXUS.lnk") } |
            ForEach-Object {
                Remove-Item -LiteralPath $_.FullName -Force `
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
    Set-ItemProperty -Path $key -Name "DisplayIcon" -Value (Join-Path $Root "bin\nexus-tray.exe")
    Set-ItemProperty -Path $key -Name "UninstallString" `
        -Value ('"' + $powershell + '" -NoProfile -ExecutionPolicy Bypass -File "' + $uninstall + '"')
    Set-ItemProperty -Path $key -Name "NoModify" -Value 1 -Type DWord
    Set-ItemProperty -Path $key -Name "NoRepair" -Value 1 -Type DWord
}

function Create-StartMenuShortcut([string]$Root) {
    $programs = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\NEXUS"
    New-Item -ItemType Directory -Force -Path $programs | Out-Null
    $shell = New-Object -ComObject WScript.Shell
    # Double-clicking "NEXUS" launches the tray resident, which starts
    # the local server (reopening the last used model when one is
    # remembered) and opens the Web GUI in the default browser.
    $link = $shell.CreateShortcut((Join-Path $programs "NEXUS.lnk"))
    $link.TargetPath = Join-Path $Root "bin\nexus-tray.exe"
    $link.Arguments = ""
    $link.WorkingDirectory = $Root
    $link.Description = "NEXUS - tray resident and Web GUI"
    $link.IconLocation = Join-Path $Root "bin\nexus-tray.exe"
    $link.Save()
}

function Set-AutoStartEntry([string]$Root) {
    $key = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Run"
    New-Item -Path $key -Force | Out-Null
    Set-ItemProperty -Path $key -Name "NEXUS" -Value (
        '"' + (Join-Path $Root "bin\nexus-tray.exe") + '" --autostart')
}

function Remove-AutoStartEntry {
    Remove-ItemProperty `
        -Path "HKCU:\Software\Microsoft\Windows\CurrentVersion\Run" `
        -Name "NEXUS" -ErrorAction SilentlyContinue
}

# Stop a resident tray/server from this installation so its executables
# are not locked while the old tree is moved aside for upgrade/rollback.
function Stop-NexusResident([string]$Root) {
    foreach ($name in @("nexus-tray", "nexus-server")) {
        Get-Process -Name $name -ErrorAction SilentlyContinue |
            Where-Object {
                -not $_.Path -or
                $_.Path.StartsWith($Root + "\",
                    [StringComparison]::OrdinalIgnoreCase)
            } |
            ForEach-Object {
                try {
                    Stop-Process -Id $_.Id -Force -ErrorAction Stop
                    $_.WaitForExit(5000) | Out-Null
                } catch {
                    Write-Warning ("Could not stop $name (PID $($_.Id)); " +
                        "close it from the tray and retry if files are locked.")
                }
            }
    }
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

function Format-Rate([double]$BytesPerSecond) {
    if ($BytesPerSecond -le 0) { return "0 B/s" }
    return ((Format-Bytes $BytesPerSecond) + "/s")
}

function Format-Eta([double]$Seconds) {
    if ($Seconds -lt 0 -or [double]::IsNaN($Seconds) -or
        [double]::IsInfinity($Seconds)) {
        return "ETA --:--"
    }
    $total = [int][Math]::Ceiling($Seconds)
    $hours = [int]($total / 3600)
    $minutes = [int](($total % 3600) / 60)
    $secs = $total % 60
    if ($hours -gt 0) {
        return ("ETA {0:00}:{1:00}:{2:00}" -f $hours, $minutes, $secs)
    }
    return ("ETA {0:00}:{1:00}" -f $minutes, $secs)
}

function Format-ProgressBar([double]$Percent, [int]$Width = 24) {
    $filled = [int][Math]::Round(($Percent / 100.0) * $Width)
    if ($filled -lt 0) { $filled = 0 }
    if ($filled -gt $Width) { $filled = $Width }
    return ("[" + ("#" * $filled) + ("-" * ($Width - $filled)) + "]")
}

$script:ProgressLast = @{}
$script:OverallDone = [uint64]0
$script:OverallTotal = [uint64]0

function Show-Progress([string]$Label, [uint64]$Done, [uint64]$Total,
                       [string]$State, [double]$Speed = 0,
                       [double]$EtaSeconds = -1,
                       [switch]$Indeterminate) {
    $interactive = -not [Console]::IsOutputRedirected
    $percent = -1.0
    $percentText = "  ?  "
    $bar = "[----------...----------]"
    if (-not $Indeterminate -and $Total -gt 0) {
        $percent = [Math]::Min(100.0,
            ([double]$Done / [double]$Total) * 100.0)
        $percentText = ("{0,5:N1}%" -f $percent)
        $bar = Format-ProgressBar $percent
    } elseif (-not $Indeterminate -and $Total -eq 0) {
        $bar = "[----------...----------]"
        $percentText = "  ?  "
    }
    $bytes = if ($Total -gt 0) {
        ("{0} / {1}" -f (Format-Bytes $Done), (Format-Bytes $Total))
    } else {
        (Format-Bytes $Done)
    }
    $line = ("{0} {1} {2}  {3}" -f $bar, $percentText, $bytes, $State)
    if ($Speed -gt 0) { $line += ("  " + (Format-Rate $Speed)) }
    if ($EtaSeconds -ge 0) { $line += ("  " + (Format-Eta $EtaSeconds)) }
    if ($Label) { $line = "$Label  $line" }

    $now = Get-Date
    if ($interactive) {
        Write-Host -NoNewline ("`r" + $line.PadRight(150))
        if ($State -eq "Complete" -or $State -eq "Verified" -or
            $State -like "error*") {
            Write-Host ""
        }
        return
    }
    $last = $script:ProgressLast[$Label]
    $decile = if ($Total -gt 0) {
        [int][Math]::Floor(([double]$Done / [double]$Total) * 10)
    } else { -1 }
    $changed = $last -eq $null -or
               $last.State -ne $State -or
               $last.Decile -ne $decile -or
               (($now - $last.At).TotalSeconds -ge 2)
    if ($changed) {
        Write-Host $line
        $script:ProgressLast[$Label] = @{
            State = $State
            Decile = $decile
            At = $now
        }
    }
}

function Show-OverallProgress([string]$State, [switch]$Indeterminate) {
    $interactive = -not [Console]::IsOutputRedirected
    if ($interactive) { Write-Host "" }
    Show-Progress "Installing NEXUS" $script:OverallDone $script:OverallTotal `
        $State 0 -1 -Indeterminate:$Indeterminate
    if ($interactive) { Write-Host "" }
}

function Add-OverallProgress([uint64]$Bytes) {
    $script:OverallDone += $Bytes
}

function Show-OverallProgress([string]$State, [switch]$Indeterminate) {
    Show-Progress "Installing NEXUS" $script:OverallDone $script:OverallTotal `
        $State 0 -1 -Indeterminate:$Indeterminate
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
    if ($PackageRoot) {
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
    $expectedSize = [uint64]0
    $expectedSha = ""
    $label = $ModelId
    if ($null -ne $model) {
        $url = $model.url
        $expectedSize = [uint64]$model.size
        $expectedSha = $model.sha256
        $label = $model.name
    } elseif ($ModelId -like "http://127.0.0.1*") {
        if (-not $TestSha) {
            Fail "Loopback test download requires NEXUS_TEST_MODEL_SHA256."
        }
        $url = $ModelId
        $expectedSha = $TestSha
        $label = "test model"
    } else {
        Fail (("Unknown model id '{0}'." -f $ModelId))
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
    $progressLabel = "Downloading $label"
    if (Test-Path -LiteralPath $target) {
        $existing = (Get-FileHash -LiteralPath $target -Algorithm SHA256).
            Hash.ToLowerInvariant()
        if ($existing -eq $expectedSha.ToLowerInvariant()) {
            Show-Progress $progressLabel 1 1 "already present and verified"
            Write-Host ("  {0}: already present and verified." -f $file)
            return
        }
        Fail (("{0} exists but its SHA-256 does not match the verified " +
               "catalog entry. Remove or rename it, then retry.") -f $file)
    }
    New-Item -ItemType Directory -Force -Path $Destination | Out-Null
    $partBytes = [uint64]0
    if (Test-Path -LiteralPath $part) {
        $partBytes = [uint64](Get-Item -LiteralPath $part).Length
    }
    if ($expectedSize -gt 0 -and $partBytes -ge $expectedSize) {
        Remove-Item -LiteralPath $part -Force
        $partBytes = [uint64]0
    }

    $buffer = New-Object byte[] (64 * 1024)
    $totalAdjusted = $false
    $attempt = 0
    while ($true) {
        $attempt += 1
        $request = [Net.HttpWebRequest]::Create($url)
        $request.UserAgent = "NEXUS-PowerShell-Installer"
        if ($partBytes -gt 0) {
            $request.AddRange([int64]$partBytes)
        }
        try {
            $response = $request.GetResponse()
        } catch {
            Show-Progress $progressLabel $partBytes $expectedSize `
                "error: network failure" 0 -1
            Fail (("Download failed for {0}. The partial file was kept for " +
                   "a safe retry: {1}. Details: {2}") -f
                  $file, $part, $_.Exception.Message)
        }
        $status = [int]$response.StatusCode
        if ($partBytes -gt 0 -and $status -ne 206) {
            $response.Close()
            Remove-Item -LiteralPath $part -Force -ErrorAction SilentlyContinue
            $partBytes = [uint64]0
            continue
        }
        $contentLength = [uint64]0
        if ($response.ContentLength -gt 0) {
            $contentLength = [uint64]$response.ContentLength
        }
        $total = $expectedSize
        if ($total -eq 0 -and $contentLength -gt 0) {
            $total = $partBytes + $contentLength
        }
        if ($partBytes -gt 0 -and $status -eq 206) {
            Add-OverallProgress $partBytes
        }
        if ($expectedSize -eq 0 -and $total -gt 0 -and
            -not $totalAdjusted) {
            $script:OverallTotal += $total
            $totalAdjusted = $true
        }
        if ($partBytes -gt 0) {
            Write-Host ("  Resuming {0} from {1}." -f $file,
                (Format-Bytes $partBytes))
        } else {
            Write-Host ("  Downloading {0} ({1})..." -f $file,
                $(if ($total -gt 0) { Format-Bytes $total }
                  else { "size unknown" }))
        }
        $stream = $response.GetResponseStream()
        $fileStream = [IO.File]::Open(
            $part,
            $(if ($partBytes -gt 0) { [IO.FileMode]::Append }
              else { [IO.FileMode]::Create }),
            [IO.FileAccess]::Write, [IO.FileShare]::None)
        $done = $partBytes
        $startTime = Get-Date
        $lastTime = $startTime
        $lastDone = $done
        $speed = 0.0
        try {
            while (($read = $stream.Read($buffer, 0, $buffer.Length)) -gt 0) {
                $fileStream.Write($buffer, 0, $read)
                $done += [uint64]$read
                Add-OverallProgress ([uint64]$read)
                $now = Get-Date
                $elapsed = ($now - $lastTime).TotalSeconds
                if ($elapsed -ge 0.2) {
                    $speed = ($done - $lastDone) / $elapsed
                    $eta = -1.0
                    if ($total -gt 0 -and $speed -gt 0) {
                        $eta = ($total - $done) / $speed
                    }
                    $overall = ""
                    if ($script:OverallTotal -gt 0) {
                        $overall = (" | overall {0:N0}%" -f
                            ([Math]::Min(100.0,
                                ([double]$script:OverallDone /
                                 [double]$script:OverallTotal) * 100.0)))
                    }
                    Show-Progress $progressLabel $done $total `
                        ("downloading" + $overall) $speed $eta
                    $lastTime = $now
                    $lastDone = $done
                }
            }
        } catch {
            Show-Progress $progressLabel $done $total "error: interrupted"
            Fail (("Download interrupted for {0}. The partial file was kept " +
                   "for a safe retry: {1}. Details: {2}") -f
                  $file, $part, $_.Exception.Message)
        } finally {
            $fileStream.Dispose()
            $stream.Dispose()
            $response.Close()
        }
        $overall = ""
        if ($script:OverallTotal -gt 0) {
            $overall = (" | overall {0:N0}%" -f
                ([Math]::Min(100.0,
                    ([double]$script:OverallDone /
                     [double]$script:OverallTotal) * 100.0)))
        }
        $elapsedTotal = ((Get-Date) - $startTime).TotalSeconds
        $averageSpeed = 0.0
        if ($elapsedTotal -gt 0) {
            $averageSpeed = ($done - $partBytes) / $elapsedTotal
        }
        Show-Progress $progressLabel $done $total `
            ("downloaded, verifying SHA-256" + $overall) $averageSpeed 0
        break
    }
    if (-not (Test-Path -LiteralPath $part)) {
        Fail ("Download did not create {0}" -f $part)
    }
    $done = [uint64](Get-Item -LiteralPath $part).Length
    if ($expectedSize -gt 0 -and $done -ne $expectedSize) {
        Show-Progress $progressLabel $done $expectedSize "error: size mismatch"
        Fail (("{0} size mismatch: expected {1}, got {2}. The partial file " +
               "is kept for retry.") -f $file,
              (Format-Bytes $expectedSize), (Format-Bytes $done))
    }
    Show-Progress $progressLabel $done $total "verifying SHA-256"
    $actual = (Get-FileHash -LiteralPath $part -Algorithm SHA256).
        Hash.ToLowerInvariant()
    if ($actual -ne $expectedSha.ToLowerInvariant()) {
        Show-Progress $progressLabel $done $expectedSize `
            "error: SHA-256 mismatch"
        Fail (("{0} SHA-256 verification failed. Expected {1}, got {2}. " +
               "The partial file is kept for a clean retry; it is never " +
               "registered as a model.") -f $file,
              $expectedSha.ToLowerInvariant(), $actual)
    }
    Move-Item -LiteralPath $part -Destination $target -Force
    Show-Progress $progressLabel $done $total "verified and installed"
    Write-Host ("  Verified {0}: SHA-256 {1}" -f $file, $actual)
    Show-OverallProgress "Downloaded and verified $label"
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
        $NoAutoStart = $true
    }
    if ($AutoStart -and $NoAutoStart) {
        Fail "Use only one of -AutoStart and -NoAutoStart."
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
    if ($script:BlockedHashes.ContainsKey($archiveHash)) {
        Fail ($script:DistributionSuspended + " Matched " +
              $script:BlockedHashes[$archiveHash] + " SHA-256 " + $archiveHash + ".")
    }

    $script:WorkRoot = Join-Path $env:TEMP ("nexus-install-" + [guid]::NewGuid().ToString("N"))
    $extract = Join-Path $script:WorkRoot "extract"
    New-Item -ItemType Directory -Force -Path $extract | Out-Null

    # Resolve model choice before extraction so the overall progress total is
    # known from real bytes: ZIP entry sizes + selected model sizes.
    $hardware = Get-HardwareSummary ""
    $chosen = Select-Models $hardware
    $modelsRoot = $ModelsDir
    if (-not $modelsRoot) {
        if ($modeName -ieq "Portable") {
            $modelsRoot = Join-Path $root "models"
        } else {
            $modelsRoot = Join-Path $env:LOCALAPPDATA "NEXUS\models"
        }
    }
    $modelTotal = [uint64]0
    foreach ($id in $chosen) {
        $model = Get-ModelById $id
        if ($null -ne $model) { $modelTotal += [uint64]$model.size }
    }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $extractTotal = [uint64]0
    $zipInfo = [IO.Compression.ZipFile]::OpenRead((Resolve-Path $archive).Path)
    try {
        foreach ($entry in $zipInfo.Entries) {
            $extractTotal += [uint64]$entry.Length
        }
    } finally {
        $zipInfo.Dispose()
    }
    $script:OverallDone = [uint64]0
    $script:OverallTotal = $extractTotal + $modelTotal
    Show-OverallProgress "Verifying package identity" -Indeterminate
    Write-Step "Extracting package safely"
    Expand-ZipSafely $archive $extract {
        param($Done, $Total)
        $script:OverallDone = [uint64]$Done
        Show-OverallProgress "Extracting runtime files"
    }
    $package = Join-Path $extract "NEXUS"
    Test-PackageTree $package
    $newVersion = (Get-Content -LiteralPath (Join-Path $package "VERSION") -Raw).Trim()
    $hardware = Get-HardwareSummary $package
    Show-HardwareSummary $hardware
    Show-OverallProgress "Package extracted and verified"

    # Autostart default: on for a fresh install, preserved on upgrade
    # (a user who removed the Run entry stays opted out), always
    # overridable with -AutoStart / -NoAutoStart.
    $hadInstall = Test-Path -LiteralPath $root
    $hadAutoStart = $null -ne (Get-ItemProperty `
        -Path "HKCU:\Software\Microsoft\Windows\CurrentVersion\Run" `
        -Name "NEXUS" -ErrorAction SilentlyContinue)
    $enableAutoStart = (-not $NoRegistry -and -not $NoAutoStart -and
        ($AutoStart -or -not $hadInstall -or $hadAutoStart))
    Stop-NexusResident $root
    $backup = $null
    if (Test-Path -LiteralPath $root) {
        $backup = Join-Path $parent ("NEXUS.backup-" + [guid]::NewGuid().ToString("N"))
        Write-Step "Backing up the existing installation"
        Move-Item -LiteralPath $root -Destination $backup
    }
    try {
        Write-Step "Installing NEXUS $newVersion"
        Show-OverallProgress "Installing runtime files"
        Move-Item -LiteralPath $package -Destination $root
        Remove-StaleShortcuts $root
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
        if ($enableAutoStart) {
            Set-AutoStartEntry $root
        } elseif ($NoAutoStart -and -not $NoRegistry) {
            Remove-AutoStartEntry
        }
        if (-not $NoPath) { Set-UserPath $root }
        if (-not $NoDoctor) { Invoke-Doctor $root }
        Show-OverallProgress "Application installed"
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

    Write-Host ""
    Write-Host "NEXUS $newVersion installed successfully." -ForegroundColor Green
    Write-Host "  Install: $root"
    Write-Host "  GUI:     double-click the NEXUS shortcut (tray resident)"
    if ($enableAutoStart) {
        Write-Host "  Startup: NEXUS starts automatically at Windows logon"
    }
    Write-Host "  Doctor:  nexus doctor"
    if ($NoPath) { Write-Host "  PATH was not changed (-NoPath)." }
    if ($modeName -ieq "Portable") {
        Write-Host "  Portable: run nexus-portable.cmd inside the install directory."
    }
    Write-Host "  User data under $env:LOCALAPPDATA\NEXUS was not modified."

    if ($chosen.Count -gt 0) {
        Write-Step "Downloading selected models"
        Write-Host ("  Destination: {0}" -f $modelsRoot)
        $disk = $hardware.disk_free_bytes
        if ($disk -gt 0 -and $modelTotal -gt $disk) {
            Fail ("Not enough free disk space: models need {0}, only {1} " +
                  "is free." -f (Format-Bytes $modelTotal),
                  (Format-Bytes $disk))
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
        Write-Host "  No model was selected yet. Start NEXUS from the shortcut"
        Write-Host "  (or 'nexus server --open') and download one from the GUI"
        Write-Host "  model catalog, re-run the installer with -Models <id,...>,"
        Write-Host "  or import one with 'nexus models import <file.gguf>'."
    }

    Show-OverallProgress "Complete"
    $suppressLaunch = $NoLaunch -or $env:NEXUS_INSTALL_NO_LAUNCH -eq "1"
    if (-not $suppressLaunch -and [Environment]::UserInteractive -and
        $modeName -ine "Portable") {
        # Launch the tray resident now; it starts the server and opens
        # the Web GUI. Start-Process does not block the installer.
        try {
            Start-Process -FilePath (Join-Path $root "bin\nexus-tray.exe") `
                -WorkingDirectory $root
            Write-Host ""
            Write-Host "NEXUS is starting in the system tray;" -ForegroundColor Green
            Write-Host "the Web GUI opens in your browser. Pick or download a model there."
        } catch {
            Write-Warning ("Could not launch the tray resident: " +
                $_.Exception.Message +
                " Start NEXUS from the Start Menu shortcut instead.")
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
    if ($_.ScriptStackTrace) {
        Write-Host $_.ScriptStackTrace -ForegroundColor DarkGray
    }
    exit 1
}
