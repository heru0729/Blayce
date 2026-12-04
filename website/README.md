# NEXUS Official Website

Static, dependency-free bilingual site for NEXUS.

## Build

```powershell
node website/build.mjs
```

Output: `website/dist/`

## Preview

```powershell
node website/serve.mjs
# http://127.0.0.1:4173/
```

## Verify

```powershell
node website/verify.mjs       # files, links, SEO/OGP, sitemap, assets
node website/verify-http.mjs  # HTTP status for every page/asset/404
```

The site is independent of CMake and the NEXUS binaries. Node is only used for
generation and verification; there are no npm dependencies.

## Structure

```text
website/
  build.mjs        # bilingual page generator
  dist/            # generated static output (committed for review)
  assets/          # CSS, JS, og.png, nexus.ico
  serve.mjs        # local static preview
  verify.mjs       # file/link/SEO checks
  verify-http.mjs  # HTTP smoke test
```

## Languages and URLs

- English: `/`, `/products/`, `/performance/`, ...
- Japanese: `/ja/`, `/ja/products/`, ...
- Each page has `hreflang` alternates and a language switch.
- The English home page redirects to `/ja/` when the browser language is
  Japanese and the user has not manually selected a language.
- Manual selection is stored in `localStorage` and wins on later visits.

## SEO / OGP

- Per-page title/description/canonical
- Open Graph and Twitter cards
- `sitemap.xml`, `robots.txt`, favicon, 404
- JSON-LD SoftwareApplication on the home page
- No external font/script dependency

`https://nexus.example` is a deliberately reserved placeholder base URL. Replace
it in `build.mjs` (`BASE`) when a real domain is approved. Do not treat the
placeholder as a live URL.

## Content policy

- Only implemented features are shown as available.
- Experimental APIs are labelled Experimental.
- Planned features are labelled Planned.
- Performance figures separate tiny-model and real Mistral measurements with
  explicit limits.
- Mistral-7B-Instruct Q4_K_M is measured (14/17 tool cases); Ollama/LM Studio
  comparison is not done because equal-condition competitors were not installed.
- MCP external-peer tests are described; multi-agent orchestration is not.
- No public download, GitHub URL, contact email, or license URL is invented.
  The `LICENSE` file in the repository is MIT.
- No model download is triggered by the site.

## Deployment

The output is plain static files and can be hosted on GitHub Pages,
Cloudflare Pages, or any static host. Deployment, DNS, and domain purchase are
not performed in this phase and require explicit approval.
