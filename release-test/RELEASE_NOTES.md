# NEXUS 1.0.0 Release Candidate Notes

Status: **pre-release acceptance candidate**. This is not a public final release.
The package uses the repository version string `1.0.0-dev`.

## Included

- Independent C++20 runtime with CPU and Vulkan backends.
- Keyboard-driven CLI and scriptable CLI.
- Local API server.
- Python, TypeScript, and C++ SDKs.
- MCP integration.
- PowerShell install, update, uninstall, and verified portable ZIP packaging.

## Installation

Use the local kit:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\install.ps1 `
  -ArchivePath .\NEXUS-windows-x64.zip `
  -ChecksumsPath .\checksums.txt
```

The public URL `https://blayce.f5.si/install.ps1` is deployed but intentionally
reports a no-release error until approved release assets exist. Do not use the
public URL for this acceptance test.

## Supported scope

- Windows 11 x64 is the primary distribution target.
- CPU backend.
- AMD Vulkan backend on compatible devices and drivers.
- Qwen2 and llama-family GGUF inference validated on the reference machine.
- Linux x64 CPU build and CI coverage; no packaged Linux installer.
- Local API, SDKs, MCP, and prompt-based tool calling.

## Not included

- CUDA, HIP/ROCm, Metal, Intel GPU, and multi-GPU execution.
- Vision and audio input.
- KV-cache quantization.
- Speculative decoding.
- Native tool tokens or automatic arbitrary tool execution.
- Automatic model download or a model marketplace.
- Legacy Hub GUI distribution.

## User data

Models, conversations, settings, and caches are stored under
`%LOCALAPPDATA%\NEXUS`. Install, update, and normal uninstall preserve them.
`--purge-user-data` is explicit and asks for a `DELETE` confirmation unless
`--yes` is supplied.

## Known limitations

- The package is not Authenticode-signed; verify SHA-256.
- Real IME/Narrator/DPI and all clean-machine combinations still require manual
  acceptance.
- Exact 7B catalog files were not run; Qwen2.5-1.5B and the existing reference
  models were.
- Update-from-release testing requires an approved GitHub Release.
