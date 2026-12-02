# NEXUS 1.0.0-rc.5 Release Notes

Release date: 2026-12-02
Status: Release Candidate RC.5. Not official 1.0.0.
Baseline: NEXUS 1.0.0-rc.4 (`v1.0.0-rc.4`, commit `7774b3f`).

## Changes since RC.4

### Runtime / memory

- Paged Vulkan KV cache with 128-position default pages, logical-to-physical
  page table, geometric growth, reuse, and Flash Attention integration.
- Post-generation KV trimming (`--gpu-kv-trim`) that compacts to the used page
  count, frees the old buffers, and preserves output.
- Process-wide in-process GPU reservation ledger (`--vram-budget-mib`), with
  automatic CPU fallback on reservation/allocation failure.
- Enforced RAM estimate (`--ram-budget-mib`) covering weights, CPU KV capacity,
  and workspaces. `EngineInfo` exposes estimate/reservation counters.
- Linux CPU process-memory metrics (`/proc/self/statm`, `/proc/self/status`).
- UTF-8 path conversion API and wide-argv handling for CLI/API Server.

### Hub

- Copy-last-reply and Regenerate controls.
- Existing model import/delete, chat save, system prompt, and chat-template
  controls retained.

### API Server

- SSE streaming for `/v1/completions` and `/v1/chat/completions`
  (`stream=true`), final `[DONE]`, usage frame, and disconnect cancellation.
- Bounded worker pool (`--workers`, `--max-queue`) with HTTP 503 backpressure.
- `--api-key-file` and `NEXUS_API_KEY` support; plaintext-LAN warning.
- `application/json; charset=utf-8` responses.

### Quality

- Linux CPU build validated with GCC 15.2 and Clang 21.
- ASAN+UBSAN: 163 synthetic tests plus real quantized-model inference passed.
- Valgrind: 0 errors and no definite/indirect leaks on engine, KV, quant, and
  stories15M model suites.
- Coverage-guided libFuzzer: JSON 3.35M executions and GGUF 449k executions in
  60-second runs, no crash.
- New paged-KV near-context-limit test, UTF-8 path tests, API concurrency test.

## Measured stability

- TinyLlama Q4_K_M GPU: 200 consecutive generations, KV 1/4 pages, 4
  allocations / 199 reuses, stable RSS.
- Mistral 7B Q4_K_M GPU: 50 consecutive generations, KV 1/4 pages, stable RSS.
- Mistral 1025-token prompt, 3 runs: 9/9 pages after trim, 288 MiB GPU KV.
- A 30-minute mixed TinyLlama/Mistral Vulkan soak completed: 3856 + 1113
  generations, 0 errors, KV at 1/4 pages, and stable RSS.

## Known limitations

- No NVIDIA/Intel/ARM64 hardware validation, no CUDA/HIP/Intel backends.
- Multi-GPU execution and P2P distributed inference are not implemented.
- GPT-2 BPE/Qwen/Gemma graphs and tokenizers are not implemented.
- Hub Markdown rendering, code-block copy, message edit, conversation browser,
  high-DPI rework, and UI automation remain incomplete.
- API Server has no built-in TLS, rate limiting, or multi-generation
  parallelism; use loopback or a TLS reverse proxy.
- Windows ASAN/UBSAN is unavailable with MinGW; use WSL/Linux.
- No clean Windows VM install test, no external security audit/code signing.
- Reference-model tests pinned to Mistral v0.2 are skipped when only v0.3 is
  available; SKIP is not counted as PASS.

## Artifacts

```text
release/rc5/NEXUS-1.0.0-rc.5-Setup.exe
release/rc5/NEXUS-1.0.0-rc.5-SDK.zip
release/rc5/SHA256SUMS.txt
```

RC.4 artifacts remain unchanged under `release/rc4/`.

## Release decision

RC.5 is tagged as `v1.0.0-rc.5`. It is a candidate. Official `v1.0.0` is withheld
until the remaining product, TLS, Hub, clean-environment, and vendor/hardware
gates are resolved. This branch does not create a `v1.0.0` tag.
