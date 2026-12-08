# NEXUS Local Test Install

This kit installs from the local `NEXUS-windows-x64.zip`. It does not depend on
the public GitHub Release or the public install URL.

## Install

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\install.ps1 `
  -ArchivePath .\NEXUS-windows-x64.zip `
  -ChecksumsPath .\checksums.txt
```

The default install location is `%LOCALAPPDATA%\Programs\NEXUS`. No
administrator rights are required.

Open a new PowerShell window after installation.

## Run

```powershell
nexus
nexus tui
nexus status
nexus doctor
```

## Update check

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\update.ps1 `
  -InstallDir "$env:LOCALAPPDATA\Programs\NEXUS" `
  -ArchivePath .\NEXUS-windows-x64.zip `
  -ChecksumsPath .\checksums.txt
```

## Uninstall

```powershell
nexus uninstall
```

User data under `%LOCALAPPDATA%\NEXUS` is preserved by default. Do not use
`--purge-user-data` on a profile containing real data.

See `FRIEND_TEST_GUIDE.md` for the full acceptance procedure.
