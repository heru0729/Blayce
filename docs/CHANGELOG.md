# Changelog

This file records user-facing changes. Internal phase reports, release-candidate logs, and temporary build artifacts are not part of the public changelog.

## Unreleased — NEXUS 1.0.0

### Added
- Independent C++20 local inference runtime with CPU and Vulkan backends.
- Keyboard-driven TUI and scriptable CLI as the primary interfaces.
- Local HTTP API server with OpenAI-compatible chat/completions endpoints.
- Python, TypeScript, and C++ SDKs.
- MCP server/client integration.
- PowerShell-based Windows installation, update, uninstall, and portable ZIP distribution workflow.
- Environment diagnostics and benchmark commands.

### Improved
- TUI session persistence, streaming output, cancellation, model selection, and narrow-terminal handling.
- CLI status, model discovery, diagnostics, and non-interactive generation workflows.
- API generation admission control and bounded queue behavior.
- Windows and Linux automated build/test coverage.

### Known limitations
- Model weights are not bundled and are not automatically downloaded.
- CUDA, HIP/ROCm, Metal, multi-GPU, Vision, and Audio are outside the 1.0.0 scope.
- KV-cache quantization and speculative decoding are not included.
- Linux CPU builds are tested in CI, but an official Linux installer is not part of the initial distribution.

**Release status:** NEXUS 1.0.0 has not yet been published as a GitHub Release.
