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
- `nexus uninstall` with `--help`, `--purge-user-data`, `--yes`, and
  `--install-dir PATH`. User data is preserved by default; purge asks for an
  explicit `DELETE` confirmation unless `--yes` is supplied.
- Uninstaller post-checks for the install directory, NEXUS PATH entries,
  uninstall registry key, and NEXUS shortcuts. Locked files are handled by
  waiting for the CLI process to exit.
- Uninstaller refuses drive roots, the user-data directory, and directories that
  do not contain NEXUS markers; a missing install exits without changing PATH or
  registry.
- `nexus sessions` lists saved TUI conversation files; `nexus models` aliases
  `models list`.
- `scripts/build-friend-kit.ps1` assembles a self-contained friend test kit with
  the portable ZIP, checksums, local install/update/uninstall scripts, install
  guide, release notes, acceptance guide, and report template.
- `release-test/` contains the friend acceptance procedure and report template.

### Improved
- TUI session persistence, streaming output, cancellation, model selection, and narrow-terminal handling.
- CLI status, model discovery, diagnostics, and non-interactive generation workflows.
- API generation admission control and bounded queue behavior.
- Windows and Linux automated build/test coverage.

### Verification
- Windows product CTest: **310/310**.
- Linux CPU: **254/254**; Linux ASAN/UBSAN: **254/254**.
- Coverage: **64.68% total** (engine 82.44%, shared 79.52%); gate passed.
- Qwen2.5-1.5B CPU prefill weight-row reuse: **14.35 s -> 8.46 s**
  (1.70x prompt processing) at 240 prompt tokens, 8 threads; generation
  throughput unchanged. See `docs/PERFORMANCE_QWEN2_CPU_PREFILL.md`.
- PowerShell 5.1 and PowerShell 7.7 distribution verifiers: PASS.
- Purge confirmation/cancel, `--yes`, `--install-dir`, CLI help/invalid option,
  and argument mapping: PASS.
- Portable ZIP: version/status/doctor/TUI help/runtime selftest PASS.

### Known limitations
- Model weights are not bundled and are not automatically downloaded.
- CUDA, HIP/ROCm, Metal, multi-GPU, Vision, and Audio are outside the 1.0.0 scope.
- KV-cache quantization and speculative decoding are not included.
- Linux CPU builds are tested in CI, but an official Linux installer is not part of the initial distribution.

**Release status:** NEXUS 1.0.0 has not yet been published as a GitHub Release.
