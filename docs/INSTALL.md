# Installing NEXUS

## PowerShell (recommended, Windows 11 x64)

NEXUS is distributed as a portable ZIP with a PowerShell installer. The public
install command is:

```powershell
irm https://blayce.f5.si/install.ps1 | iex
```

The URL is served by GitHub Pages. Installation becomes usable only after an
approved GitHub Release publishes `NEXUS-windows-x64.zip` and `checksums.txt`.
Until then the script exits with a clear "no public release" message; it does
not pretend to install.

The installer:

- checks Windows 11 x64 and PowerShell 5.1 or newer;
- does not require administrator rights;
- downloads only over HTTPS;
- verifies SHA-256 against `checksums.txt`;
- rejects absolute and `..` paths inside the ZIP;
- stages the package in a temporary directory;
- backs up an existing installation and restores it on failure;
- installs to `%LOCALAPPDATA%\Programs\NEXUS`;
- adds only `%LOCALAPPDATA%\Programs\NEXUS\bin` to the user PATH;
- removes legacy `NEXUSHub.exe` files and GUI shortcuts;
- runs `nexus doctor` after installation.

After installation:

```powershell
nexus
nexus tui
nexus status
nexus doctor
```

Models, conversations, settings, and caches live under
`%LOCALAPPDATA%\NEXUS` and are not removed by install, update, or uninstall
unless `--purge-user-data` is explicitly supplied.

## Package contents

```text
NEXUS/
├── bin/
│   ├── nexus.exe
│   ├── nexus-server.exe
│   ├── libstdc++-6.dll
│   ├── libgcc_s_seh-1.dll
│   └── libwinpthread-1.dll
├── docs/
├── LICENSE
├── LICENSES.md
├── README.md
├── VERSION
├── install.ps1
├── update.ps1
├── uninstall.ps1
└── verify-offline.ps1
```

DLLs sit next to the executables so extracting the ZIP is enough for portable
use. `vulkan-1.dll` comes from the installed GPU driver and is not bundled.
Models are never bundled.

Portable use:

```powershell
Expand-Archive .\NEXUS-windows-x64.zip -DestinationPath C:\NEXUS-portable
C:\NEXUS-portable\NEXUS\bin\nexus.exe version
C:\NEXUS-portable\NEXUS\bin\nexus.exe doctor
```

## Update

```powershell
nexus update
```

`nexus update` starts `update.ps1` in a new PowerShell window, waits for the
running CLI to exit, compares the installed `VERSION` with the latest release,
and calls the same verified install path. The same version is reported as up to
date. A failed update restores the previous installation.

Manual update:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File "$env:LOCALAPPDATA\Programs\NEXUS\update.ps1"
```

## Uninstall

```powershell
nexus uninstall
```

Options:

```text
nexus uninstall --help
nexus uninstall --purge-user-data
nexus uninstall --purge-user-data --yes
nexus uninstall --install-dir "D:\Custom\NEXUS"
```

`--purge-user-data` asks for a `DELETE` confirmation unless `--yes` is also
given. `--install-dir` targets a non-default installation directory. The CLI
starts the uninstaller in a new PowerShell window and passes its process ID so
the installer can wait for the CLI to exit before deleting locked files.

The uninstaller removes the application, its user PATH entry, its shortcuts, and
the uninstall registry entry. It preserves `%LOCALAPPDATA%\NEXUS` by default.
It refuses to delete a drive root, the user-data directory, or a directory that
does not contain NEXUS markers.

To remove user data explicitly:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File "$env:LOCALAPPDATA\Programs\NEXUS\uninstall.ps1" -PurgeUserData
```

`-PurgeUserData` asks for confirmation unless `-Yes` is also supplied.

## Offline verification

The package includes `verify-offline.ps1`:

```powershell
powershell -ExecutionPolicy Bypass -File "$env:LOCALAPPDATA\Programs\NEXUS\verify-offline.ps1"
```

It checks installed files, DLLs, CLI status/doctor, TUI help, runtime info,
runtime selftest, and the API server version. It needs no network or model file.
CPU-only operation is valid.

## Build the portable package

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DNEXUS_ENABLE_VULKAN=ON -DNEXUS_BUILD_HUB=OFF `
  -DNEXUS_BUILD_SERVER=ON -DNEXUS_BUILD_CLI=ON
cmake --build build -j
powershell -ExecutionPolicy Bypass -File scripts\package-release.ps1 -BuildDirectory build
```

Output:

```text
dist\NEXUS-windows-x64.zip
dist\checksums.txt
```

The packaging script rejects `NEXUSHub.exe`, verifies the ZIP layout, and runs a
portable extract test (`version`, `status`, `doctor`, TUI help, runtime
selftest).

## Verify install/update/uninstall locally

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-powershell-distribution.ps1
pwsh -NoProfile -ExecutionPolicy Bypass -File scripts\verify-powershell-distribution.ps1
```

The verifier covers fresh install, same-version update, new-version update,
SHA-256 mismatch, corrupt ZIP, traversal ZIP, download failure, rollback,
uninstall, reinstall, purge, PATH deduplication/removal, and user-data
preservation.

## Friend acceptance kit

`release-test/` contains `FRIEND_TEST_GUIDE.md`, `REPORT_TEMPLATE.md`,
`INSTALL.md`, and `RELEASE_NOTES.md`. Build a self-contained kit with:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build-friend-kit.ps1 -BuildDirectory build
```

The kit contains the portable ZIP, checksums, local install/update/uninstall
scripts, and the documents above. It does not require the public release URL.

## Legacy NSIS installer

The old NSIS installer is no longer the recommended or release-packaged path.
It is retained only for historical compatibility testing. It must not be used
to publish a new GUI-based build; the Hub is legacy and is not included in the
PowerShell package.

## Requirements

- Windows 11 x64
- PowerShell 5.1 or PowerShell 7
- CPU with SSE2; AVX2/FMA strongly recommended
- Vulkan 1.4 optional for GPU inference
- No Vulkan SDK, CUDA, Python, or administrator rights required to run NEXUS
- MinGW runtime DLLs are included in the ZIP
