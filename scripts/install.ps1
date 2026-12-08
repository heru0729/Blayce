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
    [switch]$AllowUnsupported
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

function Invoke-Install {
    Test-Prerequisites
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
    Write-Host "  User data under $env:LOCALAPPDATA\NEXUS was not modified."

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
