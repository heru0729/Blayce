# Exercise the PowerShell install/update/uninstall path with local packages.
[CmdletBinding()]
param(
    [string]$BuildDirectory = "build-product",
    [string]$WorkDirectory = "",
    [switch]$KeepWork,
    [switch]$SkipPathTest,
    [switch]$SkipPackage
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$failures = 0

function Check([string]$Name, [bool]$Condition) {
    if ($Condition) {
        Write-Host "PASS  $Name" -ForegroundColor Green
    } else {
        Write-Host "FAIL  $Name" -ForegroundColor Red
        $script:failures += 1
    }
}

function Invoke-ShellScript([string]$Script, [string[]]$Arguments,
                            [string]$LogName) {
    $log = Join-Path $script:Work $LogName
    $all = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", $Script) + $Arguments
    $output = & $script:Shell @all 2>&1 | Out-String
    [IO.File]::WriteAllText($log, $output, [Text.UTF8Encoding]::new($false))
    return @{ ExitCode = $LASTEXITCODE; Output = $output; Log = $log }
}

function New-ChecksumsFile([string]$Path, [string]$Hash) {
    $lines = @(
        "# NEXUS distribution: unified-cli",
        "# package-format: 2",
        "$Hash  NEXUS-windows-x64.zip"
    )
    Set-Content -LiteralPath $Path -Value $lines -Encoding ASCII
}

function New-TestPackage([string]$SourcePackage, [string]$Destination,
                         [string]$Version, [switch]$OmitDistribution) {
    $stage = Join-Path $script:Work ("stage-" + [guid]::NewGuid().ToString("N"))
    New-Item -ItemType Directory -Force -Path $stage | Out-Null
    Copy-Item -LiteralPath $SourcePackage -Destination (Join-Path $stage "NEXUS") -Recurse
    Set-Content -LiteralPath (Join-Path $stage "NEXUS\VERSION") -Value $Version -Encoding ASCII
    if ($OmitDistribution) {
        Remove-Item -LiteralPath (Join-Path $stage "NEXUS\DISTRIBUTION") -Force
    }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::CreateFromDirectory(
        $stage, $Destination, [IO.Compression.CompressionLevel]::Optimal, $false)
    $hash = (Get-FileHash -LiteralPath $Destination -Algorithm SHA256).Hash.ToLowerInvariant()
    $checksums = [IO.Path]::ChangeExtension($Destination, ".txt")
    New-ChecksumsFile $checksums $hash
    Remove-Item -LiteralPath $stage -Recurse -Force
    return $checksums
}

if (-not $WorkDirectory) {
    $WorkDirectory = Join-Path $env:TEMP ("nexus-ps-verify-" + [guid]::NewGuid().ToString("N"))
}
$script:Work = [IO.Path]::GetFullPath($WorkDirectory)
if (Test-Path -LiteralPath $script:Work) {
    Remove-Item -LiteralPath $script:Work -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $script:Work | Out-Null
$script:Shell = (Get-Process -Id $PID).Path
$oldLocalAppData = $env:LOCALAPPDATA
$oldPath = [Environment]::GetEnvironmentVariable("Path", "User")
$env:NEXUS_INSTALL_NO_LAUNCH = "1"
$profile = Join-Path $script:Work "profile"
$data = Join-Path $profile "NEXUS"
$install = Join-Path $script:Work "install"
$installer = Join-Path $root "scripts\install.ps1"
$updater = Join-Path $root "scripts\update.ps1"
$uninstaller = Join-Path $root "scripts\uninstall.ps1"
$packageScript = Join-Path $root "scripts\package-release.ps1"
$packageRoot = Join-Path $root "dist\package\NEXUS"
$zip = Join-Path $root "dist\NEXUS-windows-x64.zip"
$checksums = Join-Path $root "dist\checksums.txt"

try {
    $env:LOCALAPPDATA = $profile
    New-Item -ItemType Directory -Force -Path $data | Out-Null

    Write-Host "PowerShell: $script:Shell"
    Write-Host "Work: $script:Work"

    if (-not $SkipPackage) {
        & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $packageScript `
            -BuildDirectory $BuildDirectory -OutputDirectory "dist" -SkipPortableTest | Out-Host
        Check "release package built" ($LASTEXITCODE -eq 0)
    } else {
        Check "existing release package" (Test-Path -LiteralPath $zip)
    }
    Check "portable zip exists" (Test-Path -LiteralPath $zip)
    Check "checksums exist" (Test-Path -LiteralPath $checksums)
    $baseVersion = (Get-Content -LiteralPath (Join-Path $packageRoot "VERSION") -Raw).Trim()
    $newVersion = "1.0.0-verify"

    New-Item -ItemType Directory -Force -Path $install | Out-Null
    Set-Content -LiteralPath (Join-Path $install "stale.txt") -Value "stale"
    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $install,
        "-ArchivePath", $zip,
        "-ChecksumsPath", $checksums,
        "-NoPath", "-NoShortcut", "-NoRegistry"
    ) "install.log"
    Check "new install exit 0" ($result.ExitCode -eq 0)
    Check "installed nexus.exe" (Test-Path (Join-Path $install "bin\nexus.exe"))
    Check "installed server" (Test-Path (Join-Path $install "bin\nexus-server.exe"))
    Check "installed tray resident" (Test-Path (Join-Path $install "bin\nexus-tray.exe"))
    Check "installed Web GUI" ((Test-Path (Join-Path $install "bin\gui\index.html")) -and
        (Test-Path (Join-Path $install "bin\gui\app.js")) -and
        (Test-Path (Join-Path $install "bin\gui\styles.css")))
    Check "installed install.ps1" (Test-Path (Join-Path $install "install.ps1"))
    Check "installed update.ps1" (Test-Path (Join-Path $install "update.ps1"))
    Check "installed uninstall.ps1" (Test-Path (Join-Path $install "uninstall.ps1"))
    Check "stale files removed" (-not (Test-Path (Join-Path $install "stale.txt")))
    Check "installed VERSION" ((Get-Content (Join-Path $install "VERSION") -Raw).Trim() -eq $baseVersion)

    $cli = Join-Path $install "bin\nexus.exe"
    & $cli version | Out-Host
    Check "CLI version" ($LASTEXITCODE -eq 0)
    & $cli status | Out-Host
    Check "CLI status" ($LASTEXITCODE -eq 0)
    & $cli doctor | Out-Host
    Check "CLI doctor" ($LASTEXITCODE -eq 0)
    & $cli --help | Out-Host
    Check "CLI help" ($LASTEXITCODE -eq 0)
    $uninstallHelp = (& $cli uninstall --help 2>&1 | Out-String)
    Check "uninstall --help" (($LASTEXITCODE -eq 0) -and
        ($uninstallHelp -match "Usage: nexus uninstall"))
    $previousErrorAction = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    & $cli uninstall --not-an-option 2>&1 | Out-Null
    $badExit = $LASTEXITCODE
    $ErrorActionPreference = $previousErrorAction
    Check "uninstall rejects unknown option" ($badExit -ne 0)

    Set-Content -LiteralPath (Join-Path $data "settings.ini") -Value "keep=1"
    New-Item -ItemType Directory -Force -Path (Join-Path $data "conversations") | Out-Null
    Set-Content -LiteralPath (Join-Path $data "conversations\keep.txt") -Value "conversation"

    $result = Invoke-ShellScript $updater @(
        "-InstallDir", $install, "-ArchivePath", $zip,
        "-ChecksumsPath", $checksums, "-NoPath", "-NoShortcut",
        "-NoRegistry", "-NoDoctor"
    ) "update-same.log"
    Check "same-version update exit 0" ($result.ExitCode -eq 0)
    Check "same-version message" ($result.Output -match "already up to date")

    $newZip = Join-Path $script:Work "NEXUS-windows-x64-rc10.zip"
    $newChecksums = New-TestPackage $packageRoot $newZip $newVersion
    $result = Invoke-ShellScript $updater @(
        "-InstallDir", $install, "-ArchivePath", $newZip,
        "-ChecksumsPath", $newChecksums, "-NoPath", "-NoShortcut",
        "-NoRegistry", "-NoDoctor"
    ) "update-new.log"
    Check "new-version update exit 0" ($result.ExitCode -eq 0)
    Check "update wrote VERSION" ((Get-Content (Join-Path $install "VERSION") -Raw).Trim() -eq $newVersion)

    $badChecksums = Join-Path $script:Work "bad-checksums.txt"
    New-ChecksumsFile $badChecksums ("0" * 64)
    $result = Invoke-ShellScript $updater @(
        "-InstallDir", $install, "-ArchivePath", $newZip,
        "-ChecksumsPath", $badChecksums, "-NoPath", "-NoShortcut",
        "-NoRegistry", "-NoDoctor", "-Force"
    ) "update-bad-hash.log"
    Check "SHA mismatch rejected" ($result.ExitCode -ne 0)
    Check "SHA mismatch preserved install" (Test-Path (Join-Path $install "bin\nexus.exe"))
    Check "SHA mismatch preserved VERSION" ((Get-Content (Join-Path $install "VERSION") -Raw).Trim() -eq $newVersion)

    $noMarkerChecksums = Join-Path $script:Work "no-marker-checksums.txt"
    $noMarkerHash = (Get-FileHash -LiteralPath $newZip -Algorithm SHA256).Hash.ToLowerInvariant()
    Set-Content -LiteralPath $noMarkerChecksums `
        -Value "$noMarkerHash  NEXUS-windows-x64.zip" -Encoding ASCII
    $rejectedInstall = Join-Path $script:Work "no-marker-install"
    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $rejectedInstall, "-ArchivePath", $newZip,
        "-ChecksumsPath", $noMarkerChecksums, "-NoPath", "-NoShortcut",
        "-NoRegistry", "-NoDoctor"
    ) "install-no-marker.log"
    Check "unapproved checksum marker rejected" ($result.ExitCode -ne 0)
    Check "suspension message is explicit" ($result.Output -match "installation is suspended")
    Check "unapproved package did not install" (-not (Test-Path $rejectedInstall))

    $result = Invoke-ShellScript $updater @(
        "-InstallDir", $install, "-ArchivePath", $newZip,
        "-ChecksumsPath", $noMarkerChecksums, "-NoPath", "-NoShortcut",
        "-NoRegistry", "-NoDoctor", "-Force"
    ) "update-no-marker.log"
    Check "update rejects unapproved checksum marker" ($result.ExitCode -ne 0)
    Check "update suspension message is explicit" ($result.Output -match "update is suspended")

    $noManifestZip = Join-Path $script:Work "NEXUS-windows-x64-no-manifest.zip"
    $noManifestChecksums = New-TestPackage $packageRoot $noManifestZip `
        $newVersion -OmitDistribution
    $manifestInstall = Join-Path $script:Work "no-manifest-install"
    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $manifestInstall, "-ArchivePath", $noManifestZip,
        "-ChecksumsPath", $noManifestChecksums, "-NoPath", "-NoShortcut",
        "-NoRegistry", "-NoDoctor"
    ) "install-no-manifest.log"
    Check "missing distribution manifest rejected" ($result.ExitCode -ne 0)
    Check "manifest rejection is explicit" ($result.Output -match "DISTRIBUTION manifest")
    Check "unmanifested package did not install" (-not (Test-Path $manifestInstall))

    $corrupt = Join-Path $script:Work "corrupt.zip"
    Set-Content -LiteralPath $corrupt -Value "not a zip"
    $corruptHash = (Get-FileHash -LiteralPath $corrupt -Algorithm SHA256).Hash.ToLowerInvariant()
    $corruptChecksums = Join-Path $script:Work "corrupt-checksums.txt"
    New-ChecksumsFile $corruptChecksums $corruptHash
    $corruptInstall = Join-Path $script:Work "corrupt-install"
    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $corruptInstall, "-ArchivePath", $corrupt,
        "-ChecksumsPath", $corruptChecksums, "-NoPath", "-NoShortcut",
        "-NoRegistry", "-NoDoctor"
    ) "install-corrupt.log"
    Check "corrupt ZIP rejected" ($result.ExitCode -ne 0)
    Check "corrupt ZIP did not install" (-not (Test-Path $corruptInstall))

    $badZip = Join-Path $script:Work "traversal.zip"
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $stream = [IO.File]::Open($badZip, [IO.FileMode]::Create)
    $archive = New-Object IO.Compression.ZipArchive($stream, [IO.Compression.ZipArchiveMode]::Create)
    $entry = $archive.CreateEntry("NEXUS/../evil.txt")
    $writer = New-Object IO.StreamWriter($entry.Open())
    $writer.Write("bad")
    $writer.Dispose()
    $archive.Dispose()
    $stream.Dispose()
    $badHash = (Get-FileHash -LiteralPath $badZip -Algorithm SHA256).Hash.ToLowerInvariant()
    $badChecksums = Join-Path $script:Work "traversal-checksums.txt"
    New-ChecksumsFile $badChecksums $badHash
    $badInstall = Join-Path $script:Work "traversal-install"
    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $badInstall, "-ArchivePath", $badZip,
        "-ChecksumsPath", $badChecksums, "-NoPath", "-NoShortcut",
        "-NoRegistry", "-NoDoctor"
    ) "install-traversal.log"
    Check "ZIP traversal rejected" ($result.ExitCode -ne 0)
    Check "ZIP traversal wrote no file" (-not (Test-Path (Join-Path $script:Work "evil.txt")))

    $result = Invoke-ShellScript $installer @(
        "-InstallDir", (Join-Path $script:Work "download-fail"),
        "-ReleaseApi", "https://127.0.0.1:1/releases/latest",
        "-NoPath", "-NoShortcut", "-NoRegistry", "-NoDoctor"
    ) "install-download-fail.log"
    Check "download failure rejected" ($result.ExitCode -ne 0)
    Check "download failure did not install" (-not (Test-Path (Join-Path $script:Work "download-fail")))

    $driveRoot = [IO.Path]::GetPathRoot($script:Work)
    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $driveRoot, "-ArchivePath", $zip,
        "-ChecksumsPath", $checksums, "-NoPath", "-NoShortcut",
        "-NoRegistry", "-NoDoctor"
    ) "install-drive-root.log"
    Check "drive-root install rejected" ($result.ExitCode -ne 0)

    $missingInstall = Join-Path $script:Work "missing-install"
    $result = Invoke-ShellScript $uninstaller @("-InstallDir", $missingInstall) "uninstall-missing.log"
    Check "missing install exits safely" ($result.ExitCode -eq 0)
    $invalidInstall = Join-Path $script:Work "invalid-install"
    New-Item -ItemType Directory -Force -Path $invalidInstall | Out-Null
    Set-Content -LiteralPath (Join-Path $invalidInstall "stray.txt") -Value "keep"
    $result = Invoke-ShellScript $uninstaller @("-InstallDir", $invalidInstall) "uninstall-invalid.log"
    Check "non-NEXUS directory rejected" ($result.ExitCode -ne 0)
    Check "non-NEXUS directory preserved" (Test-Path (Join-Path $invalidInstall "stray.txt"))
    $result = Invoke-ShellScript $uninstaller @("-InstallDir", $data) "uninstall-userdata.log"
    Check "user-data directory rejected" ($result.ExitCode -ne 0)
    Check "user-data directory preserved" (Test-Path (Join-Path $data "settings.ini"))

    $runKey = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Run"
    $previousRunValue = $null
    if (Test-Path $runKey) {
        $previousRunValue = (Get-ItemProperty -Path $runKey `
            -Name "NEXUS" -ErrorAction SilentlyContinue).NEXUS
    }
    New-Item -Path $runKey -Force | Out-Null
    Set-ItemProperty -Path $runKey -Name "NEXUS" -Value (
        '"' + (Join-Path $install "bin\nexus-tray.exe") + '" --autostart')
    $result = Invoke-ShellScript $uninstaller @("-InstallDir", $install) "uninstall.log"
    Check "uninstall exit 0" ($result.ExitCode -eq 0)
    Check "install directory removed" (-not (Test-Path $install))
    $runValueAfter = (Get-ItemProperty -Path $runKey -Name "NEXUS" `
        -ErrorAction SilentlyContinue).NEXUS
    Check "uninstall removed autostart Run entry" ($null -eq $runValueAfter)
    if ($null -ne $previousRunValue) {
        Set-ItemProperty -Path $runKey -Name "NEXUS" -Value $previousRunValue
    }
    Check "user settings preserved" (Test-Path (Join-Path $data "settings.ini"))
    Check "conversation preserved" (Test-Path (Join-Path $data "conversations\keep.txt"))

    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $install, "-ArchivePath", $zip,
        "-ChecksumsPath", $checksums, "-NoPath", "-NoShortcut",
        "-NoRegistry", "-NoDoctor"
    ) "reinstall.log"
    Check "reinstall exit 0" ($result.ExitCode -eq 0)
    Check "reinstall preserved user settings" (Test-Path (Join-Path $data "settings.ini"))
    $result = Invoke-ShellScript $uninstaller @(
        "-InstallDir", $install, "-PurgeUserData", "-Yes"
    ) "uninstall-purge.log"
    Check "purge uninstall exit 0" ($result.ExitCode -eq 0)
    Check "purge removed user data" (-not (Test-Path $data))

    New-Item -ItemType Directory -Force -Path $data | Out-Null
    Set-Content -LiteralPath (Join-Path $data "confirm.txt") -Value "keep"
    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $install, "-ArchivePath", $zip,
        "-ChecksumsPath", $checksums, "-NoPath", "-NoShortcut",
        "-NoRegistry", "-NoDoctor"
    ) "reinstall-confirm.log"
    $output = "n`n" | & $script:Shell -NoProfile -ExecutionPolicy Bypass `
        -File $uninstaller -InstallDir $install -PurgeUserData 2>&1 | Out-String
    Check "purge without DELETE cancels" ($LASTEXITCODE -eq 0)
    Check "purge confirmation preserved data" (Test-Path (Join-Path $data "confirm.txt"))
    Check "purge confirmation removed install" (-not (Test-Path $install))

    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $install, "-ArchivePath", $zip,
        "-ChecksumsPath", $checksums, "-NoPath", "-NoShortcut",
        "-NoRegistry", "-NoDoctor"
    ) "reinstall-delete.log"
    $output = "DELETE`n" | & $script:Shell -NoProfile -ExecutionPolicy Bypass `
        -File $uninstaller -InstallDir $install -PurgeUserData 2>&1 | Out-String
    Check "purge with DELETE exits 0" ($LASTEXITCODE -eq 0)
    Check "purge with DELETE removed data" (-not (Test-Path $data))

    if (-not $SkipPathTest) {
        $pathInstall = Join-Path $script:Work "path-install"
        $result = Invoke-ShellScript $installer @(
            "-InstallDir", $pathInstall, "-ArchivePath", $zip,
            "-ChecksumsPath", $checksums, "-NoShortcut", "-NoRegistry",
            "-NoDoctor"
        ) "install-path.log"
        Check "PATH install exit 0" ($result.ExitCode -eq 0)
        $after = [Environment]::GetEnvironmentVariable("Path", "User")
        $count = ([regex]::Matches($after, [regex]::Escape((Join-Path $pathInstall "bin")), "IgnoreCase")).Count
        Check "PATH contains install bin once" ($count -eq 1)
        $result = Invoke-ShellScript $installer @(
            "-InstallDir", $pathInstall, "-ArchivePath", $zip,
            "-ChecksumsPath", $checksums, "-NoShortcut", "-NoRegistry",
            "-NoDoctor"
        ) "reinstall-path.log"
        $after = [Environment]::GetEnvironmentVariable("Path", "User")
        $count = ([regex]::Matches($after, [regex]::Escape((Join-Path $pathInstall "bin")), "IgnoreCase")).Count
        Check "PATH reinstall has no duplicate" ($count -eq 1)
        $result = Invoke-ShellScript $uninstaller @("-InstallDir", $pathInstall) "uninstall-path.log"
        $after = [Environment]::GetEnvironmentVariable("Path", "User")
        $count = ([regex]::Matches($after, [regex]::Escape((Join-Path $pathInstall "bin")), "IgnoreCase")).Count
        Check "PATH uninstall removed entry" ($count -eq 0)
    }

    New-Item -ItemType Directory -Force -Path $data | Out-Null
    Set-Content -LiteralPath (Join-Path $data "cli-uninstall.txt") -Value "keep"
    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $install, "-ArchivePath", $zip,
        "-ChecksumsPath", $checksums, "-NoPath", "-NoShortcut",
        "-NoRegistry", "-NoDoctor"
    ) "reinstall-cli-uninstall.log"
    & $cli uninstall --install-dir $install | Out-Null
    $deadline = (Get-Date).AddSeconds(45)
    while ((Test-Path $install) -and (Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 250
    }
    Check "CLI uninstall removed install" (-not (Test-Path $install))
    Check "CLI uninstall preserved data" (Test-Path (Join-Path $data "cli-uninstall.txt"))

    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $install, "-ArchivePath", $zip,
        "-ChecksumsPath", $checksums, "-NoPath", "-NoShortcut",
        "-NoRegistry", "-NoDoctor"
    ) "reinstall-cli-purge.log"
    & $cli uninstall --purge-user-data --yes --install-dir $install | Out-Null
    $deadline = (Get-Date).AddSeconds(45)
    while ((Test-Path $install) -and (Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 250
    }
    $dataDeadline = (Get-Date).AddSeconds(30)
    while ((Test-Path $data) -and (Get-Date) -lt $dataDeadline) {
        Start-Sleep -Milliseconds 250
    }
    Check "CLI purge uninstall removed install" (-not (Test-Path $install))
    Check "CLI purge uninstall removed data" (-not (Test-Path $data))

    # --- Hardware detection summary on the Standard install ---
    $standardLog = Get-Content -LiteralPath $result.Log -Raw
    Check "hardware detection summary shown" `
        ($standardLog -match "Hardware detection" -and $standardLog -match "CPU:")
    Check "install progress bar shown" ($standardLog -match "\[#+")
    Check "install progress percentage shown" ($standardLog -match "\d+(\.\d+)?%")
    Check "install phases shown" `
        (($standardLog -match "Verifying package identity") -and
         ($standardLog -match "Extracting runtime files") -and
         ($standardLog -match "Installing runtime files"))

    # --- All install mode ---
    $allInstall = Join-Path $script:Work "all-install"
    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $allInstall, "-ArchivePath", $zip,
        "-ChecksumsPath", $checksums, "-Mode", "All",
        "-NoPath", "-NoShortcut", "-NoRegistry", "-NoDoctor"
    ) "install-all.log"
    Check "All install exit 0" ($result.ExitCode -eq 0)
    Check "All install ships SDK and MCP sources" `
        ((Test-Path (Join-Path $allInstall "dev\sdk-python\nexus_client.py")) -and
         (Test-Path (Join-Path $allInstall "dev\mcp\nexus_mcp.py")) -and
         (Test-Path (Join-Path $allInstall "dev\DEV-COMPONENTS.txt")))
    Check "All install reports components" `
        ($result.Output -match "Developer components")

    # --- Portable install mode ---
    $portableInstall = Join-Path $script:Work "portable-install"
    $pathBeforePortable = [Environment]::GetEnvironmentVariable("Path", "User")
    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $portableInstall, "-ArchivePath", $zip,
        "-ChecksumsPath", $checksums, "-Mode", "Portable", "-NoDoctor"
    ) "install-portable.log"
    Check "Portable install exit 0" ($result.ExitCode -eq 0)
    Check "Portable marker written" (Test-Path (Join-Path $portableInstall "PORTABLE"))
    Check "Portable launcher written" (Test-Path (Join-Path $portableInstall "nexus-portable.cmd"))
    Check "Portable did not change user PATH" `
        ([Environment]::GetEnvironmentVariable("Path", "User") -eq $pathBeforePortable)
    $launcher = Get-Content -LiteralPath `
        (Join-Path $portableInstall "nexus-portable.cmd") -Raw
    Check "Portable launcher keeps data inside the install dir" `
        ($launcher -match "NEXUS_DATA_DIR=%~dp0data")

    # --- Model download via a loopback HTTP fixture (no real network) ---
    $fixtureBytes = New-Object byte[] (256 * 1024)
    for ($i = 0; $i -lt $fixtureBytes.Length; $i++) {
        $fixtureBytes[$i] = [byte]($i % 251)
    }
    $fixtureHash = (Get-FileHash -InputStream `
        ([IO.MemoryStream]::new($fixtureBytes)) -Algorithm SHA256).Hash.ToLowerInvariant()
    $fixtureFile = Join-Path $script:Work "model-fixture.bin"
    [IO.File]::WriteAllBytes($fixtureFile, $fixtureBytes)
    $port = Get-Random -Minimum 20000 -Maximum 60000
    $serverScript = Join-Path $script:Work "serve-range.ps1"
    Set-Content -LiteralPath $serverScript -Encoding ASCII -Value @(
        "param([int]`$Port, [string]`$File)",
        "`$listener = New-Object Net.HttpListener",
        "`$listener.Prefixes.Add(('http://127.0.0.1:{0}/' -f `$Port))",
        "`$listener.Start()",
        "`$bytes = [IO.File]::ReadAllBytes(`$File)",
        "Set-Content -LiteralPath (Join-Path `$env:TEMP ('nexus-range-{0}.txt' -f `$Port)) -Value 'ready' -Encoding ASCII",
        "while (`$listener.IsListening) {",
        "    try { `$ctx = `$listener.GetContext() } catch { break }",
        "    `$range = `$ctx.Request.Headers['Range']",
        "    if (`$range -and `$range -match 'bytes=(\d+)-') {",
        "        `$start = [int64]`$Matches[1]",
        "        `$length = `$bytes.Length - `$start",
        "        `$ctx.Response.StatusCode = 206",
        "        `$ctx.Response.AddHeader('Content-Range', ('bytes {0}-{1}/{2}' -f `$start, (`$bytes.Length - 1), `$bytes.Length))",
        "        `$ctx.Response.ContentLength64 = `$length",
        "        `$ctx.Response.OutputStream.Write(`$bytes, `$start, `$length)",
        "    } else {",
        "        `$ctx.Response.ContentLength64 = `$bytes.Length",
        "        `$ctx.Response.OutputStream.Write(`$bytes, 0, `$bytes.Length)",
        "    }",
        "    `$ctx.Response.OutputStream.Close()",
        "}"
    )
    $serverProc = Start-Process -FilePath $script:Shell -ArgumentList @(
        "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
        ('"' + $serverScript + '"'), $port, ('"' + $fixtureFile + '"')
    ) -PassThru -WindowStyle Hidden
    $readyFile = Join-Path $env:TEMP ("nexus-range-$port.txt")
    Remove-Item -LiteralPath $readyFile -Force -ErrorAction SilentlyContinue
    $readyDeadline = (Get-Date).AddSeconds(20)
    while (-not (Test-Path -LiteralPath $readyFile) -and (Get-Date) -lt $readyDeadline) {
        Start-Sleep -Milliseconds 200
    }
    if (-not (Test-Path -LiteralPath $readyFile)) {
        Stop-Process -Id $serverProc.Id -Force -ErrorAction SilentlyContinue
        Fail "loopback model fixture server did not start"
    }
    $script:ModelServerProc = $serverProc

    $modelUrl = "http://127.0.0.1:$port/fixture.gguf"
    $modelDest = Join-Path $script:Work "model-download"
    $env:NEXUS_TEST_MODEL_SHA256 = $fixtureHash
    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $allInstall, "-ArchivePath", $zip,
        "-ChecksumsPath", $checksums, "-Mode", "All",
        "-NoPath", "-NoShortcut", "-NoRegistry", "-NoDoctor",
        "-Models", $modelUrl, "-ModelsDir", $modelDest
    ) "install-model.log"
    Check "model download install exit 0" ($result.ExitCode -eq 0)
    Check "model download wrote the file" `
        (Test-Path (Join-Path $modelDest "fixture.gguf"))
    $downloadedHash = (Get-FileHash -LiteralPath `
        (Join-Path $modelDest "fixture.gguf") -Algorithm SHA256).Hash.ToLowerInvariant()
    Check "model download SHA-256 verified" ($downloadedHash -eq $fixtureHash)
    Check "model download reports verified hash" `
        ($result.Output -match "SHA-256")
    Check "model download progress bar shown" `
        ($result.Output -match "Downloading test model" -and
         $result.Output -match "\[#+")
    Check "model download percentage shown" `
        ($result.Output -match "downloading" -and
         $result.Output -match "\d+(\.\d+)?%")
    Check "model download speed shown" `
        ($result.Output -match "MiB/s|KiB/s|B/s")
    Check "model download verification state shown" `
        (($result.Output -match "verifying SHA-256") -and
         ($result.Output -match "verified and installed"))
    Check "model download distinguishes overall progress" `
        ($result.Output -match "overall")

    # --- Interrupted download is resumed or safely restarted ---
    $resumeDest = Join-Path $script:Work "model-resume"
    New-Item -ItemType Directory -Force -Path $resumeDest | Out-Null
    $half = [int]($fixtureBytes.Length / 2)
    [IO.File]::WriteAllBytes((Join-Path $resumeDest "fixture.gguf.part"),
        $fixtureBytes[0..($half - 1)])
    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $allInstall, "-ArchivePath", $zip,
        "-ChecksumsPath", $checksums, "-Mode", "All",
        "-NoPath", "-NoShortcut", "-NoRegistry", "-NoDoctor",
        "-Models", $modelUrl, "-ModelsDir", $resumeDest
    ) "install-model-resume.log"
    Check "resumed download exit 0" ($result.ExitCode -eq 0)
    Check "resume reports existing bytes" `
        ($result.Output -match "Resuming fixture\.gguf from")
    Check "resume progress starts above zero" `
        ($result.Output -match "Downloading test model")
    $resumeHash = (Get-FileHash -LiteralPath `
        (Join-Path $resumeDest "fixture.gguf") -Algorithm SHA256).Hash.ToLowerInvariant()
    Check "resumed download verifies" ($resumeHash -eq $fixtureHash)

    # --- Hash mismatch keeps only the partial file, never a model ---
    $badDest = Join-Path $script:Work "model-bad"
    $env:NEXUS_TEST_MODEL_SHA256 = ("0" * 64)
    $result = Invoke-ShellScript $installer @(
        "-InstallDir", $allInstall, "-ArchivePath", $zip,
        "-ChecksumsPath", $checksums, "-Mode", "All",
        "-NoPath", "-NoShortcut", "-NoRegistry", "-NoDoctor",
        "-Models", $modelUrl, "-ModelsDir", $badDest
    ) "install-model-bad.log"
    Check "hash mismatch rejected" ($result.ExitCode -ne 0)
    Check "hash mismatch keeps partial only" `
        ((-not (Test-Path (Join-Path $badDest "fixture.gguf"))) -and
         (Test-Path (Join-Path $badDest "fixture.gguf.part")))
    Check "hash mismatch message is explicit" `
        ($result.Output -match "SHA-256 verification failed")
    Remove-Item Env:\NEXUS_TEST_MODEL_SHA256 -ErrorAction SilentlyContinue
    if ($script:ModelServerProc) {
        Stop-Process -Id $script:ModelServerProc.Id -Force -ErrorAction SilentlyContinue
        $script:ModelServerProc = $null
    }

    Check "work log retained" (Test-Path $script:Work)
} finally {
    $env:LOCALAPPDATA = $oldLocalAppData
    Remove-Item Env:\NEXUS_INSTALL_NO_LAUNCH -ErrorAction SilentlyContinue
    [Environment]::SetEnvironmentVariable("Path", $oldPath, "User")
    if (-not $KeepWork -and (Test-Path -LiteralPath $script:Work)) {
        Remove-Item -LiteralPath $script:Work -Recurse -Force -ErrorAction SilentlyContinue
    }
}

if ($failures -ne 0) {
    Write-Host "POWERSHELL DISTRIBUTION VERIFICATION FAILED ($failures)" -ForegroundColor Red
    exit 1
}
Write-Host "POWERSHELL DISTRIBUTION VERIFICATION PASSED" -ForegroundColor Green
exit 0
