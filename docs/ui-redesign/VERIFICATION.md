# UI/UX & Brand Verification

Date: 2026-12-05

## Screenshots

Baseline (before redesign): `docs/ui-redesign/current/`.

Final:

- Dark Chat: `docs/ui-redesign/final/hub-chat.png`
- Generation drawer: `docs/ui-redesign/final/hub-chat-controls.png`
- Minimum 1100x720: `docs/ui-redesign/final/hub-chat-min.png`
- Light theme: `docs/ui-redesign/final/hub-chat-light.png`
- Japanese UI: `docs/ui-redesign/final/hub-chat-ja.png`
- Transcript/Markdown: `docs/ui-redesign/final/hub-chat-transcript.png`
- Models: `docs/ui-redesign/final/hub-models.png`
- Settings: `docs/ui-redesign/final/hub-settings.png`
- Dashboard: `docs/ui-redesign/final/hub-dashboard.png`
- History: `docs/ui-redesign/final/hub-history.png`
- Hardware: `docs/ui-redesign/final/hub-hardware.png`
- Performance: `docs/ui-redesign/final/hub-performance.png`
- Tools: `docs/ui-redesign/final/hub-tools.png`
- Developer API: `docs/ui-redesign/final/hub-developer-api.png`
- Logs: `docs/ui-redesign/final/hub-logs.png`
- About: `docs/ui-redesign/final/hub-about.png`
- Website home: `docs/ui-redesign/new/website-home2.png`
- Contact page: `docs/ui-redesign/new/website-contact.png`
- Installer welcome: `docs/ui-redesign/final/installer-welcome.png`

Capture tool: `scripts/capture-hub.ps1` (PrintWindow + client screenshot),
Chrome headless for website.

## Automated tests

- Windows CTest: **289/289 PASS** (final code).
- Hub UI tests: **9/9 PASS**.
- Hub surface tests: **3/3 PASS + 1 real-model tool-approval E2E PASS**
  (422.7 seconds, Mistral CPU).
- Layout: every visible control fits inside the client rect at 1100x720 on all
  pages.
- Keyboard Tab traversal: static labels skipped; icon buttons retain accessible
  window text.
- Windows icon: `WM_GETICON` big/small present.
- Installer built with the new icon/welcome/header bitmaps; install/recovery
  verification PASS; welcome screenshot captured.
- Model load/generate/unload, history open/delete, API start/stop, Japanese UI,
  first-run onboarding, synthetic DPI tests: all unchanged and passing.

## Website

- Build: 30 pages.
- `verify.mjs`: PASS (30 pages, 6 assets).
- `verify-http.mjs`: PASS (28 routed pages, 6 assets, 404).
- OpenAPI validation: PASS (16 paths / 18 operations / 26 schemas).
- axe-core 4.10.2 on all 30 EN/JA pages: **0 WCAG A/AA violations**.
- 390px mobile: no horizontal overflow; Contact iframe 306 px; mobile nav
  toggle visible.
- New mark and OG image served and verified.
- `serve.mjs` and `verify-http.mjs` serve SVG with `image/svg+xml`.

## Themes and localization

- Dark and light screenshots captured and inspected.
- Japanese strings for the new composer, empty state, prompts, sidebar, and
  status are present.
- Existing Japanese UI test remains passing.
- Minimum window at 1100x720: no control outside client; sidebar model status
  is hidden below 760 px client height to avoid overlap with navigation.

## Brand consistency checklist

| Surface | Mark | Verified |
|---|---|---|
| Hub title bar / taskbar | new multi-size ICO | yes |
| Hub sidebar | same ICO | yes |
| Hub empty state | same ICO at 64 px | yes |
| Installer/uninstaller | same ICO + new bitmaps | installer verification |
| Website favicon | same ICO | yes |
| Website header/footer | `nexus-mark.svg` | yes |
| Website OG image | new banner | yes |
| README | new banner | yes |
| Old blue N / mismatched installer mark | removed | yes |

## Known limitations

- Markdown support covers headings, bold, inline/fenced code, links, bullets,
  and speaker styling. Tables and mathematical notation are displayed as text,
  not rendered as HTML/MathML. RichEdit does not support full Markdown.
- Logged-in competitor applications were not accessed; see `learning/README.md`.
- Human IME/Narrator/DPI/screen-reader acceptance and clean-VM visual review
  remain manual.
- The native app uses GDI owner-draw controls; hover animation and web-style
  blur are intentionally not used.
