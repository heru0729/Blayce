# NEXUS

NEXUS is a local AI runtime and tooling platform built around an independent C++20 inference engine. Its primary interfaces are a terminal UI (TUI) and command-line interface (CLI), with an optional local API server, SDKs, and MCP integration.

- **Local-first:** models and conversations run on the user's own computer.
- **Independent runtime:** NEXUS does not embed or wrap Ollama or llama.cpp.
- **Backends:** CPU and Vulkan.
- **Primary interface:** keyboard-driven TUI and scriptable CLI. The former Windows GUI is legacy and is not built or shipped by default.

## Release status

**NEXUS 1.0.0 is not publicly released yet.** The repository is in pre-release development. There is currently no public v1.0.0 GitHub Release or downloadable v1.0.0 package.

The installer endpoint is available, but it intentionally stops with a clear message until an approved GitHub Release contains the required package and checksum files:

```powershell
irm https://blayce.f5.si/install.ps1 | iex
```

Do not treat development builds or historical release-candidate artifacts as stable releases.

## 1.0.0 scope

| Component | 1.0.0 scope |
|---|---|
| Runtime | Independent C++20 inference runtime |
| CPU backend | Supported |
| Vulkan backend | Supported where the device and driver are compatible |
| TUI / CLI | Primary user interface |
| Local API server | Included |
| Python / TypeScript / C++ SDKs | Included |
| MCP integration | Included |
| Windows x64 distribution | PowerShell installer and portable ZIP workflow |
| Linux | CPU build and automated test coverage; official packaged distribution is not promised |
| CUDA / HIP / Metal | Not included in 1.0.0 |
| Multi-GPU, Vision, Audio | Not included in 1.0.0 |
| Automatic model downloads | Not included; users obtain model files from their chosen source |

The exact supported model architectures and known limitations are documented in [Limitations](docs/LIMITATIONS.md) and [Compatibility](docs/COMPATIBILITY.md).

## Install and run

After the official Windows x64 package is published, install with PowerShell:

```powershell
irm https://blayce.f5.si/install.ps1 | iex
```

Then use:

```powershell
nexus
nexus tui
nexus status
nexus doctor
nexus models
```

For development builds, build from source as described below. A compatible local model file is required for inference; NEXUS does not automatically download model weights.

For offline acceptance testing, `release-test/` contains the friend test guide, report template, install notes, and release notes. `scripts/build-friend-kit.ps1` packages them with the portable ZIP and checksums into a self-contained test kit.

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

The default build does not build the legacy Hub GUI. Its source remains only for compatibility and regression reference.

## Main commands

```powershell
nexus
nexus tui
nexus status
nexus doctor
nexus models
nexus sessions
nexus run .\models\model.gguf --prompt "Hello" --max-new-tokens 64
nexus server --model .\models\model.gguf --host 127.0.0.1 --port 8080
nexus update
nexus uninstall
```

Run `nexus --help` or `nexus <command> --help` for the current command reference.

## Update and uninstall

```powershell
nexus update
nexus uninstall
```

`nexus uninstall` removes the application, its user PATH entry, shortcuts, and
uninstall registry entry. Models, conversations, and settings under
`%LOCALAPPDATA%\NEXUS` are preserved by default.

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
- [TUI Guide](docs/TUI.md)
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
