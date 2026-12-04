# Website Accessibility and Browser Verification

Date: 2026-12-05
Pages: 28 static pages (EN/JA + localized 404s)
Tooling: Chrome 158 headless, axe-core 4.10.2, site served from
`website/serve.mjs`.

Phase 4 re-ran the audit after adding the real Mistral performance table and
updating the status/changelog text. The `/developers/` API table exposed a new
`scrollable-region-focusable` violation; every `.table-wrap` is now focusable
with `tabindex="0"` and uses the existing visible focus outline. The focused
table can be scrolled from the keyboard.

## axe-core results

Audited pages:

- `/`
- `/ja/`
- `/developers/`
- `/ja/performance/`
- `/docs/`
- `/contact/`
- `/about/`
- `/products/api-server/`
- `/missing-page/` (localized 404)

Result: **0 WCAG 2.0/2.1 A/AA violations** on every page. Pass counts were
21-24 rules per page. `color-contrast` remains **incomplete** for elements on
gradient backgrounds (the tool cannot determine the effective background); this
requires visual/manual confirmation. The code-comment contrast violation found
on `/developers/` was fixed (`#8fa0b8`), the decorative TUI preview now has
`role="img"`, and the scrollable performance/API tables now have keyboard
access.

## Metadata and assets

- Home title/lang/canonical/hreflang: correct.
- header/main/footer landmarks: present.
- `nav` accessible name: present.
- Skip link: present and focused first.
- Images without `alt`: 0.
- Buttons without an accessible name: 0.
- OG image loads at **1200x630** (`/assets/og.png`).
- JSON-LD `SoftwareApplication` present on home.
- `robots.txt`, `sitemap.xml`, localized 404s verified by `verify.mjs` and
  `verify-http.mjs`.

## Keyboard

Headless Tab traversal from the document reached:

1. Skip link
2. Brand/home
3. Products
4. Performance
5. Developers
6. Docs
7. Roadmap

Each focused element had a solid computed outline. The mobile menu exposes
`aria-expanded` and opens/closes correctly.

## Responsive

At 390×844:

- `innerWidth`, document width, and body width were all 390.
- No overflowing elements were found.
- Mobile navigation opened, with `aria-expanded="true"`.
- Desktop and narrow screenshots were inspected locally.

## Not verified

- Manual screen-reader walkthrough (Narrator/NVDA).
- Human contrast judgment over gradients.
- Real mobile devices and Safari/Firefox.
- Social-network OG preview endpoints.
- The placeholder domain `https://nexus.example` is not a deployed origin.
