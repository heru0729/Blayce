import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { items } from "./items/index.mjs";

const root = path.dirname(fileURLToPath(import.meta.url));
const dist = path.join(root, "dist");
const BASE = "https://blayce.f5.si";
const BRAND = "BLAYCE";
const PRODUCT = "NEXUS";
const PUBLIC_URL = "https://blayce.f5.si";
const VERSION = "1.0.0";
const CONTACT_FORM_URL =
  "https://docs.google.com/forms/d/1bnFIaZDYyrVpOX0qhVZ7AogHoUDwyEsbxmZD6qA4pbw/viewform";
const CONTACT_FORM_EMBED_URL =
  "https://docs.google.com/forms/d/e/1FAIpQLScdN6D25VTEMAvp0nkEiqIKmIoQ0ThbqGcr7lAdiER8zUIpWg/viewform?embedded=true";

const ADMAX_SWITCH_TAG = "https://adm.shinobi.jp/o/52f2816e695957123a2cb503b6c58889";
const ADMAX_SWITCH_TAG_TOP = "https://adm.shinobi.jp/o/2dddf435edcd257fec53a8222fabfee6";

const t = (lang, en, ja) => (lang === "ja" ? ja : en);
const esc = (value) =>
  String(value).replace(/[&<>"']/g, (c) => ({
    "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;",
  })[c]);

const navItems = [
  { key: "products", path: "products", en: "Products", ja: "製品" },
  { key: "features", path: "features", en: "Features", ja: "機能" },
  { key: "performance", path: "performance", en: "Performance", ja: "性能" },
  { key: "developers", path: "developers", en: "Developers", ja: "開発者" },
  { key: "docs", path: "docs", en: "Docs", ja: "ドキュメント" },
  { key: "roadmap", path: "roadmap", en: "Roadmap", ja: "ロードマップ" },
  { key: "download", path: "download", en: "Download", ja: "ダウンロード" },
  { key: "lab", path: "lab", en: "Lab", ja: "実験室" },
  { key: "games", path: "games", en: "Games", ja: "ゲーム" },
  { key: "contact", path: "contact", en: "Contact", ja: "お問い合わせ" },
];

const pages = [
  { key: "home", path: "", nav: "", en: "BLAYCE — NEXUS local AI platform", ja: "BLAYCE — NEXUS ローカルAIプラットフォーム" },
  { key: "products", path: "products", nav: "products", en: "Products — NEXUS", ja: "製品 — NEXUS" },
  { key: "runtime", path: "products/runtime", nav: "products", en: "NEXUS Runtime", ja: "NEXUS Runtime" },
  { key: "cli", path: "products/cli", nav: "products", en: "NEXUS CLI", ja: "NEXUS CLI" },
  { key: "api", path: "products/api-server", nav: "products", en: "NEXUS API Server", ja: "NEXUS API Server" },
  { key: "features", path: "features", nav: "features", en: "Features — NEXUS", ja: "機能 — NEXUS" },
  { key: "download", path: "download", nav: "download", en: "Download — NEXUS", ja: "ダウンロード — NEXUS" },
  { key: "performance", path: "performance", nav: "performance", en: "Performance — NEXUS", ja: "性能 — NEXUS" },
  { key: "developers", path: "developers", nav: "developers", en: "Developers — NEXUS", ja: "開発者 — NEXUS" },
  { key: "explorer", path: "explorer", nav: "developers", en: "API Explorer — NEXUS", ja: "API Explorer — NEXUS" },
  { key: "docs", path: "docs", nav: "docs", en: "Documentation — NEXUS", ja: "ドキュメント — NEXUS" },
  { key: "roadmap", path: "roadmap", nav: "roadmap", en: "Roadmap — NEXUS", ja: "ロードマップ — NEXUS" },
  { key: "changelog", path: "changelog", nav: "", en: "Changelog — NEXUS", ja: "変更履歴 — NEXUS" },
  { key: "about", path: "about", nav: "", en: "About BLAYCE and NEXUS", ja: "BLAYCEとNEXUSについて" },
  { key: "privacy", path: "privacy", nav: "", en: "Privacy Policy — BLAYCE", ja: "プライバシーポリシー — BLAYCE" },
  { key: "terms", path: "terms", nav: "", en: "Terms of Service — BLAYCE", ja: "利用規約 — BLAYCE" },
  { key: "contact", path: "contact", nav: "contact", en: "Contact BLAYCE / NEXUS", ja: "BLAYCE / NEXUS お問い合わせ" },
  { key: "lab", path: "lab", nav: "lab", en: "Physics Lab — BLAYCE", ja: "物理実験室 — BLAYCE" },
  { key: "games", path: "games", nav: "games", en: "Mini Games — BLAYCE", ja: "ミニゲーム — BLAYCE" },
  ...items.map((item) => ({
    key: item.slug,
    path: `${item.section}/${item.slug}`,
    nav: item.section,
    en: item.title.en,
    ja: item.title.ja,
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
  const assets = assetBaseForFile(
    options.outputFile || fileFor(lang, page.path));
  const nav = navItems.map((item) => {
    const href = relFor(lang, linkPath, lang, item.path);
    const current = item.key === page.nav ? ' aria-current="page"' : "";
    return `<a href="${href}"${current}>${t(lang, item.en, item.ja)}</a>`;
  }).join("\n        ");
  const switchEn = relFor(lang, linkPath, "en", linkPath);
  const switchJa = relFor(lang, linkPath, "ja", linkPath);
  const langSwitch = `
      <div class="lang-switch" role="group" aria-label="${t(lang, "Language", "言語")}">
        <a href="${switchEn}" hreflang="en"${lang === "en" ? ' aria-current="true"' : ""}>EN</a>
        <a href="${switchJa}" hreflang="ja"${lang === "ja" ? ' aria-current="true"' : ""}>日本語</a>
      </div>`;
  const structured = page.key === "home" ? `
  <script type="application/ld+json">${JSON.stringify({
    "@context": "https://schema.org",
    "@type": "SoftwareApplication",
    name: "NEXUS",
    applicationCategory: "DeveloperApplication",
    operatingSystem: "Windows, Linux",
    softwareVersion: VERSION,
    license: "https://opensource.org/license/mit",
    url: BASE + "/",
    publisher: { "@type": "Organization", name: "BLAYCE", url: BASE + "/" },
    description: t(lang,
      "NEXUS is a BLAYCE local AI platform built around an independent inference runtime.",
      "NEXUSは、独自推論ランタイムを中心としたBLAYCEのローカルAIプラットフォームです。"),
    offers: { "@type": "Offer", price: "0", priceCurrency: "USD" },
  })}</script>` : "";
  return `<!doctype html>
<html lang="${lang}">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>${esc(page[lang])}</title>
  <meta name="description" content="${esc(description)}">
  <meta name="theme-color" content="#06070c">
  <meta name="robots" content="${options.noindex ? "noindex,follow" : "index,follow"}">
  <link rel="canonical" href="${canonical}">
  <link rel="alternate" hreflang="en" href="${BASE}${urlFor("en", page.path)}">
  <link rel="alternate" hreflang="ja" href="${BASE}${urlFor("ja", page.path)}">
  <link rel="alternate" hreflang="x-default" href="${BASE}${urlFor("en", page.path)}">
  <link rel="icon" href="${assets}nexus.ico">
  <link rel="stylesheet" href="${assets}style.css">
  <meta property="og:type" content="website">
  <meta property="og:site_name" content="BLAYCE">
  <meta property="og:title" content="${esc(page[lang])}">
  <meta property="og:description" content="${esc(description)}">
  <meta property="og:url" content="${canonical}">
  <meta property="og:image" content="${BASE}/assets/og.png">
  <meta property="og:locale" content="${lang === "ja" ? "ja_JP" : "en_US"}">
  <meta property="og:locale:alternate" content="${lang === "ja" ? "en_US" : "ja_JP"}">
  <meta name="twitter:card" content="summary_large_image">
  <meta name="twitter:title" content="${esc(page[lang])}">
  <meta name="twitter:description" content="${esc(description)}">
  <meta name="twitter:image" content="${BASE}/assets/og.png">
${structured}
</head>
<body>
  <a class="skip-link" href="#main">${t(lang, "Skip to content", "本文へ移動")}</a>
  <header class="site-header">
    <div class="container header-inner">
      <a class="brand" href="${urlFor(lang, "")}" aria-label="BLAYCE — NEXUS home">
        <img class="brand-mark" src="${assets}nexus-mark.svg" alt="">
        <span>BLAYCE</span><span class="brand-sub">NEXUS</span>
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
    <div class="admax-slot admax-slot--top">
      <div class="admax-fallback" style="display:none">${t(lang,
        "An ad should have appeared here \uD83E\uDD7A<br>BLAYCE runs on ad revenue. We would be grateful if you could turn off your ad blocker for this site.",
        "\u3053\u3053\u306B\u306F\u5E83\u544A\u304C\u8868\u793A\u3055\u308C\u308B\u306F\u305A\u3067\u3057\u305F\uD83E\uDD7A<br>BLAYCE\u306F\u5E83\u544A\u53CE\u76CA\u3067\u904B\u55B6\u3057\u3066\u3044\u307E\u3059\u3002\u3088\u304B\u3063\u305F\u3089\u5E83\u544A\u30D6\u30ED\u30C3\u30AF\u3092\u30AA\u30D5\u306B\u3057\u3066\u3082\u3089\u3048\u308B\u3068\u5B09\u3057\u3044\u3067\u3059\u3002")}</div>
      <script src="${ADMAX_SWITCH_TAG_TOP}"></script>
    </div>
  </div>
${body}
  </main>
  <div class="container">
    <div class="admax-slot">
      <div class="admax-fallback" style="display:none">${t(lang,
        "An ad should have appeared here \uD83E\uDD7A<br>BLAYCE runs on ad revenue. We would be grateful if you could turn off your ad blocker for this site.",
        "\u3053\u3053\u306B\u306F\u5E83\u544A\u304C\u8868\u793A\u3055\u308C\u308B\u306F\u305A\u3067\u3057\u305F\uD83E\uDD7A<br>BLAYCE\u306F\u5E83\u544A\u53CE\u76CA\u3067\u904B\u55B6\u3057\u3066\u3044\u307E\u3059\u3002\u3088\u304B\u3063\u305F\u3089\u5E83\u544A\u30D6\u30ED\u30C3\u30AF\u3092\u30AA\u30D5\u306B\u3057\u3066\u3082\u3089\u3048\u308B\u3068\u5B09\u3057\u3044\u3067\u3059\u3002")}</div>
      <script src="${ADMAX_SWITCH_TAG}"></script>
    </div>
  </div>
  <footer class="site-footer">
    <div class="container">
      <div class="footer-grid">
        <div>
          <a class="brand" href="${urlFor(lang, "")}">
            <img class="brand-mark" src="${assets}nexus-mark.svg" alt=""><span>BLAYCE</span><span class="brand-sub">NEXUS</span>
          </a>
          <p class="small" style="margin-top:14px;max-width:30ch">${t(lang,
            "BLAYCE builds NEXUS, a local AI platform with an independent inference runtime. Your AI, your hardware, your control.",
            "BLAYCEは、独自推論ランタイムを備えたローカルAIプラットフォームNEXUSを開発しています。あなたのAIを、あなたのハードウェアで、あなたの管理下に。")}</p>
        </div>
        <div>
          <h4>${t(lang, "Products", "製品")}</h4>
          <a href="${urlFor(lang, "products/cli")}">NEXUS CLI / CLI</a>
          <a href="${urlFor(lang, "products/runtime")}">NEXUS Runtime</a>
          <a href="${urlFor(lang, "products/cli")}">NEXUS CLI</a>
          <a href="${urlFor(lang, "products/api-server")}">API Server</a>
        </div>
        <div>
          <h4>${t(lang, "Resources", "リソース")}</h4>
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
        <span>© <span data-year>2026</span> BLAYCE · ${t(lang, "NEXUS 1.0.0 is available for Windows x64. This is the official product site.", "NEXUS 1.0.0はWindows x64向けに公開中です。これは公式製品サイトです。")}</span>
        <span>${t(lang, "Official site", "公式サイト")} · NEXUS ${VERSION}</span>
      </div>
    </div>
  </footer>
  <script src="${assets}app.js" defer></script>
</body>
</html>`;
}

function hero(lang) {
  return `
<section class="hero">
  <div class="container hero-inner">
    <div class="hero-copy">
      <span class="eyebrow">${t(lang, "BLAYCE · LOCAL AI PLATFORM", "BLAYCE · ローカルAIプラットフォーム")}</span>
      <h1><span class="gradient-text">NEXUS</span></h1>
      <p class="hero-brand">${t(lang, "A BLAYCE product.", "BLAYCEの製品。")}</p>
      <p class="lead"><strong>${t(lang, "Your AI. Your Hardware. Your Control.", "あなたのAIを、あなたのハードウェアで、あなたの管理下に。")}</strong><br>
      ${t(lang, "NEXUS is a local AI platform built around an independent inference runtime.", "NEXUSは、独自推論ランタイムを中心に構築されたローカルAIプラットフォームです。")}</p>
      <div class="hero-actions">
        <a class="btn primary" href="${urlFor(lang, "products")}">${t(lang, "Explore NEXUS", "NEXUSを見る")} →</a>
        <a class="btn" href="${urlFor(lang, "download")}">${t(lang, "Download", "ダウンロード")}</a>
        <a class="btn" href="${urlFor(lang, "docs")}">${t(lang, "View documentation", "ドキュメントを見る")}</a>
      </div>
      <p class="hero-note">${t(lang,
        "NEXUS 1.0.0 for Windows x64 is available from the official download page.",
        "Windows x64向けNEXUS 1.0.0を公式ダウンロードページで公開しています。")}</p>
    </div>
    <div class="hero-visual" role="img" aria-label="${t(lang, "NEXUS CLI preview", "NEXUS CLI プレビュー")}">
      <div class="window-bar"><span></span><span></span><span></span><div class="window-title">nexus</div></div>
      <div class="terminal">
        <div><span class="prompt">$</span> nexus --version</div>
        <div class="dim">nexus 1.0.0 · NEXUS Runtime 1.0.0</div>
        <div style="height:12px"></div>
        <div><span class="prompt">$</span> nexus --model model.gguf</div>
        <div><span class="ok">[ok]</span> <span class="accent">NEXUS CPU Backend</span> · state: loaded</div>
        <div class="dim">model: stories260K.gguf · session: unsaved</div>
        <div style="height:12px"></div>
        <div><span class="prompt">&gt;</span> /stats</div>
        <div>Context: 1,250 / 2,048 (61%)</div>
        <div>Prefix cache: reused 998 / prefill 250 (79%)</div>
        <div class="dim">Tok/s: 447.7 · RAM: 11.06 MiB</div>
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
  { path: "products/cli", icon: "▣", en: "NEXUS CLI", ja: "NEXUS CLI",
    enText: "Interactive terminal CLI: streaming chat, model selection, sessions, and exact context stats.",
    jaText: "対話型ターミナルCLI。ストリーミングチャット、モデル選択、セッション、正確なContext表示。" },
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

function homePage(lang) {
  const features = [
    ["◎", "Local-first AI", "ローカル優先AI", "Models, prompts, and conversations stay on this PC by default.", "モデル、プロンプト、会話は既定でこのPC内に保持されます。"],
    ["⬡", "Independent runtime", "独自ランタイム", "NEXUS does not embed Ollama or llama.cpp as its inference engine.", "NEXUSはOllamaやllama.cppを推論エンジンとして組み込みません。"],
    ["▤", "CPU inference", "CPU推論", "Quantized GGUF inference on CPU with measured statistics.", "量子化GGUFをCPUで推論し、実測値を表示します。"],
    ["◈", "AMD Vulkan", "AMD Vulkan", "A first-class Vulkan path, including full-GPU prefix cache reuse.", "Full GPUのPrefix Cache再利用を含む第一級Vulkan対応。"],
    ["⇄", "Prefix cache", "Prefix Cache", "Reuse an identical prompt prefix on CPU, full GPU, and hybrid Vulkan. Measured, not estimated.", "CPU、Full GPU、Hybrid Vulkanで同一Prompt Prefixを再利用。推定ではなく実測。"],
    ["◫", "Context management", "Context管理", "Exact token budgets, warnings, and extractive compression that preserves the original history.", "正確なToken予算、警告、元履歴を保持するextractive圧縮。"],
    ["⌁", "Local API", "ローカルAPI", "Chat/completions, validated tool calls, persistent sessions, and model lifecycle.", "chat/completions、検証済みTool Calling、永続セッション、モデルライフサイクル。"],
    ["⇢", "Validation-first tools", "検証優先Tool Calling", "Tool arguments are schema-validated. The server never executes a model-requested tool.", "Tool引数をSchema検証。サーバーはモデル要求のToolを自動実行しません。"],
    ["⌘", "Three SDKs", "3つのSDK", "Dependency-free Python, TypeScript/JavaScript, and cross-platform C++ clients.", "依存なしのPython、TypeScript/JavaScript、クロスプラットフォームC++クライアント。"],
    ["⚙", "Hardware-aware", "ハードウェア適応", "CPU/RAM/VRAM inspection and an advisory hardware plan.", "CPU/RAM/VRAMの実測とadvisoryなハードウェアプラン。"],
    ["⊘", "Offline-capable", "オフライン対応", "No telemetry or cloud dependency for normal local use.", "通常のローカル利用にテレメトリやクラウド依存はありません。"],
  ];
  return `${hero(lang)}
<section class="section" style="padding-top:8px">
  <div class="container">
    <div class="grid cols-2">
      <div class="panel reveal">
        <span class="eyebrow">BLAYCE</span>
        <h2>${t(lang, "The brand behind NEXUS.", "NEXUSを手がけるブランド。")}</h2>
        <p>${t(lang, "BLAYCE is an independent development brand focused on local-first AI software. This site is the official BLAYCE website and the home of NEXUS.", "BLAYCEは、ローカル優先のAIソフトウェアに取り組む独立系開発ブランドです。このサイトはBLAYCEの公式サイトであり、NEXUSのホームです。")}</p>
        <p class="small muted">${t(lang, "Official site: blayce.f5.si", "公式サイト: blayce.f5.si")}</p>
      </div>
      <div class="panel reveal">
        <span class="eyebrow">NEXUS</span>
        <h2>${t(lang, "A local AI platform you can inspect.", "中身を確認できるローカルAI基盤。")}</h2>
        <p>${t(lang, "NEXUS combines an independent C++ inference runtime, a interactive terminal CLI, a scriptable CLI, and a local API server. Models and conversations stay on your machine by default.", "NEXUSは、独自C++推論ランタイム、フルスクリーンCLI、スクリプト可能なCLI、ローカルAPIサーバーを統合しています。モデルと会話は既定でお使いのマシン内に保持されます。")}</p>
        <p class="small"><span class="badge experimental">${t(lang, "Windows x64 / available", "Windows x64 / 利用可能")}</span></p>
      </div>
    </div>
    <div class="notice reveal" style="margin-top:18px">
      <strong>${t(lang, "Development status", "開発状況")}</strong><br>
      ${t(lang, "Implemented features are labelled Available. Experimental features are explicitly marked, and planned or unimplemented features are not presented as finished. NEXUS 1.0.0 is available for Windows x64.", "実装済み機能は「利用可能」と表示します。実験的機能は明示し、予定・未実装機能を完成済みとして表示しません。NEXUS 1.0.0はWindows x64向けに公開されています。")}
      <div class="hero-actions" style="margin-top:10px">
        <a class="btn" href="${urlFor(lang, "features")}">${t(lang, "Feature status", "機能の状況")}</a>
        <a class="btn" href="${urlFor(lang, "roadmap")}">${t(lang, "Roadmap", "ロードマップ")}</a>
      </div>
    </div>
  </div>
</section>
<section class="section" style="padding-top:0">
  <div class="container">
    <div class="stat-grid reveal">
      <div class="stat"><div class="value">CPU + GPU</div><div class="label">${t(lang, "Independent backends", "独自バックエンド")}</div><div class="note">${t(lang, "AMD Vulkan measured", "AMD Vulkan実測")}</div></div>
      <div class="stat"><div class="value">89%</div><div class="label">${t(lang, "Mistral CPU cache hit", "Mistral CPU Cache Hit")}</div><div class="note">${t(lang, "5 trials, context 2048", "5試行・Context 2048")}</div></div>
      <div class="stat"><div class="value">90%</div><div class="label">${t(lang, "Mistral Vulkan cache hit", "Mistral Vulkan Cache Hit")}</div><div class="note">${t(lang, "Full GPU and hybrid 8/32", "Full GPU・Hybrid 8/32")}</div></div>
      <div class="stat"><div class="value">MIT</div><div class="label">${t(lang, "Source license", "ソースライセンス")}</div><div class="note">${t(lang, "Open project, no telemetry", "オープンなプロジェクト")}</div></div>
    </div>
  </div>
</section>
<section class="section" style="padding-top:0">
  <div class="container">
    <div class="section-head reveal"><span class="eyebrow">${t(lang, "ENVIRONMENTS", "対応環境")}</span><h2>${t(lang, "What is validated today.", "現在検証済みの環境。")}</h2><p>${t(lang, "Validated configurations are listed separately from untested targets. Nothing else is claimed as supported.", "検証済み構成と未検証の対象を分けて表示します。それ以外を対応済みとは主張しません。")}</p></div>
    <div class="grid cols-3">
      <div class="card reveal"><div class="icon" aria-hidden="true">▣</div><h3>${t(lang, "Windows 11", "Windows 11")}</h3><p>${t(lang, "Primary platform. CLI, API server, CPU and AMD Vulkan inference.", "主要プラットフォーム。CLI、APIサーバー、CPU/AMD Vulkan推論。")}</p></div>
      <div class="card reveal"><div class="icon" aria-hidden="true">⌁</div><h3>${t(lang, "Linux (source build)", "Linux (ソースビルド)")}</h3><p>${t(lang, "CPU build and tests are validated. The Windows x64 package is the supported binary distribution.", "CPUビルドとテストを検証済み。Windows x64パッケージがサポート対象のバイナリ配布です。")}</p></div>
      <div class="card reveal"><div class="icon" aria-hidden="true">◈</div><h3>${t(lang, "AMD Vulkan", "AMD Vulkan")}</h3><p>${t(lang, "Validated on AMD Radeon RX 9060 XT. Full-GPU and hybrid placement.", "AMD Radeon RX 9060 XTで検証済み。Full GPUおよびHybrid配置。")}</p></div>
      <div class="card reveal"><div class="icon" aria-hidden="true">⊘</div><h3>${t(lang, "Not validated", "未検証")}</h3><p>${t(lang, "NVIDIA/Intel Vulkan, CUDA, HIP, multi-GPU, macOS, and mobile are not validated.", "NVIDIA/Intel Vulkan、CUDA、HIP、マルチGPU、macOS、モバイルは未検証です。")}</p></div>
    </div>
  </div>
</section>
<section class="section" style="padding-top:20px">
  <div class="container">
    <div class="section-head reveal"><span class="eyebrow">${t(lang, "WHY NEXUS", "NEXUSの特徴")}</span><h2>${t(lang, "A runtime you can reason about.", "中身を理解できるランタイム。")}</h2><p>${t(lang, "Measured performance, explicit limits, and one shared core for the CLI and API.", "実測性能、明示された制限、CLIとAPIで共有される単一のコア。")}</p></div>
    <div class="grid cols-3">
      ${features.map(([icon, en, ja, enText, jaText]) => `<div class="card reveal"><div class="icon" aria-hidden="true">${icon}</div><h3>${esc(t(lang, en, ja))}</h3><p>${esc(t(lang, enText, jaText))}</p></div>`).join("")}
    </div>
  </div>
</section>
<section class="section">
  <div class="container">
    <div class="section-head reveal"><span class="eyebrow">${t(lang, "PRODUCTS", "製品")}</span><h2>${t(lang, "Runtime, interactive CLI, and API.", "Runtime、対話型CLI、API。")}</h2></div>
    ${productGrid(lang)}
  </div>
</section>
<section class="section">
  <div class="container grid cols-2" style="align-items:center">
    <div class="reveal"><span class="eyebrow">${t(lang, "MEASURED", "実測")}</span><h2>${t(lang, "Prefix cache makes the second turn cheaper.", "Prefix Cacheが2ターン目を軽くします。")}</h2><p>${t(lang, "Real Mistral-7B Q4_K_M reused 89.2% of the CPU prompt and cut TTFT from 12,219.5 ms to 1,353.4 ms. Full GPU reused 89.7% and cut TTFT from 1,516.4 ms to 166.4 ms; hybrid 8/32 reused 90.2% and cut TTFT from 11,536.6 ms to 1,131.6 ms. A tiny-model 1,248-token CLI test reused 79% on CPU.", "実Mistral-7B Q4_K_MはCPUでPromptの89.2%を再利用し、TTFTを12,219.5 msから1,353.4 msへ短縮しました。Full GPUは89.7%を再利用して1,516.4 msから166.4 msへ、Hybrid 8/32は90.2%を再利用して11,536.6 msから1,131.6 msへ短縮しました。tiny modelの1,248-token CLI試験ではCPUで79%を再利用しました。")}</p><a class="btn" href="${urlFor(lang, "performance")}">${t(lang, "Read the measurements", "測定結果を読む")} →</a></div>
    <div class="notice reveal">${t(lang, "<strong>Real Mistral measurement added.</strong> Mistral-7B-Instruct Q4_K_M was measured on CPU, Full Vulkan, and Hybrid Vulkan. Real prompt-based tool calling passed 17/17 cases after schema and policy fixes. Hybrid 8/32 with a 1,218-token prompt took 436.5 s to prefill. Competitor software was not installed, so no direct comparison is claimed.", "<strong>Mistral実測を追加しました。</strong>Mistral-7B-Instruct Q4_K_MをCPU、Full Vulkan、Hybrid Vulkanで測定しました。実PromptベースTool CallingはSchemaとポリシー修正後に17/17成功しました。Hybrid 8/32の1,218-token PromptはPrefillに436.5秒かかりました。競合ソフトウェアは未導入のため直接比較は主張しません。")}</div>
  </div>
</section>
<section class="section">
  <div class="container" style="text-align:center;max-width:760px">
    <div class="reveal"><span class="eyebrow">${t(lang, "NEXT", "次のステップ")}</span><h2>${t(lang, "Build locally. Verify openly.", "ローカルで作り、オープンに検証する。")}</h2><p>${t(lang, "Explore the runtime design, API surface, and the exact measurements behind the claims.", "ランタイム設計、API、そして主張の根拠となる実測値を確認してください。")}</p><div class="hero-actions" style="justify-content:center"><a class="btn primary" href="${urlFor(lang, "docs")}">${t(lang, "Documentation", "ドキュメント")}</a><a class="btn" href="${urlFor(lang, "developers")}">${t(lang, "For developers", "開発者向け")}</a></div></div>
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
    plannedEn: ["KV cache quantization", "Speculative decoding", "Gemma2/Phi-3 inference"],
    plannedJa: ["KV Cache量子化", "投機的デコード", "Gemma2/Phi-3推論"],
  },
  cli: {
    key: "cli", path: "products/cli", nav: "products",
    en: "NEXUS CLI", ja: "NEXUS CLI",
    taglineEn: "An interactive terminal CLI with exact state and fast completion.",
    taglineJa: "正確な状態表示と高速補完を備えた対話型ターミナルCLI。",
    availableEn: ["OpenCode-style layout: raised 42-column sidebar, header context, block prompts, left-ruled composer", "Four regions: menu, session tabs, conversation, composer, status", "Slash commands, descriptions, and argument completion", "Ctrl+P fuzzy palette; Ctrl+X chords (B/M/L/A/T); Ctrl+N new tab", "Plan/Build agent modes, /undo /redo, /attach, /write", "Queued messages during generation; /cancel drops the queue", "Model/session/backend/settings completion", "/lang and /catalog", "Context compression and prefix-cache stats", "Mouse-wheel scroll and IME Enter guard"],
    availableJa: ["OpenCode風レイアウト（42列raisedサイドバー、Context表示、ブロック型発言、左罫線入力欄）", "メニュー・タブ・会話・入力・ステータスの4領域", "スラッシュコマンド、説明、引数補完", "Ctrl+Pファジーパレット、Ctrl+Xコード（B/M/L/A/T）、Ctrl+N新規タブ", "Plan/Buildエージェント、/undo /redo、/attach、/write", "生成中のメッセージをキューで順次実行、/cancelで破棄", "モデル/セッション/Backend/設定の補完", "/lang と /catalog", "Context圧縮とPrefix Cache統計", "マウスホイールとIME Enterガード"],
    plannedEn: ["Full localized CLI strings", "Application-level text selection"],
    plannedJa: ["CLI文字列の完全多言語化", "アプリ内テキスト選択"],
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
    <p class="small">${t(lang, "Development build. Automated tests pass for implemented features; manual terminal/DPI/IME acceptance remains.", "開発ビルドです。実装済み機能は自動テスト済みですが、ターミナル/DPI/IMEの手動受入は残っています。")}</p>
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
      "<p>NEXUS is a local AI platform with an independent C++ inference runtime. The interactive CLI and local API Server share models, conversations, context policy, and settings.</p><p>NEXUS 1.0.0 is available for Windows x64. Build from source with CMake for development or Linux use.</p>",
      "<p>NEXUSは独自C++推論ランタイムを中心としたローカルAIプラットフォームです。CLI、API Serverはモデル、会話、Contextポリシー、設定を共有します。</p><p>NEXUS 1.0.0はWindows x64向けに公開されています。開発やLinuxではCMakeでソースからビルドできます。</p>")],
    ["quickstart", t(lang, "Quick Start", "クイックスタート"), t(lang,
      "<p>Build, start a local server with a model you already have, then connect a client. No model is downloaded.</p><pre><code>cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DNEXUS_BUILD_SERVER=ON\ncmake --build build -j\nbuild/server/nexus-server --model model.gguf --api-key change-me --context 512 --backend cpu</code></pre><p>Python: <code>NexusClient(\"http://127.0.0.1:8080\", api_key=\"change-me\").chat(...)</code>. TypeScript: <code>new NexusClient({baseUrl, apiKey}).chat(...)</code>. Streaming uses <code>chat_stream</code>/<code>chatStream</code>. Runnable Python/TypeScript basic and streaming examples are in the repository <code>examples/</code> directory and are verified by <code>examples/verify_examples.py</code>.</p>",
      "<p>既存のモデルでローカルServerを起動し、Clientから接続します。モデルのダウンロードは行いません。</p><pre><code>cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DNEXUS_BUILD_SERVER=ON\ncmake --build build -j\nbuild/server/nexus-server --model model.gguf --api-key change-me --context 512 --backend cpu</code></pre><p>Pythonは<code>NexusClient(\"http://127.0.0.1:8080\", api_key=\"change-me\").chat(...)</code>、TypeScriptは<code>new NexusClient({baseUrl, apiKey}).chat(...)</code>です。Streamingは<code>chat_stream</code>/<code>chatStream</code>を使用します。実行可能なPython/TypeScriptのbasic・streamingサンプルはリポジトリの<code>examples/</code>にあり、<code>examples/verify_examples.py</code>で検証できます。</p>")],
    ["errors", t(lang, "Errors and limits", "エラーと制限"), t(lang,
      "<p>Errors are JSON <code>{error:{message,type}}</code>. Branch on the status: 400 invalid request, 401 authentication, 404 not found, 409 lifecycle/session conflict, 413 limits, 422 context/tool/structured output, 429 rate limit, 501 not implemented, 503 model not loaded/session lock/generation busy, 507 session limit. Do not retry 400/422 unchanged. Generation admission defaults to one active generation and one waiter; excess requests get <code>503 server_busy</code> with <code>Retry-After</code>. Health, models, node, and session metadata remain outside the generation slot.</p>",
      "<p>エラーはJSON <code>{error:{message,type}}</code>です。Statusで分岐します: 400不正リクエスト、401認証、404未検出、409ライフサイクル/セッション競合、413上限、422 Context/Tool/Structured Output、429 Rate Limit、501未実装、503モデル未ロード/セッションロック/生成混雑、507セッション上限。400/422を同一内容で再試行しないでください。生成Admissionは既定で同時1件＋待機1件で、超過時は<code>503 server_busy</code>と<code>Retry-After</code>を返します。Health、Models、Node、Session metadataは生成スロットの外です。</p>")],
    ["installation", t(lang, "Installation", "インストール"), t(lang,
      "<p>Requirements: Windows with a C++20 toolchain (MinGW-w64 or MSVC), CMake 3.24+, and a GGUF model you are licensed to use. Linux CPU builds are supported by the source tree.</p><pre><code>cmake -S . -B build -DCMAKE_BUILD_TYPE=Release\ncmake --build build -j\nnexus --version\nnexus --model model.gguf</code></pre><p>No model is downloaded automatically. The installer adds the per-user install directory to PATH and removes only its own entry on uninstall.</p>",
      "<p>要件: C++20ツールチェーン（MinGW-w64またはMSVC）を備えたWindows、CMake 3.24以上、利用ライセンスを持つGGUFモデル。Linux CPUビルドもソースツリーでサポートします。</p><pre><code>cmake -S . -B build -DCMAKE_BUILD_TYPE=Release\ncmake --build build -j\nnexus --version\nnexus --model model.gguf</code></pre><p>モデルの自動ダウンロードは行いません。インストーラーはユーザーPATHに追加し、アンインストール時は自身の項目だけを削除します。</p>")],
    ["cli", t(lang, "NEXUS CLI", "NEXUS CLI"), t(lang,
      "<p>Run <code>nexus</code> in an interactive terminal or <code>nexus</code>. Supported commands include <code>/help</code>, <code>/model</code>, <code>/session</code>, <code>/lang</code>, <code>/catalog</code>, <code>/stats</code>, <code>/hardware</code>, and <code>/settings</code>. Tab/Shift+Tab navigate candidates; Ctrl+O opens the model picker; Ctrl+R recent sessions; Ctrl+P opens the command palette; Esc closes panels. Use <code>--no-prefix-cache</code> for a controlled comparison.</p>",
      "<p>対話端末で<code>nexus</code>または<code>nexus</code>を実行します。<code>/help</code>、<code>/model</code>、<code>/session</code>、<code>/lang</code>、<code>/catalog</code>、<code>/stats</code>、<code>/hardware</code>、<code>/settings</code>に対応します。Tab/Shift+Tabで候補移動、Ctrl+Pでコマンドパレット、Escで閉じます。比較用に<code>--no-prefix-cache</code>があります。</p>")],
    ["runtime", t(lang, "Runtime", "Runtime"), t(lang,
      "<p>The Runtime exposes <code>Engine</code>, <code>Tokenizer</code>, GGUF inspection, chat templates, benchmark, and system metrics. It supports llama-family and Qwen2 GGUF inference with CPU quantization and full-GPU/hybrid Vulkan. CPU, full-GPU, and hybrid placements reuse identical prompt prefixes through the real KV rewind path. Gemma2/Phi-3 inference is not implemented.</p>",
      "<p>Runtimeは<code>Engine</code>、<code>Tokenizer</code>、GGUF検査、Chat Template、Benchmark、システムメトリクスを提供します。llama系とQwen2のGGUF推論にCPU量子化とFull GPU/Hybrid Vulkanで対応します。CPU、Full GPU、Hybridの各配置で実KV rewindによる同一Prompt Prefix再利用を行います。Gemma2/Phi-3のTransformer推論は未実装です。</p>")],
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
      "<p>Models are local GGUF files. The verified catalog contains eight references (Mistral, Llama 3.2, Qwen2.5, Qwen2.5-Coder, Gemma 2, Phi-3.5, DeepSeek-R1-Distill-Qwen). Catalog entries state license and runtime status. Metadata-only architectures are not shown as runnable. No automatic download.</p>",
      "<p>モデルはローカルGGUFファイルです。検証済みカタログには8件（Mistral、Llama 3.2、Qwen2.5、Qwen2.5-Coder、Gemma 2、Phi-3.5、DeepSeek-R1-Distill-Qwen）を収録しています。ライセンスとRuntime対応状況を明記し、メタデータのみのアーキテクチャを推論可能として表示しません。自動ダウンロードは行いません。</p>")],
    ["hardware", t(lang, "Hardware", "ハードウェア"), t(lang, "<p>The CLI displays measured CPU, RAM, DXGI/Vulkan VRAM, and process memory. <code>/hardware</code> also prints an advisory plan for threads/backend/context/GPU layers. Manual settings are preserved and the plan is not applied automatically.</p>", "<p>CLIはCPU、RAM、DXGI/Vulkan VRAM、プロセスメモリの実測値を表示します。<code>/hardware</code>はThreads/Backend/Context/GPU layersのadvisoryプランも表示します。手動設定は保持され、自動適用はしません。</p>")],
    ["troubleshooting", t(lang, "Troubleshooting", "トラブルシューティング"), t(lang,
      "<p>If a model fails to load, check the exact readiness reason in Models and <code>docs/LIMITATIONS.md</code>. If Vulkan is unavailable, use <code>--backend cpu</code>. If a message exceeds the context, shorten it or raise <code>--context</code>; the CLI refuses before generation rather than truncating silently. Logs: <code>%TEMP%\\nexus-cli.log</code>.</p>",
      "<p>モデルがロードできない場合はModelsのreadiness理由と<code>docs/LIMITATIONS.md</code>を確認してください。Vulkanが使えない場合は<code>--backend cpu</code>を使用します。メッセージがContextを超える場合は短くするか<code>--context</code>を増やします。CLIは無言で切り捨てず、生成前に拒否します。ログ: <code>%TEMP%\\nexus-cli.log</code>。</p>")],
    ["faq", t(lang, "FAQ", "FAQ"), t(lang,
      "<h3>Is this a wrapper around Ollama or llama.cpp?</h3><p>No. NEXUS Runtime is an independent C++ implementation. Competitor products are used only for comparison when available.</p><h3>Is it faster than Ollama or LM Studio?</h3><p>No claim is made. They were not installed for the current measurements. Real Mistral-7B and tiny-model measurements are published separately; equal-condition competitor results do not exist.</p><h3>Does it download models?</h3><p>No. You provide local GGUF files.</p><h3>Is there a public release?</h3><p>Not yet. This is a development build.</p>",
      "<h3>Ollamaやllama.cppのラッパーですか？</h3><p>いいえ。NEXUS Runtimeは独自C++実装です。競合製品は比較可能な場合の参照用途に限ります。</p><h3>OllamaやLM Studioより高速ですか？</h3><p>主張しません。今回の測定では未導入です。実Mistral-7Bとtiny modelの測定は別々に公開していますが、同一条件の競合結果はありません。</p><h3>モデルを自動ダウンロードしますか？</h3><p>いいえ。ローカルGGUFを利用者が用意します。</p><h3>公開版はありますか？</h3><p>まだありません。開発ビルドです。</p>")],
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
    <p class="lead">${t(lang, "Development-build documentation. Only implemented behavior is described as available.", "開発ビルドのドキュメントです。実装済みの動作のみ利用可能として記載します。")}</p>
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
    ["Qwen2 inference", "available"], ["Gemma2 / Phi-3 inference", "planned"], ["KV cache quantization", "planned"],
    ["Speculative decoding", "planned"], ["Native tool tokens", "planned"],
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

function changelogPage(lang) {
  return `
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "CHANGELOG", "変更履歴")}</span><h1>${t(lang, "Release history.", "リリース履歴。")}</h1><p class="lead">${t(lang, "NEXUS 1.0.0 release history and current development changes.", "NEXUS 1.0.0のリリース履歴と現在の開発変更です。")}</p></div></section>
<section class="section" style="padding-top:10px"><div class="container docs-content" style="max-width:820px">
  <h2>${t(lang, "NEXUS 1.0.0", "NEXUS 1.0.0")} · 2026-12-05</h2>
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
    <li>${t(lang, "KV quantization, speculative decoding, native tool tokens, tool-call streaming, session TTL, multi-agent orchestration, and Gemma2/Phi-3 inference are not implemented.", "KV量子化、投機的デコード、ネイティブToolトークン、Tool Callストリーミング、セッションTTL、マルチAgent連携、Gemma2/Phi-3推論は未実装。")}</li>
    <li>${t(lang, "Hybrid 8/32 long-context prefill is very slow: 1,218 tokens took 436.5 s. A large-to-large zero-downtime switch was not proven.", "Hybrid 8/32の長いContext Prefillは非常に低速: 1,218 tokensで436.5秒。大規模同士の無停止切替は未実証。")}</li>
    <li>${t(lang, "Real IME, Narrator, legacy Console, physical DPI, second-machine LAN/TLS, and OS ACL acceptance remain manual.", "実IME、Narrator、legacy Console、物理DPI、第2マシンLAN/TLS、OS ACLの受入は手動。")}</li>
  </ul>
</div></section>`;
}

function aboutPage(lang) {
  return `
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "ABOUT BLAYCE", "BLAYCEについて")}</span><h1>${t(lang, "BLAYCE builds NEXUS.", "BLAYCEはNEXUSを開発しています。")}</h1><p class="lead">${t(lang, "BLAYCE is an independent development brand for local-first AI software. NEXUS is its product: an original C++ runtime, an interactive terminal interface, and a local API server.", "BLAYCEは、ローカル優先のAIソフトウェアを手がける独立系開発ブランドです。NEXUSはその製品であり、独自C++ランタイム、対話型ターミナルUI、ローカルAPIサーバーを統合しています。")}</p></div></section>
<section class="section" style="padding-top:10px"><div class="container grid cols-2">
  <div class="panel reveal"><h3>${t(lang, "Principles", "開発方針")}</h3><ul class="checklist">
    <li>${t(lang, "Keep inference independent; do not wrap another runtime.", "推論は独自実装を維持し、他Runtimeをラップしない。")}</li>
    <li>${t(lang, "Measure before claiming. Separate estimates from measurements.", "主張の前に測定し、推定と実測を区別する。")}</li>
    <li>${t(lang, "Do not download models without explicit permission.", "明示的許可なくモデルをダウンロードしない。")}</li>
    <li>${t(lang, "Report unimplemented and unverified features honestly.", "未実装・未検証機能を正直に表示する。")}</li>
  </ul></div>
  <div class="panel reveal"><h3>${t(lang, "Project facts", "プロジェクト情報")}</h3>
    <p class="small"><strong>${t(lang, "Brand", "ブランド")}:</strong> BLAYCE</p>
    <p class="small"><strong>${t(lang, "Product", "製品")}:</strong> NEXUS</p>
    <p class="small"><strong>${t(lang, "Official site", "公式サイト")}:</strong> blayce.f5.si</p>
    <p class="small"><strong>${t(lang, "License", "ライセンス")}:</strong> MIT (see repository LICENSE)</p>
    <p class="small"><strong>${t(lang, "Primary platform", "主要プラットフォーム")}:</strong> Windows; Linux CPU source build</p>
    <p class="small"><strong>${t(lang, "Runtime", "Runtime")}:</strong> independent C++20, CPU + AMD Vulkan (full and hybrid)</p>
    <p class="small"><strong>${t(lang, "SDKs", "SDK")}:</strong> Python, TypeScript/JavaScript, C++ (Windows/Linux)</p>
    <p class="small"><strong>${t(lang, "Developer surface", "開発者向け機能")}:</strong> ${t(lang, "tool calling, persistent sessions, REST model lifecycle, MCP stdio", "Tool Calling、永続セッション、RESTモデルライフサイクル、MCP stdio")}</p>
    <p class="small"><strong>${t(lang, "Public release", "公開版")}:</strong> ${t(lang, "NEXUS 1.0.0 for Windows x64.", "Windows x64向けNEXUS 1.0.0。")}</p>
    <p class="small"><strong>${t(lang, "Repository / download URL", "リポジトリ/ダウンロードURL")}:</strong> ${t(lang, "https://github.com/heru0729/Blayce/releases", "https://github.com/heru0729/Blayce/releases")}</p>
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
        ["CLI, API", "CLI、API", "Interactive terminal CLI, scriptable CLI, and a local OpenAI-compatible API server.", "フルスクリーンCLI、スクリプト可能なCLI、ローカルOpenAI互換APIサーバー。"],
        ["Prefix cache", "Prefix Cache", "CPU, full-GPU, and hybrid prompt-prefix reuse with measured results.", "CPU/Full GPU/HybridでのPrompt Prefix再利用と実測値。"],
        ["Tool calling", "Tool Calling", "Prompt-based JSON tool calling with schema validation and explicit approval.", "Schema検証と明示承認を伴うPromptベースJSON Tool Calling。"],
        ["Sessions and SDKs", "セッションとSDK", "Persistent sessions plus Python, TypeScript/JavaScript, and C++ clients.", "永続セッションとPython/TypeScript/JavaScript/C++クライアント。"],
        ["MCP and agent CLI", "MCPとAgent CLI", "Dependency-free MCP server/client and a bounded multi-agent plan CLI.", "依存なしMCPサーバー/クライアントとBounded Multi-Agent Plan CLI。"],
      ],
    },
    {
      status: "experimental", en: "Experimental", ja: "実験的",
      items: [
        ["Qwen2 Vulkan", "Qwen2 Vulkan", "Validated on AMD RX 9060 XT. Other Vulkan devices are not validated.", "AMD RX 9060 XTで検証済み。他のVulkanデバイスは未検証。"],
        ["Hybrid GPU", "Hybrid GPU", "Partial layer placement; long-context prefill can be very slow.", "部分Layer配置。長いContextのPrefillは非常に遅くなる場合があります。"],
        ["Pooled embeddings", "Pooled Embeddings", "Experimental pooling over token embeddings, not a dedicated embedding model.", "Token Embeddingの実験的Pooling。専用Embeddingモデルではありません。"],
        ["Structured output", "Structured Output", "JSON is validated after generation; constrained decoding is not implemented.", "JSONは生成後に検証。制約付きDecodingは未実装。"],
      ],
    },
    {
      status: "notimplemented", en: "Not implemented / unverified", ja: "未実装 / 未検証",
      items: [
        ["Gemma2 and Phi-3", "Gemma2とPhi-3", "No local GGUF and no verified runtime graph in this build.", "このビルドにはローカルGGUFも検証済みRuntime Graphもありません。"],
        ["KV cache quantization", "KV Cache量子化", "KV remains F32; Q8/Q6/Q4 cache is not implemented.", "KVはF32のまま。Q8/Q6/Q4 Cacheは未実装。"],
        ["Speculative decoding", "投機的Decoding", "No draft model or proposal/verification loop.", "Draft Modelおよび提案/検証Loopはありません。"],
        ["Vision input", "Vision入力", "No image encoder/projector; the API rejects multimodal content arrays.", "Image Encoder/Projectorなし。APIはマルチモーダルContent配列を拒否。"],
        ["Multi-Agent CLI UI", "Multi-Agent CLI UI", "The CLI has Plan/Build modes that shape the prompt and enable /write; it does not execute code or run a multi-agent task UI.", "CLIにはPlan/Buildモードがありプロンプトを変更して/writeを有効化します。コード実行やMulti-AgentタスクUIはありません。"],
        ["NVIDIA/Intel/CUDA/HIP", "NVIDIA/Intel/CUDA/HIP", "Not built or validated. Multi-GPU is not implemented.", "未ビルド・未検証。マルチGPUも未実装。"],
        ["Markdown tables / math / syntax highlighting", "Markdown表 / 数式 / シンタックスハイライト", "Not complete in the CLI chat renderer.", "CLIのチャットレンダラーでは未完成。"],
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
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "DOWNLOAD", "ダウンロード")}</span><h1>${t(lang, "Download NEXUS for Windows", "Windows版NEXUSをダウンロード")}</h1><p class="lead">${t(lang, "The stable Windows x64 package is published on GitHub Releases. The page reads the latest stable release; no development build is offered here.", "安定版Windows x64パッケージはGitHub Releasesで公開します。本ページは最新の安定版Releaseを読み取り、開発ビルドは掲載しません。")}</p></div></section>
<section class="section" style="padding-top:10px"><div class="container">
  <div id="release-missing" class="notice reveal" hidden><strong>${t(lang, "No approved unified-CLI package is available yet.", "承認済みの統合CLIパッケージはまだありません。")}</strong><br>${t(lang, "Installation stops safely until the latest stable Release contains a verified unified-CLI ZIP and checksums.txt. The legacy TUI package is blocked.", "最新の安定版Releaseに検証済みの統合CLI ZIPとchecksums.txtが含まれるまで、インストールは安全に停止します。旧TUIパッケージはブロックされます。")}</div>
  <div id="release-available" hidden>
    <div class="panel reveal">
      <h3>${t(lang, "Verified stable release", "検証済み安定版")}</h3>
      <p>${t(lang, "Version", "バージョン")}: <strong id="release-version">-</strong> · ${t(lang, "Windows 11 x64", "Windows 11 x64")}</p>
      <p class="small muted">${t(lang, "CPU and compatible Vulkan devices. Models are not bundled.", "CPUおよび互換Vulkanデバイス。モデルは同梱しません。")}</p>
      <div class="hero-actions" style="margin-top:10px">
        <a id="release-zip" class="btn primary" href="https://github.com/heru0729/Blayce/releases">${t(lang, "Download NEXUS-windows-x64.zip", "NEXUS-windows-x64.zipをダウンロード")}</a>
        <a id="release-checksums" class="btn" href="https://github.com/heru0729/Blayce/releases">checksums.txt</a>
      </div>
      <p class="small" style="margin-top:14px">SHA-256: <code id="release-sha">-</code></p>
      <p>${t(lang, "PowerShell install", "PowerShellインストール")}:</p>
      <pre><code>irm https://blayce.f5.si/install.ps1 | iex</code></pre>
      <p><a id="release-notes" href="https://github.com/heru0729/Blayce/releases">${t(lang, "Release notes", "リリースノート")}</a></p>
    </div>
  </div>
  <div class="grid cols-2" style="margin-top:18px">
    <div class="panel reveal"><h3>${t(lang, "Requirements", "動作環境")}</h3><ul class="checklist">
      <li>${t(lang, "Windows 11 x64", "Windows 11 x64")}</li>
      <li>${t(lang, "PowerShell 5.1 or PowerShell 7", "PowerShell 5.1 または PowerShell 7")}</li>
      <li>${t(lang, "No administrator rights required", "管理者権限不要")}</li>
      <li>${t(lang, "8 GiB RAM minimum; 16 GiB recommended", "RAM 8 GiB以上（16 GiB推奨）")}</li>
      <li>${t(lang, "Vulkan optional; CPU-only is supported", "Vulkanは任意。CPUのみでも動作")}</li>
    </ul></div>
    <div class="panel reveal"><h3>${t(lang, "Models and data", "モデルとデータ")}</h3><p>${t(lang, "NEXUS does not bundle or automatically download model weights. Import a GGUF from a trusted source.", "NEXUSはモデルを同梱せず、自動ダウンロードもしません。信頼できる配布元のGGUFをインポートしてください。")}</p><p class="small">${t(lang, "User data lives under %LOCALAPPDATA%\\NEXUS and is preserved by install, update, and normal uninstall.", "ユーザーデータは %LOCALAPPDATA%\\NEXUS に保存され、インストール・更新・通常のアンインストールでは保持されます。")}</p><div class="hero-actions"><a class="btn" href="${urlFor(lang, "docs")}">${t(lang, "Documentation", "ドキュメント")}</a><a class="btn" href="${urlFor(lang, "developers")}">${t(lang, "Developers", "開発者向け")}</a></div></div>
  </div>
  <div class="notice reveal" style="margin-top:18px"><strong>${t(lang, "Integrity", "整合性")}</strong><br>${t(lang, "Always compare the ZIP SHA-256 with checksums.txt. The package is checksummed but is not Authenticode-signed.", "必ずZIPのSHA-256をchecksums.txtと照合してください。パッケージはチェックサム検証されますが、Authenticode署名はありません。")}</div>
</div></section>
<script>
(function () {
  var api = "https://api.github.com/repos/heru0729/Blayce/releases/latest";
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
      var zip = null, sums = null, notes = null;
      for (var i = 0; i < assets.length; i++) {
        if (assets[i].name === "NEXUS-windows-x64.zip") { zip = assets[i]; }
        if (assets[i].name === "checksums.txt") { sums = assets[i]; }
        if (assets[i].name === "RELEASE_NOTES.md") { notes = assets[i]; }
      }
      if (!zip || !sums) { throw new Error("assets missing"); }
      return fetch(sums.browser_download_url).then(function (r) {
        if (!r.ok) { throw new Error("checksum lookup failed"); }
        return r.text();
      }).then(function (text) {
        if (!/^# NEXUS distribution: unified-cli$/m.test(text) ||
            !/^# package-format: 2$/m.test(text)) {
          throw new Error("unapproved package");
        }
        var match = text.match(/^([0-9a-fA-F]{64})\\s+NEXUS-windows-x64\\.zip$/m);
        if (!match) { throw new Error("checksum missing"); }
        document.getElementById("release-version").textContent = release.tag_name;
        document.getElementById("release-zip").href = zip.browser_download_url;
        document.getElementById("release-checksums").href = sums.browser_download_url;
        document.getElementById("release-sha").textContent = match[1].toLowerCase();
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
<section class="product-hero"><div class="container"><span class="eyebrow">${t(lang, "PRIVACY", "プライバシー")}</span><h1>${t(lang, "Privacy Policy", "プライバシーポリシー")}</h1><p class="lead">${t(lang, "This policy covers the BLAYCE website at blayce.f5.si. It does not describe data handling inside the NEXUS application.", "このポリシーは blayce.f5.si のBLAYCEウェブサイトに適用されます。NEXUSアプリケーション内部のデータ処理を説明するものではありません。")}</p><p class="small muted">${t(lang, "Last updated: 2026-12-08", "最終更新: 2026-12-08")}</p></div></section>
<section class="section" style="padding-top:10px"><div class="container grid cols-2">
  <div class="panel reveal"><h3>${t(lang, "What this site collects", "本サイトが収集する情報")}</h3><ul class="checklist">
    <li>${t(lang, "No account, login, analytics, advertising, or telemetry is provided by BLAYCE on this site.", "本サイトにはBLAYCEによるアカウント、ログイン、分析、広告、テレメトリはありません。")}</li>
    <li>${t(lang, "A language preference may be stored in your browser's localStorage (nexus.lang).", "言語設定をブラウザのlocalStorage (nexus.lang) に保存する場合があります。")}</li>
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
    <li>${t(lang, "NEXUS 1.0.0 is the current Windows x64 release.", "NEXUS 1.0.0が現在のWindows x64リリースです。")}</li>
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
  return `
<section class="product-hero" style="min-height:60vh;display:grid;place-items:center;text-align:center"><div class="container">
  <span class="eyebrow">404</span><h1>${t(lang, "This page does not exist.", "このページは存在しません。")}</h1>
  <p class="lead" style="margin-inline:auto">${t(lang, "The link may be outdated, or the page is not part of this site.", "リンクが古いか、このサイトに存在しないページです。")}</p>
  <a class="btn primary" href="${urlFor(lang, "")}">${t(lang, "Back to home", "ホームへ戻る")}</a>
</div></section>`;
}

function itemsIndexPage(lang, section) {
  const isLab = section === "lab";
  const list = items.filter((i) => i.section === section);
  const cards = list.map((item) => `
        <a class="card" href="${item.slug}/" style="display:block;text-decoration:none">
          <h3>${esc(item.title[lang].replace(/ — BLAYCE.*$/, ""))}</h3>
          <p>${esc(item.card[lang])}</p>
        </a>`).join("");
  return `
<section class="section">
  <div class="container">
    <div class="section-head">
      <span class="eyebrow">${isLab ? "BLAYCE LAB" : "BLAYCE GAMES"}</span>
      <h1>${t(lang, isLab ? "Physics Lab" : "Mini Games", isLab ? "物理実験室" : "ミニゲーム")}</h1>
      <p class="lead">${t(lang,
        isLab
          ? "Interactive physics experiments that run entirely in your browser. Drag, slide, and see how the world works."
          : "Free mini games that run entirely in your browser. No install, no sign-up — just play.",
        isLab
          ? "ブラウザだけで動く、触れる物理実験。ドラッグしたりスライダーを動かしたりして、世界の仕組みを確かめよう。"
          : "ブラウザだけで遊べる無料ミニゲーム。インストールも登録も不要、そのままプレイ。")}</p>
    </div>
    <div class="grid cols-3">${cards}
    </div>
  </div>
</section>`;
}

function bodyFor(page, lang) {
  switch (page.key) {
    case "home": return homePage(lang);
    case "products": return productsPage(lang);
    case "runtime": return productPage(lang, products.runtime);
    case "cli": return productPage(lang, products.cli);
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
    case "lab": return itemsIndexPage(lang, "lab");
    case "games": return itemsIndexPage(lang, "games");
    default: {
      const item = items.find((i) => i.slug === page.key);
      return item ? item.body(lang) : "";
    }
  }
}

function descriptionFor(page, lang) {
  const map = {
    home: t(lang, "BLAYCE is the independent brand behind NEXUS, a local AI platform built around an independent inference runtime with CPU and AMD Vulkan backends.", "BLAYCEは、独自推論ランタイム、CPU、AMD Vulkanを中心としたローカルAIプラットフォームNEXUSを手がける独立系ブランドです。"),
    products: t(lang, "NEXUS Runtime, interactive CLI, and local API Server.", "NEXUS Runtime、対話型CLI、ローカルAPI Server。"),
    runtime: t(lang, "Independent C++ inference runtime with CPU and AMD Vulkan backends.", "CPUとAMD Vulkanを備えた独自C++推論ランタイム。"),
    cli: t(lang, "NEXUS interactive terminal CLI with completion, palette, context, and catalog.", "補完、パレット、Context、カタログを備えたNEXUSフルスクリーンCLI。"),
    api: t(lang, "Local API with streaming, tool calling, sessions, model lifecycle, and experimental embeddings.", "ストリーミング、Tool Calling、セッション、モデルライフサイクル、実験的Embeddingsを備えたローカルAPI。"),
    features: t(lang, "NEXUS feature status: available, experimental, and not implemented features, stated explicitly.", "NEXUSの機能状況: 利用可能、実験的、未実装を明示的に表示します。"),
    download: t(lang, "NEXUS 1.0.0 download page for the Windows x64 package, SHA-256 checksums, and release notes.", "Windows x64パッケージ、SHA-256チェックサム、リリースノートを掲載したNEXUS 1.0.0ダウンロードページ。"),
    performance: t(lang, "Measured NEXUS prefix-cache performance on CPU, full-GPU, and hybrid Vulkan tiny models, with explicit limits.", "CPU/Full GPU/Hybrid Vulkan tiny modelでのPrefix Cache実測値と明示された制限。"),
    developers: t(lang, "NEXUS API, Python/TypeScript/C++ SDKs, tool calling, sessions, and MCP.", "NEXUS API、Python/TypeScript/C++ SDK、Tool Calling、セッション、MCP。"),
    explorer: t(lang, "Interactive local NEXUS API Explorer driven by the OpenAPI 3.1 specification.", "OpenAPI 3.1仕様に基づくローカルNEXUS API Explorer。"),
    docs: t(lang, "NEXUS documentation: installation, CLI, Runtime, API, models, and hardware.", "NEXUSドキュメント: インストール、CLI、Runtime、API、モデル、ハードウェア。"),
    roadmap: t(lang, "NEXUS implementation roadmap with available, experimental, and planned features.", "利用可能・実験的・予定の機能を示すNEXUSロードマップ。"),
    changelog: t(lang, "NEXUS release changelog.", "NEXUSの変更履歴。"),
    about: t(lang, "About BLAYCE and NEXUS: independent local AI, MIT license, project principles.", "BLAYCEとNEXUSについて: 独立系ローカルAI、MITライセンス、開発方針。"),
    privacy: t(lang, "BLAYCE website privacy policy for blayce.f5.si.", "blayce.f5.si のBLAYCEウェブサイトプライバシーポリシー。"),
    terms: t(lang, "BLAYCE website terms of service for NEXUS.", "NEXUSに関するBLAYCEウェブサイト利用規約。"),
    contact: t(lang, "Contact BLAYCE / NEXUS using the existing Google Form: general questions, support, bugs, feature requests, development, partnership, and other topics.", "既存のGoogleフォームでBLAYCE / NEXUSへお問い合わせ: 一般的な質問、サポート、不具合、機能要望、開発、パートナーシップ、その他。"),
    lab: t(lang, "Interactive physics experiments you can touch in your browser: double pendulum, waves, gravity, circuits and more.", "ブラウザで触れる物理実験: 二重振り子、波の干渉、重力、電気回路など。"),
    games: t(lang, "Free mini games you can play instantly in your browser: snake, breakout, 2048 puzzle, minesweeper and more.", "ブラウザですぐ遊べる無料ミニゲーム: スネーク、ブロック崩し、2048風パズル、マインスイーパーなど。"),
  };
  if (map[page.key]) return map[page.key];
  const item = items.find((i) => i.slug === page.key);
  if (item) return item.desc[lang];
  return map.home;
}

function build() {
  fs.rmSync(dist, { recursive: true, force: true });
  fs.mkdirSync(dist, { recursive: true });
  fs.cpSync(path.join(root, "assets"), path.join(dist, "assets"), {
    recursive: true,
  });
  fs.copyFileSync(path.join(root, "..", "assets", "nexus.ico"),
                  path.join(dist, "assets", "nexus.ico"));
  fs.copyFileSync(path.join(root, "openapi.json"),
                  path.join(dist, "openapi.json"));
  fs.copyFileSync(path.join(root, "..", "scripts", "install.ps1"),
                  path.join(dist, "install.ps1"));
  fs.copyFileSync(path.join(root, "ads.txt"),
                  path.join(dist, "ads.txt"));

  for (const lang of ["en", "ja"]) {
    for (const page of pages) {
      const html = layout(lang, page, descriptionFor(page, lang),
                          bodyFor(page, lang));
      const target = fileFor(lang, page.path);
      fs.mkdirSync(path.dirname(target), { recursive: true });
      fs.writeFileSync(target, html);
    }
    const nfPath = lang === "ja" ? path.join(dist, "ja", "404.html")
                                 : path.join(dist, "404.html");
    const notFound = layout(lang,
      { key: "404", path: "404", nav: "", en: "404 — BLAYCE / NEXUS",
        ja: "404 — BLAYCE / NEXUS" },
      t(lang, "Page not found", "ページが見つかりません"),
      notFoundPage(lang),
      { noindex: true, linkPath: "", outputFile: nfPath });
    fs.mkdirSync(path.dirname(nfPath), { recursive: true });
    fs.writeFileSync(nfPath, notFound);
  }

  const urls = [];
  for (const lang of ["en", "ja"]) {
    for (const page of pages) {
      urls.push(`${BASE}${urlFor(lang, page.path)}`);
    }
  }
  const sitemap = `<?xml version="1.0" encoding="UTF-8"?>
<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9"
        xmlns:xhtml="http://www.w3.org/1999/xhtml">
${urls.map((url) => `  <url><loc>${url}</loc><lastmod>2026-12-11</lastmod></url>`).join("\n")}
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
