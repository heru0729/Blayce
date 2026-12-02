# Installing NEXUS

## Installer

Build the installer from the repository:

```powershell
$env:PATH = "D:\NEXUS\tools;C:\msys64\mingw64\bin;$env:PATH"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
powershell -ExecutionPolicy Bypass -File scripts\build-installer.ps1
```

Output:

```text
dist\NEXUS-1.0.0-rc.6-Setup.exe
```

Automated install/offline/uninstall check:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-installer.ps1 `
  -Setup release\rc6\NEXUS-1.0.0-rc.6-Setup.exe `
  -ModelPath C:\models\tinyllama.gguf
```

The installer is per-user and does not require administrator rights:

- installs to `%LOCALAPPDATA%\Programs\NEXUS`
- installs NEXUS Hub, the `nexus` CLI, Runtime DLLs and documentation
- creates Start Menu shortcuts
- optionally creates a Desktop shortcut
- registers an uninstaller in Windows Settings / Apps
- launches NEXUS Hub after installation (interactive mode)

The installer is built with NSIS. NSIS is a build-time tool and is not
distributed with NEXUS.

## First run

NEXUS does not bundle model files. On first launch Hub shows a short setup
message and opens Settings:

1. Choose a models directory.
2. Import a GGUF file or paste a direct download URL.
3. Select a model in Chat and click Load.
4. Keep backend `Auto` to use the GPU when the model fits, otherwise CPU.

Settings are stored at `%LOCALAPPDATA%\NEXUS\settings.ini`. Models and
conversations are stored under `%LOCALAPPDATA%\NEXUS` by default.

## Offline verification

The installed package includes `verify-offline.ps1`:

```powershell
powershell -ExecutionPolicy Bypass -File "$env:LOCALAPPDATA\Programs\NEXUS\verify-offline.ps1"
```

It checks the installed files and runs CLI self-tests. It does not require a
network connection or a model file. GPU availability is reported but is not
required; CPU-only operation is valid.

Manual checks:

```powershell
& "$env:LOCALAPPDATA\Programs\NEXUS\nexus.exe" --version
& "$env:LOCALAPPDATA\Programs\NEXUS\nexus.exe" runtime selftest
& "$env:LOCALAPPDATA\Programs\NEXUS\nexus.exe" gpu info
```

## Uninstall

Use Windows Settings / Apps, or run:

```powershell
& "$env:LOCALAPPDATA\Programs\NEXUS\Uninstall.exe"
```

Silent uninstall:

```powershell
& "$env:LOCALAPPDATA\Programs\NEXUS\Uninstall.exe" /S
```

The uninstaller removes application files, shortcuts and registry entries.
Models, conversations, benchmark history and settings in
`%LOCALAPPDATA%\NEXUS` are preserved by default. Delete that directory manually
if you also want to remove user data.

## Portable / test data directory

Hub reads `NEXUS_HUB_DATA_DIR` when set:

```powershell
$env:NEXUS_HUB_DATA_DIR = "D:\NEXUS-portable-data"
& "$env:LOCALAPPDATA\Programs\NEXUS\NEXUSHub.exe"
```

Settings, conversations and benchmark history then live under that directory.
Models still come from the configured models directory.

## Silent install for testing

```powershell
& .\dist\NEXUS-1.0.0-rc.6-Setup.exe /S /D=C:\Temp\NEXUS-test
```

`/D=` must be the last argument. The silent installer still creates Start Menu
shortcuts and registry entries for the current user.

## Requirements

- Windows 11 x64 (Windows 10 untested)
- CPU with SSE2; AVX2/FMA strongly recommended
- Vulkan optional: a Vulkan 1.0-capable driver enables GPU inference
- No Vulkan SDK, CUDA, Python or external runtime is required to run NEXUS
- MinGW runtime DLLs are included in the installer
