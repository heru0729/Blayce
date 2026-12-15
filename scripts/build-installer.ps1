# Build NEXUS-Setup.exe (Inno Setup) from the staged release package.
#
# Input is the package tree staged by scripts/package-release.ps1
# (dist\package\NEXUS by default), which must already contain
# bin\nexus.exe, bin\nexus-server.exe, bin\nexus-tray.exe and bin\gui\.
# The installer script itself is installer\NEXUS.iss.
#
# Inno Setup compiler (ISCC.exe) resolution order:
#   1. $env:ISCC_PATH
#   2. iscc.exe on PATH
#   3. Standard install locations (Program Files / per-user)
#   4. Download the pinned official release and install it silently:
#        Inno Setup 6.7.4
#        https://files.jrsoftware.org/is/6/innosetup-6.7.4.exe
#      (official jrsoftware.org distribution; the download's Authenticode
#      signature must verify as Valid before it is executed)
# GitHub windows-latest runners normally already carry Inno Setup 6, so
# step 4 is only a fallback.
#
# After a successful build, the SHA-256 of NEXUS-Setup.exe is written into
# checksums.txt next to the output (dist\checksums.txt by default),
# replacing any previous NEXUS-Setup.exe line and preserving the ZIP line
# and distribution markers written by package-release.ps1.
[CmdletBinding()]
param(
    [string]$PackageDirectory = "dist\package\NEXUS",
    [string]$OutputDirectory = "dist",
    [string]$ChecksumsPath = "",
    [switch]$SkipChecksumUpdate
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$package = [IO.Path]::GetFullPath((Join-Path $root $PackageDirectory))
$output = [IO.Path]::GetFullPath((Join-Path $root $OutputDirectory))
$script = Join-Path $root "installer\NEXUS.iss"
$setupExe = Join-Path $output "NEXUS-Setup.exe"
if (-not $ChecksumsPath) {
    $ChecksumsPath = Join-Path $output "checksums.txt"
}

# Pinned Inno Setup release used only when no compiler is installed.
$script:InnoSetupVersion = "6.7.4"
$script:InnoSetupUrl =
    "https://files.jrsoftware.org/is/6/innosetup-$($script:InnoSetupVersion).exe"

function Require([string]$Path, [string]$Hint) {
    if (-not (Test-Path -LiteralPath $Path)) {
        throw "Required file is missing: $Path. $Hint"
    }
}

Require $script "The Inno Setup script must exist in the repository."
foreach ($relative in @("bin\nexus.exe", "bin\nexus-server.exe",
                        "bin\gui\index.html", "bin\gui\app.js",
                        "bin\gui\styles.css", "VERSION")) {
    Require (Join-Path $package $relative) `
        "Run scripts/package-release.ps1 first to stage the package."
}
Require (Join-Path $package "bin\nexus-tray.exe") `
    ("The tray resident is required for the installer. It is built by " +
     "the parallel tray branch; without it this branch cannot produce " +
     "NEXUS-Setup.exe. Merge the tray work and re-run package-release.ps1.")

$version = (Get-Content -LiteralPath (Join-Path $package "VERSION") -Raw).Trim()
if ($version -notmatch '^\d+\.\d+\.\d+') {
    throw "Unexpected package VERSION: $version"
}

function Find-Iscc {
    if ($env:ISCC_PATH -and (Test-Path -LiteralPath $env:ISCC_PATH)) {
        return $env:ISCC_PATH
    }
    $command = Get-Command iscc.exe -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }
    $candidates = @(
        (Join-Path ${env:ProgramFiles(x86)} "Inno Setup 6\ISCC.exe"),
        (Join-Path $env:ProgramFiles "Inno Setup 6\ISCC.exe"),
        (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe")
    )
    foreach ($candidate in $candidates) {
        if ($candidate -and (Test-Path -LiteralPath $candidate)) {
            return $candidate
        }
    }
    return $null
}

function Install-InnoSetup {
    Write-Host ("ISCC.exe not found; downloading pinned Inno Setup " +
        "$($script:InnoSetupVersion) from $($script:InnoSetupUrl)")
    $installer = Join-Path $env:TEMP `
        ("innosetup-" + $script:InnoSetupVersion + ".exe")
    [Net.ServicePointManager]::SecurityProtocol =
        [Net.SecurityProtocolType]::Tls12
    Invoke-WebRequest -Uri $script:InnoSetupUrl -OutFile $installer `
        -UseBasicParsing
    $signature = Get-AuthenticodeSignature -LiteralPath $installer
    if ($signature.Status -ne "Valid") {
        throw ("Downloaded Inno Setup installer signature is not valid: " +
            "$($signature.Status). Refusing to run it.")
    }
    Write-Host ("Signature OK: $($signature.SignerCertificate.Subject)")
    $process = Start-Process -FilePath $installer -Wait -PassThru `
        -ArgumentList @("/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART",
                        "/SP-")
    if ($process.ExitCode -ne 0) {
        throw "Inno Setup $($script:InnoSetupVersion) install failed " +
            "with exit code $($process.ExitCode)."
    }
}

$iscc = Find-Iscc
if (-not $iscc) {
    Install-InnoSetup
    $iscc = Find-Iscc
    if (-not $iscc) {
        throw ("ISCC.exe still not found after installing Inno Setup " +
            "$($script:InnoSetupVersion). Set ISCC_PATH to ISCC.exe.")
    }
}
Write-Host "Inno Setup compiler: $iscc"

New-Item -ItemType Directory -Force -Path $output | Out-Null
if (Test-Path -LiteralPath $setupExe) {
    Remove-Item -LiteralPath $setupExe -Force
}
& $iscc "/DMyAppVersion=$version" "/DSourceDir=$package" `
    "/DOutputDir=$output" $script | Out-Host
if ($LASTEXITCODE -ne 0) {
    throw "ISCC.exe failed with exit code $LASTEXITCODE."
}
Require $setupExe "ISCC.exe reported success but produced no installer."

$hash = (Get-FileHash -LiteralPath $setupExe -Algorithm SHA256).
    Hash.ToLowerInvariant()

if (-not $SkipChecksumUpdate) {
    $lines = @()
    if (Test-Path -LiteralPath $ChecksumsPath) {
        $lines = @(Get-Content -LiteralPath $ChecksumsPath |
            Where-Object { $_ -notmatch '\s+NEXUS-Setup\.exe\s*$' })
    } else {
        Write-Warning ("$ChecksumsPath does not exist yet; creating it " +
            "with only the installer entry. Run package-release.ps1 " +
            "before build-installer.ps1 for a complete checksums.txt.")
        $lines = @("# NEXUS distribution: unified-cli",
                   "# package-format: 2")
    }
    $lines += "$hash  NEXUS-Setup.exe"
    Set-Content -LiteralPath $ChecksumsPath -Value $lines -Encoding ASCII
    Write-Host "Checksums updated: $ChecksumsPath"
}

Write-Host "Installer: $setupExe"
Write-Host "Version: $version"
Write-Host "Size: $([Math]::Round((Get-Item $setupExe).Length / 1MB, 2)) MiB"
Write-Host "SHA-256: $hash"
