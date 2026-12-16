# Installing NEXUS

## Installer (recommended, Windows 11 x64)

Download **`NEXUS-Setup.exe`** from the GitHub Release and run it.
Verify it against `checksums.txt` from the same release if you want to
check the download (the file lists SHA-256 for both `NEXUS-Setup.exe`
and `NEXUS-windows-x64.zip`).

> **SmartScreen warning:** `NEXUS-Setup.exe` is not code-signed, so
> Windows SmartScreen may show 「WindowsによってPCが保護されました」
> ("Windows protected your PC"). This is expected for an unsigned
> installer. Click **「詳細情報」(More info)**, then **「実行」(Run
> anyway)** to continue. Only do this for a file you downloaded from
> the official NEXUS release and, ideally, whose SHA-256 matches
> `checksums.txt`.

The installer:

- does not require administrator rights; it installs per-user to
  `%LOCALAPPDATA%\Programs\NEXUS`;
- creates a Start Menu shortcut **NEXUS** that launches
  `bin\nexus-tray.exe` — the tray resident, which starts the local
  server and opens the Web GUI in your browser;
- offers **「Windowsログイン時に自動起動」** (start automatically at
  Windows logon, on by default): it writes the `HKCU\...\Run` value
  `NEXUS` = `"<install>\bin\nexus-tray.exe" --autostart`. Unchecking
  it on upgrade removes a previously written entry;
- optionally creates a Desktop shortcut (off by default);
- launches the tray resident when setup finishes (the Web GUI opens on
  first launch; silent installs skip this);
- on upgrade, stops the running tray resident and server before
  overwriting files;
- when NEXUS is already installed, first offers **更新 / 修復 / 変更 /
  アンインストール** (update / repair / modify / uninstall): update is
  shown only when the installed version is older than the installer
  (it is the default choice and performs a normal upgrade), repair
  reinstalls the files and restarts the tray, modify only changes the
  autostart and Desktop-shortcut settings without touching files or
  stopping the resident app, and uninstall hands off to the existing
  uninstaller. When the installed version is newer than the installer,
  repair is labelled as a downgrade and asks for confirmation. Silent
  installs skip this choice and install as before;
- on uninstall, stops the tray resident and server, removes the
  autostart Run entry and the shortcuts, and deletes the install
  directory;
- **never deletes user data**: models, conversations, and settings
  under `%LOCALAPPDATA%\NEXUS` (a different directory from the install
  directory) are preserved across install, upgrade, and uninstall.

Silent install example:

```powershell
.\NEXUS-Setup.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
```

In-app update: when the Web GUI shows a new-version banner, **今すぐ更新**
(Update now) updates in place without visiting a download page. The
server downloads `NEXUS-Setup.exe` from the official GitHub release,
verifies its SHA-256 against the release `checksums.txt`, and launches
it with `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /NEXUSUPDATE=1`.
The `/NEXUSUPDATE=1` marker makes the installer refuse to downgrade,
preserve the autostart and Desktop-shortcut settings (instead of
applying task defaults), and relaunch the tray — which opens the GUI —
when the update finishes, even though silent installs normally skip
the post-install launch. The banner also links to the changelog at
https://blayce.f5.si/ja/changelog/ （更新内容を見る）.

## PowerShell installer (alternative, Windows 11 x64)

NEXUS is also distributed as a portable ZIP with a PowerShell installer.
The public install command is:

```powershell
irm https://blayce.f5.si/install.ps1 | iex
```

The URL is served by GitHub Pages. The installer accepts only an approved
approved release package. It rejects unsupported archives, including
the known unsupported legacy ZIP with SHA-256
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
- requires a `DISTRIBUTION` manifest and a GUI-first package
  (including `bin\nexus-tray.exe` and `bin\gui\`);
- rejects absolute and `..` paths inside the ZIP;
- stages the package in a temporary directory;
- backs up an existing installation and restores it on failure;
- installs to `%LOCALAPPDATA%\Programs\NEXUS`;
- adds only `%LOCALAPPDATA%\Programs\NEXUS\bin` to the user PATH;
- creates the Start Menu shortcut **NEXUS** pointing at
  `bin\nexus-tray.exe` (tray resident + Web GUI);
- enables logon autostart by default (the same HKCU Run entry as the
  installer): pass `-NoAutoStart` to skip it, or `-AutoStart` to force
  it on. On upgrade the previous choice is preserved. `-NoRegistry`
  and Portable mode write no autostart entry;
- stops a running tray resident/server from the same installation
  before replacing files on upgrade;
- runs `nexus doctor` after installation and launches the tray
  resident (unless `-NoLaunch` is given).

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

After a successful install, NEXUS lives in the system tray: the tray
resident (`nexus-tray.exe`) keeps the local server running and opens
the Web GUI in the default browser. Start it by double-clicking the
Start Menu shortcut **NEXUS**, or just log on to Windows when autostart
is enabled. No model argument is needed; the last used model is
reopened when one is remembered, and if no model was installed yet the
GUI opens unloaded and guides you to the model catalog
(Qwen2.5-7B-Instruct is marked recommended) or the installed list
instead of pretending inference is ready. Exit NEXUS from the tray
icon's menu. The server can also be started directly from a terminal:

```powershell
nexus server --open
nexus status
nexus doctor
```

Upgrading replaces the legacy "NEXUS CLI" shortcut with "NEXUS";
uninstall removes both names, stops the tray resident, and removes the
autostart Run entry.

Models, conversations, settings, and caches live under
`%LOCALAPPDATA%\NEXUS` and are not removed by install, update, or uninstall
unless `--purge-user-data` is explicitly supplied.

## Package contents

```text
NEXUS/
├── bin/
│   ├── nexus.exe
│   ├── nexus-server.exe
│   ├── nexus-tray.exe
│   ├── gui/                 # Web GUI static files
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

The uninstaller stops the tray resident and server, removes the
autostart Run entry, the application, its user PATH entry, its
shortcuts, and the uninstall registry entry. Uninstalling from Windows
Settings (the `NEXUS-Setup.exe` uninstaller) does the same. Both
preserve `%LOCALAPPDATA%\NEXUS` by default.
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

It checks installed files (including `nexus-tray.exe` presence; the
tray is never executed by the verifier), DLLs, CLI status/doctor, CLI
help, runtime info, runtime selftest, and the API server version. It
needs no network or model file. CPU-only operation is valid.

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
dist\package\NEXUS\        # staged package tree
```

The packaging script requires `nexus.exe`, `nexus-server.exe`, and
`nexus-tray.exe` (and no other executables), verifies the ZIP layout,
and runs a portable extract test (`version`, `status`, `doctor`, CLI
help, runtime selftest; the tray resident is checked for presence
only, never executed).

## Build the installer

With the package staged as above, build `NEXUS-Setup.exe` with Inno
Setup 6 (`installer\NEXUS.iss`):

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build-installer.ps1
```

This writes `dist\NEXUS-Setup.exe` and appends its SHA-256 to
`dist\checksums.txt`. If `ISCC.exe` is not installed, the script
downloads the pinned official Inno Setup 6.7.4 from jrsoftware.org,
verifies its Authenticode signature, and installs it silently.
`scripts\prepare-release-assets.ps1` then collects the four release
assets (`NEXUS-windows-x64.zip`, `NEXUS-Setup.exe`, `checksums.txt`,
`RELEASE_NOTES.md`) into `dist\general-release\` and verifies both
hashes. CI (`.github/workflows/release-package.yml`) runs the same
steps on `windows-latest`.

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
