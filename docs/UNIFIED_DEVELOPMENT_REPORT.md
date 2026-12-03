# Unified CLI + Hub Development Report

Date: 2026-12-04
Branch: `development`
Scope: Runtime, shared Core services, CLI/TUI, Hub GUI, model catalog,
installer/PATH. No `v1.0.0` tag and no push/publication.

## 1. Baseline and final Git state

- Start HEAD: `6abca979e73680f196024a201b83cb02dcad94e7`
  (`TUI: add guided layout, command palette, and argument completion`).
- Implementation HEAD: `34ae5ce2d548c3a5f00dae8004d0489aca91b5f8`
  (`Unified CLI/Hub: shared language, context metering, and UI fixes`).
- Final HEAD: the docs/report commit that contains this file.
- Working Tree at implementation commit: clean.
- Existing tags were read only: `v1.0.0-rc.2` ... `v1.0.0-rc.9`. No tag was
  created, moved, or deleted. `release/rc*` and `dist/stage` were not modified.

## 2. Core / Runtime changes

- `Engine::generate` now checks cancellation before prefill and between prefill
  chunks, in addition to the existing between-token checks.
  - CPU batched prefill: per chunk.
  - CPU sequential prefill: per token.
  - Vulkan batched prefill: per chunk.
  - A cancelled prefill returns `FinishReason::cancelled`, `cancelled=true`,
    `generated_tokens=0`, and measured tokenization/prefill time.
- A single blocking GPU dispatch still cannot be interrupted inside the driver
  call; the check applies between dispatches.
- No change was made to KV layout, sampling, model loading, or the public Engine
  API, preserving CLI/Server compatibility.
- Exact context/token data already existed in `GenerationStats`; the new shared
  formatting consumes those measured values instead of estimating characters.

## 3. Shared Core services

New `nexus_shared` library used by both CLI/TUI and Hub:

- `preferences.ini` at `%LOCALAPPDATA%\NEXUS\preferences.ini`:
  `response_language=auto|ja|en|ko|zh|fr|de|es`.
- Language detection for instruction-shaped phrases ("answer in English",
  "日本語で", "한국어로", "用中文", "Réponds en français", etc.). Ordinary
  mentions such as "I am learning English" do not change the answer language.
- Priority: latest explicit request, earlier explicit request in the same
  conversation, saved preference, then automatic (follow input).
- System-prompt instruction injection preserves the detected chat template.
- Context formatting: used/max tokens, percentage, remaining, and a 90%
  near-limit warning. Maximum 0 renders `N/A`.
- Verified reference catalog (search, local-name matching, RAM/VRAM fit
  estimate). Entries are references, not downloads.

## 4. Model catalog

Verified against the Hugging Face model cards on 2026-12-04:

| Model | Quant | Size | License | NEXUS runtime status |
|---|---|---:|---|---|
| Mistral-7B-Instruct-v0.3 | Q4_K_M | 4.37 GB | Apache-2.0 | llama GGUF; exact file not run here |
| Llama-3.2-3B-Instruct | Q4_K_M | 2.02 GB | Llama 3.2 Community | llama GGUF; exact file not run here |
| Qwen2.5-7B-Instruct | Q4_K_M | 4.68 GB | Apache-2.0 | qwen2 inspectable; inference not implemented |
| Qwen2.5-Coder-7B-Instruct | Q4_K_M | 4.68 GB | Apache-2.0 | qwen2 inspectable; inference not implemented |
| Gemma-2-9B-it | Q4_K_M | 5.76 GB | Gemma Terms | gemma2 inspectable; inference not implemented |
| Phi-3.5-mini-instruct | Q4_K_M | 2.39 GB | MIT | phi3 inspectable; inference not implemented |
| DeepSeek-R1-Distill-Qwen-7B | Q4_K_M | 4.68 GB | MIT | qwen2 inspectable; inference not implemented |

- The GUI catalog page and one-click catalog download are **not implemented**.
  The CLI exposes `/catalog list|search|recommend|info`.
- `gpt-oss`, larger Qwen/Gemma variants, and other families were not added
  because their GGUF availability was not verified in this session. They are
  not claimed as available.
- Recommendations are estimates (file size + 1 GiB workspace) and are labelled
  as estimates.

## 5. CLI / TUI changes

- `/lang` with list/auto/ja/en/ko/zh/fr/de/es, shared persistence, status bar
  language, and explicit-message priority.
- `/catalog` list/search/recommend/info with local-match and fit labels.
- Exact context meter (`Context: used/max (pct)`), near-limit warning, and live
  prompt/stream counting during generation.
- Differential redraw: only changed rows are written; idle frames no longer
  clear the full screen. Resize, `Ctrl+L`, and color changes force a full frame.
- Mouse-wheel scrolling in Windows console input mode; native terminal
  selection remains available in Windows Terminal. Legacy Console
  QuickEdit/selection behavior is manual.
- Enter on a bare command (`/lang`, `/model`) runs it instead of silently
  accepting the first argument candidate.
- Fixed `last-chat` save deleting the file it had just written.
- Context/stat state resets on model change, clear, new session, and open.
- Language hint resets on clear/new/open.

## 6. Hub GUI changes

- Collapsed sidebar now selects the Segoe MDL2 icon font (root cause of
  dot/fallback icons), centers the glyph, and draws a keyboard focus border.
- Tooltips for all navigation buttons and the expand/collapse toggle.
- Top-level painting moved to a double-buffered `WM_PAINT` memory DC;
  `WM_ERASEBKGND` no longer paints the UI directly. This removes the white
  erase/flash mechanism.
- Page switching hides non-target pages before showing the target, suspends
  redraw, then performs one redraw; avoids Chat/Settings overlap during a
  switch.
- EDIT and RichEdit controls now receive dark/light theming; `WM_THEMECHANGED`
  reapplies themes. Native scrollbar/client-edge limits remain.
- Chat model search field filters the model combo by name/architecture/
  quantization; item data (not row index) maps a filtered row to a model.
- Models page search filters the installed list and reports visible/total.
- Chat composer shows the exact context meter and the shared answer language.
- Settings adds an Answer language selector persisted to `preferences.ini`.
- Settings card height was increased with the added row; minimum-window layout
  tests pass.
- History and API Server behavior were not changed. API authentication was not
  weakened.

## 7. Performance and cancellation measurements

Environment: Windows, Ryzen-class CPU, Vulkan-capable AMD GPU, 31.93 GiB RAM.
Only `stories260K.gguf` (1.12 MiB weights) is available locally; the
Mistral-7B Q4_K_M baseline model is **not present**, so its 24.09 tok/s and
627.6 ms TTFT figures were not reproduced. No Mistral before/after claim is
made.

Measured with `nexus benchmark`, 16 generated tokens, greedy:

| Backend | TTFT | Decode | Generation | Wall incl. load | Working set after gen | KV capacity |
|---|---:|---:|---:|---:|---:|---:|
| CPU | 2.050 ms | 1.266 ms | 11,848.3 tok/s | 4.404 ms | 11.06 MiB | 2.50 MiB |
| Vulkan | 0.996 ms | 9.152 ms | 1,639.0 tok/s | 180.347 ms | 77.61 MiB | 3.12 MiB |

These numbers are dominated by the tiny model and are not representative of
Mistral-7B. Vulkan wall time is dominated by first-use GPU initialization.

Cancellation measurement through ConPTY on the CPU tiny model, long prompt,
Ctrl+C immediately after Enter:

- Time from Enter+Ctrl+C to `Cancelled`: **149.8 ms**.
- `finish: cancelled | generated 0`.
- This exercises the new prefill checkpoint path. Mistral-scale cancellation
  latency was not measured.

## 8. Tests

- CTest: **232/232 passed**.
- `nexus_shared_tests`: **10/10**.
- `nexus_cli_tui_tests`: **13/13**.
- `verify-tui-ux.py`: **44/44** (ConPTY/pyte; language, catalog, context,
  differential redraw, palette, completion, sessions, no-color).
- `verify-tui-conpty.py`: **4/4** (startup, command Enter, streaming, exit).
- `verify-cli-tui.ps1`: **PASS** (34 checks; plain mode, sessions, Japanese,
  cancellation, JSON, legacy no-argument).
- Hub: `HubUiTest` **9/9**, `HubSurfaceTest` **1/1**, Hub core **4 passed /
  2 skipped** (skips require `NEXUS_TEST_MODEL`).
- ASAN/UBSAN (`build-asan-clang64-full`): shared 10/10, TUI 13/13, UX 44/44,
  ConPTY 4/4, no sanitizer report. This was a targeted rebuild of the changed
  CLI/shared/TUI targets, not a full clean sanitizer rebuild of every component.

## 9. Installer, PATH, and installed binaries

- `installer/nexus.nsi` now adds the exact install directory once to the
  per-user PATH, records `PathEntry`, broadcasts `WM_SETTINGCHANGE`, and removes
  only that entry on uninstall. Machine PATH is never modified.
- The installer script compiles successfully to a temporary output
  (`makensis /DOUTFILE=...`, exit 0).
- A full install → verify PATH → uninstall E2E was **not run** because it would
  overwrite/restore the real Start Menu shortcuts, registry, and user PATH. It
  remains in the manual queue.
- On the development machine, `%LOCALAPPDATA%\Programs\NEXUS` was added once to
  the user PATH (backup in `%TEMP%`), and `where.exe nexus` plus
  `nexus --version` resolve.
- Installed binaries were replaced after backups:
  - CLI `839886AE4477CA24F2F1363E405986DCBFC400633CE1CFFA6FFF94CA1402EEBF`
  - Hub `B5E3AEAEA2540B47595B5B27D24D7F3F21FD3FD7E42F521EEE9673C39BFC55FA`
  - Server `ADBA8D981B400FB86448301444B8C7D6F5E9548F3B3D7D73CAA29B71FF59459B`
- Backup directory: `%TEMP%\nexus-unified-backup-20261204-032329`.
- Installed CLI passed the 44-check UX suite.

## 10. Not implemented / not verified

- Hub catalog page, one-click catalog download, and HTTP catalog fetching.
- Unverified catalog families such as gpt-oss; no fabricated entries.
- Measured language-compliance rate. Instruction injection is implemented;
  model compliance is not guaranteed or measured.
- Incremental KV/prefix reuse. The TUI still formats and prefills the full
  conversation each turn; the Hub still sends only the current prompt plus
  system instruction.
- Cancellation inside one blocking GPU dispatch.
- Live Hub UI-language switching. It remains restart-only; the overlap fix is
  page sequencing, not live localization.
- Installer PATH E2E, full clean sanitizer rebuild, Linux rebuild after these
  changes, and memory soak.
- Mistral-7B performance/cancellation measurements (model absent).
- Real Japanese IME candidate window, Narrator, legacy Console, physical
  per-monitor DPI, mouse selection/copy, Hub visual flash/whitespace acceptance,
  and SSH.

## 11. Manual verification

Use `docs/MANUAL_VERIFICATION_QUEUE.md`, especially:

- MVQ-10: terminal/IME/mouse/scroll and `/lang`, `/catalog`, context.
- MVQ-11: Hub↔TUI shared answer language and context consistency.
- MVQ-03: Hub visuals, DPI, Narrator, sidebar, page switching.
- Installer PATH install/uninstall E2E.

## 12. Release judgment

- Automated development verification passes for the changed areas.
- This is **not** a release approval. No `v1.0.0` tag, push, or publication was
  performed. RC.7/RC.8/RC.9 artifacts are unchanged.
- Release readiness still depends on the manual items above, a full sanitizer
  rebuild, Linux verification, installer E2E, and a Mistral-scale performance
  run.

## 13. Commit list (this phase)

1. `34ae5ce` Unified CLI/Hub: shared language, context metering, and UI fixes.
2. The docs/report commit containing this file.
