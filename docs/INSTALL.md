# Installing NEXUS

## PowerShell (recommended, Windows 11 x64)

NEXUS is distributed as a portable ZIP with a PowerShell installer. The public
install command is:

```powershell
irm https://blayce.f5.si/install.ps1 | iex
```

The URL is served by GitHub Pages. The installer accepts only an approved
approved release package. It rejects unsupported archives, including
`v1.0.0` ZIP with SHA-256
`24fdc1b02e067f121d57193df9c35174d9e0de7a0b9a299b0f6eadccaf05681a`.
Until an approved package is published, installation stops with an explicit
"NEXUS installation is suspended" message and changes no files.

The installer:

- checks Windows 11 x64 and PowerShell 5.1 or newer;
- does not require administrator rights;
- downloads only over HTTPS;
- requires `checksums.txt` to declare the approved unified-CLI distribution;
- verifies SHA-256 against `checksums.txt`;
- rejects known unsupported packages by SHA-256;
- requires a `DISTRIBUTION` manifest and checks the CLI has `/copy`;
- rejects absolute and `..` paths inside the ZIP;
- stages the package in a temporary directory;
- backs up an existing installation and restores it on failure;
- installs to `%LOCALAPPDATA%\Programs\NEXUS`;
- adds only `%LOCALAPPDATA%\Programs\NEXUS\bin` to the user PATH;
- runs `nexus doctor` after installation.

### Install modes

| Mode | What it installs |
|---|---|
| `Standard` (default) | Runtime + CLI + server + docs. Models are optional and selected in the same step. |
| `All` | Standard plus the bundled developer components: Python/TypeScript/C++ SDK sources and the MCP server/client/agent (`dev\`). Backends are already inside the single binary; All does not install a second copy. |
| `Portable` | The same application files into a directory of your choice with no PATH, shortcut, or registry changes. A `nexus-portable.cmd` launcher keeps data and models inside the install directory. |

```powershell
# All components, no models
powershell -NoProfile -ExecutionPolicy Bypass -File .\install.ps1 -Mode All -Models none

# Portable, data stays inside D:\NEXUS-portable
powershell -NoProfile -ExecutionPolicy Bypass -File .\install.ps1 -Mode Portable `
  -InstallDir D:\NEXUS-portable
```

### Model selection during install

The installer lists the verified catalog (name, developer, parameters,
quantization, download size, license, CPU/Vulkan support, and a RAM-fit
estimate) and lets you pick several models, download none, or (only with
explicit confirmation) download all of them, showing the total size first:

```powershell
# one model
powershell -NoProfile -ExecutionPolicy Bypass -File .\install.ps1 `
  -Models qwen2.5-1.5b-instruct-q4km
# several models into a custom directory
powershell -NoProfile -ExecutionPolicy Bypass -File .\install.ps1 `
  -Models "qwen2.5-0.5b-instruct-q4km,tinyllama-1.1b-chat-v1.0-q4km" `
  -ModelsDir D:\Models
# none
powershell -NoProfile -ExecutionPolicy Bypass -File .\install.ps1 -Models none
```

Downloaded files come from the official Hugging Face repositories, are checked
against the exact byte size and SHA-256 recorded from the repository listings,
and are only moved into the models directory after verification. A failed
download keeps its `.part` file so a retry resumes (HTTP 206) or restarts
cleanly; an incomplete or mismatching file is never registered as a model.
Existing files are never overwritten: a matching file is skipped, a
mismatching one aborts the install with a clear message.

### Progress display

The installer prints a live progress bar with real byte counts:

- overall progress across extraction and model downloads
  (`Installing NEXUS ... [#---] 60.2% 4.77 MiB / 7.93 MiB`);
- the current phase (`Verifying package identity`, `Extracting runtime files`,
  `Installing runtime files`, `downloading`, `verifying SHA-256`);
- per-model download progress for every selected model, including the model
  name, downloaded/total bytes, transfer speed, and ETA, plus an `overall N%`
  suffix so multiple models stay distinguishable;
- explicit `error` states for network failures, size mismatches, and SHA-256
  failures, with the `.part` file retained for a safe retry;
- `verified and installed` only after the hash matched, so download completion
  and verification completion are separate states.

Percentages come from actual bytes: ZIP entry sizes for extraction, the
download offset plus `Content-Length` for transfers, and the verified catalog
size where the server does not report a length. If no size can be determined
the bar switches to an indeterminate `[----------...----------]` state instead
of inventing a percentage. Non-interactive logs print milestone lines instead
of carriage-return updates, so the download is never blocked by the display.

### Hardware detection

Before installing, the installer reports the CPU model and cores, RAM, GPUs
and reported VRAM, free disk space, and a Vulkan availability probe from the
packaged binary. The package ships CPU and Vulkan in one binary: Vulkan runs
only where the driver reports support, and CPU inference works everywhere.
Models that do not fit the detected RAM+VRAM are flagged with a memory warning
in the selection list.

After a successful install, start NEXUS by double-clicking the Start Menu
shortcut **NEXUS** (it runs `nexus.exe server --open`: the server starts,
reopening the last used model when one is remembered, and the Web GUI
opens in the default browser). No model argument is needed; if no model
was installed yet, the GUI opens unloaded and guides you to the model
catalog (Qwen2.5-7B-Instruct is marked recommended) or the installed
list instead of pretending inference is ready. The same works from a
terminal:

```powershell
nexus server --open
nexus status
nexus doctor
```

Upgrading replaces the legacy "NEXUS CLI" shortcut with "NEXUS";
uninstall removes both names. Shortcut creation and the browser
auto-open still need real-machine verification.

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
├── DISTRIBUTION
├── install.ps1
├── update.ps1
├── uninstall.ps1
├── verify-offline.ps1
└── dev/                    # SDK + MCP sources (All install mode)
    ├── sdk-python
    ├── sdk-typescript
    ├── sdk-cpp
    ├── mcp
    └── DEV-COMPONENTS.txt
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

It checks installed files, DLLs, CLI status/doctor, CLI help, runtime info,
runtime selftest, and the API server version. It needs no network or model file.
CPU-only operation is valid.

## Build the portable package

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DNEXUS_ENABLE_VULKAN=ON `
  -DNEXUS_BUILD_SERVER=ON -DNEXUS_BUILD_CLI=ON
cmake --build build -j
powershell -ExecutionPolicy Bypass -File scripts\package-release.ps1 -BuildDirectory build
```

Output:

```text
dist\NEXUS-windows-x64.zip
dist\checksums.txt
```

The packaging script rejects GUI binaries, verifies the ZIP layout, and runs a
portable extract test (`version`, `status`, `doctor`, CLI help, runtime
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

## Requirements

- Windows 11 x64
- PowerShell 5.1 or PowerShell 7
- CPU with SSE2; AVX2/FMA strongly recommended
- Vulkan 1.4 optional for GPU inference
- No Vulkan SDK, CUDA, Python, or administrator rights required to run NEXUS
- MinGW runtime DLLs are included in the ZIP
