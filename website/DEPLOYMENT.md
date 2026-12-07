# BLAYCE website deployment status

Public target: **https://blayce.f5.si**
Launch form: **Website Preview / Early Access** (not a NEXUS release)
Status: **LIVE** (verified 2026-12-07)

## Current public state

- `https://blayce.f5.si/` — **HTTP 200**, valid HTTPS, HSTS enabled
- `https://heru0729.github.io/Blayce/` — **HTTP 200**
- GitHub Pages source: **GitHub Actions**
- `deploy-website` workflow: builds `website/dist`, runs `website/verify.mjs`
  and `website/verify-http.mjs`, and publishes only that artifact
- Custom domain: `blayce.f5.si` (`CNAME` in `website/dist`)
- DNS at DDNS Now: **CNAME `blayce.f5.si` → `heru0729.github.io`**
- Bilingual English/Japanese site: 38 generated pages
- The owner's AdMax footer integration and `ads.txt` are preserved

## What is in the repository

- `website/build.mjs` — static bilingual generator
- `website/dist/` — generated output, including `CNAME` and `.nojekyll`
- `.github/workflows/pages.yml` — Pages build/deploy
- `website/verify.mjs` — files, links, SEO, OGP, CNAME, domain checks
- `website/verify-http.mjs` — every page, asset, and 404 over HTTP
- No npm dependencies, no analytics, no external scripts
- Contact uses the existing Google Form URLs unchanged

## Maintenance

1. Edit `website/build.mjs` / `website/assets/`.
2. Run `node website/build.mjs`.
3. Run `node website/verify.mjs` and `node website/verify-http.mjs`.
4. Commit and push to `development`, or run the `deploy-website` workflow.
5. Verify `https://blayce.f5.si/`, `/ja/`, `/sitemap.xml`, and a 404.

Do not commit DDNS or GitHub tokens. DNS/domain changes are repository-owner
operations. Pages custom-domain and HTTPS settings are already configured.
