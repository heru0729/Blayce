# NEXUS UI/UX & Brand Redesign — Final Report

Date: 2026-12-05
Branch: `development`
Starting HEAD: `4e38153b06c4d9e66ac9ced3a7beb81253711954`

## 1. Result

**Implemented and automatically verified. Human visual/IME/DPI acceptance
remains manual.**

The Hub is now conversation-first rather than a management dashboard. The
generation settings are progressive, the composer integrates model/attach/
settings/send/stop/context, the empty state teaches the product, and the app,
installer, website, favicon, README, taskbar, and empty state use one node-N
mark and one palette.

No Runtime, API, SDK, MCP, model format, session format, settings schema, or
user-data path was changed.

## 2. Brand

### New mark

Rounded ink tile + node-N + aurora gradient (mint → periwinkle → violet).

Assets:

- `branding/nexus-mark.svg`, `nexus-mark-light.svg`, `nexus-banner.svg`
- `branding/png/nexus-mark-16…512.png`
- `hub/nexus.ico` (multi-size ICO: 16/20/24/32/40/48/64/128/256)
- `website/assets/nexus.ico`, `nexus-mark.svg`, `nexus-mark.png`, `og.png`
- `docs/assets/nexus-banner.png`
- `installer/nexus-welcome.bmp`, `installer/nexus-header.bmp`

Consistency fixes:

- Replaced the old blue-N app/sidebar icon.
- Installer and uninstaller now use the same icon and branded welcome/header
  images.
- Website favicon, header/footer mark, and OG image use the same mark.
- README has a branded banner.
- Window icon, taskbar/start menu, Hub empty state, and sidebar use the same ICO.

## 3. Hub redesign

### Navigation

- 244 px rail (72 px collapsed) with brand, new chat, search, and grouped
  destinations.
- Active pill, cyan accent bar, semantic icons, tooltips.
- `Ctrl+N` starts a new chat.
- Sidebar search filters the conversation history.

### Chat

- Conversation-first layout with a large transcript card.
- Branded empty state: icon, "How can I help?", trust copy, three prompt chips.
- Model selector, Browse/Load, attach, generation controls, clear/save,
  context/language, Send, and Stop are integrated around one composer.
- Generation drawer is collapsed by default and opens on demand.
- Copy/Regenerate/Edit/Copy Code are contextual and hidden when empty.
- Markdown rendering now hides formatting markers while preserving the raw text
  (headings, bold, inline code, fenced code, links, bullets, speaker labels).
- Tool approval remains inline; no automatic execution.
- Raw transcript/history compatibility is preserved; saved text is normalized
  to CRLF on write.

### Other pages

- Models: compact list/details/download sections; no bottom clipping.
- Settings and Tools: centered cards.
- History: bottom action row fits at 1100x720.
- Dashboard/Hardware/Performance/API/Logs/About: new tokens, type, spacing,
  status treatment; behavior unchanged.

## 4. Reference study

- Captured public references in `learning/` with source URLs and status.
- Ollama, LM Studio, Claude, Gemini, DeepSeek, and Codex public materials were
  usable; ChatGPT, claude.ai, the Codex product page, and DeepSeek chat were
  blocked/challenged and are labelled as such.
- No logged-in competitor application was accessed.
- No third-party logo/screenshot is shipped in NEXUS assets.
- Detailed analysis: `learning/analysis/design-analysis.md`.
- Decisions: `learning/analysis/nexus-redesign-decisions.md`.

## 5. Verification

- Windows CTest: **289/289 PASS**.
- Hub UI: **9/9 PASS**.
- Hub surface: **3/3 PASS + 1 real-model tool-approval E2E PASS**
  (422.7 seconds, Mistral CPU).
- Minimum 1100x720: every visible control inside the client on every page.
- Dark, light, English, and Japanese screenshots captured and inspected.
- Website: 30 pages; `verify.mjs`/`verify-http.mjs` PASS.
- axe-core on all 30 pages: **0 WCAG A/AA violations**.
- 390 px mobile: no horizontal overflow; Contact iframe 306 px.
- Installer: install/uninstall/reinstall/PATH, recovery, and isolated-profile
  PASS. Welcome page shows the new brand.
- Installer SHA256:
  `DC656A8FF6AF9EA67E0002642D33F0364ED0B4BBE7CFFE2C947EC8C540F92535`
  (the installer ships this report; the hash is kept in the source report and
  release manifest).

Screenshots: `docs/ui-redesign/final/` (baseline in `current/`).
Verification details: `docs/ui-redesign/VERIFICATION.md`.

## 6. Compatibility

Unchanged:

- Runtime inference and backends
- API server, OpenAPI, metrics
- SDKs and MCP
- Model scan/import/load/delete
- Session/history/settings formats and locations
- Existing control IDs and navigation labels used by tests
- Light/dark themes, Japanese UI, PerMonitorV2 DPI, 1100x720 minimum

## 7. Limitations

- Markdown tables and math notation are not rendered as rich tables/MathML;
  they remain readable text.
- Logged-in competitor UIs were not accessed, so the comparison is based on
  public pages/docs only.
- Human IME, Narrator/NVDA, physical DPI, screen-reader, and clean-VM visual
  acceptance remain manual.
- No third-party logo or screenshot was reused as a NEXUS asset.

## 8. Changed areas

- `hub/src/main.cpp`
- `hub/nexus.ico`
- `installer/nexus.nsi`, `installer/nexus-welcome.bmp`,
  `installer/nexus-header.bmp`
- `website/build.mjs`, `website/assets/style.css`, `website/serve.mjs`,
  `website/verify.mjs`, `website/verify-http.mjs`, website assets and dist
- `README.md`
- `branding/*`
- `docs/assets/*`
- `docs/ui-redesign/*`
- `scripts/capture-hub.ps1`

No tag, push, public release, RC artifact change, domain purchase, paid service,
or model download was performed.
