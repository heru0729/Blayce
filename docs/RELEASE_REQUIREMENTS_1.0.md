# NEXUS 1.0.0 Release Requirements

Status: release requirements frozen for the TUI/CLI distribution. This document
reflects the implemented code, not aspirational features.

## Required interfaces

- Full-screen TUI (`nexus`, `nexus tui`, `nexus chat`) with sessions, model
  picker, streaming, cancellation, Markdown/code blocks, status bar, and narrow
  terminal handling.
- CLI (`status`, `doctor`, `models`, `generate`, `run`, `server`, `benchmark`,
  `config`, `update`, `uninstall`, `version`).
- Local API Server with OpenAI-compatible chat/completions, streaming, sessions,
  model lifecycle, admission/backpressure, and documented error responses.

## Required Runtime

- Independent C++20 Runtime; no llama.cpp or Ollama embedding.
- GGUF loading and validation.
- CPU backend with quantization support validated on the reference machine.
- AMD Vulkan full-GPU and hybrid backend validated on the reference machine.
- KV cache, context planning/compression, prefix reuse, streaming,
  cancellation, unload, and explicit typed errors.
- Supported architectures: llama-family and Qwen2.
- Unsupported architectures (Gemma2/Phi-3) must fail or remain metadata-only;
  they must never be presented as runnable.

## Required distribution

- Windows 11 x64 portable ZIP `NEXUS-windows-x64.zip`.
- `checksums.txt` with SHA-256.
- PowerShell 5.1+ installer at `scripts/install.ps1`, published at
  `https://blayce.f5.si/install.ps1`.
- PowerShell update and uninstall scripts.
- No `NEXUSHub.exe` or GUI executable in the package.
- User data under `%LOCALAPPDATA%\NEXUS` preserved by install, update, and
  uninstall unless purge is explicitly requested.
- No administrator rights required.

## Required verification

- Windows CPU and Vulkan builds, CTest, CLI/TUI/API/SDK/MCP checks.
- Linux CPU build, ASAN/UBSAN, coverage gate (no threshold reduction).
- PowerShell 5.1 and PowerShell 7 distribution verifier.
- Fresh install, update, same-version update, uninstall, reinstall, PATH,
  SHA mismatch, corrupt ZIP, traversal ZIP, download failure, rollback, legacy
  GUI migration, and user-data preservation.
- Real GGUF inference on the reference machine.

## Explicitly out of 1.0 scope

- CUDA, HIP, Intel GPU, Multi-GPU execution.
- Vision input.
- Speculative decoding.
- KV cache quantization.
- Native tool tokens and constrained tool decoding.
- Automatic model download.
- Agent/Provider UI parity with OpenCode.
- Legacy Hub GUI distribution.

These may remain future work. They are not release blockers for 1.0.0.
