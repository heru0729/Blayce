# BLAYCE Official Website

Static, dependency-free bilingual site for BLAYCE and its product NEXUS.

- Brand: **BLAYCE**
- Product: **NEXUS**
- Public site: **https://blayce.f5.si**
- Launch form: **Website Preview / Early Access** (not a NEXUS release)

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
  dist/            # generated static output (not committed; built by Actions)
  assets/          # CSS, JS, og.png, nexus.ico
  serve.mjs        # local static preview
  verify.mjs       # file/link/SEO checks
  verify-http.mjs  # HTTP smoke test
```

## Languages and URLs

- English: `/`, `/products/`, `/features/`, `/download/`, ...
- Japanese: `/ja/`, `/ja/products/`, `/ja/features/`, `/ja/download/`, ...
- Required legal and product pages: Home, Products, Features, Documentation,
  Developer, API Explorer, Download status, Contact, About, Privacy Policy, Terms
  of Service, Roadmap, Changelog.
- Each page has `hreflang` alternates and a language switch.
- The English home page redirects to `ja/` when the browser language is
  Japanese and the user has not manually selected a language.
- Manual selection is stored in `localStorage` and wins on later visits.

## SEO / OGP

- Per-page title/description/canonical
- Open Graph and Twitter cards
- `sitemap.xml`, `robots.txt`, favicon, 404
- JSON-LD SoftwareApplication on the home page
- No external font/script dependency
- Canonical/OGP base is `https://blayce.f5.si`
- `CNAME` contains `blayce.f5.si`; `.nojekyll` is generated for GitHub Pages

## Content policy

- Only implemented features are shown as available.
- Experimental APIs are labelled Experimental.
- Planned features are labelled Planned.
- Performance figures separate tiny-model and real Mistral measurements with
  explicit limits.
- Mistral-7B-Instruct Q4_K_M prompt-based tool calling was measured at 17/17
  in the documented test set; this is not a native tool-token claim.
- MCP external-peer tests are described; multi-agent orchestration is not.
- No public download, GitHub URL, contact email, or license URL is invented.
  The `LICENSE` file in the repository is MIT.
- No model download is triggered by the site.

## Deployment

The site is **live** at **https://blayce.f5.si** (GitHub Pages, GitHub Actions).
`https://heru0729.github.io/Blayce/` also returns the same site.

- `.github/workflows/pages.yml` builds `website/dist`, runs both verification
  scripts, and deploys only that directory to GitHub Pages.
- `CNAME` is `blayce.f5.si`; DDNS Now points it to `heru0729.github.io` by CNAME.
- HTTPS is valid and HSTS is enabled.
- The GitHub Pages source is **GitHub Actions**.

The generated `website/dist/` directory is intentionally excluded from Git.
The Pages workflow builds it from `website/build.mjs`, runs both verification
scripts, and deploys the generated output. After a website change, push to
`development` (or run `deploy-website`) and verify the live URLs. Do not commit
DDNS or GitHub tokens. See
`website/DEPLOYMENT.md` for current status and maintenance steps.
