# NEXUS update script.
[CmdletBinding()]
param(
    [string]$InstallDir = "",
    [string]$ArchivePath = "",
    [string]$ChecksumsPath = "",
    [string]$ReleaseApi = "https://api.github.com/repos/heru0729/Blayce/releases/latest",
    [int]$WaitForPid = 0,
    [switch]$Force,
    [switch]$NoPath,
    [switch]$NoDoctor,
    [switch]$NoShortcut,
    [switch]$NoRegistry
)

$ErrorActionPreference = "Stop"
$script:BinaryName = "NEXUS-windows-x64.zip"

function Write-Step([string]$Text) {
    Write-Host ""
    Write-Host "==> $Text" -ForegroundColor Cyan
}

function Fail([string]$Text) {
    throw "NEXUS update failed: $Text"
}

function Wait-ForParent([int]$ProcessId) {
    if ($ProcessId -le 0) { return }
    $deadline = (Get-Date).AddSeconds(30)
    while ((Get-Date) -lt $deadline) {
        $process = Get-Process -Id $ProcessId -ErrorAction SilentlyContinue
        if ($null -eq $process) { return }
        Start-Sleep -Milliseconds 250
    }
}

function Get-InstalledVersion([string]$Root) {
    $versionFile = Join-Path $Root "VERSION"
    if (Test-Path -LiteralPath $versionFile) {
        return (Get-Content -LiteralPath $versionFile -Raw).Trim()
    }
    $nexus = Join-Path $Root "bin\nexus.exe"
    if (-not (Test-Path -LiteralPath $nexus)) {
        $nexus = Join-Path $Root "nexus.exe"
    }
    if (-not (Test-Path -LiteralPath $nexus)) {
        Fail "NEXUS is not installed at $Root"
    }
    $output = (& $nexus version 2>&1 | Out-String).Trim()
    $match = [regex]::Match($output, "(?im)^nexus\s+(\S+)")
    if ($match.Success) { return $match.Groups[1].Value }
    Fail "Could not determine the installed NEXUS version."
}

function Get-ZipVersion([string]$ZipPath) {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [System.IO.Compression.ZipFile]::OpenRead($ZipPath)
    try {
        foreach ($entry in $zip.Entries) {
            $name = $entry.FullName.Replace("\", "/")
            if ($name -eq "NEXUS/VERSION" -or $name -eq "VERSION") {
                $reader = New-Object System.IO.StreamReader($entry.Open())
                try { return $reader.ReadToEnd().Trim() }
                finally { $reader.Dispose() }
            }
        }
    } finally {
        $zip.Dispose()
    }
    Fail "The package does not contain a VERSION file."
}

function Get-LatestTag {
    try {
        $uri = $null
        if (-not [Uri]::TryCreate($ReleaseApi, [UriKind]::Absolute, [ref]$uri) -or
            $uri.Scheme -ne "https") {
            Fail "Release API must be an absolute HTTPS URL."
        }
        $release = Invoke-RestMethod -Uri $uri.AbsoluteUri -UseBasicParsing `
            -Headers @{ "User-Agent" = "NEXUS-PowerShell-Updater" }
        if ($release.draft -or $release.prerelease) {
            Fail "The latest GitHub release is not a stable public release."
        }
        $tag = [string]$release.tag_name
        if ($tag -match "(?i)(dev|rc|alpha|beta|preview)") {
            Fail "The latest GitHub release is a pre-release ($tag). Stable NEXUS update is blocked."
        }
        return $tag
    } catch {
        Fail ("No public NEXUS release is available yet, or GitHub could not " +
              "be reached. Details: " + $_.Exception.Message)
    }
}

function Normalize-Version([string]$Version) {
    if ($null -eq $Version) { return "" }
    return $Version.Trim().TrimStart("v", "V")
}

try {
    Wait-ForParent $WaitForPid

    if (-not $InstallDir) {
        $InstallDir = $PSScriptRoot
        if (-not (Test-Path (Join-Path $InstallDir "bin\nexus.exe")) -and
            -not (Test-Path (Join-Path $InstallDir "nexus.exe"))) {
            $InstallDir = Join-Path $env:LOCALAPPDATA "Programs\NEXUS"
        }
    }
    $InstallDir = [IO.Path]::GetFullPath($InstallDir)
    if (-not (Test-Path (Join-Path $InstallDir "bin\nexus.exe")) -and
        -not (Test-Path (Join-Path $InstallDir "nexus.exe"))) {
        Fail "NEXUS is not installed at $InstallDir"
    }

    $current = Get-InstalledVersion $InstallDir
    $latest = ""
    if ($ArchivePath) {
        if (-not (Test-Path -LiteralPath $ArchivePath)) {
            Fail "Archive not found: $ArchivePath"
        }
        $latest = Get-ZipVersion $ArchivePath
    } else {
        $latest = Get-LatestTag
    }
    Write-Host "Installed: $current"
    Write-Host "Latest:    $latest"

    if (-not $Force -and
        (Normalize-Version $current) -eq (Normalize-Version $latest)) {
        Write-Host "NEXUS $current is already up to date. No update is needed." `
            -ForegroundColor Green
        exit 0
    }

    $installer = Join-Path $PSScriptRoot "install.ps1"
    if (-not (Test-Path -LiteralPath $installer)) {
        Fail "install.ps1 was not found next to update.ps1."
    }
    $arguments = @(
        "-NoProfile", "-ExecutionPolicy", "Bypass",
        "-File", ('"' + $installer + '"'),
        "-InstallDir", ('"' + $InstallDir + '"')
    )
    if ($ArchivePath) {
        $arguments += @("-ArchivePath", ('"' + $ArchivePath + '"'))
    }
    if ($ChecksumsPath) {
        $arguments += @("-ChecksumsPath", ('"' + $ChecksumsPath + '"'))
    }
    if ($NoPath) { $arguments += "-NoPath" }
    if ($NoDoctor) { $arguments += "-NoDoctor" }
    if ($NoShortcut) { $arguments += "-NoShortcut" }
    if ($NoRegistry) { $arguments += "-NoRegistry" }
    $arguments += "-NoLaunch"

    Write-Step "Installing NEXUS $latest"
    $shell = (Get-Process -Id $PID).Path
    $process = Start-Process -FilePath $shell -ArgumentList $arguments `
        -Wait -PassThru -NoNewWindow
    if ($process.ExitCode -ne 0) {
        Fail "install.ps1 returned exit code $($process.ExitCode). The previous installation was restored."
    }

    $updated = Get-InstalledVersion $InstallDir
    Write-Host ""
    Write-Host "NEXUS updated to $updated." -ForegroundColor Green
    Write-Host "  Install: $InstallDir"
    Write-Host "  User data under $env:LOCALAPPDATA\NEXUS was preserved."
    exit 0
} catch {
    Write-Host ""
    Write-Host "NEXUS UPDATE FAILED" -ForegroundColor Red
    Write-Host $_.Exception.Message -ForegroundColor Red
    exit 1
}
