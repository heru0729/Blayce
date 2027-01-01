import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { tools } from "./tools/index.mjs";

const root = path.dirname(fileURLToPath(import.meta.url));
const dist = path.join(root, "dist");
const BASE = "https://blayce.f5.si";
const BRAND = "BLAYCE";
const PRODUCT = "NEXUS";
const PUBLIC_URL = "https://blayce.f5.si";
const VERSION = "2.0.0";
const CONTACT_FORM_URL =
  "https://docs.google.com/forms/d/1bnFIaZDYyrVpOX0qhVZ7AogHoUDwyEsbxmZD6qA4pbw/viewform";
const CONTACT_FORM_EMBED_URL =
  "https://docs.google.com/forms/d/e/1FAIpQLScdN6D25VTEMAvp0nkEiqIKmIoQ0ThbqGcr7lAdiER8zUIpWg/viewform?embedded=true";

// Google Analytics (GA4), shared measurement ID with textimg.net.
// Loaded async so it never blocks page or game start.
const GA_MEASUREMENT_ID = "G-6CG10ZPVW3";
const GA_TAG = `  <!-- Google tag (gtag.js) -->
  <script async src="https://www.googletagmanager.com/gtag/js?id=${GA_MEASUREMENT_ID}"></script>
  <script>
    window.dataLayer = window.dataLayer || [];
    function gtag(){dataLayer.push(arguments);}
    gtag('js', new Date());
    gtag('config', '${GA_MEASUREMENT_ID}');
  </script>`;

// Google AdSense (site review / ads), loaded async in every page head.
const ADSENSE_TAG = `  <script async src="https://pagead2.googlesyndication.com/pagead/js/adsbygoogle.js?client=ca-pub-9619368699008291" crossorigin="anonymous"></script>`;

const ADMAX_SWITCH_TAG = "https://adm.shinobi.jp/o/52f2816e695957123a2cb503b6c58889";
const ADMAX_SWITCH_TAG_TOP = "https://adm.shinobi.jp/o/2dddf435edcd257fec53a8222fabfee6";

// One AdMax switching tag per slot; the same tag must never appear twice
// on a page (fixed banner div ID / single window.admaxbanner global).
function adSlot(lang, tag, extraClass = "") {
  return `    <div class="admax-slot${extraClass ? ` ${extraClass}` : ""}" data-ad-label="${t(lang, "Advertisement", "広告")}" role="complementary" aria-label="${t(lang, "Advertisement", "広告")}">
      <div class="admax-fallback" style="display:none">${t(lang,
        "An ad should have appeared here \uD83E\uDD7A<br>BLAYCE runs on ad revenue. We would be grateful if you could turn off your ad blocker for this site.",
        "\u3053\u3053\u306B\u306F\u5E83\u544A\u304C\u8868\u793A\u3055\u308C\u308B\u306F\u305A\u3067\u3057\u305F\uD83E\uDD7A<br>BLAYCE\u306F\u5E83\u544A\u53CE\u76CA\u3067\u904B\u55B6\u3057\u3066\u3044\u307E\u3059\u3002\u3088\u304B\u3063\u305F\u3089\u5E83\u544A\u30D6\u30ED\u30C3\u30AF\u3092\u30AA\u30D5\u306B\u3057\u3066\u3082\u3089\u3048\u308B\u3068\u5B09\u3057\u3044\u3067\u3059\u3002")}</div>
      <script src="${tag}"></script>
    </div>`;
}

// Game pages do not load app.js, so the no-fill fallback needs its own
// copy of the same logic (gentle note inside the slot after 8s, hidden
// again if an ad arrives late). Never a full-screen overlay.
const AD_FALLBACK_SCRIPT = `<script>
(function () {
  var slot = document.querySelector(".admax-slot--game");
  if (!slot) return;
  var fb = slot.querySelector(".admax-fallback");
  function hasAd() {
    for (var i = 0; i < slot.children.length; i++) {
      var el = slot.children[i];
      if (el.tagName === "SCRIPT" || el === fb) continue;
      if (el.offsetHeight > 0) return true;
      if (el.querySelector && el.querySelector("iframe,img,ins,object,embed,video")) return true;
    }
    return false;
  }
  new MutationObserver(function () {
    if (hasAd()) fb.style.display = "none";
  }).observe(slot, { childList: true, subtree: true, attributes: true });
  var elapsed = 0;
  var timer = setInterval(function () {
    elapsed += 3000;
    if (hasAd()) fb.style.display = "none";
    else if (elapsed >= 8000) fb.style.display = "block";
    if (elapsed >= 180000) clearInterval(timer);
  }, 3000);
})();
</script>`;

const t = (lang, en, ja) => (lang === "ja" ? ja : en);
const esc = (value) =>
  String(value).replace(/[&<>"']/g, (c) => ({
    "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;",
  })[c]);

const navItems = [
  { key: "works", path: "works", en: "Works", ja: "作品" },
  { key: "tools", path: "tools", en: "Tools", ja: "ツール集" },
  { key: "gamelab", path: "game-lab", en: "Game Lab", ja: "ゲーム研究所" },
  { key: "products", path: "products", en: "NEXUS", ja: "NEXUS" },
  { key: "contact", path: "contact", en: "Contact", ja: "お問い合わせ" },
];

const pages = [
  { key: "home", path: "", nav: "", en: "BLAYCE — Works & Tools by Heru", ja: "BLAYCE — Heruの作品とツール集" },
  { key: "products", path: "products", nav: "products", en: "Products — NEXUS", ja: "製品 — NEXUS" },
  { key: "runtime", path: "products/runtime", nav: "products", en: "NEXUS Runtime", ja: "NEXUS Runtime" },
  { key: "gui", path: "products/gui", nav: "products", en: "NEXUS Web GUI", ja: "NEXUS Web GUI" },
  { key: "api", path: "products/api-server", nav: "products", en: "NEXUS API Server", ja: "NEXUS API Server" },
  { key: "features", path: "features", nav: "products", en: "Features — NEXUS", ja: "機能 — NEXUS" },
  { key: "download", path: "download", nav: "products", en: "Download — NEXUS", ja: "ダウンロード — NEXUS" },
  { key: "performance", path: "performance", nav: "products", en: "Performance — NEXUS", ja: "性能 — NEXUS" },
  { key: "developers", path: "developers", nav: "products", en: "Developers — NEXUS", ja: "開発者 — NEXUS" },
  { key: "explorer", path: "explorer", nav: "products", en: "API Explorer — NEXUS", ja: "API Explorer — NEXUS" },
  { key: "docs", path: "docs", nav: "products", en: "Documentation — NEXUS", ja: "ドキュメント — NEXUS" },
  { key: "roadmap", path: "roadmap", nav: "products", en: "Roadmap — NEXUS", ja: "ロードマップ — NEXUS" },
  { key: "changelog", path: "changelog", nav: "", en: "Changelog — NEXUS", ja: "変更履歴 — NEXUS" },
  { key: "about", path: "about", nav: "", en: "About BLAYCE and NEXUS", ja: "BLAYCEとNEXUSについて" },
  { key: "privacy", path: "privacy", nav: "", en: "Privacy Policy — BLAYCE", ja: "プライバシーポリシー — BLAYCE" },
  { key: "terms", path: "terms", nav: "", en: "Terms of Service — BLAYCE", ja: "利用規約 — BLAYCE" },
  { key: "contact", path: "contact", nav: "contact", en: "Contact BLAYCE", ja: "BLAYCE お問い合わせ" },
  { key: "works", path: "works", nav: "works", en: "Works — BLAYCE", ja: "作品 — BLAYCE" },
  { key: "tools", path: "tools", nav: "tools", en: "Free Browser Tools — BLAYCE", ja: "無料ブラウザツール集 — BLAYCE" },
  { key: "gamelab", path: "game-lab", nav: "gamelab", ogImage: "og-game-lab.png", en: "BLAYCE Game Lab — Free Browser Games", ja: "Blayceゲーム研究所｜無料ブラウザゲーム集 — BLAYCE" },
  { key: "nearest-station", path: "game-lab/nearest-station", nav: "gamelab", ogImage: "og-nearest-station.png", en: "Guess My Nearest Station — BLAYCE Game Lab", ja: "最寄駅当てゲーム｜質問で最寄り駅を当てる無料ブラウザゲーム" },
  { key: "device-guess", path: "game-lab/device-guess", nav: "gamelab", ogImage: "og-device-guess.png", en: "Guess My Device — BLAYCE Game Lab", ja: "端末あてゲーム｜スマホの機種を当てる無料ブラウザゲーム" },
  { key: "rakugaki-ken", path: "game-lab/rakugaki-ken", nav: "gamelab", ogImage: "og-rakugaki-ken.png", en: "Doodle Prefecture — BLAYCE Game Lab", ja: "落書き県当て｜都道府県の形を描いて当てる無料クイズ" },
  { key: "kyou-no-eki", path: "game-lab/kyou-no-eki", nav: "gamelab", ogImage: "og-kyou-no-eki.png", en: "Station of the Day — BLAYCE Game Lab", ja: "今日の駅｜毎日1駅を当てるデイリー駅当てクイズ" },
  { key: "typing-kuse", path: "game-lab/typing-kuse", nav: "gamelab", ogImage: "og-typing-kuse.png", en: "Typing Habit Diagnosis — BLAYCE Game Lab", ja: "タイピング癖診断｜打鍵のリズムでタイプを診断" },
  { key: "kuni-ate", path: "game-lab/kuni-ate", nav: "gamelab", ogImage: "og-kuni-ate.png", en: "Guess the Country — BLAYCE Game Lab", ja: "国当て｜国の形シルエットクイズと落書き国当て" },
  { key: "route-guess", path: "game-lab/route-guess", nav: "gamelab", ogImage: "og-route-guess.png", en: "Route Guess — BLAYCE Game Lab", ja: "路線当て｜路線の形で何線か当てる鉄道クイズ" },
  { key: "japan-map-puzzle", path: "game-lab/japan-map-puzzle", nav: "gamelab", ogImage: "og-japan-map-puzzle.png", en: "Japan Map Puzzle — BLAYCE Game Lab", ja: "日本地図パズル｜都道府県ピースをはめる無料パズル" },
  { key: "if-world", path: "game-lab/if-world", nav: "gamelab", ogImage: "og-if-world.png", en: "IF World Simulator — BLAYCE Game Lab", ja: "IF世界シミュレーター｜AI指示で歴史を変える世界シミュレーション" },
  { key: "trainsworld-mod", path: "game-lab/trainsworld-mod", nav: "gamelab", ogImage: "og-trainsworld-mod.png", en: "Trainsworld MOD — BLAYCE Game Lab", ja: "Trainsworld MOD｜空港・港・マルチプレイ付き鉄道経営ゲーム" },
  { key: "desktop-tanken", path: "game-lab/desktop-tanken", nav: "gamelab", ogImage: "og-desktop-tanken.png", en: "Desktop Explorer — BLAYCE Game Lab", ja: "デスクトップ探検｜消えた持ち主のPCを掘る推理ゲーム" },
  { key: "iro-chigai", path: "game-lab/iro-chigai", nav: "gamelab", ogImage: "og-iro-chigai.png", en: "Spot the Odd Color — BLAYCE Game Lab", ja: "色ちがい探し｜1枚だけ色がちがうタイルを探す60秒ゲーム" },
  { key: "pittari-10", path: "game-lab/pittari-10", nav: "gamelab", ogImage: "og-pittari-10.png", en: "Exactly 10 Seconds — BLAYCE Game Lab", ja: "ぴったり10秒｜時計が見えない状態で10.00秒に止めるゲーム" },
  { key: "iso-boot-pc", path: "tools/iso-boot-pc", nav: "tools", ogImage: "og-iso-boot-pc.png", en: "ISO Boot PC — BLAYCE Special Tools", ja: "ISOブートPC｜ブラウザでISOからOSを起動する特殊ツール" },
  ...tools.map((tool) => ({
    key: tool.slug,
    path: `tools/${tool.slug}`,
    nav: "tools",
    en: tool.title.en,
    ja: tool.title.ja,
  })),
];

function urlFor(lang, pagePath) {
  const prefix = lang === "ja" ? "/ja/" : "/";
  if (!pagePath) return prefix;
  return `${prefix}${pagePath}/`;
}

function fileFor(lang, pagePath) {
  const dir = lang === "ja" ? path.join(dist, "ja") : dist;
  if (!pagePath) return path.join(dir, "index.html");
  return path.join(dir, pagePath, "index.html");
}

function assetBaseForFile(file) {
  const here = path.dirname(file);
  const relative = path
    .relative(here, path.join(dist, "assets"))
    .split(path.sep)
    .join("/");
  return relative ? `${relative}/` : "./";
}

function relFor(fromLang, fromPath, toLang, toPath) {
  const from = urlFor(fromLang, fromPath);
  const to = urlFor(toLang, toPath);
  let relative = path.posix.relative(from, to);
  if (!relative) relative = ".";
  if (!relative.endsWith("/")) relative += "/";
  return relative;
}

function badge(status, lang) {
  const labels = {
    available: t(lang, "Available", "利用可能"),
    experimental: t(lang, "Experimental", "実験的"),
    planned: t(lang, "Planned", "予定"),
    notimplemented: t(lang, "Not implemented", "未実装"),
  };
  return `<span class="badge ${status}">${labels[status] || status}</span>`;
}

function layout(lang, page, description, body, options = {}) {
  const canonical = `${BASE}${urlFor(lang, page.path)}`;
  const linkPath = options.linkPath ?? page.path;
  // The 404 page is served at arbitrary unknown URLs, so every asset and
  // navigation link on it must be root-absolute; relative paths would
  // resolve against the missing URL and lose the CSS.
  const assets = options.absolutePaths
    ? "/assets/"
    : assetBaseForFile(options.outputFile || fileFor(lang, page.path));
  const nav = navItems.map((item) => {
    const href = options.absolutePaths
      ? urlFor(lang, item.path)
      : relFor(lang, linkPath, lang, item.path);
    const current = item.key === page.nav ? ' aria-current="page"' : "";
    return `<a href="${href}"${current}>${t(lang, item.en, item.ja)}</a>`;
  }).join("\n        ");
  const switchEn = options.absolutePaths
    ? urlFor("en", linkPath)
    : relFor(lang, linkPath, "en", linkPath);
  const switchJa = options.absolutePaths
    ? urlFor("ja", linkPath)
    : relFor(lang, linkPath, "ja", linkPath);
  const langSwitch = `
      <div class="lang-switch" role="group" aria-label="${t(lang, "Language", "言語")}">
        <a href="${switchEn}" hreflang="en"${lang === "en" ? ' aria-current="true"' : ""}>EN</a>
        <a href="${switchJa}" hreflang="ja"${lang === "ja" ? ' aria-current="true"' : ""}>日本語</a>
      </div>`;
  const toolForLd = tools.find((item) => item.slug === page.key);
  const gameForLd = labGames.find((item) => item.slug === page.key);
  const specialToolForLd = specialTools.find((item) => item.slug === page.key);
  const ldScripts = [];
  const addLd = (obj) => ldScripts.push(
    `  <script type="application/ld+json">${JSON.stringify(obj)}</script>`);
  const siteLd = { "@type": "WebSite", name: "BLAYCE", url: BASE + "/" };
  if (page.key === "home") {
    addLd({
      "@context": "https://schema.org", ...siteLd,
      alternateName: t(lang, "BLAYCE — Works & Tools by Heru", "BLAYCE — Heruの作品とツール集"),
      inLanguage: lang,
      publisher: { "@type": "Organization", name: "BLAYCE", url: BASE + "/" },
      description,
    });
  }
  if (toolForLd) {
    addLd({
      "@context": "https://schema.org", "@type": "WebApplication",
      name: toolForLd.title[lang].replace(/ — BLAYCE.*$/, ""),
      url: canonical, description,
      applicationCategory: "UtilitiesApplication", operatingSystem: "Any",
      browserRequirements: "Requires JavaScript",
      offers: { "@type": "Offer", price: "0", priceCurrency: "JPY" },
      inLanguage: lang, isPartOf: siteLd,
    });
  }
  if (specialToolForLd) {
    addLd({
      "@context": "https://schema.org", "@type": "WebApplication",
      name: t(lang, specialToolForLd.en, specialToolForLd.ja),
      url: canonical, description,
      image: `${BASE}/assets/${page.ogImage || "og.png"}`,
      applicationCategory: "UtilitiesApplication", operatingSystem: "Any",
      browserRequirements: "Requires JavaScript",
      offers: { "@type": "Offer", price: "0", priceCurrency: "JPY" },
      inLanguage: lang, isPartOf: siteLd,
      publisher: { "@type": "Organization", name: "BLAYCE", url: BASE + "/" },
    });
  }
  if (gameForLd) {
    addLd({
      "@context": "https://schema.org", "@type": "VideoGame",
      name: t(lang, gameForLd.en, gameForLd.ja),
      url: canonical, description,
      image: `${BASE}/assets/${page.ogImage || "og.png"}`,
      gamePlatform: "Web browser", operatingSystem: "Any",
      applicationCategory: "Game", browserRequirements: "Requires JavaScript",
      offers: { "@type": "Offer", price: "0", priceCurrency: "JPY" },
      inLanguage: "ja", isPartOf: siteLd,
      publisher: { "@type": "Organization", name: "BLAYCE", url: BASE + "/" },
    });
  }
  if (page.key === "gamelab" || page.key === "tools" || page.key === "works") {
    const items = page.key === "gamelab"
      ? labGames.map((g) => ({ name: t(lang, g.en, g.ja), url: BASE + urlFor(lang, `game-lab/${g.slug}`) }))
      : page.key === "tools"
        ? [...tools.map((tool) => ({ name: tool.title[lang].replace(/ — BLAYCE.*$/, ""), url: BASE + urlFor(lang, `tools/${tool.slug}`) })),
           ...specialTools.map((tool) => ({ name: t(lang, tool.en, tool.ja), url: BASE + urlFor(lang, `tools/${tool.slug}`) }))]
        : [
            { name: "TextImg", url: "https://textimg.net" },
            { name: "NEXUS", url: BASE + urlFor(lang, "products") },
          ];
    addLd({
      "@context": "https://schema.org", "@type": "ItemList",
      name: page[lang], url: canonical,
      itemListElement: items.map((item, i) => ({
        "@type": "ListItem", position: i + 1, name: item.name, url: item.url })),
    });
  }
  if (["products", "download", "runtime", "gui", "api"].includes(page.key)) {
    addLd({
      "@context": "https://schema.org", "@type": "SoftwareApplication",
      name: "NEXUS", url: BASE + urlFor(lang, "products"), description,
      applicationCategory: "DeveloperApplication", operatingSystem: "Windows",
      softwareVersion: VERSION,
      offers: { "@type": "Offer", price: "0", priceCurrency: "JPY" },
      inLanguage: lang, isPartOf: siteLd,
    });
  }
  if (page.key !== "home" && page.key !== "404") {
    const crumbs = [{ name: "BLAYCE", item: BASE + urlFor(lang, "") }];
    if (toolForLd || specialToolForLd) crumbs.push({ name: t(lang, "Tools", "ツール集"), item: BASE + urlFor(lang, "tools") });
    else if (gameForLd) crumbs.push({ name: t(lang, "Game Lab", "ゲーム研究所"), item: BASE + urlFor(lang, "game-lab") });
    else if (page.path.startsWith("products/")) crumbs.push({ name: "NEXUS", item: BASE + urlFor(lang, "products") });
    crumbs.push({ name: page[lang], item: canonical });
    addLd({
      "@context": "https://schema.org", "@type": "BreadcrumbList",
      itemListElement: crumbs.map((c, i) => ({
        "@type": "ListItem", position: i + 1, name: c.name, item: c.item })),
    });
  }
  const structured = ldScripts.length ? "\n" + ldScripts.join("\n") : "";
  return `<!doctype html>
<html lang="${lang}">
<head>
${GA_TAG}
${ADSENSE_TAG}
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1${options.fullscreen ? ", viewport-fit=cover" : ""}">
  <title>${esc(page[lang])}</title>
  <meta name="description" content="${esc(description)}">
  <meta name="theme-color" content="#ffffff">
  <meta name="robots" content="${options.noindex ? "noindex,follow" : "index,follow"}">
  <link rel="canonical" href="${canonical}">
  <link rel="alternate" hreflang="en" href="${BASE}${urlFor("en", page.path)}">
  <link rel="alternate" hreflang="ja" href="${BASE}${urlFor("ja", page.path)}">
  <link rel="alternate" hreflang="x-default" href="${BASE}${urlFor("en", page.path)}">
  <link rel="preconnect" href="https://www.googletagmanager.com">
  <link rel="dns-prefetch" href="https://adm.shinobi.jp">
  <link rel="icon" href="${assets}blayce.ico" sizes="any">
  <link rel="icon" type="image/png" sizes="32x32" href="${assets}favicon-32x32.png">
  <link rel="icon" type="image/png" sizes="16x16" href="${assets}favicon-16x16.png">
  <link rel="apple-touch-icon" sizes="180x180" href="${assets}apple-touch-icon.png">
  <link rel="stylesheet" href="${assets}style.css">
  <meta property="og:type" content="website">
  <meta property="og:site_name" content="BLAYCE">
  <meta property="og:title" content="${esc(page[lang])}">
  <meta property="og:description" content="${esc(description)}">
  <meta property="og:url" content="${canonical}">
  <meta property="og:image" content="${BASE}/assets/${page.ogImage || "og.png"}">
  <meta property="og:image:width" content="1200">
  <meta property="og:image:height" content="630">
  <meta property="og:image:alt" content="${esc(page[lang])}">
  <meta property="og:locale" content="${lang === "ja" ? "ja_JP" : "en_US"}">
  <meta property="og:locale:alternate" content="${lang === "ja" ? "en_US" : "ja_JP"}">
  <meta name="twitter:card" content="summary_large_image">
  <meta name="twitter:title" content="${esc(page[lang])}">
  <meta name="twitter:description" content="${esc(description)}">
  <meta name="twitter:image" content="${BASE}/assets/${page.ogImage || "og.png"}">
  <meta name="twitter:image:alt" content="${esc(page[lang])}">
${structured}
</head>
${options.fullscreen ? `<body class="game-fullscreen">
  <main id="main">
  <noscript><p style="padding:16px">${esc(description)} ${t(lang, "This game needs JavaScript.", "このゲームのプレイにはJavaScriptが必要です。")} <a href="/ja/game-lab/">${t(lang, "BLAYCE Game Lab", "Blayceゲーム研究所")}</a></p></noscript>
${body}
${adSlot(lang, ADMAX_SWITCH_TAG, "admax-slot--game")}
  </main>
${AD_FALLBACK_SCRIPT}
</body>
</html>` : `<body class="tools-light">
  <a class="skip-link" href="#main">${t(lang, "Skip to content", "本文へ移動")}</a>
  <header class="site-header">
    <div class="container header-inner">
      <a class="brand" href="${urlFor(lang, "")}" aria-label="BLAYCE home">
        <span>BLAYCE</span>
      </a>
      <nav class="nav" id="primary-nav" aria-label="${t(lang, "Primary", "メイン")}">
        ${nav}
      </nav>
      <div class="header-actions">
        ${langSwitch.trimStart()}
        <button class="nav-toggle" type="button" aria-expanded="false"
                aria-controls="primary-nav" aria-label="${t(lang, "Menu", "メニュー")}">☰</button>
      </div>
    </div>
  </header>
  <main id="main">
  <div class="container">
${adSlot(lang, ADMAX_SWITCH_TAG_TOP, "admax-slot--top")}
  </div>
${body}
  </main>
  <div class="container">
${adSlot(lang, ADMAX_SWITCH_TAG)}
  </div>
  <footer class="site-footer">
    <div class="container">
      <div class="footer-grid">
        <div>
          <a class="brand" href="${urlFor(lang, "")}">
            <span>BLAYCE</span>
          </a>
          <p class="small" style="margin-top:14px;max-width:30ch">${t(lang,
            "BLAYCE is Heru's workshop on the web: works, experiments, and small tools that run in your browser.",
            "BLAYCEはHeruの作品置き場です。作品と、ブラウザで動く小さなツールを公開しています。")}</p>
        </div>
        <div>
          <h4>${t(lang, "Works & Tools", "作品とツール")}</h4>
          <a href="${urlFor(lang, "works")}">${t(lang, "Works", "作品一覧")}</a>
          <a href="${urlFor(lang, "tools")}">${t(lang, "Tools", "ツール集")}</a>
          <a href="${urlFor(lang, "game-lab")}">${t(lang, "Game Lab", "ゲーム研究所")}</a>
          <a href="https://textimg.net">${t(lang, "TextImg — Add text to images", "TextImg — 画像に文字入れ")}</a>
        </div>
        <div>
          <h4>NEXUS</h4>
          <a href="${urlFor(lang, "products")}">${t(lang, "Overview", "概要")}</a>
          <a href="${urlFor(lang, "features")}">${t(lang, "Features", "機能")}</a>
          <a href="${urlFor(lang, "download")}">${t(lang, "Download", "ダウンロード")}</a>
          <a href="${urlFor(lang, "docs")}">${t(lang, "Documentation", "ドキュメント")}</a>
          <a href="${urlFor(lang, "performance")}">${t(lang, "Performance", "性能")}</a>
          <a href="${urlFor(lang, "roadmap")}">${t(lang, "Roadmap", "ロードマップ")}</a>
          <a href="${urlFor(lang, "changelog")}">${t(lang, "Changelog", "変更履歴")}</a>
        </div>
        <div>
          <h4>${t(lang, "Project", "プロジェクト")}</h4>
          <a href="${urlFor(lang, "about")}">${t(lang, "About BLAYCE / NEXUS", "BLAYCE / NEXUSについて")}</a>
          <a href="${urlFor(lang, "contact")}">${t(lang, "Contact", "お問い合わせ")}</a>
          <a href="${urlFor(lang, "privacy")}">${t(lang, "Privacy Policy", "プライバシーポリシー")}</a>
          <a href="${urlFor(lang, "terms")}">${t(lang, "Terms of Service", "利用規約")}</a>
          <span class="small muted">${t(lang, "License: MIT", "ライセンス: MIT")}</span>
        </div>
      </div>
      <div class="footer-bottom">
        <span>© <span data-year>2026</span> BLAYCE · ${t(lang, "Works and tools by Heru.", "Heruの作品とツール集。")}</span>
        <span>${t(lang, "Official site", "公式サイト")} · blayce.f5.si</span>
      </div>
    </div>
  </footer>
  <script src="${assets}app.js" defer></script>
</body>
</html>`}`;
}

function hero(lang) {
  return `
<section class="hero">
  <div class="container hero-inner">
    <div class="hero-copy">
      <span class="eyebrow">${t(lang, "BLAYCE · WORKS & TOOLS", "BLAYCE · 作品とツール集")}</span>
      <h1><span class="gradient-text">BLAYCE</span></h1>
      <p class="hero-brand">${t(lang, "Heru's workshop on the web.", "Heruの作品置き場。")}</p>
      <p class="lead">${t(lang,
        "Works like TextImg and NEXUS, plus a growing collection of small tools that run entirely in your browser. No install, no sign-up.",
        "TextImgやNEXUSなどの作品と、ブラウザだけで動く小さなツール集。インストールも登録も不要です。")}</p>
      <div class="hero-actions">
        <a class="btn primary" href="${urlFor(lang, "works")}">${t(lang, "See the works", "作品を見る")} →</a>
        <a class="btn" href="${urlFor(lang, "tools")}">${t(lang, "Use the tools", "ツール集を使う")}</a>
      </div>
      <p class="small" style="margin-top:14px"><a href="https://pump.fun/coin/BLxLWMu3p5XpjhxJW8496xvCdSE4iyGgvnNZJPFypump" target="_blank" rel="noopener">$BLAYCE coin on pump.fun ↗</a></p>
    </div>
    <div class="hero-visual" role="img" aria-label="${t(lang, "BLAYCE works preview", "BLAYCE 作品プレビュー")}">
      <div class="window-bar"><span></span><span></span><span></span><div class="window-title">blayce.f5.si</div></div>
      <div class="terminal">
        <div><span class="prompt">$</span> ls works/</div>
        <div>TextImg&nbsp;&nbsp;NEXUS</div>
        <div style="height:12px"></div>
        <div><span class="prompt">$</span> ls tools/</div>
        <div>char-counter&nbsp;&nbsp;password&nbsp;&nbsp;json-formatter</div>
        <div>color-converter&nbsp;&nbsp;unit-converter&nbsp;&nbsp;pomodoro</div>
        <div>roulette&nbsp;&nbsp;encoder&nbsp;&nbsp;image-resizer&nbsp;&nbsp;metronome</div>
        <div style="height:12px"></div>
        <div><span class="prompt">&gt;</span> <span class="cursor"></span></div>
      </div>
    </div>
  </div>
</section>`;
}
const productCards = (lang) => [
  { path: "products/runtime", icon: "⬡", en: "NEXUS Runtime", ja: "NEXUS Runtime",
    enText: "Independent C++ inference engine with CPU and AMD Vulkan backends.",
    jaText: "CPUとAMD Vulkanバックエンドを備えた独自C++推論エンジン。" },
  { path: "products/gui", icon: "▣", en: "NEXUS Web GUI", ja: "NEXUS Web GUI",
    enText: "Browser chat served by the local server: streaming, model selection, catalog, and dashboard.",
    jaText: "ローカルサーバーが配信するブラウザチャット。ストリーミング、モデル選択、カタログ、ダッシュボード。" },
  { path: "products/api-server", icon: "⌁", en: "NEXUS API Server", ja: "NEXUS API Server",
    enText: "Local OpenAI-compatible API with streaming, sessions, and optional pooled embeddings.",
    jaText: "ストリーミング、セッション、任意のpooled embeddingsを備えたローカルAPI。" },
];

function productGrid(lang) {
  return `<div class="grid cols-2">${productCards(lang).map((card) => `
    <a class="card reveal" href="${urlFor(lang, card.path)}">
      <div class="icon" aria-hidden="true">${card.icon}</div>
      <h3>${esc(t(lang, card.en, card.ja))}</h3>
      <p>${esc(t(lang, card.enText, card.jaText))}</p>
      <span class="tag">${t(lang, "Learn more →", "詳細を見る →")}</span>
    </a>`).join("")}</div>`;
}


const works = [
  { name: "TextImg", icon: "▣", href: "https://textimg.net",
    en: "A free browser tool for putting text on images: layers, effects, templates, and voice input powered by AmiVoice.",
    ja: "ブラウザで画像に文字を入れられる無料ツール。レイヤー、エフェクト、テンプレート、AmiVoiceによる声で文字入れ対応。",
    tagEn: "Open textimg.net →", tagJa: "textimg.netを開く →" },
  { name: "NEXUS", icon: "⬡", path: "products",
    en: "A local AI platform built around an independent C++ inference runtime, with CPU and AMD Vulkan backends.",
    ja: "独自C++推論ランタイムを中心としたローカルAIプラットフォーム。CPUとAMD Vulkanバックエンド搭載。",
    tagEn: "About NEXUS →", tagJa: "NEXUSについて →" },
];

function worksGrid(lang) {
  return `<div class="grid cols-3">${works.map((work) => {
    const inner = `
      <div class="icon" aria-hidden="true">${work.icon}</div>
      <h3>${esc(work.name)}</h3>
      <p>${esc(t(lang, work.en, work.ja))}</p>
      <span class="tag">${t(lang, work.tagEn, work.tagJa)}</span>`;
    if (work.href) return `<a class="card reveal" href="${work.href}">${inner}</a>`;
    if (work.path) return `<a class="card reveal" href="${urlFor(lang, work.path)}">${inner}</a>`;
    return `<div class="card reveal">${inner}</div>`;
  }).join("")}</div>`;
}

// Special tools: bigger, standalone apps that do not fit the small-tool
// mold. They live on their own sites; BLAYCE hosts the introduction page.
const specialTools = [
  {
    slug: "iso-boot-pc",
    icon: "💿",
    en: "ISO Boot PC",
    ja: "ISOブートPC",
    cardEn: "Drop an ISO or disk image and a whole OS boots inside your browser. Save the machine state, go fullscreen with mouse capture, and resume later — files never leave your device.",
    cardJa: "ISOやディスクイメージをドロップすると、ブラウザの中でOSがそのまま起動。マシン状態の保存・再開、全画面＋マウス固定、スクショまで。ファイルは端末の外に出ません。",
  },
];

const toolCategories = [
  { en: "Calculators", ja: "計算ツール", slugs: ["age-calculator", "date-calculator", "percentage-calculator", "bmi-calculator", "unit-converter", "loan-calculator", "tip-calculator", "aspect-ratio", "era-converter", "tax-calculator", "tsubo-calculator", "eto-calculator", "base-converter", "shoe-size-converter", "download-time-calculator", "prime-checker"] },
  { en: "Text Tools", ja: "テキストツール", slugs: ["char-counter", "encoder", "json-formatter", "text-diff", "case-converter", "markdown-table", "dummy-text", "markdown-preview", "text-replacer", "list-cleaner", "reading-time"] },
  { en: "Developer Tools", ja: "開発者ツール", slugs: ["regex-tester", "hash-generator", "uuid-generator", "timestamp-converter", "password", "color-converter", "cron-parser", "css-gradient", "color-palette", "csv-json", "password-strength", "jwt-decoder", "yaml-json", "slug-generator"] },
  { en: "Image Tools", ja: "画像ツール", slugs: ["image-resizer", "image-compressor", "barcode-generator", "image-mosaic", "exif-viewer", "qr-reader", "color-blind-simulator"] },
  { en: "Everyday Tools", ja: "生活・その他", slugs: ["stopwatch", "pomodoro", "dice", "roulette", "metronome", "countdown", "world-clock", "random-picker", "amidakuji", "text-to-speech", "voice-recorder", "screen-ruler", "calendar-maker", "sleep-calculator"] },
  { en: "Games", ja: "ゲーム", slugs: ["typing-test", "reaction-test", "memory-game", "minesweeper", "sudoku", "fortune"] },
  { en: "Special Tools", ja: "特殊ツール", slugs: ["iso-boot-pc"], special: true },
];

function toolCard(lang, tool) {
  return `
    <a class="card reveal" href="${urlFor(lang, `tools/${tool.slug}`)}">
      <h3>${esc(tool.title[lang].replace(/ — BLAYCE.*$/, ""))}</h3>
      <p>${esc(tool.card[lang])}</p>
      <span class="tag">${t(lang, "Open →", "開く →")}</span>
    </a>`;
}

function specialToolCard(lang, tool) {
  return `
    <a class="card reveal" href="${urlFor(lang, `tools/${tool.slug}`)}">
      <div class="icon" aria-hidden="true">${tool.icon}</div>
      <h3>${esc(t(lang, tool.en, tool.ja))}</h3>
      <p>${esc(t(lang, tool.cardEn, tool.cardJa))}</p>
      <span class="tag">${t(lang, "Open →", "開く →")}</span>
    </a>`;
}

function toolsGrid(lang) {
  return `<div class="grid cols-3">${tools.map((tool) => toolCard(lang, tool)).join("")}${specialTools.map((tool) => specialToolCard(lang, tool)).join("")}</div>`;
}

const catId = (cat) => "cat-" + cat.en.toLowerCase().replace(/[^a-z0-9]+/g, "-");

function categoryNav(lang, basePath) {
  return `<nav class="cat-nav" aria-label="${t(lang, "Tool categories", "ツールカテゴリ")}">${toolCategories.map((cat) =>
    `<a href="${basePath}#${catId(cat)}">${t(lang, cat.en, cat.ja)}</a>`).join("")}</nav>`;
}

function toolsGrouped(lang) {
  return toolCategories.map((cat) => {
    if (cat.special) {
      const items = cat.slugs.map((slug) => specialTools.find((tool) => tool.slug === slug)).filter(Boolean);
      return `<h2 class="tools-cat" id="${catId(cat)}">${t(lang, cat.en, cat.ja)}</h2><div class="grid cols-3">${items.map((tool) => specialToolCard(lang, tool)).join("")}</div>`;
    }
    const items = cat.slugs.map((slug) => tools.find((tool) => tool.slug === slug)).filter(Boolean);
    return `<h2 class="tools-cat" id="${catId(cat)}">${t(lang, cat.en, cat.ja)}</h2><div class="grid cols-3">${items.map((tool) => toolCard(lang, tool)).join("")}</div>`;
  }).join("");
}

function relatedTools(lang, current) {
  const cat = toolCategories.find((c) => c.slugs.includes(current.slug));
  // Rotate within the category so internal links are spread across all
  // tools instead of always pointing at the first four in the list.
  let same = [];
  if (cat) {
    const idx = cat.slugs.indexOf(current.slug);
    same = [...cat.slugs.slice(idx + 1), ...cat.slugs.slice(0, idx)];
  }
  const rest = tools.map((tool) => tool.slug).filter((slug) => slug !== current.slug && !same.includes(slug));
  const picks = [...same, ...rest].slice(0, 4).map((slug) => tools.find((tool) => tool.slug === slug));
  const textimgCard = cat && cat.en === "Image Tools" ? `
      <a href="https://textimg.net"><b>${t(lang, "TextImg — Add text to images", "TextImg — 画像に文字入れ")}</b><span>${t(lang, "Free browser tool by the same author: layers, effects, and voice input.", "同じ作者の無料ツール。レイヤー、エフェクト、声で文字入れ対応。")}</span></a>` : "";
  return `
<section class="section" style="padding-top:0"><div class="container">
  <div class="related-tools">
    <h2>${t(lang, "Related tools", "関連ツール")}</h2>
    <div class="related-grid">${picks.map((tool) => `
      <a href="${urlFor(lang, `tools/${tool.slug}`)}"><b>${esc(tool.title[lang].replace(/ — BLAYCE.*$/, ""))}</b><span>${esc(tool.card[lang])}</span></a>`).join("")}${textimgCard}
    </div>
  </div>
</div></section>`;
}

const labGames = [
  {
    slug: "nearest-station",
    icon: "🚃",
    status: "experimental",
    en: "Guess My Nearest Station",
    ja: "最寄駅当てゲーム",
    cardEn: "A deduction game that guesses your nearest station from the feel of the place: the view from the platform, the walk home, the sound of the station front.",
    cardJa: "ホームからの眺め、帰り道、駅前の音。暮らしの手触りだけを手がかりに、最寄駅を言い当てる推理ゲームです。",
  },
  {
    slug: "device-guess",
    icon: "🔍",
    status: "experimental",
    en: "Guess My Device",
    ja: "端末あてゲーム",
    cardEn: "No questions asked: the game guesses your phone model and environment from clues your browser already shares.",
    cardJa: "質問なし。画面サイズや設定など、ブラウザが公開している手がかりだけで端末や環境を言い当てるゲームです。",
  },
  {
    slug: "rakugaki-ken",
    icon: "✏️",
    status: "experimental",
    en: "Doodle Prefecture",
    ja: "落書き県当て",
    cardEn: "Draw a Japanese prefecture from memory: the lab guesses which one it is, or take the challenge mode and get your accuracy scored.",
    cardJa: "都道府県の形を一筆で描くと何県か当てにいくモードと、お題の県を描いて正確度を測る5問チャレンジの2モード。",
  },
  {
    slug: "kyou-no-eki",
    icon: "🚉",
    status: "experimental",
    en: "Station of the Day",
    ja: "今日の駅",
    cardEn: "One station a day, same for everyone. Guess it in six tries from hints, distance and direction.",
    cardJa: "毎日1駅、全員同じ問題。ヒントと距離・方角を頼りに6回以内に当てるデイリーゲームです。",
  },
  {
    slug: "typing-kuse",
    icon: "⌨️",
    status: "experimental",
    en: "Typing Habit Diagnosis",
    ja: "タイピング癖診断",
    cardEn: "Type one short sentence: your rhythm, speed and mistakes reveal your typing type.",
    cardJa: "お題文を打つだけ。打鍵のリズム・速度・ミスの癖から、あなたのタイピングタイプを診断します。",
  },
  {
    slug: "route-guess",
    icon: "🚃",
    status: "experimental",
    en: "Route Guess",
    ja: "路線当て",
    cardEn: "Guess the railway line from its shape alone — or draw a line and let the lab guess it back.",
    cardJa: "路線の形だけで何線か当てるモードと、形を描いて当ててもらうモードの2本立て。全64路線。",
  },
  {
    slug: "kuni-ate",
    icon: "🌍",
    status: "experimental",
    en: "Guess the Country",
    ja: "国当て",
    cardEn: "Guess the country from its silhouette, or draw a country and let the lab guess it back. 140 countries.",
    cardJa: "国のシルエットを見て当てるクイズと、形を描いて当ててもらう落書き国当ての2モード。全140か国。",
  },
  {
    slug: "japan-map-puzzle",
    icon: "🧩",
    status: "experimental",
    en: "Japan Map Puzzle",
    ja: "日本地図パズル",
    cardEn: "Drag each prefecture piece onto its correct place on the map. Region modes or all 47, against the clock.",
    cardJa: "県境のない白地図に、県ピースをドラッグして正しい位置に置くタイムアタック。地方別モードと全47県モードがあります。",
  },
  {
    slug: "if-world",
    icon: "🌐",
    status: "experimental",
    en: "IF World Simulator",
    ja: "IF世界シミュレーター",
    cardEn: "Time flows in a simulated world. Give chat commands, steer countries, companies and people, rewrite history with AI — or switch on God Mode and just watch.",
    cardJa: "時間がどんどん進む世界で国を治め、決断を下し、チャットで指示して歴史を書き換える。⚡神モードなら決断も自動で眺めるだけ。今日のお題IF、年代記と世界スコア付き。",
  },
  {
    slug: "desktop-tanken",
    icon: "🖥️",
    status: "experimental",
    en: "Desktop Explorer",
    ja: "デスクトップ探検",
    cardEn: "The owner is gone and the PC is still on. Dig through files, photos, chat logs and a locked memo on a playful desktop to find the truth.",
    cardJa: "持ち主はいないのに、PCだけが点きっぱなし。ファイルや写真、チャット、パスワード付きメモを掘って真相に辿り着くデスクトップ探検ゲームです。",
  },
  {
    slug: "iro-chigai",
    icon: "🎨",
    status: "experimental",
    en: "Spot the Odd Color",
    ja: "色ちがい探し",
    cardEn: "One tile is a slightly different color. Find it, again and again, for sixty seconds — the grid grows and the difference shrinks.",
    cardJa: "並んだタイルの中で1枚だけ色がちがう。60秒で何枚見つけられるか。進むほどタイルが増えて、色の差は小さくなります。",
  },
  {
    slug: "pittari-10",
    icon: "⏱️",
    status: "experimental",
    en: "Exactly 10 Seconds",
    ja: "ぴったり10秒",
    cardEn: "The clock disappears after three seconds. Stop it at exactly 10.00 by feel alone and get ranked by your error.",
    cardJa: "3秒を過ぎると時計が見えなくなる。体感だけでぴったり10.00秒に止められるか、誤差でランク判定します。",
  },
  {
    slug: "trainsworld-mod",
    icon: "🛤️",
    status: "experimental",
    en: "Trainsworld MOD",
    ja: "Trainsworld MOD",
    cardEn: "A mod of the railway management game trainsworld: airports, ports, freight trains, through-running, automatic station and route proposals, and simultaneous multiplayer editing of one world.",
    cardJa: "鉄道経営ゲームtrainsworldのMOD版。空港・港・貨物列車・直通運転、駅や路線の自動提案、同じ世界をみんなで同時編集できるマルチプレイまで遊べます。",
  },
];

function gameLabGrid(lang) {
  return `<div class="grid cols-3">${labGames.map((game) => `
    <a class="card reveal" href="${urlFor(lang, `game-lab/${game.slug}`)}">
      <div class="icon" aria-hidden="true">${game.icon}</div>
      <h3>${esc(t(lang, game.en, game.ja))}</h3>
      <p>${esc(t(lang, game.cardEn, game.cardJa))}</p>
      <span class="tag">${t(lang, "Play →", "遊ぶ →")}</span>
    </a>`).join("")}</div>`;
}

function gameLabPage(lang) {
  return `
<section class="product-hero"><div class="container">
  <span class="eyebrow">GAME LAB</span>
  <h1>${t(lang, "BLAYCE Game Lab", "Blayceゲーム研究所")}</h1>
  <p class="lead">${t(lang,
    "A small lab for experimental games: thirteen free browser games and experiments, from guessing your nearest station to an AI world simulator, a desktop mystery and a railway management mod. No sign-up, playable on phone or PC.",
    "ツール集には収まらない実験的なゲームを作って試す、小さな研究所です。最寄駅当てからAI世界シミュレーター、鉄道経営MODまで無料ブラウザゲーム13作を展示中。登録不要、スマホ・PC対応。")}</p>
</div></section>
<section class="section" style="padding-top:20px"><div class="container">
  <div class="section-head reveal"><span class="eyebrow">${t(lang, "EXHIBITS", "展示")}</span>
    <h2>${t(lang, "Games in the lab", "研究所のゲーム")}</h2>
    <p>${t(lang, "More exhibits will be added as they are built.", "新しいゲームができたら、ここに追加していきます。")}</p>
  </div>
  ${gameLabGrid(lang)}
</div></section>`;
}


// English pages for games are introductions (the games themselves are in
// Japanese), so give each one real, unique content: what it is, how it
// plays, and links to the other exhibits instead of a two-line stub.
const gameIntroEn = {
  "nearest-station": {
    lead: "A deduction game that guesses your nearest station in Japan from the feel of the place — the view from the platform, the walk home, the sound of the station front — using only indirect yes/no questions.",
    how: ["Answer questions about scenery, daily life and senses with yes, no, probably, or don't know.",
          "A station-staff cat narrows down roughly 8,800 station groups across Japan.",
          "Landmark travel-time questions and a candidate map help close in; you get up to three guesses to confirm or correct."],
    note: "Station data: HeartRails Express API · Coastlines: Natural Earth · Elevation: Terrain Tiles · Map tiles: © OpenStreetMap contributors",
  },
  "device-guess": {
    lead: "No questions asked: this game guesses your phone model, OS, browser and environment from clues your browser already shares, such as screen size, settings and connection type.",
    how: ["Press start and guess cards appear one by one, each with its reasoning.",
          "Tap only the cards that are wrong; everything else counts as a hit.",
          "Your score and the guessed model can be shared at the end."],
    note: "Detailed signals are shown on screen only; anonymous statistics store just the guessed model name and hit/miss counts.",
  },
  "rakugaki-ken": {
    lead: "Draw the outline of a Japanese prefecture from memory in one stroke, and the lab guesses which of the 47 prefectures it is — with a similarity score and an overlay of the real shape.",
    how: ["AI-guesses mode: draw any prefecture and get the top three candidates.",
          "Challenge mode: draw five named prefectures and get an accuracy score and rank for each.",
          "Works with finger or mouse; result images can be saved and shared."],
    note: "Prefecture outlines: Natural Earth (public domain), simplified; remote islands omitted.",
  },
  "kyou-no-eki": {
    lead: "Station of the Day is a daily guessing game: one Japanese station a day, the same problem for everyone, to identify within six guesses.",
    how: ["Type a station name; suggestions cover more than 9,000 stations.",
          "Each miss shows the distance and direction to the answer and opens one more hint.",
          "Hints progress from region and line count to the first letter of the name. Past days can be replayed from the archive."],
    note: "Station data: HeartRails Express API",
  },
  "typing-kuse": {
    lead: "Type one short Japanese sentence and this diagnosis reads your typing habits — rhythm, speed, mistakes and pauses — to classify you into one of eight typing types.",
    how: ["Romaji input on PC and flick/kana input on smartphones are both measured.",
          "Six indicators (speed, accuracy, stability, explosiveness, concentration, persistence) are drawn as a radar chart.",
          "Measurement data is processed only on your device."],
    note: "The left/right hand speed estimate for romaji input is entertainment, not a medical measurement.",
  },
  "route-guess": {
    lead: "Route Guess is a Japanese railway quiz with 64 lines: guess the line from its shape alone, or draw a line from memory and let the lab guess it back.",
    how: ["Shape quiz: four choices with staged hints — region, station count, line color, endpoints. Fewer hints, higher score.",
          "Drawing mode: sketch a line in one stroke and get a similarity score with an overlay of the real route.",
          "Lines range from the Yamanote loop and subways to Shinkansen and rural JR routes."],
    note: "Route shapes: National Land Numerical Information (railway data, MLIT Japan), simplified.",
  },
  "kuni-ate": {
    lead: "Guess the Country covers 140 countries in two modes: name the country from its silhouette, or draw a country and let the lab guess what you drew.",
    how: ["Silhouette quiz: four choices, preferring same-continent distractors, with staged hints for continent, population and capital.",
          "Doodle mode: draw a country outline and get a similarity score, the top three candidates, and an overlay.",
          "Result images can be saved and shared."],
    note: "Country outlines: Natural Earth (public domain), simplified; overseas territories and remote islands omitted.",
  },
  "japan-map-puzzle": {
    lead: "A time-attack map puzzle: drag each Japanese prefecture piece onto its correct place on a blank map, where only the coastline is drawn.",
    how: ["Region modes (7–9 prefectures) or the full 47-prefecture mode, against the clock.",
          "The prefecture-border guide is off by default; turning it on is recorded separately in your best times.",
          "Hints cost five seconds; results are ranked S to C and can be shared."],
    note: "Prefecture outlines: Natural Earth (public domain), simplified; remote islands omitted.",
  },
  "if-world": {
    lead: "IF World Simulator is a world simulation where time keeps flowing: rule a country among 50, make decisions, and give free-text chat commands that an AI interprets to rewrite history.",
    how: ["Start from a what-if preset (oil discovered in Japan, dinosaurs survive, magic, AI awakening) or your own premise, in 1900, 1945, 2000, 2026 or 2050.",
          "Countries, companies and people change every year on a world map; disasters, wars and alliances reshape it.",
          "Chat commands, an AI-written chronicle every ten years, branch saves with comparison, a daily what-if topic, and an anonymous world-score ranking.",
          "God Mode can auto-pick every decision and life crossroads so time never stops — just watch. Stat editing, disasters, time jumps and the auto-pick tendency (peaceful, growth, chaos) are customizable in settings."],
    note: "Companies and people in the simulation are fictional. Country starting values are approximations; map: Natural Earth (public domain), simplified. AI features run on a free tier with a daily cap.",
  },
};

function gameIntroPageEn(slug) {
  const game = labGames.find((g) => g.slug === slug);
  const intro = gameIntroEn[slug];
  const related = labGames.filter((g) => g.slug !== slug);
  return `
<section class="section"><div class="container" style="max-width:760px">
  <span class="eyebrow">BLAYCE GAME LAB</span>
  <h1>${esc(game.en)}</h1>
  <p class="lead" style="margin-top:12px">${esc(intro.lead)}</p>
  <p class="small" style="margin-top:12px">This game is in Japanese. It is free, runs in your browser, and needs no sign-up.</p>
  <div class="hero-actions" style="margin-top:18px">
    <a class="btn primary" href="/ja/game-lab/${slug}/">Play (Japanese)</a>
    <a class="btn" href="/game-lab/">All games in the lab</a>
  </div>
  <h2 style="margin-top:32px">How it plays</h2>
  <ul class="checklist" style="margin-top:12px">${intro.how.map((line) => `<li>${esc(line)}</li>`).join("")}</ul>
  <p class="small muted" style="margin-top:20px">${esc(intro.note)}</p>
  <h2 style="margin-top:32px">More from the Game Lab</h2>
  <div class="related-grid" style="margin-top:12px">${related.map((g) => `
    <a href="/game-lab/${g.slug}/"><b>${esc(g.en)}</b><span>${esc(g.cardEn)}</span></a>`).join("")}
  </div>
</div></section>`;
}

gameIntroEn["iro-chigai"] = {
  lead: "Spot the Odd Color is a sixty-second eyesight sprint: a grid of tiles appears, one tile is a slightly different shade, and you tap it as fast as you can.",
  how: ["Each correct tap scores a point and deals a new grid.",
        "The grid grows from 3x3 to 8x8 and the color difference keeps shrinking.",
        "A wrong tap costs three seconds. Your best score is saved on your device."],
  note: "Scores are stored only in your browser.",
};
gameIntroEn["pittari-10"] = {
  lead: "Exactly 10 Seconds tests your internal clock: start the timer, watch it for three seconds, then it goes dark — stop it at exactly 10.00 seconds by feel alone.",
  how: ["Press start and the clock counts up in plain sight.",
        "After three seconds the display switches to ?.?? and only your sense of time remains.",
        "Your error is measured to the hundredth of a second and ranked, from a perfect match to a broken internal clock."],
  note: "Your best error is stored only in your browser.",
};
gameIntroEn["desktop-tanken"] = {
  lead: "Desktop Explorer is a mystery game played on someone else's PC desktop: the owner, Minato, is gone, the computer is still on, and a note says only \u201cdon't look for me.\u201d Open files, photos, browser history and chat logs to piece together what really happened.",
  how: ["Click desktop icons to open windows; drag them around, minimize them to the taskbar, and use the start menu.",
        "Collect fourteen clues from memos, photos, the calendar, the trash and more. A locked memo needs a password you can deduce from the cat's records.",
        "Right-click (or long-press) the desktop to change the wallpaper — and to reveal hidden files.",
        "With ten or more clues, open the deduction quiz from the start menu and reach the truth."],
  note: "All characters and files are fictional. Progress is stored only in your browser.",
};

const TRAINSWORLD_MOD_URL = "https://trainsworld-mod.heru0729.workers.dev";
const TRAINSWORLD_MOD_SOURCE = "https://github.com/heru0729/trainsworld-mod";

function trainsworldModPage(lang) {
  const related = labGames.filter((g) => g.slug !== "trainsworld-mod");
  if (lang === "en") {
    return `
<section class="section"><div class="container" style="max-width:760px">
  <span class="eyebrow">BLAYCE GAME LAB</span>
  <h1>Trainsworld MOD</h1>
  <p class="lead" style="margin-top:12px">An unofficial mod of trainsworld, the railway management game where you draw tracks on a real-world map and grow your network. This mod adds airports with runways and terminals, ports and ships, freight trains, through-running between lines, automatic station and route proposals you approve before building, and simultaneous multiplayer editing of one shared world.</p>
  <p class="small" style="margin-top:12px">It plays in your browser, free and with no sign-up. The game itself lives on its own site; this page is the lab's introduction.</p>
  <div class="hero-actions" style="margin-top:18px">
    <a class="btn primary" href="${TRAINSWORLD_MOD_URL}" target="_blank" rel="noopener noreferrer">Play Trainsworld MOD</a>
    <a class="btn" href="${TRAINSWORLD_MOD_SOURCE}" target="_blank" rel="noopener noreferrer">Source (AGPL-3.0)</a>
    <a class="btn" href="/game-lab/">All games in the lab</a>
  </div>
  <h2 style="margin-top:32px">What the mod adds</h2>
  <ul class="checklist" style="margin-top:12px">
    <li>Airports in four sizes with real-scale runways, taxiways and terminals, plus air routes opened by clicking two airports.</li>
    <li>Ports, ferries and cargo ships, and freight trains with production chains.</li>
    <li>Through-running, express conversion, weekday timetables and line roles.</li>
    <li>Automatic proposals for stations, routes, branches and feeder buses — candidates come with estimated profit, and only the ones you approve get built.</li>
    <li>Multiplayer from the title screen: create a room, join with a six-character code, spectate, and edit the same world together with chat.</li>
    <li>Difficulty settings for disasters, accidents, staffing and rivals, cloud save sync, missions, statistics and a route-map export.</li>
  </ul>
  <p class="small muted" style="margin-top:20px">Trainsworld MOD is an unofficial fan-made mod. The original game is trainsworld by anita.garden; the mod's source code is published under AGPL-3.0.</p>
  <h2 style="margin-top:32px">More from the Game Lab</h2>
  <div class="related-grid" style="margin-top:12px">${related.map((g) => `
    <a href="/game-lab/${g.slug}/"><b>${esc(g.en)}</b><span>${esc(g.cardEn)}</span></a>`).join("")}
  </div>
</div></section>`;
  }
  return `
<section class="section"><div class="container" style="max-width:760px">
  <span class="eyebrow">BLAYCE GAME LAB</span>
  <h1>Trainsworld MOD</h1>
  <p class="lead" style="margin-top:12px">実在の地図に線路を引いて鉄道網を育てる経営ゲーム、trainsworldの非公式MOD版です。滑走路とターミナルのある空港、港と船、貨物列車、路線同士の直通運転、承認してから建てる駅・路線の自動提案、そして同じ世界をみんなで同時編集できるマルチプレイを追加しました。</p>
  <p class="small" style="margin-top:12px">ブラウザでそのまま遊べます。無料、登録不要。ゲーム本体は専用サイトで公開中です。</p>
  <div class="hero-actions" style="margin-top:18px">
    <a class="btn primary" href="${TRAINSWORLD_MOD_URL}" target="_blank" rel="noopener noreferrer">Trainsworld MODで遊ぶ</a>
    <a class="btn" href="${TRAINSWORLD_MOD_SOURCE}" target="_blank" rel="noopener noreferrer">ソース（AGPL-3.0）</a>
    <a class="btn" href="/ja/game-lab/">ゲーム研究所の全ゲーム</a>
  </div>
  <h2 style="margin-top:32px">MODで増えたもの</h2>
  <ul class="checklist" style="margin-top:12px">
    <li>小型から国際級まで4段階の空港。滑走路・誘導路・ターミナルを実寸で描き、空港を2つクリックすると航空路線が開設できます。</li>
    <li>港、フェリーと貨物船、生産チェーン付きの貨物列車。</li>
    <li>直通運転、快速・急行化、曜日ダイヤ、路線の役割設定。</li>
    <li>駅・路線・支線・フィーダーバスの自動提案。収益見込み付きの候補から、承認したものだけが実際に建設されます。</li>
    <li>タイトル画面から入れるマルチプレイ。部屋を作る、6文字コードで参加する、観戦する、チャットしながら同じ世界を同時編集できます。</li>
    <li>災害・事故・人材・競合の難易度設定、クラウド同期、ミッション、統計、路線図の書き出し。</li>
  </ul>
  <p class="small muted" style="margin-top:20px">Trainsworld MODは非公式のファンメイドMODです。本家はanita.gardenのtrainsworldで、MODのソースコードはAGPL-3.0で公開しています。</p>
  <h2 style="margin-top:32px">ゲーム研究所の他のゲーム</h2>
  <div class="related-grid" style="margin-top:12px">${related.map((g) => `
    <a href="/ja/game-lab/${g.slug}/"><b>${esc(g.ja)}</b><span>${esc(g.cardJa)}</span></a>`).join("")}
  </div>
</div></section>`;
}

const ISO_BOOT_PC_URL = "https://iso-boot-pc.heru0729.workers.dev";

// Keyboard shortcuts, grouped. [keys, ja, en]
const isoShortcuts = [
  { ja: "画面・マウス", en: "Screen & mouse", rows: [
    ["Ctrl+Alt+Enter", "全画面＋マウス固定を同時に切替（もう一度で両方解除）", "Toggle fullscreen + mouse capture together (again to release both)"],
    ["Ctrl+Alt+F", "フルスクリーン切替", "Toggle fullscreen"],
    ["Ctrl+Alt+M", "マウス固定切替", "Toggle mouse capture"],
    ["Esc", "マウス固定を解除／開いているパネルを閉じる", "Release mouse capture / close the open panel"],
  ]},
  { ja: "保存・ファイル", en: "Save & files", rows: [
    ["Ctrl+Alt+S", "マシン状態とISO/IMGを保存（IndexedDB）", "Save machine state + ISO/IMG (IndexedDB)"],
    ["Ctrl+S", "保存（画面外フォーカス時）", "Save (when focus is outside the screen)"],
    ["Ctrl+Alt+D", "保存データ一覧を開く", "Open saved data list"],
    ["Ctrl+Alt+O", "ISO・IMGファイルを開く", "Open an ISO/IMG file"],
  ]},
  { ja: "マシン操作", en: "Machine", rows: [
    ["Ctrl+Alt+Space", "一時停止・再開", "Pause / resume"],
    ["Ctrl+Alt+R", "リセット", "Reset"],
    ["Ctrl+Alt+Delete", "Ctrl+Alt+DelをゲストOSへ送信", "Send Ctrl+Alt+Del to the guest OS"],
  ]},
  { ja: "便利機能", en: "Utilities", rows: [
    ["Ctrl+Alt+P", "スクリーンショット保存", "Save a screenshot"],
    ["Ctrl+Alt+V / Ctrl+V", "クリップボードをキー入力として貼り付け", "Paste clipboard as keystrokes"],
    ["Ctrl+Alt+L", "シリアル・ログ表示", "Serial / log view"],
    ["Ctrl+Alt+H", "ショートカット一覧", "Shortcut list"],
  ]},
];

function isoShortcutTable(lang) {
  return isoShortcuts.map((group) => `
  <h3 style="margin-top:20px">${t(lang, group.en, group.ja)}</h3>
  <div class="table-wrap" style="margin-top:8px"><table>
    <thead><tr><th>${t(lang, "Keys", "キー")}</th><th>${t(lang, "Action", "動作")}</th></tr></thead>
    <tbody>${group.rows.map(([keys, ja, en]) => `<tr><td><code>${esc(keys)}</code></td><td>${esc(t(lang, en, ja))}</td></tr>`).join("")}</tbody>
  </table></div>`).join("");
}

function isoBootPcPage(lang) {
  const related = tools.filter((tool) => ["exif-viewer", "screen-ruler", "voice-recorder", "markdown-preview"].includes(tool.slug));
  if (lang === "en") {
    return `
<section class="section"><div class="container" style="max-width:760px">
  <span class="eyebrow">BLAYCE SPECIAL TOOLS</span>
  <h1>ISO Boot PC</h1>
  <p class="lead" style="margin-top:12px">Drop an ISO or disk image onto the page and a whole OS boots inside your browser. It runs on v86, an x86 emulator compiled to WebAssembly, inside a playful desktop-style window — keyboard, mouse, fullscreen with mouse capture, and screenshots included.</p>
  <p class="small" style="margin-top:12px">Free, no sign-up. The app itself lives on its own site; this page is its introduction. Your files are processed only in your browser and never uploaded.</p>
  <div class="hero-actions" style="margin-top:18px">
    <a class="btn primary" href="${ISO_BOOT_PC_URL}" target="_blank" rel="noopener noreferrer">Open ISO Boot PC</a>
    <a class="btn" href="/tools/">All tools</a>
  </div>
  <h2 style="margin-top:32px">What it does</h2>
  <ul class="checklist" style="margin-top:12px">
    <li>Boots ISO / IMG / IMA / VFD files by drag-and-drop or file picker, auto-detecting CD-ROM, floppy or hard disk.</li>
    <li>One-click FreeDOS sample, so you can see it boot without preparing a file.</li>
    <li>Save button stores the machine state and the image itself in IndexedDB; resume later from the saved-data list.</li>
    <li>Fullscreen and mouse capture work together — one button or one shortcut toggles both.</li>
    <li>Screenshots (graphics and text mode), clipboard paste as keystrokes, serial/log view, blank floppy/HDD image creation, display scaling, optional networking relay and mute.</li>
    <li>Memory size selectable from 32 to 512 MB. Very large images depend on your browser's memory.</li>
  </ul>
  <h2 style="margin-top:32px">Keyboard shortcuts</h2>
  <p class="small" style="margin-top:8px">Host shortcuts use Ctrl+Alt (Cmd+Option on Mac). Only those combinations are captured by the host; every other key goes to the guest OS.</p>
  ${isoShortcutTable(lang)}
  <p class="small muted" style="margin-top:20px">Powered by v86 (BSD-2-Clause) with SeaBIOS/VGABIOS; the FreeDOS sample is GPL-licensed. Boot only images you have the right to use.</p>
  <h2 style="margin-top:32px">More tools</h2>
  <div class="related-grid" style="margin-top:12px">${related.map((g) => `
    <a href="/tools/${g.slug}/"><b>${esc(g.title.en.replace(/ — BLAYCE.*$/, ""))}</b><span>${esc(g.card.en)}</span></a>`).join("")}
  </div>
</div></section>`;
  }
  return `
<section class="section"><div class="container" style="max-width:760px">
  <span class="eyebrow">BLAYCE 特殊ツール</span>
  <h1>ISOブートPC</h1>
  <p class="lead" style="margin-top:12px">ISOやディスクイメージをドロップすると、ブラウザの中でOSがそのまま起動します。x86エミュレータv86（WebAssembly）が、デスクトップ風の窓の中で動きます。キーボード・マウス操作、全画面＋マウス固定、スクリーンショットまで入り。</p>
  <p class="small" style="margin-top:12px">無料、登録不要。本体は専用サイトで公開中です。ファイルはブラウザ内だけで処理され、サーバーには送られません。</p>
  <div class="hero-actions" style="margin-top:18px">
    <a class="btn primary" href="${ISO_BOOT_PC_URL}" target="_blank" rel="noopener noreferrer">ISOブートPCを開く</a>
    <a class="btn" href="/ja/tools/">ツール集</a>
  </div>
  <h2 style="margin-top:32px">できること</h2>
  <ul class="checklist" style="margin-top:12px">
    <li>ISO / IMG / IMA / VFDをドラッグ＆ドロップかファイル選択で起動。CD-ROM・フロッピー・HDDは自動判定、手動切替もできます。</li>
    <li>ワンクリックで試せるFreeDOSサンプル付き。ファイルを用意しなくても起動が見られます。</li>
    <li>保存ボタンでマシン状態とイメージ自体をIndexedDBに保存。保存データ一覧からそのまま再開できます。</li>
    <li>全画面とマウス固定は同時に使えます。ボタン1つ、キー1つで両方切替。</li>
    <li>スクリーンショット（グラフィック／テキスト両対応）、クリップボード貼り付け、シリアル・ログ表示、空のフロッピー／HDDイメージ作成、表示スケール切替、ネットワーク中継とミュート切替。</li>
    <li>メモリは32〜512MBから選択。大きなイメージはブラウザのメモリ次第です。</li>
  </ul>
  <h2 style="margin-top:32px">ショートカットキーまとめ</h2>
  <p class="small" style="margin-top:8px">ホスト側ショートカットはCtrl+Alt（MacはCmd+Option）。この組み合わせだけをホストが受け取り、それ以外のキーはゲストOSへそのまま届きます。</p>
  ${isoShortcutTable(lang)}
  <p class="small muted" style="margin-top:20px">v86（BSD-2-Clause）とSeaBIOS/VGABIOSで動作。FreeDOSサンプルはGPLライセンスです。起動するイメージは、利用する権利のあるものを使ってください。</p>
  <h2 style="margin-top:32px">他のツール</h2>
  <div class="related-grid" style="margin-top:12px">${related.map((g) => `
    <a href="/ja/tools/${g.slug}/"><b>${esc(g.title.ja.replace(/ — BLAYCE.*$/, ""))}</b><span>${esc(g.card.ja)}</span></a>`).join("")}
  </div>
</div></section>`;
}

function nearestStationPage(lang) {
  if (lang === "en") {
    return gameIntroPageEn("nearest-station");
  }
  return `
<link rel="stylesheet" href="/assets/game/nearest-station.css">
<div class="ns-fullscreen">
  <div id="ns-game-root">
    <p>読み込んでいます……</p>
  </div>
  <p class="ns-attribution">駅データ出典: HeartRails Express API／海岸線: Natural Earth／標高: Terrain Tiles／地図タイル: © OpenStreetMap contributors　<a href="/ja/game-lab/">← ゲーム研究所</a>　<a href="/ja/">Blayceトップ</a></p>
</div>
<script src="/assets/game/nearest-station.js" defer></script>`;
}

function deviceGuessPage(lang) {
  if (lang === "en") {
    return gameIntroPageEn("device-guess");
  }
  return `
<link rel="stylesheet" href="/assets/game/device-guess.css">
<div class="dg-fullscreen">
  <div id="dg-root">
    <p>読み込んでいます……</p>
  </div>
  <p class="dg-attribution">手がかりはブラウザが公開している情報だけを使います　<a href="/ja/game-lab/">← ゲーム研究所</a>　<a href="/ja/">Blayceトップ</a></p>
</div>
<script src="/assets/game/device-guess.js" defer></script>`;
}

function rakugakiKenPage(lang) {
  if (lang === "en") {
    return gameIntroPageEn("rakugaki-ken");
  }
  return `
<link rel="stylesheet" href="/assets/game/rakugaki-ken.css">
<div class="rk-fullscreen">
  <div id="rk-game-root">
    <p>読み込んでいます……</p>
  </div>
  <p class="rk-attribution">県の形出典: Natural Earth（パブリックドメイン）を簡略化・離島省略　<a href="/ja/game-lab/">← ゲーム研究所</a>　<a href="/ja/">Blayceトップ</a></p>
</div>
<script src="/assets/game/rakugaki-ken.js" defer></script>`;
}

function kyouNoEkiPage(lang) {
  if (lang === "en") {
    return gameIntroPageEn("kyou-no-eki");
  }
  return `
<link rel="stylesheet" href="/assets/game/kyou-no-eki.css">
<div class="kne-fullscreen">
  <div id="kne-root">
    <p>読み込んでいます……</p>
  </div>
  <p class="kne-attribution">駅データ出典: HeartRails Express API　<a href="/ja/game-lab/">← ゲーム研究所</a>　<a href="/ja/">Blayceトップ</a></p>
</div>
<script src="/assets/game/kyou-no-eki-data.js" defer></script>
<script src="/assets/game/kyou-no-eki.js" defer></script>`;
}

function typingKusePage(lang) {
  if (lang === "en") {
    return gameIntroPageEn("typing-kuse");
  }
  return `
<link rel="stylesheet" href="/assets/game/typing-kuse.css">
<div class="tk-fullscreen">
  <div id="tk-root">
    <p>読み込んでいます……</p>
  </div>
  <p class="tk-attribution">計測データは端末内だけで処理します　<a href="/ja/game-lab/">← ゲーム研究所</a>　<a href="/ja/">Blayceトップ</a></p>
</div>
<script src="/assets/game/typing-kuse.js" defer></script>`;
}

function desktopTankenPage(lang) {
  if (lang === "en") {
    return gameIntroPageEn("desktop-tanken");
  }
  return `
<link rel="stylesheet" href="/assets/game/desktop-tanken.css">
<div class="dt-fullscreen">
  <div id="dt-root">
    <p>読み込んでいます……</p>
  </div>
  <p class="dt-attribution">登場人物・ファイルはすべてフィクションです　<a href="/ja/game-lab/">← ゲーム研究所</a>　<a href="/ja/">Blayceトップ</a></p>
</div>
<script src="/assets/game/desktop-tanken.js" defer></script>`;
}

function routeGuessPage(lang) {
  if (lang === "en") {
    return gameIntroPageEn("route-guess");
  }
  return `
<link rel="stylesheet" href="/assets/game/route-guess.css">
<div class="rg-fullscreen">
  <div id="rg-game-root">
    <p>読み込んでいます……</p>
  </div>
  <p class="rg-attribution">路線形状出典: 国土数値情報 鉄道データ（国土交通省）を簡略化　<a href="/ja/game-lab/">← ゲーム研究所</a>　<a href="/ja/">Blayceトップ</a></p>
</div>
<script src="/assets/game/route-guess.js" defer></script>`;
}

function kuniAtePage(lang) {
  if (lang === "en") {
    return gameIntroPageEn("kuni-ate");
  }
  return `
<link rel="stylesheet" href="/assets/game/kuni-ate.css">
<div class="ka-fullscreen">
  <div id="ka-game-root">
    <p>読み込んでいます……</p>
  </div>
  <p class="ka-attribution">国の形出典: Natural Earth（パブリックドメイン）を簡略化・海外領土や離島は省略　<a href="/ja/game-lab/">← ゲーム研究所</a>　<a href="/ja/">Blayceトップ</a></p>
</div>
<script src="/assets/game/kuni-ate.js" defer></script>`;
}

function japanMapPuzzlePage(lang) {
  if (lang === "en") {
    return gameIntroPageEn("japan-map-puzzle");
  }
  return `
<link rel="stylesheet" href="/assets/game/japan-map-puzzle.css">
<div class="jm-fullscreen">
  <div id="jm-game-root">
    <p>読み込んでいます……</p>
  </div>
  <p class="jm-attribution">県の形出典: Natural Earth（パブリックドメイン）を簡略化・離島省略　<a href="/ja/game-lab/">← ゲーム研究所</a>　<a href="/ja/">Blayceトップ</a></p>
</div>
<script src="/assets/game/japan-map-data.js" defer></script>
<script src="/assets/game/japan-map-puzzle.js" defer></script>`;
}

function ifWorldPage(lang) {
  if (lang === "en") {
    return gameIntroPageEn("if-world");
  }
  return `
<link rel="stylesheet" href="/assets/game/if-world.css">
<div class="ifw-fullscreen">
  <div id="ifw-root">
    <p>読み込んでいます……</p>
  </div>
  <p class="ifw-attribution">会社・人物は架空です。国・都道府県・県/州・市の初期値は概算（区画への配分は推定）。地図出典: Natural Earth（パブリックドメイン）簡略化、実地図表示は © OpenStreetMap contributors。チャット指示・AI年代記はAIが解釈します（無料枠あり）　<a href="/ja/game-lab/">← ゲーム研究所</a>　<a href="/ja/">Blayceトップ</a></p>
</div>
<script src="/assets/game/if-world-map-data.js" defer></script>
<script src="/assets/game/if-world.js" defer></script>`;
}

function iroChigaiPage(lang) {
  if (lang === "en") {
    return gameIntroPageEn("iro-chigai");
  }
  return `
<link rel="stylesheet" href="/assets/game/iro-chigai.css">
<div class="ic-fullscreen">
  <div id="ic-root">
    <p>読み込んでいます……</p>
  </div>
  <p class="ic-attribution">ベスト記録は端末内にだけ保存します　<a href="/ja/game-lab/">← ゲーム研究所</a>　<a href="/ja/">Blayceトップ</a></p>
</div>
<script src="/assets/game/iro-chigai.js" defer></script>`;
}

function pittari10Page(lang) {
  if (lang === "en") {
    return gameIntroPageEn("pittari-10");
  }
  return `
<link rel="stylesheet" href="/assets/game/pittari-10.css">
<div class="p10-fullscreen">
  <div id="p10-root">
    <p>読み込んでいます……</p>
  </div>
  <p class="p10-attribution">ベスト記録は端末内にだけ保存します　<a href="/ja/game-lab/">← ゲーム研究所</a>　<a href="/ja/">Blayceトップ</a></p>
</div>
<script src="/assets/game/pittari-10.js" defer></script>`;
}

function worksPage(lang) {
  return `
<section class="product-hero"><div class="container">
  <span class="eyebrow">WORKS</span>
  <h1>${t(lang, "Works", "作品")}</h1>
  <p class="lead">${t(lang,
    "Things Heru has built: a text-on-image web tool and a local AI platform.",
    "Heruが作ってきたもの。画像文字入れWebツールと、ローカルAIプラットフォーム。")}</p>
</div></section>
<section class="section" style="padding-top:20px"><div class="container">${worksGrid(lang)}</div></section>`;
}

function toolsIndexPage(lang) {
  return `
<section class="product-hero"><div class="container">
  <span class="eyebrow">TOOLS</span>
  <h1>${t(lang, "Tools", "ツール集")}</h1>
  <p class="lead">${t(lang,
    "Small free tools that run entirely in your browser. Your input never leaves your device.",
    "ブラウザだけで動く無料の小さなツール集。入力したデータが端末の外に出ることはありません。")}</p>
</div></section>
<section class="section" style="padding-top:20px"><div class="container">${categoryNav(lang, "")}${toolsGrouped(lang)}</div></section>`;
}

function homePage(lang) {
  return `${hero(lang)}
<section class="section" style="padding-top:8px">
  <div class="container">
    <div class="section-head reveal"><span class="eyebrow">WORKS</span>
      <h2>${t(lang, "Works", "作品")}</h2>
      <p>${t(lang, "From a text-on-image tool used in the browser to a local AI runtime written from scratch.", "ブラウザで使える文字入れツールから、ゼロから書いたローカルAIランタイムまで。")}</p>
    </div>
    ${worksGrid(lang)}
  </div>
</section>
<section class="section" style="padding-top:0">
  <div class="container">
    <div class="section-head reveal"><span class="eyebrow">TOOLS</span>
      <h2>${t(lang, "Tools", "ツール集")}</h2>
      <p>${t(lang, "Small utilities that run entirely in your browser. Nothing you type is sent anywhere.", "ブラウザだけで完結する小さな道具たち。入力した内容がどこかに送信されることはありません。")}</p>
    </div>
    ${categoryNav(lang, urlFor(lang, "tools"))}
    ${toolsGrid(lang)}
  </div>
</section>
<section class="section" style="padding-top:0">
  <div class="container">
    <div class="section-head reveal"><span class="eyebrow">GAME LAB</span>
      <h2>${t(lang, "Game Lab", "ゲーム研究所")}</h2>
      <p>${t(lang, "Thirteen free browser games: guess your nearest station, doodle prefectures and countries, a daily station quiz, a desktop mystery, and an AI world simulator.", "無料ブラウザゲーム13作。最寄駅当て、落書き県当て、国当て、今日の駅、デスクトップ探検、AIが歴史を書き換える世界シミュレーターまで。")}</p>
    </div>
    ${gameLabGrid(lang)}
  </div>
</section>
<section class="section" style="padding-top:0">
  <div class="container">
    <div class="section-head reveal"><span class="eyebrow">NEXUS</span>
      <h2>${t(lang, "Your AI. Your Hardware. Your Control.", "あなたのAIを、あなたのハードウェアで、あなたの管理下に。")}</h2>
      <p>${t(lang, "NEXUS is a local AI platform built around an independent inference runtime — no Ollama, no llama.cpp inside.", "NEXUSは独自推論ランタイムを中心としたローカルAIプラットフォーム。Ollamaもllama.cppも組み込んでいません。")}</p>
    </div>
    ${productGrid(lang)}
    <div class="hero-actions" style="margin-top:18px">
      <a class="btn" href="${urlFor(lang, "products")}">${t(lang, "Explore NEXUS", "NEXUSを見る")} →</a>
      <a class="btn" href="${urlFor(lang, "download")}">${t(lang, "Download", "ダウンロード")}</a>
    </div>
  </div>
</section>`;
}

function productsPage(lang) {
  return `
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "PRODUCTS", "製品")}</span><h1>${t(lang, "The NEXUS stack.", "NEXUSスタック。")}</h1><p class="lead">${t(lang, "Four surfaces, one shared runtime, settings, sessions, and context model.", "4つの入口、共有される単一のRuntime・設定・セッション・Contextモデル。")}</p></div></section>
<section class="section" style="padding-top:20px"><div class="container">${productGrid(lang)}</div></section>
<section class="section"><div class="container"><div class="notice">${t(lang, "Development status: features marked Planned are not available. The API Server is local-only by default; LAN mode requires an API key and TLS termination for real exposure.", "開発状況: Plannedの機能は利用できません。API Serverは既定でローカルのみです。LAN公開にはAPIキーとTLS終端が必要です。")}</div></div></section>`;
}

const products = {
  runtime: {
    key: "runtime", path: "products/runtime", nav: "products",
    en: "NEXUS Runtime", ja: "NEXUS Runtime",
    taglineEn: "An independent C++ inference engine for CPU and AMD Vulkan.",
    taglineJa: "CPUとAMD Vulkanのための独自C++推論エンジン。",
    availableEn: ["Llama-family GGUF inference", "Quantized CPU matmul (Q4/Q5/Q6/Q8)", "Full-GPU and hybrid Vulkan paths", "Paged KV cache", "CPU, full-GPU, and hybrid prefix cache", "Prefill/decode cancellation checkpoints", "Exact TTFT, cache, and KV statistics"],
    availableJa: ["Llama系GGUF推論", "CPU量子化Matmul（Q4/Q5/Q6/Q8）", "Full GPU / Hybrid Vulkan", "Paged KV Cache", "CPU / Full GPU / Hybrid Prefix Cache", "Prefill/Decodeキャンセル確認", "正確なTTFT・Cache・KV統計"],
    plannedEn: ["KV cache quantization", "Speculative decoding", "Gemma2/Phi-3 Vulkan inference (CPU inference is available)"],
    plannedJa: ["KV Cache量子化", "投機的デコード", "Gemma2/Phi-3のVulkan推論（CPU推論は利用可能）"],
  },
  gui: {
    key: "gui", path: "products/gui", nav: "products",
    en: "NEXUS Web GUI", ja: "NEXUS Web GUI",
    taglineEn: "A browser interface served by the local API server, with no build step.",
    taglineJa: "ローカルAPIサーバーが配信する、ビルド不要のブラウザインターフェース。",
    availableEn: ["Tray-resident app: click the tray icon to open the GUI, right-click for model status, auto-start toggle, and quit", "Streaming chat with stop, copy, and measured tok/s", "Conversation history in the browser, with Markdown/text export", "Text-file attachments included in the prompt", "Model load/unload, one-click catalog downloads for all 15 models (progress, cancel, SHA-256 verification, load after download), and an installed-model list", "Opens without a model and reopens the last loaded model on the next start", "Saved-conversation import from the conversations folder", "Dashboard with real health/node data only", "Generation-parameter sliders with custom numeric entry", "Response-language setting shared via preferences.ini"],
    availableJa: ["トレイ常駐アプリ：アイコンクリックでGUI、右クリックでモデル状態・自動起動切替・終了", "生成停止・コピー・実測tok/s付きストリーミングチャット", "ブラウザ内の会話履歴とMarkdown/テキスト書き出し", "テキストファイル添付（プロンプトに含める方式）", "モデルload/unload、カタログ全15モデルのワンクリックダウンロード（進捗・キャンセル・SHA-256検証・完了後そのまま読み込み）、インストール済み一覧", "モデル無しで起動し、前回読み込んだモデルを次回自動で再開", "conversationsフォルダからの保存済み会話インポート", "実データのみのダッシュボード（health/node）", "生成パラメータのスライダー＋カスタム数値入力", "preferences.ini共有の応答言語設定"],
    plannedEn: ["Session rename", "Agent mode"],
    plannedJa: ["セッションのリネーム", "エージェントモード"],
  },
  api: {
    key: "api", path: "products/api-server", nav: "products",
    en: "NEXUS API Server", ja: "NEXUS API Server",
    taglineEn: "A local API that exposes the Runtime without hiding its limits.",
    taglineJa: "Runtimeの限界を隠さず公開するローカルAPI。",
    availableEn: ["GET /health", "GET /v1/models and /v1/models/{id}", "GET /v1/models/{id}/status", "POST /v1/completions", "POST /v1/chat/completions with SSE streaming", "Multi-turn assistant and tool-result messages", "Prompt-based tool calls with JSON Schema validation", "POST /v1/embeddings (explicit --embeddings pooled)", "In-memory sessions; optional JSON-file persistence", "REST model load/unload/cancel with progress", "Bounded generation admission with 503 + Retry-After", "GET /metrics Prometheus text", "OpenAPI 3.1 + API Explorer", "Bearer API key and LAN key requirement", "Validated JSON object/schema output"],
    availableJa: ["GET /health", "GET /v1/models と /v1/models/{id}", "GET /v1/models/{id}/status", "POST /v1/completions", "POST /v1/chat/completions（SSE）", "複数ターンとTool結果メッセージ", "JSON Schema検証付きPromptベースTool Calling", "POST /v1/embeddings（--embeddings pooled指定時）", "メモリ内セッション、任意のJSONファイル永続化", "RESTモデルload/unload/cancelと進捗", "503 + Retry-After付きの有限Generation Admission", "GET /metrics Prometheusテキスト", "OpenAPI 3.1 + API Explorer", "Bearer APIキー、LANキー必須", "JSON object/schemaの生成後検証"],
    plannedEn: ["Native/grammar-constrained tool tokens", "Tool-call streaming", "Session TTL eviction", "Constrained decoding"],
    plannedJa: ["ネイティブ/文法制約Toolトークン", "Tool Callストリーミング", "セッションTTL削除", "制約付きデコード"],
  },
};

function productPage(lang, product) {
  return `
<section class="product-hero"><div class="container">
  <span class="eyebrow">${t(lang, "PRODUCT", "製品")}</span>
  <h1>${esc(product[lang])}</h1>
  <p class="lead">${esc(t(lang, product.taglineEn, product.taglineJa))}</p>
</div></section>
<section class="section" style="padding-top:10px"><div class="container product-grid">
  <div>
    <div class="panel reveal"><h3>${t(lang, "Available now", "利用可能")}</h3><ul class="checklist">${product.availableEn.map((_, i) => `<li>${esc(t(lang, product.availableEn[i], product.availableJa[i]))}</li>`).join("")}</ul></div>
    <div class="panel reveal" style="margin-top:18px"><h3>${t(lang, "Planned / not complete", "予定 / 未完成")}</h3><ul class="checklist">${product.plannedEn.map((_, i) => `<li class="planned">${esc(t(lang, product.plannedEn[i], product.plannedJa[i]))}</li>`).join("")}</ul></div>
  </div>
  <aside class="panel reveal"><h3>${t(lang, "Status", "状態")}</h3>
    <p class="small">${t(lang, "NEXUS 2.0.0 for Windows x64. Automated tests and CI pass for implemented features; real-machine verification of some paths is still ongoing and stated where it applies.", "Windows x64向けNEXUS 2.0.0。実装済み機能は自動テストとCIを通過しています。一部経路の実機検証は継続中で、該当箇所に明記します。")}</p>
    <hr>
    <p class="small"><strong>${t(lang, "License", "ライセンス")}:</strong> MIT</p>
    <p class="small"><strong>${t(lang, "Platform", "プラットフォーム")}:</strong> Windows (primary), Linux CPU build</p>
    <p class="small"><strong>${t(lang, "Version", "バージョン")}:</strong> ${VERSION}</p>
    <a class="btn" href="${urlFor(lang, "docs")}" style="margin-top:10px">${t(lang, "Read documentation", "ドキュメント")} →</a>
  </aside>
</div></section>`;
}

function performancePage(lang) {
  return `
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "PERFORMANCE", "性能")}</span><h1>${t(lang, "Measured, with context.", "条件とともに示す実測値。")}</h1><p class="lead">${t(lang, "Tiny-model and real Mistral-7B measurements on one development machine, with the conditions and failures stated. They are not competitor results.", "1台の開発機でのtiny modelと実Mistral-7Bの測定です。条件と失敗も明記します。競合製品の結果ではありません。")}</p></div></section>
<section class="section" style="padding-top:10px"><div class="container">
  <h3>${t(lang, "Mistral-7B-Instruct Q4_K_M (Phase 4)", "Mistral-7B-Instruct Q4_K_M（Phase 4）")}</h3>
  <div class="table-wrap reveal" tabindex="0"><table>
    <thead><tr><th>${t(lang, "Placement", "配置")}</th><th>${t(lang, "Cache", "Cache")}</th><th>TTFT mean ± SD</th><th>${t(lang, "Reuse", "再利用率")}</th><th>${t(lang, "Generation", "生成")}</th></tr></thead>
    <tbody>
      <tr><td>CPU</td><td>ON</td><td>1,353.4 ± 4.6 ms</td><td>89.19%</td><td>2.80 tok/s</td></tr>
      <tr><td>CPU</td><td>OFF</td><td>12,219.5 ± 115.7 ms</td><td>0%</td><td>2.81 tok/s</td></tr>
      <tr><td>${t(lang, "Full GPU Vulkan", "Full GPU Vulkan")}</td><td>ON</td><td>166.4 ± 6.4 ms</td><td>89.74%</td><td>20.68 tok/s</td></tr>
      <tr><td>${t(lang, "Full GPU Vulkan", "Full GPU Vulkan")}</td><td>OFF</td><td>1,516.4 ± 9.1 ms</td><td>0%</td><td>21.45 tok/s</td></tr>
      <tr><td>${t(lang, "Hybrid Vulkan 8/32", "Hybrid Vulkan 8/32")}</td><td>ON</td><td>1,131.6 ± 8.4 ms</td><td>90.24%</td><td>3.53 tok/s</td></tr>
      <tr><td>${t(lang, "Hybrid Vulkan 8/32", "Hybrid Vulkan 8/32")}</td><td>OFF</td><td>11,536.6 ± 78.8 ms</td><td>0%</td><td>3.50 tok/s</td></tr>
    </tbody>
  </table></div>
  <p class="small muted" style="margin-top:12px">${t(lang, "5 trials, context 2048, identical prompts for ON/OFF, Greedy outputs matched. Full GPU 977-token prompt at context 4096: 38.5 s prefill / 17.5 tok/s. Hybrid 8/32 context 8192: 1,218-token prompt took 436.5 s to prefill; it is not interactive for long context. One machine, one model/quantization; not a competitor benchmark.", "5試行、Context 2048、ON/OFFで同一Prompt、Greedy出力一致。Full GPUのContext 4096・977-token PromptはPrefill 38.5秒 / 17.5 tok/s。Hybrid 8/32のContext 8192・1,218-token PromptはPrefill 436.5秒で、長いContextでは対話利用に適しません。1台・1モデル/量子化の測定で、競合Benchmarkではありません。")}</p>
  <h3 style="margin-top:30px">${t(lang, "Tiny-model baseline", "tiny model基準値")}</h3>
  <div class="table-wrap reveal" tabindex="0"><table>
    <thead><tr><th>${t(lang, "Condition", "条件")}</th><th>${t(lang, "Cache", "Cache")}</th><th>TTFT</th><th>${t(lang, "Generation", "生成")}</th></tr></thead>
    <tbody>
      <tr><td>${t(lang, "CPU, 5 turns, 1,248-token prompt", "CPU・5ターン・1,248 tokens")}</td><td>998 / 250 (79%)</td><td>498.3 ms</td><td>447.7 tok/s</td></tr>
      <tr><td>${t(lang, "CPU, cache disabled", "CPU・Cache無効")}</td><td>0 / 1,248 (0%)</td><td>1,441.4 ms</td><td>375.7 tok/s</td></tr>
      <tr><td>${t(lang, "AMD RX 9060 XT Vulkan, 3 turns, 760-token prompt", "AMD RX 9060 XT Vulkan・3ターン・760 tokens")}</td><td>506 / 254 (66%)</td><td>33.5 ms</td><td>316.4 tok/s</td></tr>
      <tr><td>${t(lang, "AMD RX 9060 XT Vulkan, cache disabled", "AMD RX 9060 XT Vulkan・Cache無効")}</td><td>0 / 760 (0%)</td><td>54.7 ms</td><td>498.0 tok/s</td></tr>
      <tr><td>${t(lang, "Hybrid Vulkan 1/5 layers, cache enabled, paired run", "Hybrid Vulkan 1/5レイヤー・Cache有効・ペア測定")}</td><td>16 / 20 (80%)</td><td>3.4 ms</td><td>3,850.6 tok/s</td></tr>
      <tr><td>${t(lang, "Hybrid Vulkan 1/5 layers, cache disabled, paired run", "Hybrid Vulkan 1/5レイヤー・Cache無効・ペア測定")}</td><td>0 / 20 (0%)</td><td>8.6 ms</td><td>4,399.9 tok/s</td></tr>
    </tbody>
  </table></div>
  <h3 style="margin-top:30px">${t(lang, "Repeated trials (5 paired runs, context 512)", "反復測定（5ペア、Context 512）")}</h3>
  <div class="table-wrap reveal" tabindex="0"><table>
    <thead><tr><th>${t(lang, "Placement", "配置")}</th><th>${t(lang, "Cache", "Cache")}</th><th>TTFT mean ± SD</th><th>${t(lang, "Median", "中央値")}</th><th>${t(lang, "Reuse", "再利用率")}</th></tr></thead>
    <tbody>
      <tr><td>CPU</td><td>ON</td><td>2.31 ± 0.52 ms</td><td>2.08 ms</td><td>94.03%</td></tr>
      <tr><td>CPU</td><td>OFF</td><td>12.29 ± 0.69 ms</td><td>12.16 ms</td><td>0%</td></tr>
      <tr><td>${t(lang, "Full GPU Vulkan", "Full GPU Vulkan")}</td><td>ON</td><td>2.86 ± 1.14 ms</td><td>3.39 ms</td><td>94.37%</td></tr>
      <tr><td>${t(lang, "Full GPU Vulkan", "Full GPU Vulkan")}</td><td>OFF</td><td>5.10 ± 0.63 ms</td><td>4.97 ms</td><td>0%</td></tr>
      <tr><td>${t(lang, "Hybrid Vulkan 1/5", "Hybrid Vulkan 1/5")}</td><td>ON</td><td>3.94 ± 0.87 ms</td><td>3.72 ms</td><td>94.74%</td></tr>
      <tr><td>${t(lang, "Hybrid Vulkan 1/5", "Hybrid Vulkan 1/5")}</td><td>OFF</td><td>42.80 ± 2.58 ms</td><td>43.94 ms</td><td>0%</td></tr>
    </tbody>
  </table></div>
  <p class="small muted" style="margin-top:12px">${t(lang, "The repeated tiny-model rows use 67-76-token prompts and five paired trials. They are a separate condition from both the 1,248-token tiny table and the Mistral table above.", "反復tiny model行は67〜76 tokensのPromptと5ペア測定を使用します。上の1,248-token tiny表とMistral表とは別条件です。")}</p>
  <div class="notice reveal" style="margin-top:22px"><strong>${t(lang, "Important limits", "重要な制限")}</strong><br>${t(lang, "Mistral-7B-Instruct Q4_K_M is present and measured; it is not redistributed. Environment: AMD Ryzen 7 5700X, Radeon RX 9060 XT 8GB, 32GB RAM. The tiny-model rows are a separate condition. Hybrid 8/32 long-context prefill is very slow. Ollama, LM Studio, and llama.cpp were not installed for an equal-condition comparison.", "Mistral-7B-Instruct Q4_K_Mは存在し測定済みですが、再配布はしません。環境: AMD Ryzen 7 5700X、Radeon RX 9060 XT 8GB、RAM 32GB。tiny modelの行は別条件です。Hybrid 8/32の長いContext Prefillは非常に低速です。Ollama、LM Studio、llama.cppは同一条件比較のために未導入です。")}</div>
  <div class="stat-grid" style="margin-top:22px">
    <div class="stat reveal"><div class="value">-65.4%</div><div class="label">${t(lang, "CPU TTFT change", "CPU TTFT変化")}</div><div class="note">${t(lang, "Same prompt, cache on/off", "同一Prompt・Cache ON/OFF")}</div></div>
    <div class="stat reveal"><div class="value">-38.7%</div><div class="label">${t(lang, "Vulkan TTFT change", "Vulkan TTFT変化")}</div><div class="note">${t(lang, "Same prompt, cache on/off", "同一Prompt・Cache ON/OFF")}</div></div>
    <div class="stat reveal"><div class="value">-90.8%</div><div class="label">${t(lang, "Hybrid TTFT change", "Hybrid TTFT変化")}</div><div class="note">${t(lang, "5 paired runs, 1/5 layers", "5ペア・1/5レイヤー")}</div></div>
    <div class="stat reveal"><div class="value">172–185 ms</div><div class="label">${t(lang, "Cancellation", "キャンセル")}</div><div class="note">${t(lang, "Tiny model, prefill checkpoint", "tiny model・prefill checkpoint")}</div></div>
  </div>
  <p class="small muted" style="margin-top:22px">${t(lang, "Measurement conditions and the full methodology are documented in the repository: docs/BENCHMARK_METHODOLOGY.md and docs/PERFORMANCE_BASELINE.md.", "測定条件と完全な手法はリポジトリの docs/BENCHMARK_METHODOLOGY.md と docs/PERFORMANCE_BASELINE.md に記録しています。")}</p>
</div></section>`;
}

function developersPage(lang) {
  return `
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "DEVELOPERS", "開発者")}</span><h1>${t(lang, "Build against the local runtime.", "ローカルRuntimeで開発する。")}</h1><p class="lead">${t(lang, "Chat, streaming, validated tool calls, persistent sessions, model lifecycle, and Python, TypeScript, and C++ clients.", "chat、streaming、検証付きTool Calling、永続セッション、モデルライフサイクル、Python・TypeScript・C++クライアント。")}</p></div></section>
<section class="section" style="padding-top:10px"><div class="container">
  <div class="grid cols-2">
    <div class="panel reveal"><h3>${t(lang, "Quick start", "クイックスタート")}</h3>
<pre><code><span class="c"># start the local server (no download)</span>
nexus-server --model model.gguf --api-key secret

<span class="c"># chat</span>
curl http://127.0.0.1:8080/v1/chat/completions \\
  -H "Authorization: Bearer secret" \\
  -H "Content-Type: application/json" \\
  -d '{"messages":[{"role":"user","content":"Hello"}],"max_tokens":32}'</code></pre>
      <p class="small">${t(lang, "Embeddings are disabled by default. Add <code>--embeddings pooled</code> to opt into the experimental pooled-token method.", "Embeddingsは既定で無効です。<code>--embeddings pooled</code>を指定した場合のみ実験的なpooled-token方式を利用できます。")}</p>
    </div>
    <div class="panel reveal"><h3>${t(lang, "API surface", "API一覧")}</h3>
      <div class="table-wrap" tabindex="0"><table><thead><tr><th>Endpoint</th><th>${t(lang, "Status", "状態")}</th></tr></thead><tbody>
        <tr><td><code>GET /health</code></td><td>${badge("available", lang)}</td></tr>
        <tr><td><code>GET /v1/models</code></td><td>${badge("available", lang)}</td></tr>
        <tr><td><code>GET /v1/models/{id}/status</code></td><td>${badge("available", lang)}</td></tr>
        <tr><td><code>POST /v1/chat/completions</code></td><td>${badge("available", lang)}</td></tr>
        <tr><td><code>POST /v1/embeddings</code></td><td>${badge("experimental", lang)}</td></tr>
        <tr><td><code>/v1/sessions/*</code></td><td>${badge("available", lang)}</td></tr>
        <tr><td><code>POST /v1/models/load</code> + unload/cancel</td><td>${badge("available", lang)}</td></tr>
        <tr><td>${t(lang, "Tool calls (caller-executed)", "Tool Calling（呼び出し側が実行）")}</td><td>${badge("experimental", lang)}</td></tr>
        <tr><td>MCP stdio server</td><td>${badge("available", lang)}</td></tr>
        <tr><td>${t(lang, "MCP client / single-loop agent", "MCPクライアント / 単一ループAgent")}</td><td>${badge("available", lang)}</td></tr>
      </tbody></table></div>
    </div>
  </div>
  <div class="panel reveal" style="margin-top:18px"><h3>${t(lang, "API Explorer and OpenAPI", "API ExplorerとOpenAPI")}</h3><p>${t(lang, "Inspect the OpenAPI 3.1 document and send local requests from the browser. CORS is opt-in; API keys stay out of the URL.", "OpenAPI 3.1仕様を確認し、ブラウザからローカルAPIへリクエストを送信できます。CORSはopt-inで、APIキーをURLへ含めません。")}</p><div class="hero-actions"><a class="btn primary" href="${urlFor(lang, "explorer")}">${t(lang, "Open API Explorer", "API Explorerを開く")} →</a><a class="btn" href="/openapi.json" target="_blank" rel="noopener">OpenAPI 3.1 JSON</a></div></div>
  <div class="panel reveal" style="margin-top:18px"><h3>${t(lang, "Tool call request", "Tool Callリクエスト")}</h3>
<pre><code>curl http://127.0.0.1:8080/v1/chat/completions \\
  -H "Authorization: Bearer secret" \\
  -H "Content-Type: application/json" \\
  -d '{
    "messages":[{"role":"user","content":"Time in UTC?"}],
    "tools":[{"type":"function","function":{
      "name":"clock",
      "parameters":{"type":"object",
        "properties":{"zone":{"type":"string"}},
        "required":["zone"]}
    }}]
  }'</code></pre>
    <p class="small">${t(lang, "The response contains <code>tool_calls</code>. The server does not execute them. Send the real result back as a <code>tool</code> message after your own approval step.", "応答には<code>tool_calls</code>が含まれます。サーバーは実行しません。独自の承認後に実際の結果を<code>tool</code>メッセージとして返してください。")}</p>
  </div>
  <div class="grid cols-3" style="margin-top:18px">
    <div class="card reveal"><h3>${t(lang, "Structured output", "Structured Output")}</h3><p>${t(lang, "JSON object and a supported JSON Schema subset are validated after generation. This is not grammar-constrained decoding; invalid output returns 422.", "JSON objectと対応サブセットのJSON Schemaを生成後に検証します。文法制約デコードではなく、不正出力は422を返します。")}</p><span class="tag">${badge("experimental", lang)}</span></div>
    <div class="card reveal"><h3>${t(lang, "Tool calling", "Tool Calling")}</h3><p>${t(lang, "The model returns JSON tool calls; arguments are schema-validated. The server never executes a tool. The CLI and CLI can display the proposed calls; they do not execute them automatically. Real Mistral passed 17/17 prompt-based cases after prompt-policy and JSON Schema fixes; this is not native tool-token calling.", "モデルはJSON Tool Callを返し、引数をSchema検証します。サーバーはToolを自動実行しません。CLIは提案された呼び出しを表示できますが、自動実行はしません。実MistralはPromptポリシーとJSON Schema修正後にPromptベースの17件すべてへ成功しました。ネイティブToolトークンではありません。")}</p><span class="tag">${badge("experimental", lang)}</span></div>
    <div class="card reveal"><h3>${t(lang, "MCP client / agent", "MCP Client / Agent")}</h3><p>${t(lang, "A dependency-free stdio MCP client performs initialize, tools/list, tools/call, and resources/read. The single-loop agent requires approval for every MCP tool and bounds rounds and timeouts. Nine tests use an independent external MCP peer, including reconnect, timeout, and a 1 MB response.", "依存なしstdio MCPクライアントがinitialize、tools/list、tools/call、resources/readを実行します。単一ループAgentはMCP Toolごとの承認を必須とし、回数とTimeoutを制限します。独立した外部MCP Peerで再接続、Timeout、1MB応答を含む9テストを実施しています。")}</p><span class="tag">${badge("available", lang)}</span></div>
    <div class="card reveal"><h3>${t(lang, "Stateful sessions", "Stateful Sessions")}</h3><p>${t(lang, "Create a session, add messages, and continue with shared Context planning. In-memory by default; optional JSON-file persistence survives restart with backup and corruption recovery.", "セッションを作成し、メッセージを追加し、共有Context計画で継続します。既定はメモリ内。任意のJSONファイル永続化はバックアップと破損復旧付きで再起動後も保持します。")}</p><span class="tag">${badge("available", lang)}</span></div>
    <div class="card reveal"><h3>${t(lang, "Three SDKs", "3つのSDK")}</h3><p>${t(lang, "Dependency-free Python, TypeScript/JavaScript with local package generation, and a C++ client with WinHTTP on Windows or POSIX sockets on Linux, including streaming and async calls.", "依存なしPython、ローカルパッケージ生成対応のTypeScript/JavaScript、WindowsはWinHTTP・LinuxはPOSIX Socketを使うC++クライアント。streaming/async対応。")}</p><span class="tag">${badge("available", lang)}</span></div>
    <div class="card reveal"><h3>${t(lang, "Runnable examples", "実行可能なサンプル")}</h3><p>${t(lang, "Python and TypeScript basic/streaming examples plus an approval-gated tool loop live in <code>examples/</code>. The basic/streaming set is executed against a temporary local stories260K server; no model is downloaded.", "Python/TypeScriptのbasic・streamingと承認必須Toolループを<code>examples/</code>に収録しています。basic/streamingは一時的なローカルstories260K Serverで実行検証済みで、モデルのダウンロードは行いません。")}</p><span class="tag">${badge("available", lang)}</span></div>
  </div>
  <p class="small muted" style="margin-top:22px">${t(lang, "Tool-call streaming and native tool tokens are not implemented. The API Explorer uses the OpenAPI 3.1 document; the repository docs remain authoritative.", "Tool CallストリーミングとネイティブToolトークンは未実装です。API ExplorerはOpenAPI 3.1仕様を使用し、リポジトリ内ドキュメントが正となります。")}</p>
</div></section>`;
}

function explorerPage(lang) {
  return `
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "DEVELOPER TOOLS", "開発ツール")}</span><h1>${t(lang, "API Explorer.", "API Explorer。")}</h1><p class="lead">${t(lang, "Inspect the OpenAPI 3.1 surface and send requests to a local NEXUS API Server. Requests are sent only when you click Send, and the API key is never placed in the URL.", "OpenAPI 3.1のAPI一覧を確認し、ローカルNEXUS API Serverへリクエストを送信できます。送信はSendを押した時だけ行われ、APIキーをURLへ含めません。")}</p></div></section>
<section class="section" style="padding-top:10px"><div class="container api-explorer">
  <div class="grid cols-2" style="align-items:start">
    <div class="panel reveal">
      <h3>${t(lang, "Request", "リクエスト")}</h3>
      <label>${t(lang, "Base URL", "Base URL")}
        <input id="api-base" value="http://127.0.0.1:8080" autocomplete="off" spellcheck="false">
      </label>
      <label>${t(lang, "API key", "APIキー")}
        <input id="api-key" type="password" autocomplete="off" placeholder="${t(lang, "Required if the server has a key", "Serverがキーを要求する場合に入力")}">
      </label>
      <label>${t(lang, "Endpoint", "エンドポイント")}
        <select id="api-endpoint"><option>${t(lang, "Loading OpenAPI…", "OpenAPIを読み込み中…")}</option></select>
      </label>
      <label>${t(lang, "Path", "Path")}
        <input id="api-path" autocomplete="off" spellcheck="false">
      </label>
      <label>${t(lang, "Request body (JSON)", "Request Body（JSON）")}
        <textarea id="api-body" rows="11" spellcheck="false"></textarea>
      </label>
      <div class="api-actions">
        <button type="button" class="btn primary" id="api-send">${t(lang, "Send request", "リクエスト送信")}</button>
        <button type="button" class="btn" id="api-copy">${t(lang, "Copy curl", "curlをコピー")}</button>
      </div>
      <p class="small muted" id="api-status" role="status">${t(lang, "Local requests only. The Explorer does not run tools automatically.", "ローカルリクエストのみ。Toolを自動実行しません。")}</p>
    </div>
    <div class="panel reveal">
      <h3>${t(lang, "Response", "レスポンス")}</h3>
      <pre id="api-response" class="api-response" aria-live="polite">${t(lang, "No request sent yet.", "まだリクエストを送信していません。")}</pre>
      <p class="small muted">${t(lang, "The API server must allow this site's origin. Start it with, for example, <code>--cors-origin http://127.0.0.1:4174</code>. CORS is off by default.", "API ServerがこのサイトのOriginを許可する必要があります。例: <code>--cors-origin http://127.0.0.1:4174</code>。CORSは既定で無効です。")}</p>
    </div>
  </div>
  <div class="notice reveal" style="margin-top:18px"><strong>${t(lang, "Safety", "安全性")}</strong><br>${t(lang, "The Explorer sends only the request you construct. Model-requested tools are never executed, and API keys are not stored or placed in the URL. Use a local API URL only.", "Explorerはあなたが構成したリクエストだけを送信します。モデル要求のToolは実行せず、APIキーは保存せずURLにも含めません。ローカルAPI URLのみを使用してください。")}</div>
</div></section>`;
}

function docsPage(lang) {
  const sections = [
    ["getting-started", t(lang, "Getting started", "はじめに"), t(lang,
      "<p>NEXUS is a local AI platform with an independent C++ inference runtime. The Web GUI and local API Server share models, conversations, context policy, and settings.</p><p>NEXUS 2.0.0 is available for Windows x64. The recommended way to install it is <code>NEXUS-Setup.exe</code> from the <a href=\"../download/\">download page</a>: it installs without administrator rights, starts the tray-resident app, and opens the Web GUI in your browser. No model is bundled; you download one from the GUI catalog or use a GGUF you already have. Building from source with CMake remains available for development or Linux use.</p>",
      "<p>NEXUSは独自C++推論ランタイムを中心としたローカルAIプラットフォームです。Web GUIとAPI Serverはモデル、会話、Contextポリシー、設定を共有します。</p><p>NEXUS 2.0.0はWindows x64向けに公開されています。推奨インストール方法は<a href=\"../download/\">ダウンロードページ</a>の<code>NEXUS-Setup.exe</code>です。管理者権限なしでインストールされ、トレイ常駐アプリが起動してブラウザでWeb GUIが開きます。モデルは同梱されていないため、GUIのカタログからダウンロードするか、手持ちのGGUFを使ってください。開発やLinux向けにはCMakeでのソースビルドも可能です。</p>")],
    ["quickstart", t(lang, "Quick Start", "クイックスタート"), t(lang,
      "<ol><li>Download <code>NEXUS-Setup.exe</code> from the download page and run it. If SmartScreen warns, choose <strong>More info</strong>, then <strong>Run anyway</strong> (the installer is not code-signed).</li><li>Finish the installer. The tray-resident app starts and the Web GUI opens in your browser. Later, click the tray icon to reopen the GUI; right-click it for model status, the Windows-logon auto-start toggle, and quit.</li><li>In the GUI, open the model catalog and download a model. Qwen2.5-7B-Instruct is the recommended starting point. Downloads show progress, can be cancelled, and are SHA-256 verified before loading.</li><li>When the download finishes, the model loads and you can start chatting. On the next start, the last loaded model is reopened automatically.</li></ol><p>Developers can also start the server directly with <code>nexus server --open</code> (no model argument needed) and connect a client to <code>http://127.0.0.1:8080/</code>.</p>",
      "<ol><li>ダウンロードページから<code>NEXUS-Setup.exe</code>を入手して実行します。SmartScreenの警告が出たら<strong>「詳細情報」</strong>→<strong>「実行」</strong>を選んでください（インストーラーは未署名です）。</li><li>インストーラーを完了すると、トレイ常駐アプリが起動してブラウザでWeb GUIが開きます。次回からはトレイアイコンをクリックするとGUIが開き、右クリックでモデル状態・Windowsログイン時自動起動の切替・終了ができます。</li><li>GUIのモデルカタログからモデルをダウンロードします。最初はQwen2.5-7B-Instructがおすすめです。ダウンロードは進捗表示・キャンセル・SHA-256検証付きで、完了後にそのまま読み込まれます。</li><li>読み込みが終わればチャット開始です。次回起動時は前回のモデルが自動で再開されます。</li></ol><p>開発者は<code>nexus server --open</code>（モデル指定不要）で直接サーバーを起動し、<code>http://127.0.0.1:8080/</code>へ接続することもできます。</p>")],
    ["errors", t(lang, "Errors and limits", "エラーと制限"), t(lang,
      "<p>Errors are JSON <code>{error:{message,type}}</code>. Branch on the status: 400 invalid request, 401 authentication, 404 not found, 409 lifecycle/session conflict, 413 limits, 422 context/tool/structured output, 429 rate limit, 501 not implemented, 503 model not loaded/session lock/generation busy, 507 session limit. Do not retry 400/422 unchanged. Generation admission defaults to one active generation and one waiter; excess requests get <code>503 server_busy</code> with <code>Retry-After</code>. Health, models, node, and session metadata remain outside the generation slot.</p>",
      "<p>エラーはJSON <code>{error:{message,type}}</code>です。Statusで分岐します: 400不正リクエスト、401認証、404未検出、409ライフサイクル/セッション競合、413上限、422 Context/Tool/Structured Output、429 Rate Limit、501未実装、503モデル未ロード/セッションロック/生成混雑、507セッション上限。400/422を同一内容で再試行しないでください。生成Admissionは既定で同時1件＋待機1件で、超過時は<code>503 server_busy</code>と<code>Retry-After</code>を返します。Health、Models、Node、Session metadataは生成スロットの外です。</p>")],
    ["installation", t(lang, "Installation", "インストール"), t(lang,
      "<p><strong>Installer (recommended, Windows 11 x64):</strong> run <code>NEXUS-Setup.exe</code> from the download page. It needs no administrator rights and installs per-user to <code>%LOCALAPPDATA%\\Programs\\NEXUS</code>. The Start Menu shortcut <strong>NEXUS</strong> launches the tray resident; auto-start at Windows logon is on by default and can be toggled in the installer or the tray menu. Uninstall from Windows Settings &gt; Apps. Models, conversations, and settings under <code>%LOCALAPPDATA%\\NEXUS</code> are preserved across install, upgrade, and uninstall.</p><p><strong>PowerShell alternative:</strong></p><pre><code>irm https://blayce.f5.si/install.ps1 | iex</code></pre><p><strong>Portable ZIP:</strong> extract <code>NEXUS-windows-x64.zip</code> and run <code>bin\\nexus-tray.exe</code>.</p><p><strong>From source (development / Linux):</strong> a C++20 toolchain (MinGW-w64 or MSVC) and CMake 3.24+ are required.</p><pre><code>cmake -S . -B build -DCMAKE_BUILD_TYPE=Release\ncmake --build build -j</code></pre>",
      "<p><strong>インストーラー（推奨、Windows 11 x64）:</strong>ダウンロードページの<code>NEXUS-Setup.exe</code>を実行してください。管理者権限は不要で、ユーザー単位で<code>%LOCALAPPDATA%\\Programs\\NEXUS</code>へインストールされます。スタートメニューの<strong>NEXUS</strong>がトレイ常駐アプリを起動します。Windowsログイン時の自動起動は既定で有効で、インストーラーまたはトレイメニューから切り替えられます。アンインストールはWindowsの「設定」→「アプリ」から行います。モデル・会話・設定（<code>%LOCALAPPDATA%\\NEXUS</code>）はインストール・更新・アンインストールでも保持されます。</p><p><strong>PowerShellによる代替インストール:</strong></p><pre><code>irm https://blayce.f5.si/install.ps1 | iex</code></pre><p><strong>ポータブルZIP:</strong><code>NEXUS-windows-x64.zip</code>を展開し、<code>bin\\nexus-tray.exe</code>を実行してください。</p><p><strong>ソースから（開発 / Linux）:</strong>C++20ツールチェーン（MinGW-w64またはMSVC）とCMake 3.24以上が必要です。</p><pre><code>cmake -S . -B build -DCMAKE_BUILD_TYPE=Release\ncmake --build build -j</code></pre>")],
    ["gui", t(lang, "Web GUI and management commands", "Web GUIと管理コマンド"), t(lang,
      "<p>The tray resident starts the local server and opens the Web GUI at <code>http://127.0.0.1:8080/</code>. The GUI opens without a model; download one from the catalog or pick an installed model, and the last loaded model is reopened on the next start. The <code>nexus</code> command keeps developer/administrator commands: <code>status</code>, <code>doctor</code>, <code>models</code>, <code>sessions</code>, <code>generate</code>, <code>benchmark</code>, <code>update</code>, and <code>uninstall</code>. Run <code>nexus --help</code> for the full list, or <code>nexus server --open</code> to start the server and open the GUI.</p>",
      "<p>トレイ常駐アプリがローカルサーバーを起動し、<code>http://127.0.0.1:8080/</code>でWeb GUIを開きます。GUIはモデル無しでも開き、カタログからダウンロードするかインストール済みモデルを選べます。前回読み込んだモデルは次回起動時に自動で再開されます。<code>nexus</code>コマンドには開発・管理用コマンド（<code>status</code>、<code>doctor</code>、<code>models</code>、<code>sessions</code>、<code>generate</code>、<code>benchmark</code>、<code>update</code>、<code>uninstall</code>）があります。全一覧は<code>nexus --help</code>、サーバー起動＋GUI表示は<code>nexus server --open</code>で確認・実行できます。</p>")],
    ["runtime", t(lang, "Runtime", "Runtime"), t(lang,
      "<p>The Runtime exposes <code>Engine</code>, <code>Tokenizer</code>, GGUF inspection, chat templates, benchmark, and system metrics. It supports llama-family and Qwen2 GGUF inference with CPU quantization and full-GPU/hybrid Vulkan. CPU, full-GPU, and hybrid placements reuse identical prompt prefixes through the real KV rewind path. Gemma 2 and Phi-3.5 inference run on CPU; Vulkan acceleration currently covers llama-family and Qwen2 models, and auto mode falls back to CPU with a stated reason for the others.</p>",
      "<p>Runtimeは<code>Engine</code>、<code>Tokenizer</code>、GGUF検査、Chat Template、Benchmark、システムメトリクスを提供します。llama系とQwen2のGGUF推論にCPU量子化とFull GPU/Hybrid Vulkanで対応します。CPU、Full GPU、Hybridの各配置で実KV rewindによる同一Prompt Prefix再利用を行います。Gemma 2とPhi-3.5の推論はCPUで動作します。Vulkan高速化は現在llama系とQwen2が対象で、それ以外は自動モードで理由を表示してCPUへフォールバックします。</p>")],
    ["api", t(lang, "API", "API"), t(lang,
      "<p>Start <code>nexus-server --model model.gguf --api-key secret</code>. Health and model list are documented in <code>docs/API_SERVER.md</code>. The server defaults to loopback. LAN mode requires an API key; internet exposure must use a TLS-terminating reverse proxy. Sessions are in-memory by default and can persist to a user-selected directory with <code>--session-dir</code>; a process lock rejects concurrent writers. Embeddings require <code>--embeddings pooled</code> and are experimental. Generation admission returns 503 <code>server_busy</code> with Retry-After. <code>/metrics</code> exposes Prometheus text. OpenAPI 3.1 is at <code>/openapi.json</code>, and the local API Explorer is at <code>/explorer/</code>; CORS is opt-in with <code>--cors-origin</code>.</p>",
      "<p><code>nexus-server --model model.gguf --api-key secret</code>で起動します。Healthとモデル一覧は<code>docs/API_SERVER.md</code>に記載しています。既定はループバックです。LANではAPIキーが必須で、インターネット公開にはTLS終端リバースプロキシが必要です。セッションは既定でメモリ内、<code>--session-dir</code>でユーザー選択のディレクトリへ永続化でき、プロセスロックが同時書き込みを拒否します。Embeddingsは<code>--embeddings pooled</code>指定時の実験的機能です。Generation Admissionは503 <code>server_busy</code>とRetry-Afterを返します。<code>/metrics</code>はPrometheusテキストを公開します。OpenAPI 3.1は<code>/openapi.json</code>、ローカルAPI Explorerは<code>/explorer/</code>にあり、CORSは<code>--cors-origin</code>でopt-inです。</p>")],
    ["tools", t(lang, "Tool Calling", "Tool Calling"), t(lang,
      "<p><code>tools</code>, <code>tool_choice</code>, <code>parallel_tool_calls</code>, and <code>max_tool_calls</code> request a prompt-based JSON tool call. Arguments are validated against the supported JSON Schema subset. The server returns <code>tool_calls</code> and <code>auto_executed:false</code>; it never runs a model-requested tool. Send the real result back as a <code>tool</code> message after approval. Real Mistral-7B-Instruct Q4_K_M passed 17/17 prompt-based cases on Full Vulkan after prompt-policy and JSON Schema fixes. Tool-call streaming and native tool tokens are not implemented.</p>",
      "<p><code>tools</code>、<code>tool_choice</code>、<code>parallel_tool_calls</code>、<code>max_tool_calls</code>でPromptベースのJSON Tool Callを要求します。引数は対応JSON Schemaサブセットで検証されます。サーバーは<code>tool_calls</code>と<code>auto_executed:false</code>を返し、モデル要求のToolを実行しません。承認後に実際の結果を<code>tool</code>メッセージとして返してください。実Mistral-7B-Instruct Q4_K_MはPromptポリシーとJSON Schema修正後にFull VulkanでPromptベースの17件すべてへ成功しました。Tool CallストリーミングとネイティブToolトークンは未実装です。</p>")],
    ["sdk", t(lang, "SDKs", "SDK"), t(lang,
      "<p>Python (<code>sdk/python</code>) is dependency-free. TypeScript/JavaScript (<code>sdk/typescript</code>) provides ESM, typed declarations, streaming, retries for safe methods, and local <code>npm pack</code>. The C++ SDK (<code>sdk/cpp</code>, target <code>NEXUS::CppSdk</code>) uses WinHTTP on Windows and POSIX sockets on Linux, with streaming and async calls. All three expose caller-executed tool calls; Python and TypeScript include approval-gated, timeout-bound tool loops.</p>",
      "<p>Python（<code>sdk/python</code>）は依存なしです。TypeScript/JavaScript（<code>sdk/typescript</code>）はESM、型定義、streaming、安全なメソッドのretry、ローカル<code>npm pack</code>に対応します。C++ SDK（<code>sdk/cpp</code>、ターゲット<code>NEXUS::CppSdk</code>）はWindowsでWinHTTP、LinuxでPOSIX Socketを使用し、streamingとasync呼び出しを提供します。3つとも呼び出し側実行のTool Callに対応し、PythonとTypeScriptは承認必須・Timeout付きのToolループを提供します。</p>")],
    ["mcp", t(lang, "MCP", "MCP"), t(lang,
      "<p><code>mcp/nexus_mcp.py</code> implements a dependency-free stdio MCP server. It negotiates supported protocol versions, exposes allowlisted tools and read-only resources, and returns method-not-found for unimplemented features. Default tools read health/models/status; <code>nexus_chat</code> requires an explicit allowlist entry. <code>mcp/nexus_mcp_client.py</code> provides initialize, tools/list, tools/call, resources/list, and resources/read, plus a bounded single-loop agent that requires approval for every MCP tool. Nine tests use an independent external MCP peer for reconnect, timeout, malformed response, a 1 MB response, schemas, and denial. Prompts, sampling, subscriptions, and multi-agent orchestration are not implemented.</p>",
      "<p><code>mcp/nexus_mcp.py</code>は依存なしのstdio MCPサーバーです。対応Protocol Versionを交渉し、許可制Toolと読み取り専用Resourceを公開し、未実装機能にはmethod-not-foundを返します。既定Toolはhealth/models/statusの読み取りで、<code>nexus_chat</code>は明示的な許可リスト登録が必要です。<code>mcp/nexus_mcp_client.py</code>はinitialize、tools/list、tools/call、resources/list、resources/readと、MCP Toolごとの承認を必須とする回数制限付き単一ループAgentを提供します。独立した外部MCP Peerで再接続、Timeout、不正応答、1MB応答、Schema、拒否の9テストを実施しています。Prompts、sampling、subscriptions、マルチAgent連携は未実装です。</p>")],
    ["model-lifecycle", t(lang, "Model lifecycle", "モデルライフサイクル"), t(lang,
      "<p>The CLI server owns its model. <code>POST /v1/models/load</code> starts a background load while the old model continues serving; status reports coarse, real phase progress. Cancellation is cooperative at phase boundaries. A failed load leaves the old model available. Unload drops the server owner reference, and in-flight generation keeps a safe snapshot; a new chat after unload returns JSON 503 <code>model_not_loaded</code>. Non-owning test servers return explicit 501. A large-to-large zero-downtime switch needs room for both models; otherwise unload first.</p>",
      "<p>CLIサーバーはモデルを所有します。<code>POST /v1/models/load</code>は旧モデルを提供しながらバックグラウンドでロードし、statusは実際の粗いフェーズ進捗を返します。キャンセルはフェーズ境界での協調方式です。ロード失敗時は旧モデルが利用可能なままです。Unloadはサーバーの所有参照を外し、実行中の生成は安全なスナップショットを保持します。unload後の新しいchatはJSON 503 <code>model_not_loaded</code>を返します。非所有のテストサーバーは明示的に501を返します。大規模同士の無停止切替には両モデル分の余裕が必要で、不足時は先にunloadします。</p>")],
    ["models", t(lang, "Models", "モデル"), t(lang,
      "<p>Models are local GGUF files and are not bundled with NEXUS. The GUI catalog lists 15 models (Mistral-7B, Llama-3.2-3B, Qwen2.5 0.5B/1.5B/3B/7B, Qwen2.5-Coder-3B/7B, Gemma-2-2B/9B, Phi-3-mini-4k, Phi-3.5-mini, DeepSeek-R1-Distill-Qwen-1.5B/7B, TinyLlama-1.1B) that can be downloaded in one click with progress, cancel, and SHA-256 verification, then loaded immediately. Qwen2.5-7B-Instruct is the recommended starting point. GGUF files you already have under <code>%LOCALAPPDATA%\\NEXUS\\models</code> appear in the installed-model list. Nothing is downloaded without your explicit action in the GUI or installer.</p>",
      "<p>モデルはローカルGGUFファイルで、NEXUSには同梱されていません。GUIのカタログには15モデル（Mistral-7B、Llama-3.2-3B、Qwen2.5 0.5B/1.5B/3B/7B、Qwen2.5-Coder-3B/7B、Gemma-2-2B/9B、Phi-3-mini-4k、Phi-3.5-mini、DeepSeek-R1-Distill-Qwen-1.5B/7B、TinyLlama-1.1B）があり、進捗・キャンセル・SHA-256検証付きでワンクリックダウンロードしてそのまま読み込めます。最初はQwen2.5-7B-Instructがおすすめです。手持ちのGGUFを<code>%LOCALAPPDATA%\\NEXUS\\models</code>に置くとインストール済み一覧に表示されます。GUIやインストーラーで明示的に操作しない限り、モデルがダウンロードされることはありません。</p>")],
    ["hardware", t(lang, "Hardware", "ハードウェア"), t(lang, "<p>The CLI displays measured CPU, RAM, DXGI/Vulkan VRAM, and process memory. <code>/hardware</code> also prints an advisory plan for threads/backend/context/GPU layers. Manual settings are preserved and the plan is not applied automatically.</p>", "<p>CLIはCPU、RAM、DXGI/Vulkan VRAM、プロセスメモリの実測値を表示します。<code>/hardware</code>はThreads/Backend/Context/GPU layersのadvisoryプランも表示します。手動設定は保持され、自動適用はしません。</p>")],
    ["troubleshooting", t(lang, "Troubleshooting", "トラブルシューティング"), t(lang,
      "<p>If a model fails to load, check the exact readiness reason in Models and <code>docs/LIMITATIONS.md</code>. If Vulkan is unavailable, use <code>--backend cpu</code>. If a message exceeds the context, shorten it or raise <code>--context</code>; the CLI refuses before generation rather than truncating silently. Logs: <code>%TEMP%\\nexus-cli.log</code>.</p>",
      "<p>モデルがロードできない場合はModelsのreadiness理由と<code>docs/LIMITATIONS.md</code>を確認してください。Vulkanが使えない場合は<code>--backend cpu</code>を使用します。メッセージがContextを超える場合は短くするか<code>--context</code>を増やします。CLIは無言で切り捨てず、生成前に拒否します。ログ: <code>%TEMP%\\nexus-cli.log</code>。</p>")],
    ["faq", t(lang, "FAQ", "FAQ"), t(lang,
      "<h3>Is this a wrapper around Ollama or llama.cpp?</h3><p>No. NEXUS Runtime is an independent C++ implementation. Competitor products are used only for comparison when available.</p><h3>Is it faster than Ollama or LM Studio?</h3><p>No claim is made. They were not installed for the current measurements. Real Mistral-7B and tiny-model measurements are published separately; equal-condition competitor results do not exist.</p><h3>Does it download models?</h3><p>Only when you ask it to. Models are not bundled; the GUI catalog downloads a model in one click (with SHA-256 verification) when you choose one, and you can also use GGUF files you already have.</p><h3>Is there a public release?</h3><p>Yes. NEXUS 2.0.0 for Windows x64 is published on GitHub Releases with an installer (<code>NEXUS-Setup.exe</code>), a portable ZIP, checksums, and release notes.</p>",
      "<h3>Ollamaやllama.cppのラッパーですか？</h3><p>いいえ。NEXUS Runtimeは独自C++実装です。競合製品は比較可能な場合の参照用途に限ります。</p><h3>OllamaやLM Studioより高速ですか？</h3><p>主張しません。今回の測定では未導入です。実Mistral-7Bとtiny modelの測定は別々に公開していますが、同一条件の競合結果はありません。</p><h3>モデルをダウンロードしますか？</h3><p>利用者が選んだときだけです。モデルは同梱されておらず、GUIカタログで選んだモデルをSHA-256検証付きでワンクリックダウンロードできます。手持ちのGGUFも使えます。</p><h3>公開版はありますか？</h3><p>あります。Windows x64向けNEXUS 2.0.0をGitHub Releasesで公開しており、インストーラー（<code>NEXUS-Setup.exe</code>）、ポータブルZIP、チェックサム、リリースノートが揃っています。</p>")],
  ];
  const nav = sections.map(([id, title]) => `<a href="#${id}">${title}</a>`).join("");
  const article = sections.map(([id, title, html]) => `<h2 id="${id}">${title}</h2>${html}`).join("\n");
  return `
<div class="container docs-shell">
  <aside class="docs-nav" aria-label="${t(lang, "Documentation sections", "ドキュメント目次")}">
    <h3>${t(lang, "Documentation", "ドキュメント")}</h3>
    ${nav}
  </aside>
  <article class="docs-content">
    <span class="eyebrow">${t(lang, "DOCS", "ドキュメント")}</span>
    <h1 style="font-size:clamp(2rem,4vw,3rem)">${t(lang, "NEXUS documentation", "NEXUSドキュメント")}</h1>
    <p class="lead">${t(lang, "Documentation for NEXUS 2.0.0. Only implemented behavior is described as available; unverified paths are stated as such.", "NEXUS 2.0.0のドキュメントです。実装済みの動作のみ利用可能として記載し、未検証の経路はその旨を明記します。")}</p>
    ${article}
  </article>
</div>`;
}

function roadmapPage(lang) {
  const rows = [
    ["CPU prefix cache", "available"], ["Full-GPU prefix cache", "available"],
    ["Hybrid Vulkan prefix cache", "available"],
    ["Context planning/compression", "available"], ["CLI model status", "available"],
    ["Pooled embeddings API", "experimental"], ["Validated structured output", "experimental"],
    ["Stateful sessions", "available"], ["Persistent JSON sessions", "available"],
    ["Prompt-based tool calling", "experimental"], ["CLI tool-plan display", "experimental"],
    ["Real Mistral tool calling (17/17 measured)", "experimental"],
    ["External MCP peer / reconnect / timeout", "available"],
    ["Python SDK", "available"],
    ["TypeScript / JavaScript SDK", "available"], ["C++ SDK (Windows / Linux)", "available"],
    ["MCP stdio server", "available"], ["MCP client / single-loop agent", "available"],
    ["REST model load/unload", "available"], ["Linux CPU build", "available"],
    ["Qwen2 inference", "available"], ["Gemma2 / Phi-3.5 CPU inference", "available"],
    ["Tray-resident app + installer (NEXUS-Setup.exe)", "available"],
    ["GUI catalog downloads (15 models)", "available"], ["F16 KV cache (opt-in)", "experimental"],
    ["Speculative decoding (greedy/CPU, opt-in)", "experimental"], ["Native tool tokens", "planned"],
    ["Tool-call streaming", "planned"], ["Session TTL eviction", "planned"],
    ["Multi-agent orchestration", "planned"],
  ];
  const labels = {
    available: t(lang, "Available", "利用可能"),
    experimental: t(lang, "Experimental", "実験的"),
    planned: t(lang, "Planned", "予定"),
  };
  return `
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "ROADMAP", "ロードマップ")}</span><h1>${t(lang, "What exists. What comes next.", "存在するもの、次に来るもの。")}</h1><p class="lead">${t(lang, "This page mirrors the repository, not marketing wishes. Planned means not implemented.", "このページはリポジトリの実状を反映します。Plannedは未実装です。")}</p></div></section>
<section class="section" style="padding-top:10px"><div class="container"><div class="table-wrap reveal" tabindex="0"><table><thead><tr><th>${t(lang, "Capability", "機能")}</th><th>${t(lang, "Status", "状態")}</th></tr></thead><tbody>
${rows.map(([name, status]) => `<tr><td>${esc(name)}</td><td><span class="badge ${status}">${labels[status]}</span></td></tr>`).join("")}
</tbody></table></div></div></section>`;
}

function releaseHeading(lang, version, date) {
  const url = `https://github.com/heru0729/NEXUS/releases/tag/v${version}`;
  return `<h2 class="release-heading"><a class="release-version-link" href="${url}" target="_blank" rel="noopener noreferrer">NEXUS ${version}</a><span class="release-date">\u00b7 ${date}</span><a class="release-github-link" href="${url}" target="_blank" rel="noopener noreferrer">${t(lang, "View on GitHub \u2197", "GitHub\u3067\u898b\u308b \u2197")}</a></h2>`;
}

function changelogPage(lang) {
  return `
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "CHANGELOG", "変更履歴")}</span><h1>${t(lang, "Release history.", "リリース履歴。")}</h1><p class="lead">${t(lang, "NEXUS 2.0.0 release history and current development changes.", "NEXUS 2.0.0のリリース履歴と現在の開発変更です。")}</p></div></section>
<section class="section" style="padding-top:10px"><div class="container docs-content" style="max-width:820px">
  ${releaseHeading(lang, "2.0.0", "2026-12-16")}
  <ul>
    <li>${t(lang, "GUI: conversation search, pinning, and inline rename; Markdown/JSON export and import of one or all conversations; system-prompt and generation-parameter presets; stronger text/code attachments; per-model settings memory and per-model tok/s records; and Settings panels for usage statistics, LAN access, MCP management, and backups.", "GUI: 会話の検索・ピン留め・インライン名前変更、1件/全件のMarkdown/JSON書き出しと取り込み、システムプロンプト/生成パラメータのプリセット、テキスト/コード添付の強化、モデル別設定の記憶とモデル別tok/s記録、設定画面に使用統計・LAN公開・MCP管理・バックアップのパネルを追加。")}</li>
    <li>${t(lang, "Server: opt-in LAN access (off by default, API key required from other devices, applied on restart), persistent usage statistics, automatic backups (every 24 hours by default, 10 generations), an MCP management API, stronger OpenAI-compatible tool calling, per-model context-length settings, and a 15-model catalog (5 verified additions; Qwen3 and Llama 3.1 are not supported by the engine yet).", "サーバー: LAN公開（既定無効、他端末からはAPIキー必須、再起動時に適用）、使用統計の永続化、自動バックアップ（既定24時間ごと・10世代）、MCP管理API、OpenAI互換ツール呼び出しの強化、モデル別context設定、カタログ15件化（検証済み5件追加。Qwen3/Llama 3.1はエンジン未対応）。")}</li>
    <li>${t(lang, "Engine: performance work (CPU Q4_K AVX2, fewer GPU descriptor writes/barriers, large-vocabulary GPU sampling, Vulkan out-of-memory placement fix, richer benchmark options), an opt-in F16 KV cache (F32 remains the default), and a minimal speculative decoding mode (greedy/CPU only, off by default). GPU performance and the new opt-in paths are not yet verified on real hardware with real models; see the release notes for the exact limits.", "エンジン: 性能改善（CPU Q4_K AVX2、GPU descriptor/バリア削減、大語彙GPUサンプリング、Vulkan OOM配置修正、benchmark拡張）、opt-inのF16 KVキャッシュ（既定はF32のまま）、投機的デコード最小版（greedy/CPU専用、既定無効）。GPU性能と新しいopt-in経路は実機・実モデル未検証です。制限の詳細はリリースノート参照。")}</li>
    <li>${t(lang, "Note: updating from v1.3.0 or earlier still needs one manual run of NEXUS-Setup.exe; the in-app Update now button works from v1.4.1 onward.", "なお、v1.3.0以前からの更新は一度だけNEXUS-Setup.exeの手動実行が必要です。アプリ内「今すぐ更新」はv1.4.1以降で使えます。")}</li>
  </ul>
  ${releaseHeading(lang, "1.4.1", "2026-12-16")}
  <ul>
    <li>${t(lang, "Fixed in-app update dying before it could install: the installer now breaks away from the tray job object instead of being terminated with it, update steps are logged with an [update] prefix (plus a separate installer log), the server log is append-only, and a failed update is reported again on the next GUI start. Note: updating from v1.3.0 or earlier to this release still needs one manual run of NEXUS-Setup.exe, because the old code has the job-object problem; the Update now button works from this release onward.", "アプリ内アップデートがインストール前に終了してしまう問題を修正: インストーラーがトレイのJob Objectから離脱して起動するようになり、更新の各段階が[update]ログ（インストーラー用ログも別ファイル）に残ります。サーバーログは追記式になり、失敗した更新は次回GUI起動時に理由付きで再表示されます。なお、v1.3.0以前からこの版へは旧コードのJob Object問題のため一度だけNEXUS-Setup.exeの手動実行が必要で、「今すぐ更新」ボタンはこの版以降の更新で使えます。")}</li>
    <li>${t(lang, "Tray right-click menu expanded: restart / stop / start the server, check for updates, update now, open Settings and the server log, toggle auto-start, and quit — all without opening the GUI first.", "トレイの右クリックメニューを拡充: サーバーの再起動 / 停止 / 起動、アップデート確認、今すぐ更新、設定やサーバーログを開く、自動起動の切り替え、終了をGUIを開かずに操作できます。")}</li>
    <li>${t(lang, "Reasoning level none no longer renders the answer inside the thinking block, and the reasoning level selector moved from Settings into the chat composer bar.", "推論レベル「なし」で本文が思考過程ブロック側に表示される問題を修正。推論レベルの選択は設定画面からチャット入力バーへ移設しました。")}</li>
  </ul>
  ${releaseHeading(lang, "1.4.0", "2026-12-16")}
  <ul>
    <li>${t(lang, "Reasoning is now separated at token level: DeepSeek-style think output is delivered as reasoning_content and folded in the GUI, while the reply body stays clean. Copy, reply quotes, and conversation history use the body only.", "思考過程をトークンレベルで分離しました。DeepSeek系のthink出力はreasoning_contentとして返され、GUIでは折りたたみ表示になります。本文はそのまま表示され、コピー・返信引用・会話履歴には本文のみを使います。")}</li>
    <li>${t(lang, "Reasoning effort levels (none / low / medium / high) cap thinking at 0 / 128 / 512 / 2048 tokens. Set it in the GUI, through the API reasoning_effort field, or with the CLI --reasoning-effort option.", "推論レベル（なし / 低 / 中 / 高）を追加し、思考トークン上限を0 / 128 / 512 / 2048で制御できます。GUI設定、APIのreasoning_effort、CLIの--reasoning-effortから指定できます。")}</li>
  </ul>
  ${releaseHeading(lang, "1.3.0", "2026-12-16")}
  <ul>
    <li>${t(lang, "In-app update: when a newer release is available, the GUI banner now has an Update now button. It downloads the official NEXUS-Setup.exe, verifies its SHA-256 against the release checksums, and runs the installer silently; the GUI reopens when the update finishes. No trip to the release page is needed. A link to this changelog sits next to the button.", "アプリ内アップデート: 新しいリリースがある場合、GUIのバナーに「今すぐ更新」ボタンが表示されます。公式のNEXUS-Setup.exeをダウンロードし、リリースのチェックサムとSHA-256を照合してからインストーラーをサイレント実行します。完了後にGUIが自動で開きます。リリースページを経由する必要はありません。ボタンの隣にこの変更履歴へのリンクも併記しています。")}</li>
    <li>${t(lang, "The update download source is fixed to the official heru0729/NEXUS GitHub release; an installer whose checksum does not match is never run. Updates are refused while generation or a model download is in progress.", "アップデートのダウンロード先は公式heru0729/NEXUS GitHubリリースに固定されており、チェックサムが一致しないインストーラーは実行されません。生成中・モデルダウンロード中は更新を受け付けません。")}</li>
  </ul>
  ${releaseHeading(lang, "1.2.0", "2026-12-16")}
  <ul>
    <li>${t(lang, "Model switching now unloads the previous model before loading the new one, so switching from one 7B model to another no longer leaves the new model mostly on CPU (hybrid) because the old model still held VRAM. GPU placement details are logged for diagnosis.", "モデル切替時に旧モデルを先に解放するようになり、7Bモデル同士の切替で旧モデルのVRAM予約が残って新モデルが大半CPU実行（hybrid）になる問題を修正。GPU配置の内訳をログに出力します。")}</li>
    <li>${t(lang, "GUI: the top model selector lists all installed models and loads the one you pick; DeepSeek-style think output is folded into a collapsible section; messages gain resend / reply (quote) / copy / delete, and assistant messages gain regenerate.", "GUI: 上部モデル選択欄にインストール済みモデルを全部表示し、選ぶとその場で読み込み。DeepSeek系の思考過程は折りたたみ表示に分離。メッセージに再送信 / 返信（引用） / コピー / 削除、アシスタントに再生成を追加。")}</li>
    <li>${t(lang, "Connection status no longer sticks on unconnected: follow-up status requests have timeouts and run in parallel, and the badge updates immediately.", "接続表示が「未接続」のまま固まる問題を修正: 後続の状態確認リクエストにタイムアウトを付け並行化し、バッジを即時描画します。")}</li>
    <li>${t(lang, "Shorter default system prompt and unified sampling defaults (top_p 0.95, top_k 40, repetition penalty 1.1) so replies follow the conversation instead of reciting instructions.", "デフォルトシステムプロンプトを短縮し、sampling既定値を統一（top_p 0.95、top_k 40、repetition penalty 1.1）。指示の復唱ではなく会話に沿った応答になります。")}</li>
    <li>${t(lang, "Installer: over an older version, the maintenance page now offers Update (old to new) as the default choice, with a downgrade warning when a newer version is installed.", "インストーラー: 旧バージョンが入っている場合、メンテナンス画面に「更新（v旧→v新）」を既定選択肢として追加。新しいバージョンが入っている場合はダウングレード警告を表示します。")}</li>
  </ul>
  ${releaseHeading(lang, "1.1.1", "2026-12-16")}
  <ul>
    <li>${t(lang, "Installer maintenance mode: when NEXUS is already installed, the installer first offers repair / modify / uninstall. Modify only applies the auto-start and desktop-shortcut settings; user data is preserved.", "インストーラーのメンテナンスモード: 既にインストール済みの場合は最初に修復 / 変更 / アンインストールを選べます。変更は自動起動・デスクトップショートカットの設定のみで、ユーザーデータは保持されます。")}</li>
    <li>${t(lang, "Server startup: the HTTP listener now starts before the remembered model loads (the model loads asynchronously), logs are flushed so the tray log shows the listening line, and the bind is exclusive on Windows. The tray auto-restarts an unexpectedly exited server and adds an open-log menu item; the GUI shows the connection target and last error while disconnected.", "サーバー起動の改善: 記憶モデルの読み込みより先にHTTPが立ち上がるようになり（モデルは非同期ロード）、ログがflushされてトレイログにlistening行が出ます。Windowsでは排他bindに変更。トレイは予期せず終了したサーバーを自動再起動し、ログを開くメニューを追加。GUIは未接続時に接続先と直近エラーを表示します。")}</li>
  </ul>
  ${releaseHeading(lang, "1.1.0", "2026-12-16")}
  <ul>
    <li>${t(lang, "GUI: light theme matching the BLAYCE site, and a stuck \u201cnexus-server unreachable\u201d banner fix (saved connection URL self-healing, dismissible banner).", "GUI: BLAYCEサイトと統一したライトテーマ。「nexus-serverに接続できません」バナーが残る問題を修正（保存済み接続先の自己修復、閉じられるバナー）。")}</li>
    <li>${t(lang, "GUI update check: once at startup the GUI checks the latest GitHub release and shows a dismissible banner when a newer version exists. Can be turned off in Settings.", "GUIアップデート確認: 起動時に一度だけGitHubの最新リリースを確認し、新しいバージョンがあれば閉じられるバナーで知らせます。設定で無効化できます。")}</li>
    <li>${t(lang, "Model downloads resume from where they stopped, retry transient failures automatically, and show speed and ETA; free disk space is checked before starting.", "モデルダウンロードが途中から再開でき、一時的な失敗は自動リトライ。速度・残り時間表示と、開始前の空き容量チェックを追加。")}</li>
    <li>${t(lang, "Installer header image fixed (no longer squashed) with high-DPI variants; RAM estimate and budget error messages improved.", "インストーラー右上画像の潰れを修正し高DPI対応。RAM見積もりと予算超過エラーを改善。")}</li>
  </ul>
  ${releaseHeading(lang, "1.0.0", "2026-12-05")}
  <h3>${t(lang, "Phase 4 real-model validation", "Phase 4 実モデル検証")}</h3>
  <ul>
    <li>${t(lang, "Real Mistral-7B-Instruct Q4_K_M measured on CPU, Full Vulkan, and Hybrid Vulkan; no model was downloaded.", "実Mistral-7B-Instruct Q4_K_MをCPU、Full Vulkan、Hybrid Vulkanで測定。モデルのダウンロードはなし。")}</li>
    <li>${t(lang, "Real tool calling: 17/17 prompt-based cases passed after policy and JSON Schema fixes; this is not native tool-token calling.", "実Tool Calling: ポリシーとJSON Schema修正後にPromptベースの17件すべてに成功。ネイティブToolトークンではありません。")}</li>
    <li>${t(lang, "External MCP peer: 9 tests for reconnect, timeout, malformed/1 MB response, schemas, and denial; real Mistral echo/deny agent passed.", "外部MCP Peer: 再接続、Timeout、不正/1MB応答、Schema、拒否の9テスト。実Mistralのecho/拒否Agentも成功。")}</li>
    <li>${t(lang, "Security: 9/9 local checks; unload-then-chat now returns JSON 503 instead of an empty reply.", "セキュリティ: ローカル9/9。unload後chatは空応答ではなくJSON 503を返却。")}</li>
  </ul>
  <h3>${t(lang, "Added", "追加")}</h3>
  <ul>
    <li>${t(lang, "CPU, full-GPU, and hybrid Vulkan prefix-cache reuse with cache statistics.", "CPU/Full GPU/Hybrid Vulkan Prefix Cache再利用と統計。")}</li>
    <li>${t(lang, "Shared Context Manager with generation/current-message reserve, target ratio, and extractive compression.", "生成/現在メッセージ予約、目標比率、extractive圧縮を備えた共有Context Manager。")}</li>
    <li>${t(lang, "Experimental pooled token embeddings (explicit opt-in).", "実験的なpooled token embeddings（明示的opt-in）。")}</li>
    <li>${t(lang, "Validated JSON object/schema output (not constrained decoding).", "JSON object/schemaの生成後検証（制約付きデコードではない）。")}</li>
    <li>${t(lang, "Stateful sessions, optional JSON-file persistence, and backup/corruption recovery.", "Stateful Sessions、任意のJSONファイル永続化、バックアップ/破損復旧。")}</li>
    <li>${t(lang, "Validated prompt-based tool calls with multi-turn tool results and bounded SDK loops.", "複数ターンTool結果と回数制限付きSDKループを備えた検証済みPromptベースTool Calling。")}</li>
    <li>${t(lang, "MCP stdio client and approval-gated single-loop agent.", "MCP stdioクライアントと承認必須の単一ループAgent。")}</li>
    <li>${t(lang, "Context-budget errors identify tool-definition overhead and suggest reducing tools/prompt or raising context.", "Context不足エラーがTool定義のオーバーヘッドを示し、Tool/Prompt削減またはContext拡大を案内。")}</li>
    <li>${t(lang, "Persistent-session process lock, concurrent-write test, and oversized-allocation guard.", "永続セッションのプロセスロック、同時書き込みテスト、過大確保ガード。")}</li>
    <li>${t(lang, "REST model load/unload/cancel and cooperative phase progress.", "RESTモデルload/unload/cancelと協調フェーズ進捗。")}</li>
    <li>${t(lang, "Python, TypeScript/JavaScript, and cross-platform C++ SDKs.", "Python、TypeScript/JavaScript、クロスプラットフォームC++ SDK。")}</li>
    <li>${t(lang, "MCP stdio server with allowlisted tools and resources.", "許可制Tool/Resource付きMCP stdioサーバー。")}</li>
  </ul>
  <h3>${t(lang, "Fixed", "修正")}</h3>
  <ul>
    <li>${t(lang, "Collapsed sidebar icon font and tooltips.", "折りたたみサイドバーのアイコンフォントとTooltip。")}</li>
    <li>${t(lang, "CLI idle full-screen redraw; differential redraw is now used.", "CLIアイドル時の全画面再描画を差分描画へ。")}</li>
    <li>${t(lang, "CLI last-chat save deleting itself.", "CLIのlast-chat保存が自身を削除する問題。")}</li>
  </ul>
  <h3>${t(lang, "Known limitations", "既知の制限")}</h3>
  <ul>
    <li>${t(lang, "Mistral-7B prompt-based tool quality is 17/17 in the current set; competitor comparison is not complete because equal-condition competitors are not installed.", "Mistral-7BのPromptベースTool品質は現行セットで17/17。同一条件の競合が未導入のため競合比較は未完了。")}</li>
    <li>${t(lang, "KV quantization, speculative decoding, native tool tokens, tool-call streaming, session TTL, and multi-agent orchestration are not implemented. Gemma2/Phi-3.5 inference is CPU-only.", "KV量子化、投機的デコード、ネイティブToolトークン、Tool Callストリーミング、セッションTTL、マルチAgent連携は未実装。Gemma2/Phi-3.5推論はCPUのみ。")}</li>
    <li>${t(lang, "Hybrid 8/32 long-context prefill is very slow: 1,218 tokens took 436.5 s. A large-to-large zero-downtime switch was not proven.", "Hybrid 8/32の長いContext Prefillは非常に低速: 1,218 tokensで436.5秒。大規模同士の無停止切替は未実証。")}</li>
    <li>${t(lang, "Real IME, Narrator, legacy Console, physical DPI, second-machine LAN/TLS, and OS ACL acceptance remain manual.", "実IME、Narrator、legacy Console、物理DPI、第2マシンLAN/TLS、OS ACLの受入は手動。")}</li>
  </ul>
</div></section>`;
}

function aboutPage(lang) {
  return `
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "ABOUT BLAYCE", "BLAYCEについて")}</span><h1>${t(lang, "BLAYCE builds NEXUS.", "BLAYCEはNEXUSを開発しています。")}</h1><p class="lead">${t(lang, "BLAYCE is an independent development brand for local-first AI software. NEXUS is its product: an original C++ runtime, a Web GUI, and a local API server.", "BLAYCEは、ローカル優先のAIソフトウェアを手がける独立系開発ブランドです。NEXUSはその製品であり、独自C++ランタイム、Web GUI、ローカルAPIサーバーを統合しています。")}</p></div></section>
<section class="section" style="padding-top:10px"><div class="container grid cols-2">
  <div class="panel reveal"><h3>${t(lang, "Principles", "開発方針")}</h3><ul class="checklist">
    <li>${t(lang, "Keep inference independent; do not wrap another runtime.", "推論は独自実装を維持し、他Runtimeをラップしない。")}</li>
    <li>${t(lang, "Measure before claiming. Separate estimates from measurements.", "主張の前に測定し、推定と実測を区別する。")}</li>
    <li>${t(lang, "Do not download models without explicit permission.", "明示的許可なくモデルをダウンロードしない。")}</li>
    <li>${t(lang, "Report unimplemented and unverified features honestly.", "未実装・未検証機能を正直に表示する。")}</li>
  </ul></div>
  <div class="panel reveal"><h3>${t(lang, "Project facts", "プロジェクト情報")}</h3>
    <p class="small"><strong>${t(lang, "Brand", "ブランド")}:</strong> BLAYCE</p>
    <p class="small"><strong>${t(lang, "Operator", "運営者")}:</strong> ${t(lang, "Heru, an independent software developer", "Heru（個人開発者）")}</p>
    <p class="small"><strong>${t(lang, "Product", "製品")}:</strong> NEXUS</p>
    <p class="small"><strong>${t(lang, "Official site", "公式サイト")}:</strong> blayce.f5.si</p>
    <p class="small"><strong>${t(lang, "License", "ライセンス")}:</strong> MIT (see repository LICENSE)</p>
    <p class="small"><strong>${t(lang, "Primary platform", "主要プラットフォーム")}:</strong> Windows; Linux CPU source build</p>
    <p class="small"><strong>${t(lang, "Runtime", "Runtime")}:</strong> independent C++20, CPU + AMD Vulkan (full and hybrid)</p>
    <p class="small"><strong>${t(lang, "SDKs", "SDK")}:</strong> Python, TypeScript/JavaScript, C++ (Windows/Linux)</p>
    <p class="small"><strong>${t(lang, "Developer surface", "開発者向け機能")}:</strong> ${t(lang, "tool calling, persistent sessions, REST model lifecycle, MCP stdio", "Tool Calling、永続セッション、RESTモデルライフサイクル、MCP stdio")}</p>
    <p class="small"><strong>${t(lang, "Public release", "公開版")}:</strong> ${t(lang, "NEXUS 2.0.0 for Windows x64.", "Windows x64向けNEXUS 2.0.0。")}</p>
    <p class="small"><strong>${t(lang, "Repository / download URL", "リポジトリ/ダウンロードURL")}:</strong> ${t(lang, "https://github.com/heru0729/NEXUS/releases", "https://github.com/heru0729/NEXUS/releases")}</p>
  </div>
</div></section>`;
}

function contactPage(lang) {
  return `
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "CONTACT", "お問い合わせ")}</span><h1>${t(lang, "Contact BLAYCE / NEXUS.", "BLAYCE / NEXUSへのお問い合わせ。")}</h1><p class="lead">${t(lang, "Use the existing Google Form for questions about BLAYCE or NEXUS: support, bug reports, feature requests, development, partnership, or other topics. The form is not modified from this site.", "BLAYCEまたはNEXUSに関するご質問、サポート、不具合報告、機能要望、開発、パートナーシップ、その他は既存のGoogleフォームをご利用ください。このサイトからフォームの内容は変更しません。")}</p></div></section>
<section class="section" style="padding-top:10px"><div class="container contact-layout">
  <aside class="panel reveal">
    <h3>${t(lang, "What can we help with?", "お問い合わせ内容")}</h3>
    <ul class="checklist contact-topics">
      <li>${t(lang, "General Questions", "一般的なご質問")}</li>
      <li>${t(lang, "Technical Support", "技術サポート")}</li>
      <li>${t(lang, "Bug Reports", "不具合報告")}</li>
      <li>${t(lang, "Feature Requests", "機能要望")}</li>
      <li>${t(lang, "Development", "開発")}</li>
      <li>${t(lang, "Partnership", "パートナーシップ")}</li>
      <li>${t(lang, "Other", "その他")}</li>
    </ul>
    <p class="small muted">${t(lang, "These are page guidance only. The existing Google Form remains the authoritative intake form, including its questions and required fields.", "これらはページ上の案内です。質問項目・必須設定を含め、既存Googleフォームが正式な受付フォームです。")}</p>
  </aside>
  <div class="panel reveal">
    <h3>${t(lang, "Contact form", "お問い合わせフォーム")}</h3>
    <p class="small">${t(lang, "The form opens inside this page. If your browser blocks third-party embeds, use the direct link below.", "このページ内にフォームを表示します。ブラウザが埋め込みをブロックする場合は下の直接リンクを使用してください。")}</p>
    <div class="contact-form" id="contact-form">
      <div class="form-loading" role="status">${t(lang, "Loading contact form…", "お問い合わせフォームを読み込み中…")}</div>
      <iframe src="${CONTACT_FORM_EMBED_URL}"
              title="${t(lang, "BLAYCE / NEXUS contact form", "BLAYCE / NEXUSお問い合わせフォーム")}"
              loading="lazy" referrerpolicy="strict-origin-when-cross-origin"
              onload="this.closest('.contact-form').classList.add('is-loaded')"></iframe>
    </div>
    <p class="small" style="margin-top:12px">
      <a href="${CONTACT_FORM_URL}" target="_blank" rel="noopener noreferrer">${t(lang, "Open the Google Form in a new tab", "Googleフォームを新しいタブで開く")} ↗</a>
    </p>
    <p class="small muted">${t(lang, "If the embedded form does not load, the direct link above is the fallback. Do not send passwords, API keys, model files, or other secrets through the form.", "埋め込みフォームが表示されない場合は上の直接リンクを使用してください。パスワード、APIキー、モデルファイル、その他の秘密情報はフォームに送信しないでください。")}</p>
  </div>
</div>
<div class="container" style="margin-top:18px"><div class="notice reveal"><strong>${t(lang, "Privacy", "プライバシー")}</strong><br>${t(lang, "The form is hosted by Google. NEXUS does not receive telemetry from this website. Do not include secrets or private model data in a support request.", "フォームはGoogleがホストします。このWebsiteからNEXUSへテレメトリは送信されません。サポート依頼に秘密情報や非公開モデルデータを含めないでください。")}</div></div>
</section>`;
}

function featuresPage(lang) {
  const groups = [
    {
      status: "available", en: "Available", ja: "利用可能",
      items: [
        ["Local GGUF inference", "ローカルGGUF推論", "Llama/Mistral and Qwen2 on CPU, with measured Qwen2 CPU and Vulkan paths.", "Llama/MistralとQwen2のCPU推論。Qwen2はCPU/Vulkanとも実測済み。"],
        ["AMD Vulkan", "AMD Vulkan", "Full-GPU and hybrid placement, including Qwen2 attention bias and NeoX RoPE.", "Qwen2のAttention BiasとNeoX RoPEを含むFull GPU/Hybrid配置。"],
        ["Web GUI, CLI, API", "Web GUI、CLI、API", "Browser GUI, administrator commands, and a local OpenAI-compatible API server.", "ブラウザGUI、管理用コマンド、ローカルOpenAI互換APIサーバー。"],
        ["Prefix cache", "Prefix Cache", "CPU, full-GPU, and hybrid prompt-prefix reuse with measured results.", "CPU/Full GPU/HybridでのPrompt Prefix再利用と実測値。"],
        ["Tool calling", "Tool Calling", "Prompt-based JSON tool calling with schema validation and explicit approval.", "Schema検証と明示承認を伴うPromptベースJSON Tool Calling。"],
        ["Sessions and SDKs", "セッションとSDK", "Persistent sessions plus Python, TypeScript/JavaScript, and C++ clients.", "永続セッションとPython/TypeScript/JavaScript/C++クライアント。"],
        ["MCP", "MCP", "Dependency-free MCP server/client with an allowlisted tool set.", "許可制Toolセットを備えた依存なしMCPサーバー/クライアント。"],
      ],
    },
    {
      status: "experimental", en: "Experimental", ja: "実験的",
      items: [
        ["Qwen2 Vulkan", "Qwen2 Vulkan", "Validated on AMD RX 9060 XT. Other Vulkan devices are not validated.", "AMD RX 9060 XTで検証済み。他のVulkanデバイスは未検証。"],
        ["Hybrid GPU", "Hybrid GPU", "Partial layer placement; long-context prefill can be very slow.", "部分Layer配置。長いContextのPrefillは非常に遅くなる場合があります。"],
        ["Pooled embeddings", "Pooled Embeddings", "Experimental pooling over token embeddings, not a dedicated embedding model.", "Token Embeddingの実験的Pooling。専用Embeddingモデルではありません。"],
        ["Structured output", "Structured Output", "JSON is validated after generation; constrained decoding is not implemented.", "JSONは生成後に検証。制約付きDecodingは未実装。"],
        ["Gemma2 and Phi-3.5 (CPU)", "Gemma2とPhi-3.5（CPU）", "CPU inference is implemented; Vulkan covers llama-family and Qwen2. Real-file quality/speed verification is ongoing.", "CPU推論は実装済み。Vulkanはllama系とQwen2が対象。実ファイルでの品質・速度検証は継続中。"],
      ],
    },
    {
      status: "notimplemented", en: "Not implemented / unverified", ja: "未実装 / 未検証",
      items: [
        ["KV cache quantization", "KV Cache量子化", "KV remains F32; Q8/Q6/Q4 cache is not implemented.", "KVはF32のまま。Q8/Q6/Q4 Cacheは未実装。"],
        ["Speculative decoding", "投機的Decoding", "No draft model or proposal/verification loop.", "Draft Modelおよび提案/検証Loopはありません。"],
        ["Vision input", "Vision入力", "No image encoder/projector; the API rejects multimodal content arrays.", "Image Encoder/Projectorなし。APIはマルチモーダルContent配列を拒否。"],
        ["NVIDIA/Intel/CUDA/HIP", "NVIDIA/Intel/CUDA/HIP", "Not built or validated. Multi-GPU is not implemented.", "未ビルド・未検証。マルチGPUも未実装。"],
        ["Markdown tables / math / syntax highlighting", "Markdown表 / 数式 / シンタックスハイライト", "Not complete in the GUI chat renderer.", "GUIのチャットレンダラーでは未完成。"],
      ],
    },
  ];
  return `
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "FEATURES", "機能")}</span><h1>${t(lang, "What works, and what does not.", "動作する機能と、そうでない機能。")}</h1><p class="lead">${t(lang, "NEXUS is an early-access product. This page separates implemented, experimental, and unimplemented work.", "NEXUSはアーリーアクセス製品です。このページでは実装済み・実験的・未実装を分けて表示します。")}</p></div></section>
<section class="section" style="padding-top:10px"><div class="container">
  ${groups.map((group) => `
  <div class="section-head reveal" style="margin-top:28px"><span class="badge ${group.status}">${t(lang, group.en, group.ja)}</span><h2>${t(lang, group.en, group.ja)}</h2></div>
  <div class="grid cols-3">
    ${group.items.map(([en, ja, enText, jaText]) => `<div class="card reveal"><h3>${esc(t(lang, en, ja))}</h3><p>${esc(t(lang, enText, jaText))}</p></div>`).join("")}
  </div>`).join("")}
  <div class="notice reveal" style="margin-top:28px"><strong>${t(lang, "Official download", "公式ダウンロード")}</strong><br>${t(lang, "Use the official download page for the verified Windows x64 package and checksums.", "検証済みのWindows x64パッケージとチェックサムは公式ダウンロードページをご利用ください。")}<div class="hero-actions" style="margin-top:10px"><a class="btn" href="${urlFor(lang, "download")}">${t(lang, "Download", "ダウンロード")}</a><a class="btn" href="${urlFor(lang, "roadmap")}">${t(lang, "Roadmap", "ロードマップ")}</a></div></div>
</div></section>`;
}

function downloadPage(lang) {
  return `
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "DOWNLOAD", "ダウンロード")}</span><h1>${t(lang, "Download NEXUS for Windows", "Windows版NEXUSをダウンロード")}</h1><p class="lead">${t(lang, "NEXUS 2.0.0 for Windows x64. The recommended install is the installer: run NEXUS-Setup.exe, and the tray-resident app starts and opens the Web GUI. No administrator rights, no model bundled.", "Windows x64向けNEXUS 2.0.0。推奨はインストーラーです。NEXUS-Setup.exeを実行するとトレイ常駐アプリが起動し、Web GUIが開きます。管理者権限不要、モデルは同梱しません。")}</p></div></section>
<section class="section" style="padding-top:10px"><div class="container">
  <div id="release-missing" class="notice reveal" hidden><strong>${t(lang, "Release information could not be loaded.", "リリース情報を読み込めませんでした。")}</strong><br>${t(lang, "Download NEXUS-Setup.exe directly from the official GitHub Release instead.", "公式GitHub Releaseから直接NEXUS-Setup.exeをダウンロードしてください。")}<div class="hero-actions" style="margin-top:10px"><a class="btn primary" href="https://github.com/heru0729/NEXUS/releases/tag/v2.0.0">${t(lang, "Open the v2.0.0 release", "v2.0.0リリースを開く")}</a></div></div>
  <div id="release-available" hidden>
    <div class="panel reveal">
      <h3>${t(lang, "Verified stable release", "検証済み安定版")}</h3>
      <p>${t(lang, "Version", "バージョン")}: <strong id="release-version">-</strong> · ${t(lang, "Windows 11 x64", "Windows 11 x64")}</p>
      <p class="small muted">${t(lang, "CPU and compatible Vulkan devices. Models are not bundled; download one from the GUI catalog after installing.", "CPUおよび互換Vulkanデバイス。モデルは同梱しません。インストール後にGUIのカタログからダウンロードしてください。")}</p>
      <div class="hero-actions" style="margin-top:10px">
        <a id="release-setup" class="btn primary" href="https://github.com/heru0729/NEXUS/releases">${t(lang, "Download NEXUS-Setup.exe (recommended)", "NEXUS-Setup.exeをダウンロード（推奨）")}</a>
        <a id="release-zip" class="btn" href="https://github.com/heru0729/NEXUS/releases">${t(lang, "Portable ZIP", "ポータブルZIP")}</a>
        <a id="release-checksums" class="btn" href="https://github.com/heru0729/NEXUS/releases">checksums.txt</a>
      </div>
      <p class="small" style="margin-top:14px">NEXUS-Setup.exe SHA-256: <code id="release-setup-sha">-</code></p>
      <p class="small">NEXUS-windows-x64.zip SHA-256: <code id="release-sha">-</code></p>
      <p><a id="release-notes" href="https://github.com/heru0729/NEXUS/releases">${t(lang, "Release notes", "リリースノート")}</a></p>
    </div>
  </div>
  <div class="panel reveal" style="margin-top:18px">
    <h3>${t(lang, "Install in four steps", "インストール手順（4ステップ）")}</h3>
    <ol>
      <li>${t(lang, "Download <code>NEXUS-Setup.exe</code> with the button above and run it.", "上のボタンから<code>NEXUS-Setup.exe</code>をダウンロードして実行します。")}</li>
      <li>${t(lang, "If Windows SmartScreen shows “Windows protected your PC”, click <strong>More info</strong>, then <strong>Run anyway</strong>. The installer is not code-signed, so this warning is expected; only continue for a file from this page or the official release, ideally after checking its SHA-256 against checksums.txt.", "Windows SmartScreenで「WindowsによってPCが保護されました」と表示されたら、<strong>「詳細情報」</strong>→<strong>「実行」</strong>をクリックしてください。インストーラーは未署名のためこの警告は想定内です。このページまたは公式リリースから入手したファイルでのみ進め、できればSHA-256をchecksums.txtと照合してください。")}</li>
      <li>${t(lang, "Finish the installer. No administrator rights are needed; NEXUS installs per-user to <code>%LOCALAPPDATA%\\Programs\\NEXUS</code>. Auto-start at Windows logon is on by default and can be unchecked here or toggled later from the tray menu.", "インストーラーを完了します。管理者権限は不要で、<code>%LOCALAPPDATA%\\Programs\\NEXUS</code>へユーザー単位でインストールされます。Windowsログイン時の自動起動は既定で有効です。ここで外すことも、後からトレイメニューで切り替えることもできます。")}</li>
      <li>${t(lang, "The tray-resident app starts and the Web GUI opens in your browser. In the GUI, download a model from the catalog (Qwen2.5-7B-Instruct is recommended) and start chatting. Later, click the tray icon to reopen the GUI; right-click it for model status, auto-start, and quit.", "トレイ常駐アプリが起動し、ブラウザでWeb GUIが開きます。GUIのカタログからモデルをダウンロードして（Qwen2.5-7B-Instructがおすすめ）チャットを開始してください。次回からはトレイアイコンをクリックするとGUIが開き、右クリックでモデル状態・自動起動・終了を操作できます。")}</li>
    </ol>
    <p class="small">${t(lang, "Uninstall from Windows Settings &gt; Apps. Models, conversations, and settings under <code>%LOCALAPPDATA%\\NEXUS</code> are kept.", "アンインストールはWindowsの「設定」→「アプリ」から行います。モデル・会話・設定（<code>%LOCALAPPDATA%\\NEXUS</code>）は保持されます。")}</p>
    <p>${t(lang, "Alternative: PowerShell install", "代替方法：PowerShellインストール")}</p>
    <pre><code>irm https://blayce.f5.si/install.ps1 | iex</code></pre>
    <p class="small">${t(lang, "Or extract the portable ZIP and run <code>bin\\nexus-tray.exe</code>.", "ポータブルZIPを展開して<code>bin\\nexus-tray.exe</code>を実行する方法もあります。")}</p>
  </div>
  <div class="grid cols-2" style="margin-top:18px">
    <div class="panel reveal"><h3>${t(lang, "Requirements", "動作環境")}</h3><ul class="checklist">
      <li>${t(lang, "Windows 11 x64", "Windows 11 x64")}</li>
      <li>${t(lang, "No administrator rights required", "管理者権限不要")}</li>
      <li>${t(lang, "8 GiB RAM minimum; 16 GiB recommended", "RAM 8 GiB以上（16 GiB推奨）")}</li>
      <li>${t(lang, "Free disk space for the model you choose (several GB for 7B-class models)", "選ぶモデル分の空き容量（7Bクラスで数GB）")}</li>
      <li>${t(lang, "Vulkan optional; CPU-only is supported", "Vulkanは任意。CPUのみでも動作")}</li>
    </ul></div>
    <div class="panel reveal"><h3>${t(lang, "Models and data", "モデルとデータ")}</h3><p>${t(lang, "NEXUS does not bundle model weights. After installing, the GUI catalog offers 15 models for one-click download with progress, cancel, and SHA-256 verification; Qwen2.5-7B-Instruct is the recommended start. GGUF files you already have can be placed under %LOCALAPPDATA%\\NEXUS\\models.", "NEXUSはモデルを同梱しません。インストール後、GUIのカタログから全15モデルを進捗・キャンセル・SHA-256検証付きでワンクリックダウンロードできます。最初はQwen2.5-7B-Instructがおすすめです。手持ちのGGUFは %LOCALAPPDATA%\\NEXUS\\models に置けます。")}</p><p class="small">${t(lang, "User data lives under %LOCALAPPDATA%\\NEXUS and is preserved by install, update, and normal uninstall.", "ユーザーデータは %LOCALAPPDATA%\\NEXUS に保存され、インストール・更新・通常のアンインストールでは保持されます。")}</p><div class="hero-actions"><a class="btn" href="${urlFor(lang, "docs")}">${t(lang, "Documentation", "ドキュメント")}</a><a class="btn" href="${urlFor(lang, "developers")}">${t(lang, "Developers", "開発者向け")}</a></div></div>
  </div>
  <div class="notice reveal" style="margin-top:18px"><strong>${t(lang, "Integrity", "整合性")}</strong><br>${t(lang, "Compare the SHA-256 of NEXUS-Setup.exe (or the ZIP) with checksums.txt from the same release. The package is checksummed but is not Authenticode-signed, which is why SmartScreen may warn.", "NEXUS-Setup.exe（またはZIP）のSHA-256を、同じリリースのchecksums.txtと照合してください。パッケージはチェックサム検証されますがAuthenticode署名はないため、SmartScreenが警告する場合があります。")}</div>
</div></section>
<script>
(function () {
  var api = "https://api.github.com/repos/heru0729/NEXUS/releases/latest";
  var missing = document.getElementById("release-missing");
  var available = document.getElementById("release-available");
  function showMissing() {
    if (missing) { missing.hidden = false; }
    if (available) { available.hidden = true; }
  }
  fetch(api, { headers: { Accept: "application/vnd.github+json" } })
    .then(function (response) {
      if (!response.ok) { throw new Error("release lookup failed"); }
      return response.json();
    })
    .then(function (release) {
      if (!release || release.draft || release.prerelease) { throw new Error("not stable"); }
      if (String(release.tag_name || "").toLowerCase().match(/(dev|rc|alpha|beta|preview)/)) { throw new Error("pre-release"); }
      var assets = release.assets || [];
      var setup = null, zip = null, sums = null, notes = null;
      for (var i = 0; i < assets.length; i++) {
        if (assets[i].name === "NEXUS-Setup.exe") { setup = assets[i]; }
        if (assets[i].name === "NEXUS-windows-x64.zip") { zip = assets[i]; }
        if (assets[i].name === "checksums.txt") { sums = assets[i]; }
        if (assets[i].name === "RELEASE_NOTES.md") { notes = assets[i]; }
      }
      if (!setup || !zip || !sums) { throw new Error("assets missing"); }
      return fetch(sums.browser_download_url).then(function (r) {
        if (!r.ok) { throw new Error("checksum lookup failed"); }
        return r.text();
      }).then(function (text) {
        if (!/^# NEXUS distribution: unified-cli$/m.test(text) ||
            !/^# package-format: 2$/m.test(text)) {
          throw new Error("unapproved package");
        }
        var setupMatch = text.match(/^([0-9a-fA-F]{64})\\s+NEXUS-Setup\\.exe$/m);
        var zipMatch = text.match(/^([0-9a-fA-F]{64})\\s+NEXUS-windows-x64\\.zip$/m);
        if (!setupMatch || !zipMatch) { throw new Error("checksum missing"); }
        document.getElementById("release-version").textContent = release.tag_name;
        document.getElementById("release-setup").href = setup.browser_download_url;
        document.getElementById("release-zip").href = zip.browser_download_url;
        document.getElementById("release-checksums").href = sums.browser_download_url;
        document.getElementById("release-setup-sha").textContent = setupMatch[1].toLowerCase();
        document.getElementById("release-sha").textContent = zipMatch[1].toLowerCase();
        if (notes) {
          document.getElementById("release-notes").href = notes.browser_download_url;
        } else {
          document.getElementById("release-notes").style.display = "none";
        }
        if (missing) { missing.hidden = true; }
        if (available) { available.hidden = false; }
      });
    })
    .catch(showMissing);
})();
</script>`;
}

function privacyPage(lang) {
  return `
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "PRIVACY", "プライバシー")}</span><h1>${t(lang, "Privacy Policy", "プライバシーポリシー")}</h1><p class="lead">${t(lang, "This policy covers the BLAYCE website at blayce.f5.si. It does not describe data handling inside the NEXUS application.", "このポリシーは blayce.f5.si のBLAYCEウェブサイトに適用されます。NEXUSアプリケーション内部のデータ処理を説明するものではありません。")}</p><p class="small muted">${t(lang, "Last updated: 2027-01-01", "最終更新: 2027-01-01")}</p></div></section>
<section class="section" style="padding-top:10px"><div class="container grid cols-2">
  <div class="panel reveal"><h3>${t(lang, "What this site collects", "本サイトが収集する情報")}</h3><ul class="checklist">
    <li>${t(lang, "This site has no BLAYCE account or login, and the NEXUS application receives no telemetry from this website.", "本サイトにBLAYCEのアカウントやログインはなく、このWebsiteからNEXUSアプリケーションへテレメトリが送信されることもありません。")}</li>
    <li>${t(lang, "This site uses Google Analytics (GA4) to understand how pages are used. Google may collect usage data such as pages viewed, device and browser information, and approximate location, using cookies and similar technologies, under Google's privacy policy. You can opt out with the Google Analytics opt-out browser add-on or by blocking cookies in your browser.", "本サイトは利用状況の把握のためGoogle Analytics（GA4）を使用します。GoogleはCookie等を用いて、閲覧ページ、端末・ブラウザ情報、おおよその位置などの利用データを、Googleのプライバシーポリシーに基づき収集する場合があります。Google AnalyticsオプトアウトアドオンやブラウザのCookie設定で無効化できます。")}</li>
    <li>${t(lang, "This site displays advertising provided by Ninja AdMax, which may use cookies and similar technologies under its own policy.", "本サイトは忍者AdMaxの広告を表示します。AdMaxはそのポリシーに基づきCookie等を使用する場合があります。")}</li>
    <li>${t(lang, "This site may display advertising provided by Google AdSense. Third-party vendors, including Google, use cookies to serve ads based on your prior visits to this and other websites. Google's use of advertising cookies enables it and its partners to serve ads based on your visits. You can opt out of personalized advertising in Google Ads Settings (adssettings.google.com), and you can disable cookies in your browser settings. See Google's Privacy Policy and its advertising policies for details.", "本サイトはGoogle AdSenseの広告を表示する場合があります。Googleを含む第三者配信事業者はCookieを使用して、利用者が本サイトや他サイトに過去にアクセスした情報に基づく広告を配信します。パーソナライズ広告はGoogleの広告設定（adssettings.google.com）から無効化でき、Cookie自体もブラウザの設定で無効化できます。詳細はGoogleプライバシーポリシーおよびGoogleの広告に関するポリシーをご確認ください。")}</li>
    <li>${t(lang, "A language preference may be stored in your browser's localStorage (nexus.lang).", "言語設定をブラウザのlocalStorage (nexus.lang) に保存する場合があります。")}</li>
    <li>${t(lang, "Some Game Lab games store anonymous aggregate counts on the server (for example, answer counts in the nearest-station game, device model plus hit/miss counts, and IF theme keyword counts in the IF World Simulator). Chat instruction text itself is not stored. In the IF World Simulator, a world name is shown in the ranking and recent-worlds list only when you choose to share it at registration; nicknames and scores you register are displayed publicly.", "ゲーム研究所の一部のゲームは、匿名の集計値（最寄駅当てゲームの回答集計、端末あてゲームの機種名と正誤集計、IF世界シミュレーターのテーマキーワード集計など）をサーバーに保存します。チャット指示文そのものは保存しません。IF世界シミュレーターの世界名は、ランキング登録時に共有を選んだ場合だけランキングと最近の世界に表示され、登録したニックネームとスコアは公開されます。")}</li>
    <li>${t(lang, "The hosting provider may keep standard access logs (IP address, user agent, time) for security and operations.", "ホスティング事業者はセキュリティと運用のため、標準的なアクセスログ（IPアドレス、User-Agent、時刻）を保持する場合があります。")}</li>
  </ul></div>
  <div class="panel reveal"><h3>${t(lang, "Contact form and external services", "お問い合わせフォームと外部サービス")}</h3><ul class="checklist">
    <li>${t(lang, "The Contact page embeds a Google Form. Google processes submitted data under its own privacy policy.", "お問い合わせページはGoogleフォームを埋め込みます。送信データはGoogleのプライバシーポリシーに基づき処理されます。")}</li>
    <li>${t(lang, "Do not submit passwords, API keys, model files, or other secrets.", "パスワード、APIキー、モデルファイル、その他の秘密情報を送信しないでください。")}</li>
    <li>${t(lang, "Links to external sites are provided for convenience; their policies apply.", "外部サイトへのリンクは利便性のためであり、各サイトのポリシーが適用されます。")}</li>
  </ul></div>
</div>
<div class="container" style="margin-top:18px"><div class="notice reveal"><strong>${t(lang, "Contact", "お問い合わせ")}</strong><br>${t(lang, "Privacy questions can be sent through the Contact page. This policy may be updated when the site or hosting changes.", "プライバシーに関するご質問はお問い合わせページから送信できます。サイトやホスティングの変更に応じて本ポリシーを更新する場合があります。")} <a href="${urlFor(lang, "contact")}">${t(lang, "Contact page", "お問い合わせ")} →</a></div></div>
</section>`;
}

function termsPage(lang) {
  return `
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "TERMS", "利用規約")}</span><h1>${t(lang, "Terms of Service", "利用規約")}</h1><p class="lead">${t(lang, "These terms cover the BLAYCE website. They do not replace the MIT license of the NEXUS source code.", "この規約はBLAYCEウェブサイトに適用されます。NEXUSソースコードのMITライセンスを置き換えるものではありません。")}</p><p class="small muted">${t(lang, "Last updated: 2026-12-08", "最終更新: 2026-12-08")}</p></div></section>
<section class="section" style="padding-top:10px"><div class="container grid cols-2">
  <div class="panel reveal"><h3>${t(lang, "Product status", "製品の状態")}</h3><ul class="checklist">
    <li>${t(lang, "NEXUS 2.0.0 is the current Windows x64 release.", "NEXUS 2.0.0が現在のWindows x64リリースです。")}</li>
    <li>${t(lang, "Features, documentation, and availability may change without notice.", "機能、ドキュメント、提供状況は予告なく変更される場合があります。")}</li>
    <li>${t(lang, "Windows packages are distributed through the official GitHub Releases page and verified by SHA-256.", "Windowsパッケージは公式GitHub Releasesで配布され、SHA-256で検証されます。")}</li>
  </ul></div>
  <div class="panel reveal"><h3>${t(lang, "No warranty", "無保証")}</h3><ul class="checklist">
    <li>${t(lang, "The website and any source code are provided \"as is\", without warranties of any kind.", "本サイトおよびソースコードは現状のまま提供され、いかなる保証もありません。")}</li>
    <li>${t(lang, "The NEXUS source is licensed under MIT; see the repository LICENSE file for the binding terms.", "NEXUSソースはMITライセンスです。拘束力のある条件はリポジトリのLICENSEを参照してください。")}</li>
    <li>${t(lang, "Do not use the site to distribute malware, break the law, or attempt unauthorized access.", "マルウェア配布、法令違反、不正アクセスを目的として本サイトを利用しないでください。")}</li>
  </ul></div>
</div>
<div class="container" style="margin-top:18px"><div class="notice reveal"><strong>${t(lang, "Changes and contact", "変更とお問い合わせ")}</strong><br>${t(lang, "These terms may be updated as the project evolves. Questions can be sent through the Contact page.", "プロジェクトの進行に応じて本規約を更新する場合があります。ご質問はお問い合わせページから送信できます。")} <a href="${urlFor(lang, "contact")}">${t(lang, "Contact", "お問い合わせ")} →</a></div></div>
</section>`;
}

function notFoundPage(lang) {
  // GitHub Pages serves the root 404.html for every unknown URL, including
  // Japanese ones, so the body is bilingual regardless of layout language.
  return `
<section class="product-hero" style="min-height:60vh;display:grid;place-items:center;text-align:center"><div class="container">
  <span class="eyebrow">404</span>
  <h1>このページは存在しません。</h1>
  <p class="lead" style="margin-inline:auto">リンクが古いか、URLが間違っているかもしれません。<br>
  <span lang="en">This page does not exist. The link may be outdated, or the URL may be mistyped.</span></p>
  <p style="display:flex;gap:12px;justify-content:center;flex-wrap:wrap;margin-top:24px">
    <a class="btn primary" href="${urlFor("ja", "")}">ホームへ戻る</a>
    <a class="btn" href="${urlFor("ja", "tools")}">ツール集</a>
    <a class="btn" href="${urlFor("ja", "game-lab")}">ゲーム研究所</a>
  </p>
  <p class="small muted" style="margin-top:18px" lang="en">
    <a href="${urlFor("en", "")}">Home</a> ·
    <a href="${urlFor("en", "tools")}">Tools</a> ·
    <a href="${urlFor("en", "game-lab")}">Game Lab</a>
  </p>
</div></section>`;
}

function bodyFor(page, lang) {
  switch (page.key) {
    case "home": return homePage(lang);
    case "products": return productsPage(lang);
    case "runtime": return productPage(lang, products.runtime);
    case "gui": return productPage(lang, products.gui);
    case "api": return productPage(lang, products.api);
    case "features": return featuresPage(lang);
    case "download": return downloadPage(lang);
    case "performance": return performancePage(lang);
    case "developers": return developersPage(lang);
    case "explorer": return explorerPage(lang);
    case "docs": return docsPage(lang);
    case "roadmap": return roadmapPage(lang);
    case "changelog": return changelogPage(lang);
    case "about": return aboutPage(lang);
    case "privacy": return privacyPage(lang);
    case "terms": return termsPage(lang);
    case "contact": return contactPage(lang);
    case "works": return worksPage(lang);
    case "tools": return toolsIndexPage(lang);
    case "gamelab": return gameLabPage(lang);
    case "nearest-station": return nearestStationPage(lang);
    case "device-guess": return deviceGuessPage(lang);
    case "rakugaki-ken": return rakugakiKenPage(lang);
    case "kyou-no-eki": return kyouNoEkiPage(lang);
    case "typing-kuse": return typingKusePage(lang);
    case "kuni-ate": return kuniAtePage(lang);
    case "route-guess": return routeGuessPage(lang);
    case "japan-map-puzzle": return japanMapPuzzlePage(lang);
    case "if-world": return ifWorldPage(lang);
    case "trainsworld-mod": return trainsworldModPage(lang);
    case "desktop-tanken": return desktopTankenPage(lang);
    case "iro-chigai": return iroChigaiPage(lang);
    case "pittari-10": return pittari10Page(lang);
    case "iso-boot-pc": return isoBootPcPage(lang);
    default: {
      const tool = tools.find((item) => item.slug === page.key);
      return tool ? tool.body(lang) + relatedTools(lang, tool) : "";
    }
  }
}

function descriptionFor(page, lang) {
  const map = {
    home: t(lang, "BLAYCE is Heru's workshop on the web: works like TextImg and NEXUS, plus free browser tools.", "BLAYCEはHeruの作品置き場です。TextImgやNEXUSなどの作品と、無料のブラウザツール集を公開しています。"),
    works: t(lang, "Works by Heru: TextImg, a free tool for putting text on images, and NEXUS, a local AI platform with an independent C++ runtime.", "Heruの作品一覧: 画像に文字を入れられる無料ツールTextImgと、独自C++ランタイムのローカルAIプラットフォームNEXUS。"),
    tools: t(lang, "60 free browser tools plus special tools like ISO Boot PC, which boots an OS from an ISO image in your browser: character counter, password generator, JSON formatter, image resizer, calculators and more. No sign-up, input stays on your device.", "文字数カウンター、パスワード生成、JSON整形、画像リサイズ、各種計算など無料ブラウザツール60種と、ブラウザでISOからOSを起動するISOブートPCなどの特殊ツール。登録不要、入力は端末内で処理されます。"),
    gamelab: t(lang, "BLAYCE Game Lab: thirteen free browser games and experiments — nearest-station guessing, doodle prefectures and countries, a daily station quiz, an AI world simulator, and a railway management mod.", "Blayceゲーム研究所: 最寄駅当て、落書き県当て、国当て、今日の駅、タイピング癖診断、IF世界シミュレーター、Trainsworld MODなど、無料で遊べるブラウザゲーム13作の展示。登録不要。"),
    "device-guess": t(lang, "A game that guesses your phone model and environment from clues your browser already shares — screen size, settings, connection.", "質問なしでスマホの機種やOS、ブラウザ、回線を言い当てる無料ブラウザゲーム。画面サイズや設定など、ブラウザが公開している手がかりだけで端末と環境を推測します。登録不要。"),
    "rakugaki-ken": t(lang, "Draw the outline of a Japanese prefecture from memory and the lab guesses which one it is, with a similarity score and an overlay of the real shape.", "都道府県の形を一筆で描くと何県か当てにいく無料クイズ「落書き県当て」。似てる度と本物の形との重ね表示、お題の県を描いて正確度を測る5問チャレンジ付き。登録不要、スマホ対応。"),
    "kuni-ate": t(lang, "Guess the Country: name the country from its silhouette with staged hints, or draw a country and let the lab guess it with a similarity score. 140 countries.", "国のシルエットを見て国名を当てる無料クイズと、国の形を描いて当ててもらう落書き国当ての2モード。全140か国、段階ヒントと似てる度・重ね表示付き。登録不要、スマホ対応。"),
    "typing-kuse": t(lang, "Typing Habit Diagnosis: type a short sentence and your rhythm, speed and mistakes reveal your typing type, with a six-axis radar chart.", "お題文を打つだけでタイピングの癖を診断する無料ツール。打鍵のリズム・速度・ミスの癖から8タイプを判定し、6指標のレーダーチャートで表示します。ローマ字入力もフリック入力も計測可能。"),
    "route-guess": t(lang, "Route Guess: guess the Japanese railway line from its shape alone, or draw a line from memory and the lab guesses which one it is. 64 lines, two modes.", "路線の形だけで何線か当てる鉄道クイズと、形を描いて当ててもらう落書きモードの2本立て。山手線や地下鉄、新幹線から地方路線まで全64路線。無料・登録不要、スマホ対応。"),
    "kyou-no-eki": t(lang, "Station of the Day: one Japanese station a day, same for everyone. Guess it in six tries from hints, distance and direction.", "毎日1駅、全員同じ問題の駅当てデイリークイズ。ヒントと距離・方角を頼りに6回以内に当てる無料ブラウザゲームで、過去の問題もアーカイブから遊べます。登録不要。"),
    "japan-map-puzzle": t(lang, "A time-attack puzzle: drag each Japanese prefecture piece onto its correct place on the map. Region modes and an all-47 mode.", "県境のない白地図に都道府県ピースをはめる無料の日本地図パズル。地方別モードと全47県モードのタイムアタックで、ベストタイムとランクを記録します。登録不要、スマホ対応。"),
    "if-world": t(lang, "IF World Simulator: time flows in a simulated world. Give chat commands, steer countries, companies and people, and let AI rewrite history.", "時間がどんどん進む世界シミュレーション。50か国の世界地図で国を治め、チャットで自由に指示するとAIが解釈して歴史が書き換わります。神モードで眺めるだけでも進む。今日のお題IF、年代記、世界ランキング付き。無料・登録不要。"),
    "trainsworld-mod": t(lang, "Trainsworld MOD: an unofficial mod of the railway management game trainsworld, adding airports, ports, freight trains, through-running, automatic station and route proposals, and simultaneous multiplayer editing. Free in your browser.", "鉄道経営ゲームtrainsworldの非公式MOD版。空港・港・貨物列車・直通運転、駅や路線の自動提案、同じ世界をみんなで同時編集できるマルチプレイを追加。ブラウザで無料、登録不要。"),
    "desktop-tanken": t(lang, "Desktop Explorer: the owner is gone and the PC is still on. Dig through files, photos, chat logs, a locked memo and hidden folders on a playful desktop, collect fourteen clues, and deduce the truth.", "持ち主はいないのにPCだけが点きっぱなし。ファイル・写真・チャット・パスワード付きメモ・隠しフォルダを掘って手がかり14個を集め、真相を推理する無料ブラウザゲーム「デスクトップ探検」。窓ドラッグや右クリックも楽しい、スマホ対応。"),
    "iro-chigai": t(lang, "Spot the Odd Color: one tile is a slightly different shade. Find it again and again for sixty seconds as the grid grows and the difference shrinks.", "並んだタイルの中で1枚だけ色がちがう、60秒の色ちがい探し。進むほどタイルが増えて色の差は小さくなり、間違えると3秒減ります。ベスト記録とランク付き。無料・登録不要、スマホ対応。"),
    "pittari-10": t(lang, "Exactly 10 Seconds: the clock disappears after three seconds. Stop it at exactly 10.00 by feel alone and get ranked by your error.", "スタートから3秒で時計が見えなくなる、体感だけの10秒チャレンジ。ぴったり10.00秒に止められるか、誤差0.01秒単位でランク判定します。無料・登録不要、スマホ対応。"),
    "iso-boot-pc": t(lang, "ISO Boot PC: drop an ISO or disk image and an OS boots inside your browser with the v86 x86 emulator. Save and resume the machine state in IndexedDB, fullscreen with mouse capture, screenshots and keyboard shortcuts. Files stay on your device.", "ISOやディスクイメージをドロップすると、ブラウザの中でOSが起動する「ISOブートPC」。x86エミュレータv86で動作し、マシン状態の保存・再開、全画面＋マウス固定、スクリーンショット、ショートカットキーに対応。ファイルは端末内だけで処理されます。無料・登録不要。"),
    "nearest-station": t(lang, "A deduction game that guesses your nearest station from the feel of the place — the view from the platform, the walk home, the sound of the station front.", "質問に答えるだけで最寄り駅を当てる無料ブラウザゲーム。ホームからの眺めや帰り道、駅前の音といった暮らしの手触りから、駅員見習い猫が全国約8,800駅グループを絞り込みます。登録不要、スマホ対応。"),
    products: t(lang, "NEXUS Runtime, Web GUI, and local API Server.", "NEXUSの製品構成: 独自C++推論ランタイム、ブラウザで使えるWeb GUI、ローカルAPI Server。モデルカタログからワンクリックでダウンロードして使えます。"),
    runtime: t(lang, "Independent C++ inference runtime with CPU and AMD Vulkan backends.", "CPUとAMD Vulkanバックエンドを備えた独自C++推論ランタイム。GGUFモデルの量子化推論、Paged KV Cache、Prefix Cacheを実装しています。"),
    gui: t(lang, "NEXUS Web GUI: streaming chat, model catalog, dashboard, and settings in the browser.", "NEXUS Web GUI: ブラウザで使えるストリーミングチャット、モデルカタログ、ダッシュボード、設定。"),
    api: t(lang, "Local API with streaming, tool calling, sessions, model lifecycle, and experimental embeddings.", "ストリーミング、Tool Calling、セッション、モデルライフサイクル、実験的Embeddingsを備えたローカルAPI。"),
    features: t(lang, "NEXUS feature status: available, experimental, and not implemented features, stated explicitly.", "NEXUSの機能一覧と開発状況: 利用可能、実験的、未実装の機能を明示的に分けて表示します。ローカルLLMをGUIとAPIで使うための現状が分かります。"),
    download: t(lang, "NEXUS 2.0.0 download page for the Windows x64 package, SHA-256 checksums, and release notes.", "Windows x64パッケージ、SHA-256チェックサム、リリースノートを掲載したNEXUS 2.0.0ダウンロードページ。"),
    performance: t(lang, "Measured NEXUS prefix-cache performance on CPU, full-GPU, and hybrid Vulkan tiny models, with explicit limits.", "CPU/Full GPU/Hybrid Vulkan tiny modelでのPrefix Cache実測値と明示された制限。"),
    developers: t(lang, "NEXUS API, Python/TypeScript/C++ SDKs, tool calling, sessions, and MCP.", "NEXUS API、Python/TypeScript/C++ SDK、Tool Calling、セッション、MCP。"),
    explorer: t(lang, "Interactive local NEXUS API Explorer driven by the OpenAPI 3.1 specification.", "OpenAPI 3.1仕様に基づくローカルNEXUS API Explorer。"),
    docs: t(lang, "NEXUS documentation: installation, CLI, Runtime, API, models, and hardware.", "NEXUSドキュメント: インストール、CLI、Runtime、API、モデル、ハードウェア。"),
    roadmap: t(lang, "NEXUS implementation roadmap with available, experimental, and planned features.", "NEXUSの開発ロードマップ: 利用可能・実験的・予定の機能と、今後の実装計画を示します。"),
    changelog: t(lang, "NEXUS release changelog: version history, new features and fixes for the local AI platform, with links to GitHub Releases.", "NEXUSの変更履歴: ローカルAIプラットフォームのバージョン履歴、新機能と修正をGitHub Releasesへのリンク付きで掲載しています。"),
    about: t(lang, "About BLAYCE and NEXUS: independent local AI, MIT license, project principles.", "BLAYCEとNEXUSについて: 独立系ローカルAI、MITライセンス、開発方針。"),
    privacy: t(lang, "BLAYCE website privacy policy for blayce.f5.si.", "blayce.f5.si のBLAYCEウェブサイトプライバシーポリシー。Google Analyticsと広告、Cookieの取り扱いについて説明します。"),
    terms: t(lang, "BLAYCE website terms of service for NEXUS.", "BLAYCEウェブサイトの利用規約。NEXUSの製品状態、無保証、MITライセンスとの関係について説明します。"),
    contact: t(lang, "Contact BLAYCE / NEXUS using the existing Google Form: general questions, support, bugs, feature requests, development, partnership, and other topics.", "既存のGoogleフォームでBLAYCE / NEXUSへお問い合わせ: 一般的な質問、サポート、不具合、機能要望、開発、パートナーシップ、その他。"),
  };
  if (map[page.key]) return map[page.key];
  const tool = tools.find((item) => item.slug === page.key);
  if (tool) return tool.desc[lang];
  return map.home;
}

function build() {
  fs.rmSync(dist, { recursive: true, force: true });
  fs.mkdirSync(dist, { recursive: true });
  fs.cpSync(path.join(root, "assets"), path.join(dist, "assets"), {
    recursive: true,
  });
  fs.copyFileSync(path.join(root, "openapi.json"),
                  path.join(dist, "openapi.json"));
  fs.copyFileSync(path.join(root, "..", "scripts", "install.ps1"),
                  path.join(dist, "install.ps1"));
  fs.copyFileSync(path.join(root, "ads.txt"),
                  path.join(dist, "ads.txt"));
  fs.copyFileSync(path.join(root, "assets", "blayce.ico"),
                  path.join(dist, "favicon.ico"));

  for (const lang of ["en", "ja"]) {
    for (const page of pages) {
      const html = layout(lang, page, descriptionFor(page, lang),
                          bodyFor(page, lang),
                          { fullscreen: lang === "ja" && ["nearest-station", "device-guess", "rakugaki-ken", "kyou-no-eki", "typing-kuse", "route-guess", "kuni-ate", "japan-map-puzzle", "if-world", "desktop-tanken", "iro-chigai", "pittari-10"].includes(page.key) });
      const target = fileFor(lang, page.path);
      fs.mkdirSync(path.dirname(target), { recursive: true });
      fs.writeFileSync(target, html);
    }
    // ISO Boot PC moved from the Game Lab to Special Tools (2026-12-29);
    // keep the old introduction URL working as a redirect.
    const isoRedirectTarget = `${BASE}${urlFor(lang, "tools/iso-boot-pc")}`;
    const isoRedirectFile = fileFor(lang, "game-lab/iso-boot-pc");
    fs.mkdirSync(path.dirname(isoRedirectFile), { recursive: true });
    fs.writeFileSync(isoRedirectFile, `<!doctype html>
<html lang="${lang}">
<head>
  <meta charset="utf-8">
  <title>${t(lang, "ISO Boot PC — BLAYCE Special Tools", "ISOブートPC｜特殊ツール")}</title>
  <link rel="icon" href="/assets/blayce.ico" sizes="any">
  <link rel="canonical" href="${isoRedirectTarget}">
  <meta http-equiv="refresh" content="0; url=${urlFor(lang, "tools/iso-boot-pc")}">
  <meta name="robots" content="noindex,follow">
${ADSENSE_TAG}
</head>
<body>
  <p>${t(lang, "ISO Boot PC has moved to Special Tools.", "ISOブートPCは特殊ツールへ移りました。")} <a href="${urlFor(lang, "tools/iso-boot-pc")}">${t(lang, "ISO Boot PC", "ISOブートPC")}</a></p>
</body>
</html>`);
    const nfPath = lang === "ja" ? path.join(dist, "ja", "404.html")
                                 : path.join(dist, "404.html");
    const notFound = layout(lang,
      { key: "404", path: "404", nav: "", en: "404 — BLAYCE / NEXUS",
        ja: "404 — BLAYCE / NEXUS" },
      t(lang, "Page not found", "ページが見つかりません"),
      notFoundPage(lang),
      { noindex: true, linkPath: "", outputFile: nfPath,
        absolutePaths: true });
    fs.mkdirSync(path.dirname(nfPath), { recursive: true });
    fs.writeFileSync(nfPath, notFound);
  }

  const lastmod = new Date().toISOString().slice(0, 10);
  const sitemap = `<?xml version="1.0" encoding="UTF-8"?>
<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9"
        xmlns:xhtml="http://www.w3.org/1999/xhtml">
${pages.flatMap((page) => ["en", "ja"].map((lang) => `  <url><loc>${BASE}${urlFor(lang, page.path)}</loc><lastmod>${lastmod}</lastmod><xhtml:link rel="alternate" hreflang="en" href="${BASE}${urlFor("en", page.path)}"/><xhtml:link rel="alternate" hreflang="ja" href="${BASE}${urlFor("ja", page.path)}"/><xhtml:link rel="alternate" hreflang="x-default" href="${BASE}${urlFor("en", page.path)}"/></url>`)).join("\n")}
  <url><loc>${BASE}/livia/</loc><lastmod>${lastmod}</lastmod></url>
</urlset>
`;
  fs.writeFileSync(path.join(dist, "sitemap.xml"), sitemap);
  fs.writeFileSync(path.join(dist, "robots.txt"),
    `User-agent: *\nAllow: /\nSitemap: ${BASE}/sitemap.xml\n`);
  fs.writeFileSync(path.join(dist, "CNAME"), "blayce.f5.si\n");
  fs.writeFileSync(path.join(dist, ".nojekyll"), "");
  console.log(`Built ${pages.length * 2 + 2} pages into ${dist}`);
}

build();
