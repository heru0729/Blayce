# Competitive Audit: Ollama, LM Studio, and NEXUS

Date: 2026-12-04
Branch: `development`
Baseline: `55c6861cfcda8f6c708fdd89ac6bb176891f824f`

## Method and confidence

- Official sources reviewed in this session:
  - Ollama API introduction: <https://docs.ollama.com/api/introduction>
  - LM Studio OpenAI-compatible endpoint list:
    <https://lmstudio.ai/docs/developer/openai-compat>
- The NEXUS column comes from a direct source audit of `engine/`, `cli/`,
  `hub/`, and `server/` at the baseline commit.
- Ollama and LM Studio were **not installed** on this machine. Their detailed
  behavior (exact context handling, cache internals, memory use, and UI
  ergonomics) was not measured. Rows that rely only on general product
  knowledge are marked "docs not re-fetched" or "unverified here".
- No competing software was copied into NEXUS. No external inference runtime is
  used inside NEXUS.

## Capability comparison

| Area | Ollama | LM Studio | NEXUS (current) | Evidence / confidence |
|---|---|---|---|---|
| Independent local runtime | Yes (llama.cpp-based) | Yes (llama.cpp-based) | Yes, independent C++ Runtime | NEXUS source audit; competitors' internal reuse not independently verified |
| CPU inference | Yes | Yes | Yes | NEXUS tests + tiny-model runs |
| AMD Vulkan | Varies by build | Yes | Yes, first-class Vulkan path | NEXUS code/tests; AMD hardware runs in prior RC reports |
| Model load/unload/switch | CLI + API | GUI + REST + CLI | CLI/TUI/Hub; engine released on switch | NEXUS source + Hub test |
| Model discovery/download | `ollama pull`, registry | Search/download in app | Local scan + direct-URL download; no catalog page | NEXUS models/download UI |
| Model catalog | Registry-backed | Hub-backed | 7 verified references, CLI only | `docs/UNIFIED_DEVELOPMENT_REPORT.md` |
| OpenAI-compatible API | `/v1` compatibility + native API | OpenAI-compatible endpoints incl. Responses/Embeddings | `/health`, `/v1/models`, `/v1/completions`, `/v1/chat/completions` | NEXUS server source |
| Streaming | Yes | Yes | SSE | NEXUS server + tests |
| Embeddings | Yes | Yes | No | NEXUS source |
| Tool calling | Yes (models/API) | Yes | No | NEXUS source |
| Structured output / JSON Schema | Yes | Yes | No | NEXUS source |
| MCP | Integrations, not core (unverified here) | Yes (MCP via API) | No | LM Studio docs index; NEXUS source |
| SDKs | Python/JS | Python/JS etc. | No | Official docs / NEXUS source |
| REST management API | Native API | REST v0 load/unload/download/status | No load/unload REST endpoints | LM Studio docs index; NEXUS source |
| Context usage meter | API stats | Rich stats | Exact used/max/percent in CLI/TUI/Hub | NEXUS shared formatter + tests |
| Automatic context compression | Product-specific, not audited | Product-specific, not audited | Extractive compression policy in TUI/Hub | NEXUS source + tests |
| KV prefix reuse | Runtime-dependent, not audited | Runtime-dependent, not audited | CPU + full-GPU identical-prefix reuse with stats | NEXUS Engine/GPU tests + measured TTFT |
| KV quantization | Runtime-dependent | Runtime-dependent | No | NEXUS source |
| Speculative decoding | Runtime-dependent | Runtime-dependent | No | NEXUS source |
| Model architectures | Broad | Broad | llama inference; qwen2/gemma2/phi3 metadata only | NEXUS architecture registry |
| Multi-turn chat context | Yes | Yes | TUI yes; Hub now yes (same Context Manager) | NEXUS source; Hub two-turn test |
| Cancellation | Yes | Yes | Between decode tokens and between prefill chunks | NEXUS Engine + test |
| Hardware inspection | Basic | Rich | CPU/RAM/DXGI/Vulkan, measured | NEXUS hardware commands |
| GUI | No native GUI (third-party) | Full desktop app | Native Win32 Hub | NEXUS source/tests |
| TUI | No dedicated TUI (CLI) | CLI | Full-screen TUI | NEXUS source/tests |
| Offline operation | Local models; cloud optional | Local models | Fully local; no telemetry | NEXUS source |

## NEXUS strengths

1. **Independent Runtime**: no llama.cpp/Ollama embedding or wrapper.
2. **CPU + AMD Vulkan in one product**, with measured memory and KV statistics.
3. **Unified CLI, TUI, Hub, API Server** sharing models, sessions, settings,
   answer language, context formatting, and now context planning.
4. **No automatic download** and no network dependency for normal use.
5. **Honest capability reporting**: metadata-only architectures are not shown as
   runnable; the catalog states runtime limits per entry.

## NEXUS gaps

1. Model architecture coverage is narrow (llama-family inference; qwen2, gemma2,
   phi3 are inspectable only).
2. No embeddings, tool calling, structured outputs, MCP, or SDK.
3. Hub has a catalog view, but no one-click catalog download; downloads require the source URL and import.
4. No KV quantization or speculative decoding.
5. No REST model-management endpoints (load/unload/download status).
6. Context compression is extractive, not model-generated, and is not applied
   in the API Server request path.
7. GPU prefix reuse is implemented for full-GPU placement; hybrid placement still falls back to full prefill.

## Priority conclusion

NEXUS should not compete on the number of listed features. The defensible
near-term advantages are: measured runtime behavior, AMD Vulkan, unified
CLI/TUI/Hub context, honest model support reporting, and a stable local API.
The next features with the highest user impact are architecture coverage,
API embeddings/tools, Hub catalog integration, and GPU KV reuse.
