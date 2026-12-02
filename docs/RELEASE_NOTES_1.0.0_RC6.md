# NEXUS 1.0.0-rc.6 Release Notes

Release date: 2026-12-02
Status: Release Candidate RC.6. Not official 1.0.0.
Baseline: NEXUS 1.0.0-rc.5 (`v1.0.0-rc.5`, commit `2f6a0d3`).

## Changes since RC.5

### Scope

- ADR 0003 fixes 1.0.0 as a **single-PC local LLM runner**. P2P distributed
  inference and real multi-GPU execution are 1.x extension candidates.
  NVIDIA/Intel/ARM64/Linux GPU and GPT-2/Qwen/Gemma are documented as
  unsupported rather than claimed.

### API Server

- Global token-bucket rate limiting (`--rate-limit`, HTTP 429).
- Configurable socket timeout (`--request-timeout-ms`).
- LAN binds now always require an API key; `--allow-insecure-lan` is deprecated
  and cannot bypass authentication.
- CLI launcher: `nexus server ...` forwards to the sibling `nexus-server.exe`.
- Existing SSE, `[DONE]`, usage, API-key file/env, bounded workers/queue, and
  disconnect cancellation retained.

### Hub

- `History` tab: list saved conversations, Open, Delete, New Chat.
- RichEdit transcript with basic Markdown styling for headings, bold, inline
  code, and fenced code blocks.
- System-DPI-aware layout scaling and font sizing.
- `Ctrl+Enter` sends, `Escape` requests stop.
- `HubUiTest` automates launch, RichEdit presence, History navigation,
  conversation open, and delete confirmation with an isolated data directory.

### Runtime / tests

- Windows DXGI local VRAM/non-local shared GPU budget query, displayed by
  `nexus gpu info` and Hub Hardware (informational, not enforced).
- Explicit test for VRAM-budget CPU fallback and explicit-Vulkan failure.
- 60-minute mixed TinyLlama/Mistral Vulkan soak: 7741 + 2243 generations,
  0 errors, 49 cancellations, KV 1/4 pages, stable RSS.
- Cppcheck static analysis (warning/performance/portability) reports no critical
  defects; Linux ASAN/UBSAN/Valgrind and libFuzzer results remain valid.

## Known limitations

- Windows ASAN/UBSAN unavailable with MinGW; Linux-only sanitizer evidence.
- No clean Windows VM install test, no built-in TLS, no external audit/code
  signing.
- Hub full Markdown/HTML rendering, DPI rework, virtualized long-chat
  transcript, and exhaustive UI automation remain incomplete.
- NVIDIA/Intel/ARM64/Linux GPU, real multi-GPU, P2P, GPT-2/Qwen/Gemma remain
  unsupported or 1.x candidates.
- Reference tests pinned to Mistral v0.2 skip when only v0.3 is available.

## Artifacts

```text
release/rc6/NEXUS-1.0.0-rc.6-Setup.exe
release/rc6/NEXUS-1.0.0-rc.6-SDK.zip
release/rc6/SHA256SUMS.txt
```

RC.4 and RC.5 artifacts remain unchanged.

## Release decision

RC.6 is tagged as `v1.0.0-rc.6` for manual verification. Official `v1.0.0` is
withheld until the manual release gates in `docs/MANUAL_VERIFICATION_QUEUE.md`
are completed. No `v1.0.0` tag is created.
