# Learning Image Reference Analysis

Date: 2026-12-03
Scope: all ten images in `learning/`
Purpose: extract concrete UI/UX requirements for NEXUS Hub and the CLI TUI.
Status: reference analysis only. The images are third-party product screenshots;
no bitmap, icon, font, or proprietary layout was copied into NEXUS.

## Why these references are relevant

The images consistently show local-model desktops rather than chat-only web
pages. Their useful ideas are:

- a persistent model/runtime identity, always visible while chatting;
- a quiet conversation surface with actions attached to the current reply;
- a model picker that is searchable and keyboard-friendly;
- server/runtime status separated from generation settings;
- explicit storage, memory, and "what is running" information;
- a first-run path that explains local/private operation before asking for a
  model;
- compact controls with helper text, not unexplained switches.

NEXUS already has the native Win32 shell, page hierarchy, dark/light palette,
model scanning, Runtime worker, API Server page, History page, and benchmark
history. The gap is mostly information architecture and interaction polish, not
the inference backend.

## Image-by-image findings

### 1. `1_fPfiDK1zeC_BaBOvv0CQJg.png` - LM Studio Developer screen

Observed:

- Left navigation rail with Chat, Discover, Developer, Settings, My Models.
- Top model/runtime bar with a persistent model selector.
- Main area split into a narrow configuration column and a wide content area.
- Server status card with a clear red destructive action ("Stop Server").
- Option rows pair a label with a one-line explanation and a switch.
- Loaded-models tab has a purposeful empty state.
- Bottom server log is a monospaced, color-coded console with timestamps,
  levels, endpoints, and paths.
- Bottom status bar exposes resource usage and user mode.

Concrete requirements:

1. Every page should show the active model/runtime near the top, not only in a
   form field.
2. Server state needs a dedicated status card with Start/Stop, bind mode, port,
   and endpoint summary; the action's destructive state must be unmistakable.
3. Configuration rows need label + explanation + control alignment. A bare
   label/switch pair is insufficient for unfamiliar options.
4. Logs/benchmark output should use a monospaced, selectable, color-coded view.
5. Empty states must name the missing object and the next action.

### 2. `image-32.png` - Ollama download page

Observed:

- Centered, single-purpose download page.
- OS selector with a selected card.
- Copyable install command with a copy icon.
- One dominant rounded primary action.
- Minimum-OS requirement directly below the action.
- Generous whitespace and almost no chrome.

Concrete requirements:

1. The first-run/model-missing state should offer one obvious next action:
   import a GGUF, choose a model folder, or open the model catalog.
2. Platform-specific installation guidance should be copyable; do not bury the
   model folder in a settings page on first launch.
3. Primary actions should be visually dominant; secondary and tertiary actions
   should not compete with them.

### 3. `image1_l.png` - floating model picker

Observed:

- Compact floating menu anchored to the composer.
- Header "Models".
- "Default" badge and check mark on the active model.
- Number shortcuts 1-5 for fast selection.
- Hover/selection highlight independent of the check mark.
- Search/filter is available in the related Ollama picker.

Concrete requirements:

1. The Chat model selector should open a searchable picker, not only a native
   combo box with unlabeled rows.
2. Show active/default state and a keyboard shortcut or numbered position.
3. Keep the picker anchored near the composer so selecting a model does not
   navigate away from the conversation.
4. Preserve standard keyboard access: arrows, Enter, Escape, and type-to-filter.

### 4. `images (1).jpg` - minimal empty chat

Observed:

- A single centered character, one-line prompt placeholder, small model pill,
  and circular send button.
- No sidebar or settings unless the user asks for them.
- The model identity lives inside the composer.
- The empty state is calm rather than a large marketing panel.

Concrete requirements:

1. The first Chat screen should be usable before a model is loaded: explain the
   missing model once and expose load/import actions without a wall of controls.
2. The composer should retain a compact model chip and a clear send affordance.
3. Avoid duplicating the same model selector in three separate places on the
   Chat page.

### 5. `images (2).jpg` - NebulaLLM settings

Observed:

- Dense but grouped Settings page with cards.
- Server URL plus Save and Test Connection.
- Default model, system prompt, and explicit Save Settings.
- System information card with versions, endpoint, model count, theme, and
  message style.
- Right-side status card: connected pill, server version, active model,
  running models, local models, disk usage, refresh.
- Cyan accent reserved for actions and live status.

Concrete requirements:

1. Settings should be grouped as Runtime, Models/Storage, Appearance, and
   Diagnostics; a flat form is hard to scan.
2. Connection/status information belongs in a separate card with a refresh
   action.
3. Show model count, loaded model, storage size, and process status in one
   place.
4. Destructive changes and connection tests need explicit result text.

### 6. `images (3).jpg` - three-pane code chat workspace

Observed:

- Narrow primary rail, conversation list, main transcript, and right inspector.
- Folder/chat tree with selected conversation.
- Code blocks with their own background and copy affordances.
- Right inspector for session/system/model parameters.
- Context usage and token metadata near the composer.
- Model selector and edit action in the top bar.
- Dark surface hierarchy: rail, list, transcript, cards, code blocks.

Concrete requirements:

1. A conversation navigator should remain available while chatting; History
   should not be only a separate page.
2. Assistant replies need per-message actions, not one global action row.
3. Code blocks need a distinct surface, copy, and preserved whitespace.
4. Runtime parameters and context usage belong in an inspector that can be
   hidden, not permanently squeezed beside the transcript on small windows.
5. Show token/context metadata near the current turn.

### 7. `images (4).jpg` - LM Studio dark chat

Observed:

- Chat tree on the left with folders and selected chat.
- Model pill in the top bar.
- Flat messages with role labels and assistant model attribution.
- A reply action row (regenerate, copy, edit, delete).
- Large multi-line composer with attach button.
- "Creating reply" status near the top of the transcript.
- Bottom resource bar with RAM/CPU/GPU values.

Concrete requirements:

1. Keep message headers lightweight and readable; full bubbles are optional,
   but role and model attribution must be clear.
2. Put actions on the message they affect and reveal them on focus/hover.
3. Show streaming state at the transcript, not only in a distant status line.
4. Keep the composer border/focus state obvious and allow multi-line input.
5. Surface measured resource values; do not fabricate GPU utilization.

### 8. `images.jpg` - LM Studio Japanese chat

Observed:

- Japanese navigation and chat-list labels ("チャット一覧") mixed with product
  and model names left in English.
- Japanese prompt and response with bullets and paragraph spacing.
- Assistant model name above the response.
- Token throughput, finish reason, and action icons below the response.
- "Context is 13.25% full" below the composer.
- Composer placeholder remains English in the reference; NEXUS should localize
  the placeholder and helper text.
- Technical values (model IDs, tokens/s) remain Latin/numeric.

Concrete requirements:

1. Localize navigation, page titles, helper text, buttons, statuses, empty
   states, validation, and accessibility names.
2. Do not translate model filenames, backend identifiers, API paths, or units.
3. Japanese text must wrap by display width, not byte count; preserve full-width
   punctuation and avoid replacement characters.
4. IME composition must not submit on the Enter used to confirm candidates.
5. Show context usage and finish reason in the chat surface.

### 9. `images.png` - Ollama model picker over composer

Observed:

- Dark composer with a model pill.
- Popup above the composer with a search field ("Find model...").
- Scrollable model list with strong row hit areas.
- Other composer controls: web/search mode, "Turbo" mode, model picker, send.
- Empty background and centered brand mark keep attention on the input.

Concrete requirements:

1. The model picker needs search and a scrollable list; long GGUF filenames must
   ellipsize with a full-path tooltip.
2. Model switching must clearly state that the current model will be unloaded
   and that the next send reloads the selected model.
3. Do not hide load errors inside a dropdown.

### 10. `StorageReview-Ollama-Desktop-First-Launch.webp` - first-launch welcome

Observed:

- Centered logo and short value proposition.
- Three value bullets: connect apps, switch models, data stays local.
- One full-width primary Continue button.
- Small progress indicator.
- Light, low-density layout with no model form yet.

Concrete requirements:

1. First launch should explain local/private operation in three short points,
   then provide one Continue action.
2. Do not force model-folder selection before the user understands what the app
   does.
3. Put optional folder/model setup on the next step, not in the welcome copy.

## Consolidated requirement set for NEXUS

### Must have for the next UI phase

- Japanese/English language setting with auto-detection on Windows and a
  restart-safe persisted preference.
- Searchable model picker with active/default state, full-path tooltip, and
  explicit unload/reload messaging.
- Chat surface with role/model attribution, per-message actions, code-block
  styling, streaming state, and context/token metadata.
- Persistent conversation navigation or a collapsible History rail in Chat.
- Model/runtime status card with active model, backend, context, memory, and
  load/unload actions.
- Settings grouped into cards with explicit Save and test/refresh results.
- First-run and no-model states that offer Import, Choose folder, and Open model
  catalog as primary paths.
- Keyboard and accessibility support for every new custom surface.

### Should have

- Offline model catalog with hardware-based recommendation and a clear
  "not downloaded" state.
- Memory manager showing loaded model/KV/weights, process working set, and an
  explicit unload action.
- Multi-agent conversation setup with visible roles, per-agent model/status,
  and no hidden background service.
- Context-usage meter and warning before truncation.
- Hover/focus-revealed message actions and copy-code controls.

### Must not do

- Do not copy third-party artwork, icons, fonts, or exact layouts.
- Do not show estimated VRAM/GPU utilization as measured data.
- Do not add network catalog/download calls without explicit approval.
- Do not replace the native control stack or add a web view solely for styling.
- Do not mark real-terminal, IME, Narrator, or physical-DPI checks as automated.

## Mapping to NEXUS pages

| Reference pattern | NEXUS page | Current state | Next action |
|---|---|---|---|
| Persistent model/runtime bar | Chat | model form row | add compact active-model chip and status |
| Searchable model picker | Chat/Models | native combo + list | add searchable picker over existing model store |
| Chat tree | Chat | History page only | add collapsible conversation rail |
| Per-message actions | Chat | global action row | attach actions to last/each reply |
| Status card | API/Settings | form + status text | split status into card |
| Grouped settings | Settings | flat rows | card groups + explicit save result |
| Model catalog | Models | import/download URL only | offline catalog/recommendation design |
| Memory manager | Hardware/Chat | metrics only | explicit unload + model/KV breakdown |
| First-run value props | Welcome | TaskDialog command links | add concise welcome surface |
| Japanese labels | all | English only | add persisted language setting |
