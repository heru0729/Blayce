# NEXUS 1.0.0 — Release Notes

<small>Status: Released for Windows 11 x64.</small>

## Overview

NEXUS 1.0.0 establishes the independent local inference runtime and the CLI-first product experience. The release target is a dependable local workflow: install NEXUS, provide a compatible model file, start a conversation, and optionally use the local API.

## Included

- Independent C++20 inference runtime.
- CPU backend and Vulkan backend on compatible hardware and drivers.
- Interactive CLI launched by `nexus`, with streaming generation, cancellation,
  model selection, session tabs, a fuzzy command palette, Plan/Build agent
  modes, `/undo` `/redo`, file attachments, and session history.
- OpenCode-informed terminal layout and dark palette: raised 42-column sidebar,
  session header with context usage, block-style user messages, left-ruled
  composer, and shortcut footer.
- CLI for model inspection, diagnostics, non-interactive generation, and server operation.
- Local HTTP API server.
- Python, TypeScript, and C++ SDKs.
- MCP integration.
- Windows x64 PowerShell installation and portable ZIP distribution.
- Installer starts NEXUS automatically after a successful install.
- Standard / All / Portable install modes with hardware detection.
- Byte-accurate install and model-download progress bars (phase, percentage,
  transferred/total size, speed, ETA, resume, SHA-256 state).
- Install-time model selection from a verified catalog with exact-size and
  SHA-256 checks, resume, and safe retry; models are never bundled.
- `nexus uninstall` with user-data preservation and explicit purge options.
- `/model` arrow-key selector and `/copy` clipboard command.
- Automated build, test, packaging, and checksum verification workflows.

## Model setup

Model weights are not bundled with NEXUS and are not automatically downloaded. Users must obtain a compatible model file from its publisher or another trusted source and import/select the local file. Supported architectures and limitations are listed in [Compatibility](COMPATIBILITY.md) and [Limitations](LIMITATIONS.md).

## Platform scope

- Windows x64: primary 1.0.0 distribution target; CPU and compatible Vulkan devices.
- Linux x64: CPU build and CI test coverage; no official packaged installer in this release scope.
- CUDA, HIP/ROCm, Metal, ARM64, and multi-GPU: outside 1.0.0 scope.

## Security and privacy

Local inference does not require a cloud account. The API server should remain on localhost unless authentication and secure network deployment have been deliberately configured. Model-generated tool calls are not automatically executed by the API server.

## Not included

- Automatic model downloads and model marketplace functionality.
- CUDA, HIP/ROCm, Metal, and multi-GPU execution.
- Vision and Audio inference.
- KV-cache quantization and speculative decoding.
- Automatic execution of arbitrary shell, filesystem, browser, or network tools.

## Publication

NEXUS 1.0.0 is distributed as `NEXUS-windows-x64.zip` with `checksums.txt` and these release notes. The PowerShell installer verifies the package identity and SHA-256 before installation, detects the hardware, offers Standard / All / Portable modes and verified model downloads, then starts the CLI.
