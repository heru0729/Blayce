# UI/UX & Brand Implementation

## Hub

### Navigation rail

- 244 px expanded / 72 px collapsed.
- Brand icon from the same multi-size ICO as the EXE.
- `+ New chat` primary action (Ctrl+N), search field, grouped destinations.
- Active state uses an accent-dim pill and a 3 px cyan bar.
- Corrected semantic icons: chat bubble, folder, history, home, hardware,
  speed, tools, settings, code, page, info.

### Chat

- Conversation-first layout with a full-width transcript card.
- Branded empty state: 64 px mark, "How can I help?", trust line, three prompt
  chips that fill the composer.
- Markdown renderer preserves raw text (so history/Copy Code remain compatible)
  while hiding markers and styling headings, bold, inline code, fenced code,
  links, bullets, and speaker labels.
- Composer: borderless multiline prompt, model selector, Browse/Load, attach,
  generation drawer toggle, clear/save icon buttons, context/language, Send,
  Stop.
- Generation settings drawer contains backend, GPU layers, threads, context,
  temperature, top-p, max tokens, seed, template, and system prompt.
- Transcript actions are hidden when empty and contextual when a conversation
  exists.
- Tool approval remains inline; no automatic execution.

### Other pages

- Models: list and details retained; compact download card fully visible at the
  minimum window size.
- Settings and Tools: centered cards.
- History: list and bottom actions fit at 1100x720.
- Dashboard, Hardware, Performance, API, Logs, About: new palette, type,
  radius, and status treatment; behavior unchanged.

## Brand

- New node-N mark: `branding/nexus-mark.svg`.
- Multi-size ICO: `hub/nexus.ico` (16, 20, 24, 32, 40, 48, 64, 128, 256).
- Installer icon, welcome bitmap, header bitmap: unified.
- Website favicon, header/footer mark, and OG image: unified.
- README banner: `docs/assets/nexus-banner.png`.
- App window icon, taskbar/start menu, empty state, sidebar: same mark.

## Compatibility

Unchanged:

- Runtime/API/SDK/MCP behavior
- Model scan/import/load/delete
- Settings schema and user-data paths
- Session/history text format (raw markdown is preserved in saved transcripts)
- Existing control IDs and navigation labels used by UI tests
- Light/dark theme and Japanese localization
- 1100x720 minimum and PerMonitorV2 DPI

## Files

- `hub/src/main.cpp` — layout, palette, brand rendering, composer, search,
  generation drawer, markdown renderer, save normalization.
- `hub/nexus.ico` — new multi-size icon.
- `installer/nexus.nsi`, `installer/nexus-welcome.bmp`,
  `installer/nexus-header.bmp`.
- `website/build.mjs`, `website/assets/style.css`, `website/assets/nexus.ico`,
  `website/assets/nexus-mark.svg`, `website/assets/og.png`, `website/serve.mjs`.
- `README.md`, `docs/assets/nexus-banner.png`.
- `scripts/capture-hub.ps1` — repeatable client screenshot capture.
