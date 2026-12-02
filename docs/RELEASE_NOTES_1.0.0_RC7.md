# NEXUS 1.0.0-rc.7 Release Notes

Release date: 2026-12-02
Status: Release Candidate RC.7. Not official 1.0.0.
Baseline: NEXUS 1.0.0-rc.6 (`v1.0.0-rc.6`, commit `4eecbce`).

## Changes since RC.6

### Hub

- Per-monitor DPI manifest and `WM_DPICHANGED` handling: recreated fonts,
  list-view headers, RichEdit formats, and layout.
- History export to a user-selected UTF-8 `.txt` path (byte-for-byte copy).
- `HubUiTest` now covers a large Markdown/code transcript (open/delete) and the
  model-delete confirmation dialog.
- Basic Markdown styling extended with italic and underlined-link ranges;
  HTML/script is not rendered or executed.
- Ctrl+Enter/Escape and system/per-monitor DPI scaling retained.

### API Server / security

- ADR 0004: 1.0.0 uses plain HTTP on loopback and requires a TLS-terminating
  reverse proxy for LAN/remote use; built-in TLS is deferred.
- Local TLS tunnel smoke (`scripts/verify-tls.ps1`) verifies HTTPS health,
  401 without a key, 200 with a key, and SSE `data:`/`[DONE]`.
- API load smoke (`scripts/verify-api-load.ps1`) verifies 24 concurrent health
  clients and 4 concurrent generation requests.
- Client-disconnect and slow-request timeout regression tests added.
- Global token-bucket rate limiting, 503 queue backpressure, mandatory LAN key,
  and configurable timeouts retained.

### Runtime / memory

- Windows DXGI local VRAM/non-local shared GPU budget reporting is displayed by
  `nexus gpu info` and Hub Hardware (informational, not enforced).
- 2-hour four-phase TinyLlama/Mistral model-switch Vulkan soak: 12270 + 3247
  generations, 0 errors, 76 cancellations, KV 1/4 pages, stable RSS.

## Known limitations

- Windows ASAN/UBSAN remains BLOCKED with the available MinGW toolchain.
- No clean Windows VM installation test, built-in TLS, external security audit,
  or code signing.
- Hub full Markdown/HTML rendering, virtualized long-chat rendering, and
  exhaustive visual/accessibility automation remain incomplete.
- NVIDIA/Intel/ARM64/Linux GPU, real multi-GPU, P2P, GPT-2/Qwen/Gemma remain
  unsupported or 1.x candidates.
- The three hard-coded reference fixtures use `stories260K.gguf`; set
  `NEXUS_TEST_MODEL` to that checkpoint for the complete Windows run.

## Artifacts

```text
release/rc7/NEXUS-1.0.0-rc.7-Setup.exe
release/rc7/NEXUS-1.0.0-rc.7-SDK.zip
release/rc7/SHA256SUMS.txt
```

RC.4, RC.5, and RC.6 artifacts remain unchanged.

## Release decision

RC.7 is tagged as `v1.0.0-rc.7` for manual verification. Official `v1.0.0` is
withheld until the manual release gates in `docs/MANUAL_VERIFICATION_QUEUE.md`
are completed. No `v1.0.0` tag is created.
