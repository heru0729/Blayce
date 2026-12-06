# NEXUS Unified Development Progress

Date: 2026-12-06
Branch: `development`
Starting HEAD: `4aeb1fe`
Working tree at start: clean

## Phase 0 — Audit snapshot

### Build and environment

- Windows 11 x64, MSYS2 MinGW-w64, CMake/Ninja, Release.
- Build directory: `build-phase4-final`.
- Linux: WSL Ubuntu, native ASAN/UBSAN build: `build-asan-final`.
- Real models locally available: stories260K, stories15M, TinyLlama
  1.1B (several formats), Qwen2.5-1.5B Q4_K_M, Mistral-7B
  Instruct v0.3 Q4_K_M.
- Vulkan device: AMD RX 9060 XT (16 GiB class).

### Component classification

| Area | State | Notes |
|---|---|---|
| Runtime llama CPU | A | Mistral Q4_K_M CPU/hybrid/full GPU tests |
| Runtime Vulkan | A/B | AMD RX 9060 XT validated; other GPUs untested |
| KV / prefix cache | A | CPU and GPU prefix reuse tested |
| Context management | A | shared plan, compression, metrics |
| Server API | A | OpenAI-compatible, streaming, tools, sessions |
| SDKs | A | Python 7, TypeScript 6, C++ 3/3 Win+Linux |
| MCP | A | 18 tests + external peer |
| CLI/TUI | A/B | functional; physical IME/Narrator still manual |
| Hub Chat UI | A/B | bubbles/composer/attachments/model search; visual review ongoing |
| Hub other pages | A/B | functional; visual/accessibility acceptance ongoing |
| Installer | A/B | development artifact; signing/clean VM still limited |
| Website/docs | A/B | build/link/axe checks; some docs were stale |
| qwen2/gemma2/phi3 runtime | D | metadata only |
| KV quantization/speculative decoding | D | not implemented |
| Multi-agent orchestration | D | not implemented |
| CUDA/HIP/Intel GPU | D | not built |

### Immediate defects found and fixed in this pass

1. Hub Chat still used a document-style RichEdit and card layout.
2. The empty Chat showed a welcome sentence and decorative prompt cards.
3. Model/Browse/Load/Clear/Save/Attach/Controls formed an unstructured toolbar.
4. The model picker was a native combo with a white outline in dark theme.
5. Attachments appended raw content into the visible prompt.
6. Runtime statistics were appended to the visible reply.
7. White `WS_EX_CLIENTEDGE` borders and empty-list scrollbars.
8. Tool checkboxes were native white controls.
9. No regression test for attachment drop/remove.
10. Documentation still claimed prefix cache/tool calling were absent.

## Phase 1 — Reference study

Reviewed:

- `learning/gemini/landing.png`
- `learning/deepseek/landing.png`
- `learning/ollama/landing.png`
- `learning/claude/product.png`
- `learning/lm-studio/landing.png`
- `learning/lm-studio/docs.png`
- OpenCode TUI, keybinds, and CLI config docs (2026-12-05)

New analysis files are under `learning/analysis/`:
`chat-ui-comparison.md`, `bubble-chat-analysis.md`, `composer-analysis.md`,
`embedded-interaction-design.md`, `attachment-ui-design.md`,
`model-selector-design.md`, `visual-bug-analysis.md`,
`nexus-design-decisions.md`.

## Phase 2–5 — Implementation

### Chat rendering

- Added `ChatBubble` + per-message RichEdit bodies in a custom scroll view.
- User turns: right-aligned rounded bubble, max 72% width.
- NEXUS turns: left-aligned flat text, 16 px N mark and `NEXUS` label.
- Consecutive NEXUS messages share the header.
- Conversation viewport scrolls independently; header/composer stay fixed.
- Auto-scroll only follows while the reader is near the bottom.
- Hidden full transcript remains for save/test/back-compat.

### Composer

- Visible Chat operations reduced to `+`, model name, settings,
  Send/Stop.
- Browse/Clear compatibility controls remain alive but are not visual
  hierarchy elements.
- Send and Stop occupy the same slot and icon size.
- `Enter` send / `Shift+Enter` newline / IME composition guard retained.

### Attachments

- `+` opens a compact menu: file, image, drop.
- OS file picker and `WM_DROPFILES`.
- Text/code files up to 1 MiB become a one-line `name (size)` chip.
- Remove X clears the chip.
- Text content is passed to the model; image/vision is explicitly rejected
  because the current runtime path does not support it.

### Model selector

- Model name is the selector.
- In-conversation searchable list; `Import model...` row.
- Compatibility native combo remains 1 x 1 and out of tab traversal.
- Runtime loaded state still comes from the existing engine/status path.

### Generation settings

- Settings glyph opens the existing right drawer.
- Backend, GPU layers, threads, context, temperature, top-p, max tokens,
  seed, template, system prompt.
- No claim is made that unsupported settings are implemented.

### Other screens

- Flat palette across Settings/Models/History/Hardware/Performance/Tools/
  Developer API/Logs/About/Dashboard.
- Removed client-edge white borders and empty-list scrollbars.
- Owner-drawn tool checkboxes preserve `BM_SETCHECK`/`BM_GETCHECK`.
- Responsive 1100x720 through 2560x1440 and sidebar collapse.

## Phase 6 — Content display

Implemented: headings, bold, italic, lists, quotes, links, inline code,
fenced code blocks, copy code, basic keyword/string/comment code colouring.

Not complete: real Markdown table grid, typeset math, per-code-block
horizontal scroll, full syntax grammar, image/vision content.

## Phase 7–8 — Verification

### Windows

- Build: PASS.
- CTest: **289/289, 0 failed** (serial final).
- Hub UI: **10/10 PASS** with stories260K.
- Hub surface: **3/3 PASS**, 1 environment skip.
- Real Mistral Tool Approval E2E: **PASS, 407 s**.
- TUI unit: **13/13 PASS**.
- TUI UX script: **PASS**.
- New attachment drop/remove regression test: PASS.

### Linux

- ASAN/UBSAN CTest: **225/225, 0 failed**.
- TUI/runtime/shared layers only; Hub is Win32.

### Screenshots

`docs/ui-redesign/v2/final/` includes:
empty, seeded bubbles, live answer, 1100/1280/1366/1920/2560,
long answer/code, long history, streaming, model menu, model search,
attach menu, attached chip, generation drawer, light/dark, EN/JA,
sidebar collapsed, and all non-chat pages at 1100x720.

## Phase 9 — Open items

1. Image attachment/vision and image rendering.
2. Markdown table grid and typeset math.
3. Per-code-block horizontal scrolling.
4. Full language syntax highlighting.
5. Model picker metadata: developer, parameters, quantization, size,
   load state, compatibility in the picker row.
6. Generation settings controls are plain inputs/dropdowns; sliders and
   automatic unsupported-field hiding are not implemented.
7. Clean stopped-state screenshot/cancellation timing.
8. Physical IME, Narrator, mixed-monitor DPI, clean Windows VM.
9. GPU backends other than Vulkan/AMD; multi-GPU.
10. KV quantization, speculative decoding, qwen2/gemma2/phi3 runtime.
11. Multi-agent orchestration.
12. Performance before/after comparison for runtime changes: **not
    applicable**, no inference kernel changes were made in this pass.

## Changed files in this pass

- `hub/src/main.cpp`
- `hub/tests/test_hub_ui.cpp`
- `scripts/capture-hub.ps1`
- `docs/HUB.md`
- `docs/IMPLEMENTATION_STATUS.md`
- `docs/LIMITATIONS.md`
- `docs/PHASE4_VERIFICATION.md`
- `docs/ui-redesign/v2/**`
- `learning/**` v2 reference analysis

## Next concrete work

1. Add model-picker metadata rows and a runtime load-state badge.
2. Add Markdown table rendering (split rows into aligned cells).
3. Add per-code-block horizontal scroll or a code-only scrollable child.
4. Add a real image-capability probe before enabling image attachments.
5. Re-run Windows/Linux tests and capture the stopped-state screen.
