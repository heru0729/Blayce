# Phase 0 — NEXUS UI/Brand Audit

Date: 2026-12-05
Branch: `development`
Baseline: `4e38153` (clean tree before this redesign)

## Method

- Read the Hub implementation (`hub/src/main.cpp`, tests, resources, installer).
- Captured the running Hub at 1320x860 and 1100x720 using
  `scripts/capture-hub.ps1` (PrintWindow, client-only).
- Audited the website header/footer, favicon/OG assets, and README brand.
- Ran the existing Hub UI/surface tests before changes to establish a baseline.
- Compared public reference material captured in `learning/`.

Baseline screenshots are in `docs/ui-redesign/current/`:

- `hub-chat.png`
- `hub-dashboard.png`
- `hub-models.png`
- `hub-settings.png`
- `hub-history.png`
- `hub-hardware.png`
- `hub-developer-api.png`
- `hub-performance.png`
- `hub-tools.png`
- `hub-logs.png`
- `hub-about.png`

## Concrete findings

### Brand

1. The app icon is an old blue tile with a white/gray "N".
2. The website uses a separate CSS gradient "N" inside a rounded tile.
3. The installer uses the same `hub/nexus.ico`, but the design is visually
   unrelated to the website mark.
4. The README has no brand banner or mark.
5. The sidebar draws a third, simplified blue tile with an "N".
6. The window icon, taskbar/start-menu icon, installer/uninstaller icon, website
   favicon, website header/footer, and README are not one system.
7. The website palette is violet/blue; the Hub palette is a different blue; the
   installer has no palette.

### Information architecture

1. Eleven destinations have equal visual weight in the sidebar.
2. Chat shows a permanent "Model & Runtime" card and a permanent "Generation"
   right rail, leaving a small transcript for the primary task.
3. The Chat composer puts Copy/Regenerate/Edit/Copy Code, Send/Stop, Clear/Save,
   status, context, and model controls in separate rows and columns.
4. The empty state is text-only ("Start a conversation") and does not teach the
   product or offer a starting point.
5. Models, Settings, History, Hardware, and API pages use the same
   label-left/control-right form at full width, which reads as a management tool
   rather than a product.
6. On small screens the bottom action rows of History/Hardware/Models can be
   clipped or crowd the client edge.
7. The Models page shows a long path in a status line and truncates it with
   ellipsis and stray dots.
8. Status text uses long backend strings in the header and truncates mid-word.
9. Section labels are uppercase everywhere, reducing hierarchy.
10. Button labels are inconsistent in scale (`Browse...`, `Use in Chat`, `Copy
    Code`, icon-less actions) and are not visually grouped by intent.

### Visual system

1. Dark palette is near-black with a saturated blue accent; light theme has a
   different blue.
2. Border-heavy panels, 8-12 px radii, and 1 px outlines create a dense, boxed
   look.
3. Typography is small (8-10 pt) and lacks a clear display/body/meta scale.
4. The sidebar icon set uses several unrelated Segoe MDL2 glyphs; several are
   semantically wrong (History showed a gear, for example).
5. There is no persistent model status near the composer.
6. There is no brand presence in the main content.
7. The window title bar is native dark, but the app's content and icon feel
   detached from it.

### Interaction

1. Empty Chat has no example prompts.
2. The prompt is a plain multiline EDIT with a visible scrollbar, not a modern
   composer.
3. No file attachment affordance.
4. Generation options cannot be collapsed; they consume attention permanently.
5. Model selection is at the top of a card, far from the send action.
6. There is no chat search in the sidebar.
7. Copy/regenerate actions are visible before a conversation exists.
8. Loading a model appends a technical string to the transcript and leaves the
   empty state visible, mixing system status with conversation content.

### Accessibility / platform

1. The existing tests require stable control IDs and navigation button labels.
2. Focus outlines exist, but the icon-only actions introduced later must retain
   accessible names.
3. Minimum window size is 1100x720. The redesign must keep every visible control
   inside the client rect on every page.
4. Per-monitor V2 DPI is enabled; all layout must remain DPI-scaled.
5. Light theme, Japanese UI, keyboard Tab traversal, synthetic DPI changes, API
   start/stop, model load/generate, history open/delete, and first-run dialog
   are covered by tests.

## Baseline test state

- `nexus_hub_ui_tests`: 9/9 passed before redesign (with a local test model).
- `nexus_hub_surface_tests`: 3/3 + 1 real-model test skipped without env.
- Full Windows CTest at the previous release checkpoint: 289/289.

## Audit conclusion

A partial restyle is insufficient. The Hub needs a conversation-first
information architecture, a single composer, progressive disclosure of
generation settings, a real empty state, a unified brand mark, and a consistent
dark/light token system — while preserving control IDs, data formats, runtime
behavior, and UI tests.
