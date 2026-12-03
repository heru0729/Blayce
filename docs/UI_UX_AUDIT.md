# NEXUS Hub UI/UX Audit

Date: 2026-12-03
Build audited: `58f5a9b` plus the current Windows development build
(`NEXUSHub.exe`, `1.0.0-rc.9`)
Method: native window capture at 1440x900, source review of
`hub/src/main.cpp`, comparison with all `learning/` references, and review of
`HubUiTest`, `verify-uia.ps1`, and the existing UI reports.
Scope: engineering audit and prioritized design direction. This is not the final
subjective visual or accessibility acceptance (MVQ-03).

## Implementation update (post-audit)

The audit above describes the `58f5a9b` baseline. A first implementation slice
has since landed on `development`:

- `language=auto|en|ja` is stored in `settings.ini`; Auto follows the Windows UI
  language.
- Core shell, Chat, Models, Hardware, Benchmarks, Settings, History, and API
  Server labels are localized, including statuses, empty states, and common
  dialogs. Technical identifiers and detailed runtime reports remain English.
- Settings has an explicit Language selector. A change is applied on restart and
  the save result states that clearly.
- Hardware has an explicit `Unload Model` action with a disabled state while
  work is running; the next Chat Send reloads the model.
- `NEXUS_HUB_LANG=en|ja` gives tests/UIA a deterministic language without
  changing user settings.
- `HubUiTest` is now 9/9, including a Japanese Chat-label/empty-prompt test.
  `verify-uia.ps1` passes with its existing Narrator warning.

- Chat now highlights user turns and adds measured paragraph spacing; assistant
  replies stay flat for long-form readability. This is not a full rounded-bubble
  renderer or a per-message action system.

Still open from the P1/P2 list: a searchable model picker, conversation rail,
per-message actions/true chat bubbles, offline catalog/recommendation, full
memory breakdown, detailed Japanese runtime output, and multi-agent chat.

## Current screen inventory

| Area | What exists | What is missing or weak |
|---|---|---|
| Shell | 224 px navigation rail, brand, page title/subtitle, local-runtime footer, dark/light palette, Japanese/English core labels | Rail has no conversation list; detailed reports/dialogs remain English; no high-contrast fallback |
| Chat - model bar | Model combo, Browse, Load, backend, GPU layers | No active-model chip or searchable picker; explicit unload lives on Hardware; empty combo gives little guidance |
| Chat - transcript | RichEdit, basic Markdown styling, empty state, streaming text | Flat text rather than message surfaces; no per-message actions; no inline model attribution; no context meter |
| Chat - actions | Copy Reply, Regenerate, Edit Last, Copy Code, Clear, Save Chat | One global row; most actions are disabled without a reply; labels crowd the status |
| Chat - composer | Multiline prompt, Enter send, Shift+Enter newline, IME guard, cue banner | Visual focus state is weak; no attach/context controls; no local draft persistence |
| Chat - Generation inspector | Threads, context, temperature, top-p, max tokens, seed, template, system | Always visible even at minimum size; no memory/context estimate; no "show advanced" grouping |
| Models | Native list view, import/delete/use/open, direct-URL download, checksum | No offline catalog/recommendation; no "not downloaded" state; list/scrollbars partly light in dark mode |
| Hardware | Measured CPU/RAM/Vulkan/DXGI report, loaded model/weights/KV, refresh, explicit Unload Model | No per-model history or copy/export of the report; some report labels remain English |
| Benchmarks | Settings, worker run, history table, measured stats | No CSV export; empty/history states are visually sparse |
| Settings | Models/download folders, backend, threads, context, theme, language, Save | Flat form; no connection/diagnostics card; no side-by-side language preview |
| History | Saved conversation list, open/delete/export/new | Separate page only; no in-chat rail; empty state is just a blank list |
| API Server | Start/stop, model, bind, port, key, endpoints, TLS warning | Status is form-like, not a status card; no running-process metrics or recent request log |

## Findings

### P0 - correctness and release blockers

1. **Stale installed CLI (fixed in `58f5a9b`).** The installed `nexus.exe`
   predated the TUI command. The installed binary was replaced and verified;
   the final installer still needs to be rebuilt from final source.
   See `docs/CLI_FAILURE_ANALYSIS.md`.
2. **Hub prompt started with demo text and required Ctrl+Enter.** This made the
   first action look like generated content and conflicted with the reference
   products. Fixed: empty prompt, Enter sends, Shift+Enter inserts a newline,
   IME composition is guarded, and the model auto-loads on first Send.
3. **Hub icon was a single 256 px frame.** Windows scaled it down for the title
   bar and taskbar. Fixed: multi-size ICO (16-256) and explicit
   `WM_SETICON` small/big icons.
4. **Tests were not startup-safe.** `KeyboardTabChainSkipsStaticLabels` could
   sample the tab chain before the Chat page became visible under load. Fixed:
   the test waits for the Chat model/browse controls and CTest is 220/220.

### P1 - required for a complete Japanese desktop UI

1. **Japanese UI (core implemented, detail pending).** Navigation, page
   titles, core labels, buttons, key statuses, empty states, and common dialogs
   now have Japanese variants. Detailed runtime reports, native file dialogs,
   and some dynamic diagnostics remain English. Japanese IME and real
   display-width acceptance remain manual.
2. **Language preference (implemented).** Settings has persisted
   `Auto / English / 日本語`; Auto follows the Windows UI language and a changed
   choice is applied on restart with an explicit message.
3. **Native control theming is incomplete.** In the dark theme, edit fields,
   combo boxes, list headers, and scrollbars still expose light system colors.
   This is the largest visual inconsistency in the 1440x900 capture.
4. **Empty/no-model state is too passive.** Chat tells the user to load a model
   but does not make Import, Choose folder, Open model folder, or a catalog the
   obvious primary action.
5. **No model picker.** A native dropdown is not enough for long GGUF names,
   active/default state, search, and explicit "will reload on next send"
   messaging.
6. **No per-message actions.** Copy/regenerate/edit are global. The references
   attach actions to the current reply and keep the transcript readable.

### P2 - model and memory management

1. **No offline model catalog or hardware recommendation.** Models page only
   lists local files and a direct URL download. A catalog must be explicit
   about what is local, what is not downloaded, size, license, and hardware
   fit. Network catalog/download calls need user approval before implementation.
2. **Loaded model is hard to unload deliberately.** Changing the model
   selection resets the engine, and Benchmarks unload Chat, but there is no
   single "Unload model" action with measured working-set/VRAM feedback.
3. **Memory is reported, not managed.** Hardware shows process working set,
   VRAM budgets, weights, and KV bytes, but there is no per-model breakdown or
   cleanup action.
4. **No context warning.** Chat shows tokens after generation in the result
   text, but not a live context meter or a "near truncation" warning before
   sending.

### P2 - conversation and agent workflow

1. **History is a separate page.** The reference products keep a conversation
   rail visible. NEXUS should add a collapsible rail or an in-chat drawer that
   reuses the existing History model, without creating a second session store.
2. **No multi-agent chat.** All turns use one model and one system prompt.
   A future design needs visible roles, per-agent model/backend state, clear
   turn ownership, cancellation per agent, and no hidden server process.
3. **No assistant streaming state in the transcript.** The status text says
   "Generating", but the reply area does not show a stable "Creating reply"
   row or elapsed time.
4. **No token/context metadata near the composer.** Finish reason and tokens/s
   are appended as text after generation; the reference keeps them compact and
   near the current turn.

### Accessibility and verification gaps

- The tab chain and UIA names are automated, but Narrator speech quality,
  focus order inside custom surfaces, contrast, and physical per-monitor DPI
  remain manual (MVQ-03).
- Japanese IME composition in Hub is guarded for Enter but has not been tested
  with a real IME/candidate window.
- Native list scrollbars and file dialogs are not fully themed.
- The RichEdit transcript is not virtualized; very long chats can grow without
  bound.
- No high-contrast palette or forced-colors mode.

## Design direction

Keep the existing native Win32 stack and the current calm dark shell. Do not
copy the reference products pixel-for-pixel. The NEXUS identity should remain:

- dark-first with an explicit light theme;
- one accent color for actions and live state;
- flat bordered cards, 8-12 px radii, 8/16/24 px spacing;
- measured values only, with `N/A` when the platform cannot report;
- one obvious primary action per page or state.

Proposed information architecture:

1. **Chat** - persistent model/runtime chip; collapsible conversation rail;
   transcript with role/model attribution and per-reply actions; composer with
   model picker and context meter; collapsible generation inspector.
2. **Models** - Installed / Catalog / Downloads sections or segmented control;
   details panel; explicit license/storage/fit information.
3. **Hardware & Memory** - measured system/process/GPU data plus loaded-model
   breakdown and Unload.
4. **Benchmarks** - run form, current result card, history, CSV export.
5. **Settings** - General (language/appearance), Runtime, Storage, Diagnostics;
   connection test and explicit save result.
6. **History** - saved conversations plus the same rail used in Chat.
7. **API Server** - status card, start/stop, security summary, endpoint list,
   and recent request status without exposing secrets.
8. **Agents** (deferred) - explicit agent roster, models, turn routing, and
   cancellation; never infer multi-agent execution when only one engine is
   loaded.

## Prioritized next work

### Phase A - finish correctness and localization foundation

- Add `language=auto|en|ja` to settings; auto-detect Japanese Windows UI
  language; allow explicit English/Japanese override.
- Localize shell, Chat, Models, Hardware, Benchmarks, Settings, History, API
  Server, statuses, empty states, dialogs, and accessible names.
- Add a `NEXUS_HUB_LANG` test override so automated UIA/tests remain
  deterministic.
- Fix remaining dark-theme control backgrounds and `&` mnemonic rendering
  (`MODEL & RUNTIME` currently loses the separator).
- Add no-model primary actions and a model status chip.

### Phase B - chat surface

- Add message surfaces/role headers, per-reply actions, streaming row, elapsed
  time, finish reason, and token/context metadata.
- Add a searchable model picker with active state, path tooltip, and explicit
  reload behavior.
- Add collapsible conversation rail backed by the existing conversation store.
- Add a context meter and near-limit warning.
- Keep Enter/Shift+Enter/IME behavior and add automated coverage for empty
  prompt, auto-load, and model-change unload.

### Phase C - models, memory, and catalog

- Add an offline catalog data format and recommendation rules based on measured
  RAM/VRAM and model size. Do not fetch or download without explicit approval.
- Add Installed/Catalog/Downloads views and license/storage/fit details.
- Add explicit Unload, measured model/KV/working-set breakdown, and cleanup.

### Phase D - multi-agent chat (design gate first)

- Define roles, engine ownership, per-agent model selection, turn routing,
  cancellation, persistence, and failure states.
- Implement only after the single-model chat surface and memory lifetime are
  stable; do not create fake agent output or hidden background services.

## Acceptance criteria

- All existing Hub UI tests remain green; add tests for language switching,
  empty prompt, first-send auto-load, model-change unload, and no-model action
  targets.
- Japanese capture at 1100x720 and 1440x900 shows no clipped labels, missing
  glyphs, or replacement characters; technical identifiers remain readable.
- Model picker is keyboard-operable and shows full paths on demand.
- A user can import/select/load/generate/unload a model without visiting three
  pages for basic feedback.
- No new external network dependency is introduced without explicit approval.
- Manual verification items stay in `docs/MANUAL_VERIFICATION_QUEUE.md` until a
  human performs them.
