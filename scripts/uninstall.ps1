# NEXUS uninstall script.
# Stops the tray resident (and its server), removes the logon autostart
# Run entry, shortcuts, PATH entry and uninstall registry entry, then
# deletes the install directory. User data under %LOCALAPPDATA%\NEXUS
# is preserved unless -PurgeUserData is explicitly supplied.
[CmdletBinding()]
param(
    [string]$InstallDir = "",
    [int]$WaitForPid = 0,
    [switch]$PurgeUserData,
    [switch]$Yes
)

$ErrorActionPreference = "Stop"

function Write-Step([string]$Text) {
    Write-Host ""
    Write-Host "==> $Text" -ForegroundColor Cyan
}

function Normalize-PathEntry([string]$Value) {
    if ($null -eq $Value) { return "" }
    return $Value.Trim().TrimEnd("\")
}

function Remove-UserPath([string]$Root) {
    $current = [Environment]::GetEnvironmentVariable("Path", "User")
    if (-not $current) { return }
    $bin = Normalize-PathEntry (Join-Path $Root "bin")
    $rootNormalized = Normalize-PathEntry $Root
    $kept = New-Object System.Collections.Generic.List[string]
    foreach ($part in ($current -split ";")) {
        $normalized = Normalize-PathEntry $part
        if (-not $normalized) { continue }
        $key = $normalized.ToLowerInvariant()
        if ($key -eq $bin.ToLowerInvariant() -or
            $key -eq $rootNormalized.ToLowerInvariant()) {
            continue
        }
        $kept.Add($part)
    }
    [Environment]::SetEnvironmentVariable("Path", ($kept -join ";"), "User")
    $env:Path = ($env:Path -split ";" | Where-Object {
        $value = Normalize-PathEntry $_
        $value -and $value.ToLowerInvariant() -ne $bin.ToLowerInvariant()
    }) -join ";"
}

function Remove-Shortcuts {
    $directories = @(
        (Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\NEXUS"),
        [Environment]::GetFolderPath("Desktop"),
        (Join-Path $env:PUBLIC "Desktop")
    )
    foreach ($directory in $directories) {
        if (-not $directory -or -not (Test-Path $directory)) { continue }
        Get-ChildItem -LiteralPath $directory -File -Filter "NEXUS *.lnk" `
            -ErrorAction SilentlyContinue | ForEach-Object {
                Remove-Item -LiteralPath $_.FullName -Force `
                    -ErrorAction SilentlyContinue
            }
        # "NEXUS.lnk" has no space, so the "NEXUS *.lnk" wildcard misses it.
        Remove-Item -LiteralPath (Join-Path $directory "NEXUS.lnk") `
            -Force -ErrorAction SilentlyContinue
        Remove-Item -LiteralPath (Join-Path $directory "Uninstall NEXUS.lnk") `
            -Force -ErrorAction SilentlyContinue
    }
    $programs = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\NEXUS"
    if (Test-Path $programs) {
        Remove-Item -LiteralPath $programs -Recurse -Force -ErrorAction SilentlyContinue
    }
}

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
                    throw ("Could not stop $name (PID $($_.Id)). " +
                        "Exit NEXUS from the system tray and retry.")
                }
            }
    }
}

function Remove-AutoStartEntry([string]$Root) {
    $key = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Run"
    $value = (Get-ItemProperty -Path $key -Name "NEXUS" `
        -ErrorAction SilentlyContinue).NEXUS
    if (-not $value) { return }
    # Only remove the entry when it points at this installation; an
    # entry for a different NEXUS install is left alone.
    $tray = Join-Path $Root "bin\nexus-tray.exe"
    if ($value -like "*$tray*") {
        Remove-ItemProperty -Path $key -Name "NEXUS" `
            -ErrorAction SilentlyContinue
    }
}

function Wait-ForParent([int]$ProcessId) {
    if ($ProcessId -le 0) { return }
    $deadline = (Get-Date).AddSeconds(30)
    while ((Get-Date) -lt $deadline) {
        if ($null -eq (Get-Process -Id $ProcessId -ErrorAction SilentlyContinue)) {
            return
        }
        Start-Sleep -Milliseconds 250
    }
    throw "NEXUS process $ProcessId did not exit within 30 seconds. Retry after closing it."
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
    if ($InstallDir -eq [IO.Path]::GetPathRoot($InstallDir)) {
        throw "Refusing to uninstall a drive root: $InstallDir"
    }
    $userData = [IO.Path]::GetFullPath((Join-Path $env:LOCALAPPDATA "NEXUS"))
    if ($InstallDir -eq $userData -or
        $InstallDir.StartsWith($userData + [IO.Path]::DirectorySeparatorChar,
                               [StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to uninstall the user-data directory: $userData"
    }
    if (-not (Test-Path -LiteralPath $InstallDir)) {
        Write-Host "NEXUS is not installed at $InstallDir. Nothing was removed."
        exit 0
    }
    $markers = @(
        (Join-Path $InstallDir "bin\nexus.exe"),
        (Join-Path $InstallDir "bin\nexus-tray.exe"),
        (Join-Path $InstallDir "nexus.exe"),
        (Join-Path $InstallDir "VERSION")
    )
    $isNexus = $false
    foreach ($marker in $markers) {
        if (Test-Path -LiteralPath $marker) { $isNexus = $true; break }
    }
    if (-not $isNexus) {
        throw "Refusing to remove a directory that does not look like a NEXUS installation: $InstallDir"
    }

    Write-Step "Removing NEXUS from $InstallDir"
    Stop-NexusResident $InstallDir
    Remove-AutoStartEntry $InstallDir
    Remove-UserPath $InstallDir
    Remove-Shortcuts
    Remove-Item -LiteralPath "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS" `
        -Recurse -Force -ErrorAction SilentlyContinue

    if (Test-Path -LiteralPath $InstallDir) {
        $removed = $false
        for ($attempt = 0; $attempt -lt 10; $attempt++) {
            try {
                Remove-Item -LiteralPath $InstallDir -Recurse -Force -ErrorAction Stop
                $removed = $true
                break
            } catch {
                Start-Sleep -Milliseconds 500
            }
        }
        if (-not $removed -and (Test-Path -LiteralPath $InstallDir)) {
            throw "Could not remove $InstallDir. Close running NEXUS processes and retry."
        }
    }

    $userData = Join-Path $env:LOCALAPPDATA "NEXUS"
    if ($PurgeUserData) {
        if (-not $Yes) {
            Write-Host "User data at $userData contains models, conversations and settings."
            $answer = Read-Host "Type DELETE to remove it, or press Enter to keep it"
            if ($answer -ne "DELETE") {
                Write-Host "User data preserved: $userData"
                $PurgeUserData = $false
            }
        }
        if ($PurgeUserData -and (Test-Path -LiteralPath $userData)) {
            Write-Step "Removing user data"
            Remove-Item -LiteralPath $userData -Recurse -Force
        }
    }
    if (-not $PurgeUserData -or (Test-Path -LiteralPath $userData)) {
        if (Test-Path -LiteralPath $userData) {
            Write-Host "User data preserved: $userData"
        }
    }

    $remaining = @()
    if (Test-Path -LiteralPath $InstallDir) {
        $remaining += "install directory"
    }
    $currentPath = [Environment]::GetEnvironmentVariable("Path", "User")
    if ($currentPath) {
        $bin = Normalize-PathEntry (Join-Path $InstallDir "bin")
        $rootEntry = Normalize-PathEntry $InstallDir
        foreach ($part in ($currentPath -split ";")) {
            $normalized = Normalize-PathEntry $part
            if ($normalized -and
                ($normalized.ToLowerInvariant() -eq $bin.ToLowerInvariant() -or
                 $normalized.ToLowerInvariant() -eq $rootEntry.ToLowerInvariant())) {
                $remaining += "user PATH entry"
                break
            }
        }
    }
    if (Test-Path "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS") {
        $remaining += "uninstall registry entry"
    }
    $runValue = (Get-ItemProperty `
        -Path "HKCU:\Software\Microsoft\Windows\CurrentVersion\Run" `
        -Name "NEXUS" -ErrorAction SilentlyContinue).NEXUS
    if ($runValue -and $runValue -like `
            "*$(Join-Path $InstallDir 'bin\nexus-tray.exe')*") {
        $remaining += "autostart Run entry"
    }
    $start = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\NEXUS"
    foreach ($path in @(
        (Join-Path $start "NEXUS.lnk"),
        (Join-Path $start "NEXUS CLI.lnk"),
        (Join-Path ([Environment]::GetFolderPath("Desktop")) "NEXUS.lnk"),
        (Join-Path ([Environment]::GetFolderPath("Desktop")) "NEXUS CLI.lnk"))) {
        if (Test-Path -LiteralPath $path) {
            $remaining += "shortcut: $path"
        }
    }
    if ($remaining.Count -gt 0) {
        throw ("Uninstall incomplete; remaining: " + ($remaining -join ", ") +
               ". Retry after closing NEXUS processes.")
    }

    Write-Host ""
    Write-Host "NEXUS was uninstalled." -ForegroundColor Green
    exit 0
} catch {
    Write-Host ""
    Write-Host "NEXUS UNINSTALL FAILED" -ForegroundColor Red
    Write-Host $_.Exception.Message -ForegroundColor Red
    exit 1
}
