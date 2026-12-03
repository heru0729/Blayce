# NEXUS Hub UI Redesign and UI Audit

Date: 2026-12-03
Scope: NEXUS Hub in the development branch after RC.8; RC.9 adds synthetic DPI checks.

## Reference and direction

The redesign used the local reference images under `learning/` (LM Studio,
Ollama, Nebula, and Jan-style desktop layouts) as visual guidance only. The
implementation remains native Win32/C++ with RichEdit and common controls; no
web view, Electron, Qt, or new GUI dependency was introduced.

The target was a calm, dark-first desktop tool with a persistent navigation
rail, a clear model bar, a conversation inspector, flat bordered surfaces, and
an explicit light theme. Feature-only or fake controls were not added.

## Problems found before the redesign

The audit used 1440x900 and 1100x720 window captures in a live desktop session.

| Area | Problem |
|---|---|
| Theme | List and header controls rendered with a white system background inside the dark window. |
| Chat | Twelve runtime/sampling fields were compressed into two top rows; labels clipped at the minimum width. |
| Hierarchy | No page title or short description; every screen started directly with controls. |
| Navigation | Sidebar selected state was a flat rectangle; collapsed labels were single letters. |
| Chat empty state | Empty transcript was indistinguishable from a rendering failure. |
| Long content | Chat copy actions competed with the status text; `Copy Reply` clipped at narrow width. |
| API Server | No UI page for starting/stopping the installed server, selecting a model, or copying a key. |
| Appearance | No light theme or persisted appearance setting. |
| Lists | Native headers and selected rows used light system colors; no custom row presentation. |
| Onboarding | First launch was a plain message box rather than a guided setup dialog. |
| Model details | Read-only output used the same proportional font and raw border as normal input. |
| Resize | Fixed minimum-width layout had clipped labels and no responsive inspector split. |

## Implemented design

### Shell

- 224 px navigation rail with a brand mark, page icons, selected pill, version
  and local-runtime footer.
- Page header with title, one-line description, and a divider.
- A responsive two-column Chat layout: conversation/composer on the left,
  generation inspector on the right.
- Minimum window 1100x720 logical pixels; layout is recalculated on resize and
  `WM_DPICHANGED`.
- Native Windows 11 rounded-corner hint and dark title bar where supported.

### Design system

- Palette-driven dark and light themes, persisted in `settings.ini`.
- Consistent 8/12 px radii, 8/16/24 px spacing, and one accent color.
- Custom owner-drawn buttons with primary, secondary, danger, and ghost states.
  Disabled state is visually distinct from enabled state.
- Custom list headers and rows; headers and selected rows follow the active
  theme instead of system colors.
- Page sections use labels and cards; no renderer is used for HTML.

### Pages

1. **Chat**: model bar, backend/GPU controls, transcript with highlighted user
   turns and paragraph spacing, copy/regenerate/edit actions, prompt composer,
   streaming stats, empty state, generation inspector (threads, context,
   temperature, top-p, max tokens, seed, template, system).
2. **Models**: themed installed-model table, details, import/delete/use/open
   folder, direct-URL download with progress and checksum.
3. **Hardware**: CPU, RAM, Vulkan, and local/shared GPU budget report.
4. **Benchmarks**: settings, measured result, recent runs.
5. **Settings**: storage, runtime defaults, dark/light appearance, save status.
6. **History**: themed saved-conversation table, open/delete/new/export.
7. **API Server**: start/stop the installed `nexus-server.exe`, choose model,
   loopback or LAN bind, port, backend, generated/copyable API key, endpoint
   reference, and TLS/LAN warning.

### States and accessibility

- Loading, success, warning, and error status text use semantic colors.
- Chat has a real empty state (“Start a conversation”).
- All interactive controls are native child windows with text labels and
  keyboard tab stops; no custom hit-testing-only buttons were introduced.
- `Enter` sends, `Shift+Enter` inserts a newline, `Escape` requests stop, and
  Tab traversal is routed through `IsDialogMessageW` for the custom top-level
  window. Enter is ignored while an IME composition is active.
- The prompt starts empty and the selected model loads on the first Send.
- Core UI text can be English or Japanese from the persisted language setting;
  the next restart applies a changed language.
- Hardware exposes `Unload Model` so loaded weights/KV memory can be released
  without closing Hub.
- Long model names and paths are clipped or wrapped without changing layout.
- First run uses a TaskDialog with “Start chatting” and “Choose model folders”
  actions instead of a blocking information-only message.

## Verification

Automated, final development build:

- `HubSettingsTest`: 5/5 PASS, including dark/light round-trip and Unicode
  `NEXUS_HUB_DATA_DIR`.
- `HubUiTest`: 9/9 PASS:
  - navigation/history open/delete and transcript control;
  - minimum-window bounds on all seven pages;
  - synthetic 125/150/200% DPI changes;
  - long transcript/code-fence and long Japanese model-filename coverage;
  - first-run onboarding dialog;
  - real model load and generation through the Hub Runtime;
  - API Server page start/stop with generated key and status transitions;
  - long Japanese model filename and model-delete confirmation;
  - keyboard tab chain excludes static labels and includes the prompt, Clear,
    and API Server navigation controls;
  - numeric big/small icon handles are installed;
  - Japanese core Chat labels and empty prompt under `NEXUS_HUB_LANG=ja`;
  - Hardware Unload releases the engine.
- Visual inspection: dark and light captures at 1440x900; dark capture at
  1100x720. The API page start/stop path was exercised against the installed
  server process; health 200, no-key 401, key 200 were observed.

## Remaining manual checks

- Physical per-monitor DPI transitions at 100/125/150/200%, including dragging
  between monitors and mixed-DPI setups.
- Narrator/UI Automation pass, keyboard-only full walkthrough, and Japanese IME
  composition in the prompt/system fields.
- Subjective visual acceptance of the final candidate on Windows 11.
- LAN firewall prompts and a second-machine API test through a real TLS proxy.

These are tracked in `docs/MANUAL_VERIFICATION_QUEUE.md` as MVQ-03 and MVQ-04.
