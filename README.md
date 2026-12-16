# NEXUS

NEXUS is a local AI runtime and tooling platform built around an independent C++20 inference engine. Its primary interface is a Web GUI served by the local API server, with a developer/administrator CLI, SDKs, and MCP integration.

- **Local-first:** models and conversations run on the user's own computer.
- **Independent runtime:** NEXUS does not embed or wrap Ollama or llama.cpp.
- **Backends:** CPU and Vulkan.
- **Primary interface:** Web GUI in the browser, served by `nexus-server`; the `nexus` CLI keeps developer/administrator commands.

## Release status

**NEXUS 1.1.0 is published on GitHub Releases.** The recommended way to
install is **`NEXUS-Setup.exe`** from the release: a per-user installer
(no administrator rights) that installs to
`%LOCALAPPDATA%\Programs\NEXUS`, adds a Start Menu shortcut, and can
start NEXUS automatically at Windows logon. NEXUS then lives in the
system tray (`nexus-tray.exe`), which keeps the local server running
and opens the Web GUI in your browser.

`NEXUS-Setup.exe` is not code-signed, so Windows SmartScreen may show
「WindowsによってPCが保護されました」. Click **「詳細情報」(More
info)** → **「実行」(Run anyway)** to continue, after checking the
SHA-256 against `checksums.txt` from the same release.

A PowerShell installer is also available:

```powershell
irm https://blayce.f5.si/install.ps1 | iex
```

It verifies the package manifest and SHA-256 checksums before
installing, and sets up the same shortcut and logon autostart
(`-NoAutoStart` skips autostart).

## 1.0.0 scope

| Component | 1.0.0 scope |
|---|---|
| Runtime | Independent C++20 inference runtime |
| CPU backend | Supported |
| Vulkan backend | Supported where the device and driver are compatible |
| Web GUI + CLI | GUI is the primary user interface; CLI keeps developer/administrator commands |
| Local API server | Included |
| Python / TypeScript / C++ SDKs | Included |
| MCP integration | Included |
| Windows x64 distribution | `NEXUS-Setup.exe` installer (tray resident + logon autostart), PowerShell installer (Standard / All / Portable modes), and portable ZIP |
| Linux | CPU build and automated test coverage; official packaged distribution is not promised |
| CUDA / HIP / Metal | Not included in 1.0.0 |
| Multi-GPU, Vision, Audio | Not included in 1.0.0 |
| Install-time model downloads | Verified Hugging Face catalog with SHA-256 checks; models are never bundled |

The exact supported model architectures and known limitations are documented in [Limitations](docs/LIMITATIONS.md) and [Compatibility](docs/COMPATIBILITY.md).

## Install and run

Run `NEXUS-Setup.exe` from the GitHub Release (see the SmartScreen note
above), or install with PowerShell. The PowerShell installer detects
the hardware, offers Standard / All / Portable modes, and can download
verified catalog models with SHA-256 checks in the same step:

```powershell
irm https://blayce.f5.si/install.ps1 | iex
```

After installation NEXUS runs as a tray resident: double-click the
Start Menu shortcut **NEXUS** (or log on to Windows with autostart
enabled) and the Web GUI opens in your browser. Exit from the tray
icon's menu. Developer/administrator commands remain available:

```powershell
nexus server --open   # GUI opens in the browser; no model argument needed
nexus status
nexus doctor
nexus models
```

For development builds, build from source as described below. A compatible
local model file is required for inference; NEXUS never downloads model
weights unless you explicitly select them during installation or in the
GUI model catalog. Starting without --model reopens the last used model
or opens the GUI unloaded so a model can be downloaded or picked.

## Build from source

Requirements:
- CMake 3.24 or later
- A C++20-capable compiler
- Ninja or another supported CMake generator
- Vulkan SDK/headers and a compatible driver for Vulkan builds

Windows:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DNEXUS_ENABLE_VULKAN=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Linux CPU build:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DNEXUS_ENABLE_VULKAN=OFF -DNEXUS_BUILD_SERVER=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```



## Main commands

```powershell
nexus server --open   # Web GUI opens in the browser (last model reopened)
nexus status
nexus doctor
nexus models
nexus sessions
nexus run .\models\model.gguf --prompt "Hello" --max-new-tokens 64
nexus server --model .\models\model.gguf --host 127.0.0.1 --port 8080
nexus update
nexus uninstall
```

The Web GUI provides chat with streaming, model load/unload, a model view,
and a dashboard; see [gui/README.md](gui/README.md).

Run `nexus --help` or `nexus <command> --help` for the current command reference.

## Update and uninstall

```powershell
nexus update
nexus uninstall
```

`nexus uninstall` (or uninstalling NEXUS from Windows Settings) stops
the tray resident, removes the logon autostart entry, the application,
its user PATH entry, shortcuts, and uninstall registry entry. Models,
conversations, and settings under `%LOCALAPPDATA%\NEXUS` are preserved
by default.

```powershell
nexus uninstall --help
nexus uninstall --purge-user-data            # asks for DELETE confirmation
nexus uninstall --purge-user-data --yes      # no confirmation
nexus uninstall --install-dir "D:\Custom\NEXUS"
```

The CLI starts the PowerShell uninstaller in a new window and passes its process
ID so the script can wait for the CLI to exit before removing locked files.

## API, SDK, and MCP

- Local HTTP API: [API Server](docs/API_SERVER.md)
- Python SDK: `sdk/python`
- TypeScript SDK: `sdk/typescript`
- C++ SDK: `sdk/cpp`
- MCP integration: `mcp`
- OpenAPI specification: [website/openapi.json](website/openapi.json)

The API server does not automatically execute model-requested tools. Tool execution remains under the caller's control.

## Documentation

- [Quick Start](docs/QUICKSTART.md)
- [Installation](docs/INSTALL.md)
- [CLI Guide](docs/CLI.md)
- [CLI Reference](docs/CLI_REFERENCE.md)
- [Build Guide](docs/BUILD.md)
- [Architecture](docs/ARCHITECTURE.md)
- [API Server](docs/API_SERVER.md)
- [API Errors](docs/API_ERRORS.md)
- [API Security](docs/API_SERVER_SECURITY.md)
- [Developer Platform](docs/DEVELOPER_PLATFORM.md)
- [SDK Guide](docs/SDK.md)
- [Compatibility](docs/COMPATIBILITY.md)
- [Support Matrix](docs/SUPPORT_MATRIX.md)
- [Known Limitations](docs/LIMITATIONS.md)
- [Testing](docs/TESTING.md)
- [Vulkan Backend](docs/VULKAN_BACKEND.md)
- [License Notices](docs/LICENSES.md)
- [Website Guide](website/README.md)

## Privacy and security

Normal inference is local. NEXUS does not require a cloud account or telemetry service for local use. The API server should remain bound to localhost unless the operator has deliberately configured authentication and a secure network deployment. See [API Server Security](docs/API_SERVER_SECURITY.md).

## License

MIT. See [LICENSE](LICENSE).
