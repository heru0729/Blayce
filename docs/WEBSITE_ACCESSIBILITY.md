# Website Accessibility and Browser Verification

Date: 2026-12-05
Pages: 30 static pages (EN/JA, including Contact, Explorer, and localized 404s)
Tooling: Chrome 158 headless, axe-core 4.10.2, site served from
`website/serve.mjs`.

Phase 4 re-ran the audit after adding the real Mistral performance table,
Contact pages, the API Explorer, and updating the status text. The
`/developers/` API table exposed a new `scrollable-region-focusable` violation;
every `.table-wrap` is now focusable with `tabindex="0"` and uses the existing
visible focus outline. The focused table can be scrolled from the keyboard.

## axe-core results

Audited pages (all 30, including EN and JA):

- `/`, `/ja/`
- `/products/`, `/products/hub/`, `/products/runtime/`, `/products/cli/`,
  `/products/api-server/` and their `/ja/` counterparts
- `/performance/`, `/developers/`, `/explorer/`, `/docs/`, `/roadmap/`,
  `/changelog/`, `/about/`, `/contact/` and their `/ja/` counterparts
- `/404.html`, `/ja/404.html`

Result: **0 WCAG 2.0/2.1 A/AA violations** on every page. Pass counts were
19-25 rules per page. `color-contrast` remains **incomplete** for elements on
gradient backgrounds (the tool cannot determine the effective background); this
requires visual/manual confirmation. The code-comment contrast violation found
on `/developers/` was fixed (`#8fa0b8`), the decorative TUI preview now has
`role="img"`, and the scrollable performance/API tables now have keyboard
access. The Contact page was checked for the Google Form embed URL, iframe
title, direct external link, and fallback text.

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

- `innerWidth`, document width, and body width were all 390 on `/`, `/contact/`,
  `/explorer/`, `/developers/`, and `/docs/`.
- The Contact iframe width was 306 px and did not overflow.
- No horizontal page overflow was found after adding `overflow-x: clip` and
  `min-width: 0` to grid/content containers.
- Mobile navigation opened, with `aria-expanded="true"`.
- Desktop and narrow screenshots were inspected locally.

## Not verified

- Manual screen-reader walkthrough (Narrator/NVDA).
- Human contrast judgment over gradients.
- Real mobile devices and Safari/Firefox.
- Social-network OG preview endpoints.
- The placeholder domain `https://nexus.example` is not a deployed origin.
