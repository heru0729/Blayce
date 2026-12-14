# Changelog

This file records user-facing changes.

## NEXUS 1.0.0

### Added
- Independent C++20 local inference runtime with CPU and Vulkan backends.
- Web GUI served by `nexus-server`: chat with streaming, conversation
  history, model selection and catalog, dashboard, settings with
  generation-parameter sliders, text-file attachments, conversation
  export, and saved-conversation import.
- Developer/administrator CLI for diagnostics, model management,
  generation, benchmarks, server launch, update, and uninstall.
- Local HTTP API server with OpenAI-compatible chat/completions endpoints.
- Python, TypeScript, and C++ SDKs.
- MCP server/client integration.
- PowerShell-based Windows installation, update, uninstall, and portable
  ZIP distribution workflow.
- Environment diagnostics and benchmark commands.
- `nexus uninstall` with `--help`, `--purge-user-data`, `--yes`, and
  `--install-dir PATH`. User data is preserved by default; purge asks for
  an explicit `DELETE` confirmation unless `--yes` is supplied.
- Uninstaller post-checks for the install directory, NEXUS PATH entries,
  uninstall registry key, and NEXUS shortcuts. Locked files are handled
  by waiting for the CLI process to exit.
- Uninstaller refuses drive roots, the user-data directory, and
  directories that do not contain NEXUS markers; a missing install exits
  without changing PATH or registry.
- `nexus sessions` lists saved conversation files; `nexus models`
  aliases `models list`.

### Improved
- Status, model discovery, diagnostics, and generation workflows.
- API generation admission control and bounded queue behavior.
- Windows and Linux automated build/test coverage.

### Known limitations
- Model weights are not bundled and are not automatically downloaded.
- CUDA, HIP/ROCm, Metal, multi-GPU, Vision, and Audio are outside the
  1.0.0 scope.
- KV-cache quantization and speculative decoding are not included.
- Linux CPU builds are tested in CI, but an official Linux installer is
  not part of the initial distribution.
