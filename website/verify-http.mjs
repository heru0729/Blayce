import fs from "node:fs";
import http from "node:http";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.dirname(fileURLToPath(import.meta.url));
const dist = path.join(root, "dist");
const pages = [
  "", "products", "products/runtime", "products/gui",
  "products/api-server", "features", "download", "performance", "developers",
  "explorer", "docs", "roadmap", "changelog", "about", "privacy", "terms",
  "contact",
];

const types = {
  ".html": "text/html; charset=utf-8",
  ".css": "text/css; charset=utf-8",
  ".js": "text/javascript; charset=utf-8",
  ".png": "image/png",
  ".svg": "image/svg+xml",
  ".ico": "image/x-icon",
  ".xml": "application/xml; charset=utf-8",
  ".txt": "text/plain; charset=utf-8",
  ".json": "application/json; charset=utf-8",
};

const server = http.createServer((request, response) => {
  const urlPath = decodeURIComponent((request.url || "/").split("?")[0]);
  let target = path.join(dist, urlPath.replace(/^\/+/, ""));
  if (urlPath.endsWith("/")) target = path.join(target, "index.html");
  if (!target.startsWith(dist) || !fs.existsSync(target) ||
      fs.statSync(target).isDirectory()) {
    const notFound = urlPath.startsWith("/ja/")
      ? path.join(dist, "ja", "404.html")
      : path.join(dist, "404.html");
    response.writeHead(404, { "Content-Type": types[".html"] });
    response.end(fs.readFileSync(notFound));
    return;
  }
  response.writeHead(200, {
    "Content-Type": types[path.extname(target)] || "application/octet-stream",
  });
  response.end(fs.readFileSync(target));
});

const failures = [];
await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
const port = server.address().port;
const base = `http://127.0.0.1:${port}`;

for (const lang of ["en", "ja"]) {
  for (const pagePath of pages) {
    const url = lang === "ja" ? `/ja/${pagePath}${pagePath ? "/" : ""}`
                               : `/${pagePath}${pagePath ? "/" : ""}`;
    const response = await fetch(base + url);
    const body = await response.text();
    if (response.status !== 200 ||
        !body.includes(`<html lang="${lang}">`) ||
        !body.includes('<meta name="description"')) {
      failures.push(`${url}: status=${response.status}`);
    }
  }
}

const assets = ["/assets/style.css", "/assets/app.js",
                "/assets/og.png", "/assets/blayce.ico",
                "/assets/blayce-logo.png",
                "/openapi.json", "/sitemap.xml", "/robots.txt", "/CNAME"];
for (const asset of assets) {
  const response = await fetch(base + asset);
  if (response.status !== 200) failures.push(`${asset}: ${response.status}`);
}
const missing = await fetch(base + "/no-such-page/");
if (missing.status !== 404) failures.push(`404: ${missing.status}`);

await new Promise((resolve) => server.close(resolve));

if (failures.length) {
  console.error(`HTTP verification FAILED (${failures.length})`);
  failures.forEach((failure) => console.error(`- ${failure}`));
  process.exit(1);
}
console.log(`HTTP verification PASSED (${pages.length * 2} pages, `
            + `${assets.length} assets, 404)`);
