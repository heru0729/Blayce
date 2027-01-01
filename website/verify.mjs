import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.dirname(fileURLToPath(import.meta.url));
const dist = path.join(root, "dist");
const pages = [
  "",
  "products",
  "products/runtime",
  "products/gui",
  "products/api-server",
  "features",
  "download",
  "performance",
  "developers",
  "explorer",
  "docs",
  "roadmap",
  "changelog",
  "about",
  "privacy",
  "terms",
  "contact",
  "works",
  "tools",
  "game-lab",
  "game-lab/nearest-station",
  "game-lab/device-guess",
  "game-lab/rakugaki-ken",
  "game-lab/kyou-no-eki",
  "game-lab/typing-kuse",
  "game-lab/route-guess",
  "game-lab/kuni-ate",
  "game-lab/japan-map-puzzle",
  "game-lab/if-world",
  "game-lab/trainsworld-mod",
  "game-lab/desktop-tanken",
  "game-lab/iro-chigai",
  "game-lab/pittari-10",
  "tools/iso-boot-pc",
  "tools/char-counter",
  "tools/password",
  "tools/json-formatter",
  "tools/color-converter",
  "tools/unit-converter",
  "tools/pomodoro",
  "tools/roulette",
  "tools/encoder",
  "tools/image-resizer",
  "tools/metronome",
  "tools/age-calculator",
  "tools/date-calculator",
  "tools/percentage-calculator",
  "tools/bmi-calculator",
  "tools/stopwatch",
  "tools/dice",
  "tools/uuid-generator",
  "tools/regex-tester",
  "tools/hash-generator",
  "tools/timestamp-converter",
  "tools/loan-calculator",
  "tools/aspect-ratio",
  "tools/countdown",
  "tools/text-diff",
  "tools/markdown-table",
  "tools/case-converter",
  "tools/random-picker",
  "tools/world-clock",
  "tools/era-converter",
  "tools/tip-calculator",
  "tools/tax-calculator",
  "tools/tsubo-calculator",
  "tools/eto-calculator",
  "tools/cron-parser",
  "tools/css-gradient",
  "tools/color-palette",
  "tools/image-compressor",
  "tools/csv-json",
  "tools/password-strength",
  "tools/dummy-text",
  "tools/barcode-generator",
  "tools/amidakuji",
  "tools/image-mosaic",
  "tools/exif-viewer",
  "tools/text-to-speech",
  "tools/voice-recorder",
  "tools/jwt-decoder",
  "tools/yaml-json",
  "tools/base-converter",
  "tools/markdown-preview",
  "tools/qr-reader",
  "tools/color-blind-simulator",
  "tools/screen-ruler",
  "tools/typing-test",
  "tools/reaction-test",
  "tools/memory-game",
  "tools/minesweeper",
  "tools/sudoku",
  "tools/calendar-maker",
  "tools/fortune",
  "tools/text-replacer",
  "tools/list-cleaner",
  "tools/reading-time",
  "tools/shoe-size-converter",
  "tools/download-time-calculator",
  "tools/sleep-calculator",
  "tools/slug-generator",
  "tools/prime-checker",
];
const failures = [];
const check = (condition, message) => {
  if (!condition) failures.push(message);
};

function fileFor(lang, pagePath) {
  const dir = lang === "ja" ? path.join(dist, "ja") : dist;
  if (!pagePath) return path.join(dir, "index.html");
  return path.join(dir, pagePath, "index.html");
}

function resolveLocal(fromFile, href) {
  const clean = href.split("#")[0].split("?")[0];
  if (!clean) return fromFile;
  if (/^[a-z]+:/i.test(clean) || clean.startsWith("//")) return null;
  let target;
  if (clean.startsWith("/")) {
    target = path.join(dist, clean.replace(/^\/+/, ""));
  } else {
    target = path.resolve(path.dirname(fromFile), clean);
  }
  if (clean.endsWith("/")) target = path.join(target, "index.html");
  return target;
}

function checkLinks(file, label, html) {
  const ids = new Set(
    [...html.matchAll(/\sid="([^"]+)"/g)].map((match) => match[1]));
  for (const match of html.matchAll(/href="([^"]+)"/g)) {
    const href = match[1];
    if (href.startsWith("#")) {
      check(ids.has(href.slice(1)), `${label}: missing anchor ${href}`);
      continue;
    }
    if (href.startsWith("mailto:") || href.startsWith("tel:")) continue;
    const target = resolveLocal(file, href);
    if (target === null) continue;
    check(fs.existsSync(target),
          `${label}: broken link ${href} -> ${target}`);
  }
  for (const match of html.matchAll(/src="([^"]+)"/g)) {
    const target = resolveLocal(file, match[1]);
    if (target === null) continue;
    check(fs.existsSync(target),
          `${label}: broken asset ${match[1]}`);
  }
}

for (const lang of ["en", "ja"]) {
  for (const pagePath of pages) {
    const file = fileFor(lang, pagePath);
    const label = `${lang}/${pagePath || "home"}`;
    check(fs.existsSync(file), `${label}: missing file`);
    if (!fs.existsSync(file)) continue;
    const html = fs.readFileSync(file, "utf8");
    check(html.includes(`<html lang="${lang}">`), `${label}: lang`);
    check(/<title>[^<]+<\/title>/.test(html), `${label}: title`);
    check(/<meta name="description" content="[^"]+"/.test(html),
          `${label}: description`);
    check(/rel="canonical" href="https:\/\//.test(html),
          `${label}: canonical`);
    check(/property="og:title" content="[^"]+"/.test(html),
          `${label}: og:title`);
    check(/property="og:image" content="[^"]+"/.test(html),
          `${label}: og:image`);
    check(/name="twitter:card" content="summary_large_image"/.test(html),
          `${label}: twitter card`);
    check(html.includes('rel="alternate" hreflang="ja"'),
          `${label}: ja alternate`);
    check(html.includes('rel="alternate" hreflang="en"'),
          `${label}: en alternate`);
    // SEO: description present and not a stub, structured data parses,
    // breadcrumb everywhere except home, VideoGame on game pages.
    const descMatch = html.match(/<meta name="description" content="([^"]+)"/);
    check(descMatch && [...descMatch[1]].length >= 30,
          `${label}: description too short`);
    const ldBlocks = [...html.matchAll(
      /<script type="application\/ld\+json">([\s\S]*?)<\/script>/g)];
    for (const block of ldBlocks) {
      try { JSON.parse(block[1]); }
      catch { check(false, `${label}: ld+json parse`); }
    }
    if (pagePath) {
      check(html.includes('"@type":"BreadcrumbList"'),
            `${label}: breadcrumb ld`);
    }
    if (pagePath.startsWith("game-lab/")) {
      check(html.includes('"@type":"VideoGame"'),
            `${label}: VideoGame ld`);
    }
    if (pagePath === "game-lab" || pagePath === "tools" ||
        pagePath === "works") {
      check(html.includes('"@type":"ItemList"'), `${label}: ItemList ld`);
    }
    check(!html.includes("undefined"), `${label}: literal undefined`);
    check(!html.includes("NaN"), `${label}: literal NaN`);
    // Allowed external scripts: the AdMax switching tag (ads), the
    // Google Analytics gtag.js tag and the Google AdSense tag,
    // exactly once per page.
    const gaCount = (html.match(
      /googletagmanager\.com\/gtag\/js\?id=G-6CG10ZPVW3/g) || []).length;
    check(gaCount === 1, `${label}: GA tag count ${gaCount}`);
    const adsenseCount = (html.match(
      /pagead2\.googlesyndication\.com\/pagead\/js\/adsbygoogle\.js\?client=ca-pub-9619368699008291/g) || []).length;
    check(adsenseCount === 1, `${label}: AdSense tag count ${adsenseCount}`);
    const htmlWithoutAllowed = html
      .replace(/<script src="https:\/\/adm\.shinobi\.jp\/o\/[a-f0-9]+"><\/script>/g, "")
      .replace(/<script async src="https:\/\/www\.googletagmanager\.com\/gtag\/js\?id=G-6CG10ZPVW3"><\/script>/g, "")
      .replace(/<script async src="https:\/\/pagead2\.googlesyndication\.com\/pagead\/js\/adsbygoogle\.js\?client=ca-pub-9619368699008291" crossorigin="anonymous"><\/script>/g, "");
    check(!/<script[^>]+src="https?:/.test(htmlWithoutAllowed),
          `${label}: external script dependency`);
    check(!/<link[^>]+href="https?:[^"]*stylesheet/.test(html),
          `${label}: external stylesheet dependency`);
    checkLinks(file, label, html);
    if (pagePath === "contact") {
      check(html.includes(
              "https://docs.google.com/forms/d/e/1FAIpQLScdN6D25VTEMAvp0nkEiqIKmIoQ0ThbqGcr7lAdiER8zUIpWg/viewform?embedded=true"),
            `${label}: Google Form embed URL`);
      check(html.includes(
              "https://docs.google.com/forms/d/1bnFIaZDYyrVpOX0qhVZ7AogHoUDwyEsbxmZD6qA4pbw/viewform"),
            `${label}: Google Form direct URL`);
      check(/<iframe[^>]+title="[^"]+"/.test(html),
            `${label}: iframe title`);
      check(html.includes('target="_blank"') &&
            html.includes('rel="noopener noreferrer"'),
            `${label}: external link rel`);
      check(html.includes('id="contact-form"'),
            `${label}: contact form container`);
    }
    if (pagePath === "explorer") {
      check(html.includes('id="api-endpoint"') &&
            html.includes('id="api-send"') &&
            html.includes('id="api-response"'),
            `${label}: explorer controls`);
    }
  }

  const notFound = lang === "ja"
    ? path.join(dist, "ja", "404.html")
    : path.join(dist, "404.html");
  check(fs.existsSync(notFound), `${lang}: 404 missing`);
  if (fs.existsSync(notFound)) {
    const html = fs.readFileSync(notFound, "utf8");
    check(html.includes('name="robots" content="noindex,follow"'),
          `${lang}: 404 noindex`);
    check(html.includes(`<html lang="${lang}">`), `${lang}: 404 lang`);
    // Served at arbitrary unknown URLs: assets must be root-absolute or
    // the page renders without CSS at deep paths.
    check(html.includes('href="/assets/style.css"'),
          `${lang}: 404 stylesheet absolute path`);
    check(!/(?:href|src)="(?:\.\.\/)*assets\//.test(html),
          `${lang}: 404 no relative asset paths`);
    check((html.match(/googletagmanager\.com\/gtag\/js\?id=G-6CG10ZPVW3/g)
            || []).length === 1,
          `${lang}: 404 GA tag count`);
    checkLinks(notFound, `${lang}/404`, html);
  }
}

const requiredAssets = ["style.css", "app.js", "og.png", "blayce.ico",
                        "favicon-32x32.png",
                        "favicon-16x16.png", "apple-touch-icon.png"];
for (const asset of requiredAssets) {
  check(fs.existsSync(path.join(dist, "assets", asset)),
        `asset missing: ${asset}`);
}
check(fs.existsSync(path.join(dist, "sitemap.xml")), "sitemap missing");
check(fs.existsSync(path.join(dist, "robots.txt")), "robots missing");
check(fs.existsSync(path.join(dist, "openapi.json")), "openapi missing");
check(fs.existsSync(path.join(dist, "install.ps1")), "install.ps1 missing");
if (fs.existsSync(path.join(dist, "install.ps1"))) {
  const installer = fs.readFileSync(path.join(dist, "install.ps1"), "utf8");
  check(installer.includes("NEXUS install failed"), "install.ps1 content");
  check(installer.includes("# NEXUS distribution: unified-cli"),
        "install.ps1 distribution marker");
  check(installer.includes(
          "24fdc1b02e067f121d57193df9c35174d9e0de7a0b9a299b0f6eadccaf05681a"),
        "install.ps1 blocked-hash guard");
  check(installer.includes("installation is suspended"),
        "install.ps1 suspension message");
}
for (const lang of ["en", "ja"]) {
  const download = fileFor(lang, "download");
  if (!fs.existsSync(download)) continue;
  const html = fs.readFileSync(download, "utf8");
  check(!/not a public release|has not been published|No public installer/i.test(html),
        `${lang}/download: stale unpublished wording`);
  check(html.includes("NEXUS 2.0.0"), `${lang}/download: release version`);
  check(html.includes("# NEXUS distribution: unified-cli"),
        `${lang}/download: distribution marker check`);
  check(html.includes("\\s+NEXUS-windows-x64"), `${lang}/download: SHA regex`);
  check(html.includes("\\.zip"), `${lang}/download: escaped ZIP suffix`);
  check(!html.includes("available in checksums.txt"),
        `${lang}/download: SHA fallback text`);
}
check(fs.existsSync(path.join(dist, "CNAME")), "CNAME missing");
check(fs.existsSync(path.join(dist, ".nojekyll")), ".nojekyll missing");
if (fs.existsSync(path.join(dist, "CNAME"))) {
  check(fs.readFileSync(path.join(dist, "CNAME"), "utf8").trim() ===
          "blayce.f5.si", "CNAME domain");
}
{
  const home = fs.readFileSync(path.join(dist, "index.html"), "utf8");
  check(home.includes("https://blayce.f5.si"), "home canonical domain");
  check(home.includes("BLAYCE"), "home BLAYCE brand");
  check(!home.includes("nexus.example"), "home placeholder domain");
}
if (fs.existsSync(path.join(dist, "openapi.json"))) {
  try {
    const spec = JSON.parse(
      fs.readFileSync(path.join(dist, "openapi.json"), "utf8"));
    check(spec.openapi === "3.1.0", "openapi version");
    check(Object.keys(spec.paths || {}).length >= 10, "openapi paths");
    check(!!spec.components?.securitySchemes?.BearerAuth,
          "openapi bearer auth");
  } catch (error) {
    check(false, `openapi parse: ${error.message}`);
  }
}
if (fs.existsSync(path.join(dist, "sitemap.xml"))) {
  const sitemap = fs.readFileSync(path.join(dist, "sitemap.xml"), "utf8");
  check(sitemap.includes("<urlset"), "sitemap urlset");
  check((sitemap.match(/<loc>/g) || []).length === pages.length * 2 + 1,
        "sitemap page count");
  check(sitemap.includes("https://blayce.f5.si/livia/"),
        "sitemap includes livia");
}
if (fs.existsSync(path.join(dist, "robots.txt"))) {
  const robots = fs.readFileSync(path.join(dist, "robots.txt"), "utf8");
  check(robots.includes("Sitemap:"), "robots sitemap");
}
check(!fs.existsSync(path.join(dist, "ja", "ja")), "nested ja path");
// ISO Boot PC moved Game Lab -> Special Tools: old URL redirects, new
// page is a WebApplication (not VideoGame), lab no longer lists it.
for (const lang of ["en", "ja"]) {
  const redirect = fileFor(lang, "game-lab/iso-boot-pc");
  check(fs.existsSync(redirect), `${lang}: iso old URL redirect exists`);
  if (fs.existsSync(redirect)) {
    const html = fs.readFileSync(redirect, "utf8");
    check(html.includes(lang === "ja" ? "/ja/tools/iso-boot-pc/" : "/tools/iso-boot-pc/"),
          `${lang}: iso redirect target`);
  }
  const iso = fs.readFileSync(fileFor(lang, "tools/iso-boot-pc"), "utf8");
  check(iso.includes('"@type":"WebApplication"'), `${lang}: iso WebApplication ld`);
  check(!iso.includes('"@type":"VideoGame"'), `${lang}: iso not VideoGame ld`);
  const lab = fs.readFileSync(fileFor(lang, "game-lab"), "utf8");
  check(!lab.includes("iso-boot-pc"), `${lang}: game lab no iso card`);
  const toolsIndex = fs.readFileSync(fileFor(lang, "tools"), "utf8");
  check(toolsIndex.includes("tools/iso-boot-pc") || toolsIndex.includes("iso-boot-pc/"),
        `${lang}: tools index lists iso`);
  check(toolsIndex.includes(lang === "ja" ? "特殊ツール" : "Special Tools"),
        `${lang}: special tools category`);
}

if (failures.length) {
  console.error(`Website verification FAILED (${failures.length})`);
  for (const failure of failures.slice(0, 50)) {
    console.error(`- ${failure}`);
  }
  process.exit(1);
}
console.log(`Website verification PASSED (${pages.length * 2 + 2} pages, `
            + `${requiredAssets.length} assets)`);
