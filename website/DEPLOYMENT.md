# BLAYCE website deployment status

Public target: **https://blayce.f5.si**
Launch form: **Website Preview / Early Access** (not a NEXUS release)

## What is prepared in the repository

- Static bilingual site under `website/`, built with `node website/build.mjs`.
- Real canonical/OGP/sitemap domain: `https://blayce.f5.si`.
- `dist/CNAME` = `blayce.f5.si`.
- `dist/.nojekyll` for GitHub Pages.
- `.github/workflows/pages.yml` builds and deploys **only** `website/dist` to
  GitHub Pages, with the standard `pages: write` / `id-token: write`
  permissions.
- File/link/SEO verification: `node website/verify.mjs`.
- HTTP/404 verification: `node website/verify-http.mjs`.
- No npm dependencies, no analytics, no external scripts.
- Contact uses the existing Google Form URLs unchanged.

## Audit result (2026-12-07)

- Git branch: `development`; HEAD at audit time: `53bf31a`.
- **No git remote is configured** in this workspace.
- No `gh` CLI, `GITHUB_TOKEN`, SSH key, or stored git credential is available.
- No DDNS Now credentials or API token are present in the repository or
  environment.
- DNS: `blayce.f5.si` resolves to an **A record at 118.27.104.166**.
- HTTP port 80 responds with a **308 redirect to HTTPS** from `Server: Caddy`.
- HTTPS port 443 fails with a TLS alert (`TLSV1_ALERT_INTERNAL_ERROR`) even when
  certificate verification is disabled. The server is not successfully
  terminating TLS for this hostname.
- The public IP of this development machine is different from the DNS target, so
  the live Caddy server is remote and cannot be inspected or fixed from here.

Conclusion: the website is ready to publish, but the actual public launch
(GitHub push, Pages enablement, DNS change, HTTPS certificate) is **blocked by
missing remote/credentials and by the existing server's TLS failure**.

## Option A — GitHub Pages (recommended)

1. Create/choose the GitHub repository that will own the site. Keep NEXUS
   source private if desired; the Pages artifact is only `website/dist`.
2. Add the remote and push this branch:
   ```powershell
   git remote add origin git@github.com:<owner>/<repo>.git
   git push -u origin development
   ```
3. In the repository: **Settings → Pages → Source: GitHub Actions**.
4. Run **Actions → deploy-website → Run workflow** (or push a website change).
   The workflow runs both verification scripts before uploading the artifact.
5. In **Settings → Pages → Custom domain**, enter `blayce.f5.si`.
6. At DDNS Now, replace the current A record with the CNAME GitHub shows for
   Pages (`<owner>.github.io`) or GitHub Pages' documented A/AAAA records.
   If GitHub displays a TXT ownership record, add exactly that TXT value.
7. Wait for DNS propagation and certificate issuance. Then enable
   **Enforce HTTPS**.
8. Verify:
   ```powershell
   curl.exe -I https://blayce.f5.si/
   curl.exe -I https://blayce.f5.si/ja/
   curl.exe -I https://blayce.f5.si/sitemap.xml
   curl.exe -I https://blayce.f5.si/no-such-page/
   ```

Do not commit GitHub or DDNS tokens. Use repository/environment secrets only if
a future workflow needs them.

## Option B — existing Caddy server

If the Caddy host at the DNS target is accessible by its owner:

1. Fix the TLS certificate for `blayce.f5.si` first. The current handshake
   returns an internal TLS alert.
2. Copy the contents of `website/dist/` to the site root (include `CNAME` and
   `.nojekyll` only if the host uses them; they are harmless static files).
3. Keep the HTTP→HTTPS redirect.
4. Verify every page, `/assets/*`, `sitemap.xml`, `robots.txt`, and the 404 page.

## Current HTTPS state

**Not working.** Do not announce the site as publicly live until
`https://blayce.f5.si/` returns a valid certificate and HTTP 200.
