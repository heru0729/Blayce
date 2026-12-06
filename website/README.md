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
  dist/            # generated static output (committed for review)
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
- Mistral-7B-Instruct Q4_K_M is measured (14/17 tool cases); Ollama/LM Studio
  comparison is not done because equal-condition competitors were not installed.
- MCP external-peer tests are described; multi-agent orchestration is not.
- No public download, GitHub URL, contact email, or license URL is invented.
  The `LICENSE` file in the repository is MIT.
- No model download is triggered by the site.

## Deployment

The output is plain static files. The repository includes
`.github/workflows/pages.yml`, which builds `website/dist` and deploys only that
directory to GitHub Pages.

For GitHub Pages + `blayce.f5.si`:

1. Push the repository to a GitHub repository (website source stays private or
   public as chosen; the Pages artifact contains only `website/dist`).
2. In **Settings → Pages**, set **Source: GitHub Actions**.
3. Run the `deploy-website` workflow (or push a relevant commit).
4. Set **Custom domain** to `blayce.f5.si` and wait for the DNS check.
5. Enable **Enforce HTTPS** only after the certificate is issued.

At DDNS Now, point `blayce.f5.si` at GitHub Pages. Use a CNAME to
`<github-owner>.github.io` (the owner is not known until the repository exists),
or GitHub Pages' documented A/AAAA records. If GitHub asks for a TXT ownership
record, add the exact value it displays. Do not commit DDNS or GitHub tokens.

Current environment limitation: this workspace has **no git remote**, no GitHub
CLI/token/SSH credentials, and no DDNS/server credentials. The live host at
`blayce.f5.si` currently returns a TLS internal error on port 443, so public
deployment and HTTPS cannot be completed from here. See
`website/DEPLOYMENT.md` for the exact remaining steps.
