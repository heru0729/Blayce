/* 端末あてゲーム — Blayceゲーム研究所 第2弾
   ブラウザが公開している情報（画面サイズ・UA・設定・描画や音声の
   個性など、権限ダイアログなしで読める信号の限界まで）から
   端末や環境を推測するゲーム。位置情報などの権限は使わない。
   詳しい推測・ハッシュは表示のみで保存・送信しない。回線情報と
   匿名統計だけ Cloudflare Worker を経由する（統計の保存は機種名と
   当否の集計のみ）。 */
(function () {
  "use strict";
  var root = document.getElementById("dg-root");
  if (!root) return;
  var WORKER = "https://blayce-device-guess.chantesub0729.workers.dev";
  var PAGE_URL = "https://blayce.f5.si/ja/game-lab/device-guess/";

  var ua = navigator.userAgent || "";
  var W = Math.min(screen.width, screen.height);
  var H = Math.max(screen.width, screen.height);
  var DPR = Math.round((window.devicePixelRatio || 1) * 100) / 100;
  var PHYS_W = Math.round(W * DPR);
  var PHYS_H = Math.round(H * DPR);

  function mq(q) { try { return !!(window.matchMedia && matchMedia(q).matches); } catch (e) { return false; } }

  /* ---------- 機種推測 ---------- */
  // iPhone: CSS寸法(短辺x長辺)@DPR -> [代表名, 候補一覧, 画面インチ]
  var IPHONES = {
    "320x568@2": ["iPhone SE（第1世代）あたり", "iPhone 5s / SE（第1世代）あたり", "4.0"],
    "375x667@2": ["iPhone SE（第2・3世代）あたり", "iPhone 6 / 7 / 8 / SE（第2・3世代）あたり", "4.7"],
    "414x736@3": ["iPhone 8 Plusあたり", "iPhone 6 Plus / 7 Plus / 8 Plusあたり", "5.5"],
    "375x812@3": ["iPhone 13 miniあたり", "iPhone X / XS / 11 Pro / 12 mini / 13 miniあたり", "5.4〜5.8"],
    "414x896@2": ["iPhone 11あたり", "iPhone XR / 11あたり", "6.1"],
    "414x896@3": ["iPhone 11 Pro Maxあたり", "iPhone XS Max / 11 Pro Maxあたり", "6.5"],
    "390x844@3": ["iPhone 14あたり", "iPhone 12 / 13 / 14 / 16eあたり", "6.1"],
    "428x926@3": ["iPhone 14 Plusあたり", "iPhone 12 Pro Max / 13 Pro Max / 14 Plusあたり", "6.7"],
    "393x852@3": ["iPhone 16あたり", "iPhone 14 Pro / 15 / 15 Pro / 16あたり", "6.1"],
    "430x932@3": ["iPhone 16 Plusあたり", "iPhone 14 Pro Max / 15 Plus / 15 Pro Max / 16 Plusあたり", "6.7"],
    "402x874@3": ["iPhone 17あたり", "iPhone 16 Pro / 17 / 17 Proあたり", "6.3"],
    "440x956@3": ["iPhone 17 Pro Maxあたり", "iPhone 16 Pro Max / 17 Pro Maxあたり", "6.9"],
    "420x912@3": ["iPhone Airあたり", "iPhone Airあたり", "6.5"]
  };
  // リフレッシュレートで同寸法世代を絞れるもの: [120Hz側, 60Hz側]
  var IPHONE_HZ_SPLIT = {
    "393x852@3": ["iPhone 14 Pro / 15 Proあたり", "iPhone 15 / 16あたり"],
    "430x932@3": ["iPhone 14 Pro Max / 15 Pro Maxあたり", "iPhone 15 Plus / 16 Plusあたり"]
  };
  var IPADS = {
    "768x1024": ["iPad（第6〜9世代）あたり", "9.7"], "810x1080": ["iPad（第7〜9世代）あたり", "10.2"],
    "820x1180": ["iPad Air / iPad（第10世代）あたり", "10.9"], "834x1112": ["iPad Air（第3世代）/ Pro 10.5あたり", "10.5"],
    "834x1194": ["iPad Pro 11インチあたり", "11"], "1024x1366": ["iPad Pro 12.9インチあたり", "12.9"],
    "744x1133": ["iPad mini（第6世代）あたり", "8.3"], "768x1004": ["iPad miniあたり", "7.9"]
  };
  var GALAXY = {
    "SM-S921": "Galaxy S24", "SM-S926": "Galaxy S24+", "SM-S928": "Galaxy S24 Ultra",
    "SM-S931": "Galaxy S25", "SM-S936": "Galaxy S25+", "SM-S938": "Galaxy S25 Ultra",
    "SM-S911": "Galaxy S23", "SM-S916": "Galaxy S23+", "SM-S918": "Galaxy S23 Ultra",
    "SM-S901": "Galaxy S22", "SM-S906": "Galaxy S22+", "SM-S908": "Galaxy S22 Ultra",
    "SM-F731": "Galaxy Z Flip5", "SM-F741": "Galaxy Z Flip6", "SM-F946": "Galaxy Z Fold5",
    "SM-F956": "Galaxy Z Fold6", "SM-A145": "Galaxy A14", "SM-A256": "Galaxy A25",
    "SM-A346": "Galaxy A34", "SM-A546": "Galaxy A54", "SC-51": "Galaxy（ドコモモデル）",
    "SCG": "Galaxy（auモデル）", "SM-G991": "Galaxy S21", "SM-G996": "Galaxy S21+", "SM-G998": "Galaxy S21 Ultra"
  };

  function androidModelFromUA() {
    var m;
    if ((m = ua.match(/Pixel [0-9]+[a-z]*(?: Pro(?: XL| Fold)?| Fold)?/i))) return m[0].replace(/pixel/i, "Pixel");
    if ((m = ua.match(/SM-[A-Z0-9]+/))) {
      var code = m[0].slice(0, 7);
      return GALAXY[code] || ("Galaxy（" + m[0] + "）");
    }
    if (/Xperia/i.test(ua)) {
      m = ua.match(/(?:SO-[0-9]+[A-Z]?|SOG[0-9]+|A[0-9]{4})/);
      return "Xperia" + (m ? "（" + m[0] + "）" : "");
    }
    if (/AQUOS|SH-[0-9]|SHG|SH-M/i.test(ua)) return "AQUOS";
    if (/arrows|FCG|F-[0-9]{2}[A-Z]/i.test(ua)) return "arrows";
    if (/Xiaomi|Redmi|POCO/i.test(ua)) return "Xiaomi / Redmi系";
    if (/OPPO|CPH[0-9]+/i.test(ua)) return "OPPO";
    if (/HUAWEI|HW-[0-9]/i.test(ua)) return "HUAWEI";
    if (/moto|motorola/i.test(ua)) return "moto（Motorola）";
    if (/Nothing|A065|A142/i.test(ua)) return "Nothing Phone";
    return null;
  }

  function guessDevice(env) {
    var key = W + "x" + H + "@" + DPR;
    var isIPhone = /iPhone/.test(ua) || (/Macintosh/.test(ua) && navigator.maxTouchPoints > 1 && W < 500);
    var isIPad = /iPad/.test(ua) || (/Macintosh/.test(ua) && navigator.maxTouchPoints > 1 && W >= 500);
    if (isIPhone) {
      var c = IPHONES[key];
      if (c) {
        var name = c[0], cand = c[1], hzNote = "";
        var split = IPHONE_HZ_SPLIT[key];
        if (split && env.hz) {
          if (env.hz >= 90) { cand = split[0]; name = split[0]; hzNote = "、画面の滑らかさ（約" + env.hz + "Hz）からPro系に絞りました"; }
          else if (env.hz <= 70) { cand = split[1]; name = split[1]; hzNote = "、画面の滑らかさ（約" + env.hz + "Hz）から無印系に絞りました"; }
        }
        return { name: name, guess: "あなたの端末は " + cand + " ですね",
          why: "画面が " + W + "×" + H + "（密度 " + DPR + "倍、物理解像度は約" + PHYS_W + "×" + PHYS_H + "、約" + c[2] + "インチ）で、この世代のiPhoneと一致しました" + hzNote };
      }
      return { name: "iPhone", guess: "あなたの端末は iPhone ですね",
        why: "画面 " + W + "×" + H + "（密度 " + DPR + "倍、物理解像度は約" + PHYS_W + "×" + PHYS_H + "）のiPhoneです。世代までは絞り切れませんでした" };
    }
    if (isIPad) {
      var ip = IPADS[W + "x" + H];
      var ipName = ip ? ip[0] : "iPad";
      return { name: ipName, guess: "あなたの端末は " + ipName + " ですね",
        why: "画面が " + W + "×" + H + "（密度 " + DPR + "倍" + (ip ? "、約" + ip[1] + "インチ" : "") + "）で、iPadの寸法と一致しました" };
    }
    if (/Android/.test(ua)) {
      var model = env.hintsModel || androidModelFromUA();
      if (model) return { name: model, guess: "あなたの端末は " + model + " ですね",
        why: "ブラウザが名乗る機種情報と、画面 " + W + "×" + H + "（密度 " + DPR + "倍、物理解像度は約" + PHYS_W + "×" + PHYS_H + "）から推測しました" };
      return { name: "Androidスマホ", guess: "あなたの端末は Androidスマホ ですね",
        why: "画面 " + W + "×" + H + "（密度 " + DPR + "倍、物理解像度は約" + PHYS_W + "×" + PHYS_H + "）のAndroid端末です。機種名は伏せられていました" };
    }
    if (/Windows/.test(ua)) return { name: "Windows PC", guess: "あなたは Windows PC から見ていますね",
      why: "画面 " + W + "×" + H + "（密度 " + DPR + "倍）のデスクトップ環境です。スマホのつもりで開いたら外れにしてください" };
    if (/Macintosh/.test(ua)) return { name: "Mac", guess: "あなたは Mac から見ていますね",
      why: "画面 " + W + "×" + H + "（密度 " + DPR + "倍）のデスクトップ環境です" };
    if (/CrOS/.test(ua)) return { name: "Chromebook", guess: "あなたは Chromebook から見ていますね", why: "ChromeOSのブラウザからアクセスしています" };
    if (/Linux/.test(ua)) return { name: "Linux PC", guess: "あなたは Linux PC から見ていますね", why: "画面 " + W + "×" + H + " のデスクトップ環境です" };
    return { name: "不明な端末", guess: "端末の種類までは分かりませんでした", why: "ブラウザの自己紹介が控えめでした" };
  }

  /* Safari 26以降、UAのOSバージョンは凍結される（iOS 26でも
     「iPhone OS 18_7」、macOSは昔から「10_15_7」固定）。実バージョンは
     Safariの Version/ トークン側に出るので、そちらを優先する。
     Version/ が無いブラウザ（アプリ内ブラウザ等）は、Safari 26で
     追加された機能（WebGPU・アンカーポジショニング等）の有無で補う。 */
  function webkit26Features() {
    try {
      var css = window.CSS && CSS.supports;
      return !!(navigator.gpu && css &&
        (CSS.supports("anchor-name: --dg") || CSS.supports("animation-timeline: scroll()")));
    } catch (e) { return false; }
  }

  function guessOSBrowser(env) {
    var os = null, m, osNote = "";
    var pv = env.hintsPlatformVersion || "";
    var safariVer = null;
    if (!/CriOS|FxiOS|EdgiOS|OPiOS/.test(ua) && (m = ua.match(/Version\/([0-9]+(?:\.[0-9]+)?).*Safari\//))) safariVer = m[1];
    if ((m = ua.match(/(iPhone OS|CPU OS) ([0-9_]+)/))) {
      var iosName = m[1] === "CPU OS" ? "iPadOS" : "iOS";
      var uaVer = m[2].replace(/_/g, ".");
      if (safariVer && parseInt(safariVer, 10) > parseInt(uaVer, 10)) {
        // Safariのメジャー版＝OSのメジャー版（26以降も同調する前提）
        os = iosName + " " + safariVer;
        osNote = "。UAのOS版は「" + uaVer + "」で凍結されているので、Safari " + safariVer + " の版数から読み取りました";
      } else if (!safariVer && parseInt(uaVer, 10) <= 18 && webkit26Features()) {
        os = iosName + " 26以降";
        osNote = "。UAの申告は「" + uaVer + "」ですが、Safari 26世代の新機能（WebGPU等）が使えるので26以降と推測しました";
      } else os = iosName + " " + uaVer;
    }
    else if (/Android/.test(ua)) {
      os = "Android " + (pv ? pv.split(".")[0] : ((m = ua.match(/Android ([0-9.]+)/)) ? m[1] : ""));
      if (!pv && /Chrome\//.test(ua) && /Android 10[;)]/.test(ua)) {
        os = "Android 10以降";
        osNote = "。ChromeはUAのAndroid版を10で凍結するので、正確な版までは分かりません";
      }
    }
    else if (/Windows NT 10/.test(ua)) os = pv ? (parseInt(pv, 10) >= 13 ? "Windows 11" : "Windows 10") : "Windows 10 / 11";
    else if (/Macintosh/.test(ua)) {
      if (pv) os = "macOS " + pv.split(".").slice(0, 2).join(".");
      else {
        // SafariのUAは macOS 10_15_7 固定。Safari 26は旧macOSにも入るので
        // OS版は断定せず、Safariの世代だけ添える
        os = "macOS";
        osNote = "。SafariはUAのmacOS版を10.15.7で凍結するので、正確な版までは分かりません" +
          (safariVer ? "（Safari " + safariVer + " 世代です）" : "");
      }
    }
    else if (/CrOS/.test(ua)) os = "ChromeOS" + (pv ? " " + pv : "");
    else if (/Linux/.test(ua)) os = "Linux";
    if (os) os = os.replace(/\s+$/, "");

    var br = null, ver = null;
    var brands = env.hintsBrands || [];
    for (var i = 0; i < brands.length; i++) {
      if (/Not.A.Brand|Chromium/i.test(brands[i].brand)) continue;
      br = brands[i].brand; ver = brands[i].version; break;
    }
    if (!br) {
      var pats = [
        [/Edg\/([0-9]+)/, "Microsoft Edge"], [/OPR\/([0-9]+)/, "Opera"],
        [/CriOS\/([0-9]+)/, "Chrome（iOS版）"], [/FxiOS\/([0-9]+)/, "Firefox（iOS版）"],
        [/SamsungBrowser\/([0-9]+)/, "Samsung Internet"], [/Chrome\/([0-9]+)/, "Chrome"],
        [/Firefox\/([0-9]+)/, "Firefox"], [/Version\/([0-9.]+).*Safari\//, "Safari"]
      ];
      for (var j = 0; j < pats.length; j++) {
        if ((m = ua.match(pats[j][0]))) { br = pats[j][1]; ver = m[1]; break; }
      }
    }
    if (!os && !br) return null;
    var brLabel = br ? br + (ver ? " " + ver : "") : null;
    return { guess: (os ? os + " で" : "") + (brLabel ? " " + brLabel + " を使っていますね" : "使っていますね"),
      why: "ブラウザの自己紹介文（User-Agent" + (env.hintsPlatformVersion || env.hintsBrands ? "とClient Hints" : "") + "）から読み取りました" + osNote };
  }

  /* ---------- GPU / SoC 推定 ---------- */
  function guessGPU() {
    try {
      var canvas = document.createElement("canvas");
      var gl = canvas.getContext("webgl2") || canvas.getContext("webgl");
      if (!gl) return null;
      var ext = gl.getExtension("WEBGL_debug_renderer_info");
      var renderer = ext ? gl.getParameter(ext.UNMASKED_RENDERER_WEBGL) : gl.getParameter(gl.RENDERER);
      if (!renderer) return null;
      renderer = String(renderer).replace(/\s+/g, " ").trim();
      var soc = null, m;
      if (/Apple GPU/i.test(renderer)) soc = "Appleシリコン（Aシリーズ/Mシリーズ）";
      else if ((m = renderer.match(/Adreno \(TM\) ([0-9]+)/i))) {
        var a = parseInt(m[1], 10);
        soc = a >= 830 ? "Snapdragon 8 Elite系" : a >= 750 ? "Snapdragon 8 Gen 3系" :
              a >= 740 ? "Snapdragon 8 Gen 2系" : a >= 730 ? "Snapdragon 8 Gen 1系" :
              a >= 660 ? "Snapdragon 888系" : a >= 650 ? "Snapdragon 865系" :
              a >= 640 ? "Snapdragon 855系" : a >= 600 ? "Snapdragon 8系" :
              a >= 700 ? "Snapdragon 7系" : "Snapdragon系";
      }
      else if (/Mali-G(715|710|78)/i.test(renderer)) soc = "Tensor / Dimensity / Exynos系";
      else if (/Mali/i.test(renderer)) soc = "Dimensity / Exynos系";
      else if (/Xclipse/i.test(renderer)) soc = "Exynos系";
      else if (/Immortalis/i.test(renderer)) soc = "Dimensity 9000系";
      else if (/Intel/i.test(renderer)) soc = "Intel内蔵グラフィックス";
      else if (/NVIDIA|GeForce/i.test(renderer)) soc = "NVIDIA GeForce";
      else if (/AMD|Radeon/i.test(renderer)) soc = "AMD Radeon";
      var short = renderer;
      var angle = renderer.match(/^ANGLE \(([^,]+),\s*([^,)]+)/);
      if (angle) short = angle[2].trim();
      else short = renderer.replace(/^ANGLE \(/, "").replace(/\)$/, "").split(",")[0].trim();
      if (short.length > 48) short = short.slice(0, 48) + "…";
      return { guess: "グラフィックスは「" + short + "」" + (soc ? "、" + soc + "の端末ですね" : "ですね"),
        why: "WebGLが申告する描画チップ名から読み取りました" + (navigator.gpu ? "。最新のWebGPUにも対応しています" : "") };
    } catch (e) { return null; }
  }

  /* ---------- 限界まで調べる: 追加の信号収集 ---------- */
  function hashStr(s) {
    var h = 0x811c9dc5;
    for (var i = 0; i < s.length; i++) { h ^= s.charCodeAt(i); h = (h * 0x01000193) >>> 0; }
    return ("0000000" + h.toString(16)).slice(-8);
  }

  // Canvas描画の個性
  function canvasPersonality() {
    try {
      var c = document.createElement("canvas"); c.width = 280; c.height = 70;
      var x = c.getContext("2d");
      var g = x.createLinearGradient(0, 0, 280, 70);
      g.addColorStop(0, "#e8842c"); g.addColorStop(0.5, "#2c7be8"); g.addColorStop(1, "#37b24d");
      x.fillStyle = g; x.fillRect(0, 0, 280, 70);
      x.fillStyle = "rgba(255,255,255,0.85)";
      x.font = "28px sans-serif"; x.fillText("Blayce あいう 🔍📱", 8, 38);
      x.font = "italic 17px serif"; x.fillStyle = "rgba(20,20,60,0.7)";
      x.fillText("描画の個性 12345", 10, 62);
      x.beginPath(); x.arc(248, 20, 14, 0, Math.PI * 2); x.fillStyle = "rgba(255,220,0,0.6)"; x.fill();
      var url = c.toDataURL();
      var emojiW = Math.round(x.measureText("🔍").width * 10) / 10;
      return { hash: hashStr(url), emojiW: emojiW };
    } catch (e) { return null; }
  }

  // WebGL詳細（guessGPUと共有）
  var _glCache = undefined;
  function glInfo() {
    if (_glCache !== undefined) return _glCache;
    try {
      var canvas = document.createElement("canvas");
      var gl = canvas.getContext("webgl2") || canvas.getContext("webgl");
      if (!gl) { _glCache = null; return null; }
      var ext = gl.getExtension("WEBGL_debug_renderer_info");
      var prec = null;
      try {
        var pf = gl.getShaderPrecisionFormat(gl.FRAGMENT_SHADER, gl.HIGH_FLOAT);
        if (pf) prec = pf.precision;
      } catch (e) {}
      _glCache = {
        renderer: ext ? String(gl.getParameter(ext.UNMASKED_RENDERER_WEBGL)) : String(gl.getParameter(gl.RENDERER)),
        vendor: ext ? String(gl.getParameter(ext.UNMASKED_VENDOR_WEBGL)) : String(gl.getParameter(gl.VENDOR)),
        version: String(gl.getParameter(gl.VERSION)),
        maxTexture: gl.getParameter(gl.MAX_TEXTURE_SIZE),
        maxRenderbuffer: gl.getParameter(gl.MAX_RENDERBUFFER_SIZE),
        extensions: (gl.getSupportedExtensions() || []).length,
        precision: prec,
        antialias: !!(gl.getContextAttributes() && gl.getContextAttributes().antialias),
        webgl2: typeof WebGL2RenderingContext !== "undefined" && gl instanceof WebGL2RenderingContext
      };
    } catch (e) { _glCache = null; }
    return _glCache;
  }

  // フォント検出（canvas計測）
  function detectFonts() {
    try {
      var c = document.createElement("canvas");
      var x = c.getContext("2d");
      var text = "あいうえお漢字ABCabcxyz0123456789";
      var bases = ["monospace", "serif", "sans-serif"];
      var baseW = bases.map(function (b) { x.font = "72px " + b; return x.measureText(text).width; });
      var candidates = [
        ["Hiragino Sans", "ヒラギノ角ゴ"], ["Hiragino Maru Gothic ProN", "ヒラギノ丸ゴ"],
        ["Hiragino Mincho ProN", "ヒラギノ明朝"], ["Osaka", "Osaka"],
        ["Yu Gothic", "游ゴシック"], ["Yu Mincho", "游明朝"], ["Meiryo", "メイリオ"],
        ["MS PGothic", "ＭＳ Ｐゴシック"], ["BIZ UDPGothic", "BIZ UDPゴシック"],
        ["Noto Sans JP", "Noto Sans JP"], ["Noto Sans CJK JP", "Noto Sans CJK"],
        ["Roboto", "Roboto"], ["Segoe UI", "Segoe UI"], ["Helvetica Neue", "Helvetica Neue"],
        ["PingFang SC", "PingFang"], ["Microsoft YaHei", "Microsoft YaHei"],
        ["Malgun Gothic", "Malgun Gothic"], ["Apple SD Gothic Neo", "Apple SD Gothic"],
        ["Ubuntu", "Ubuntu"], ["Cantarell", "Cantarell"], ["DejaVu Sans", "DejaVu Sans"],
        ["Liberation Sans", "Liberation Sans"], ["Menlo", "Menlo"], ["Consolas", "Consolas"],
        ["Georgia", "Georgia"], ["Arial", "Arial"], ["Times New Roman", "Times New Roman"]
      ];
      var found = [];
      candidates.forEach(function (pair) {
        for (var i = 0; i < bases.length; i++) {
          x.font = "72px '" + pair[0] + "'," + bases[i];
          if (Math.abs(x.measureText(text).width - baseW[i]) > 0.5) { found.push(pair[1]); return; }
        }
      });
      return found;
    } catch (e) { return []; }
  }

  function fontEnvGuess(found) {
    var s = found.join(" ");
    if (/ヒラギノ|Osaka|PingFang|Apple SD/.test(s)) return "Apple系のフォント環境";
    if (/游|メイリオ|ＭＳ|Segoe|BIZ/.test(s)) return "Windows系のフォント環境";
    if (/Ubuntu|Cantarell|DejaVu|Liberation/.test(s)) return "Linux系のフォント環境";
    if (/Noto|Roboto/.test(s)) return "Android / Google系のフォント環境";
    return "標準的なフォント環境";
  }

  // Intl書式の個性
  function intlCard() {
    try {
      var ro = Intl.DateTimeFormat().resolvedOptions();
      var d = new Date(2026, 11, 24);
      var dateStr = new Intl.DateTimeFormat(undefined, { year: "numeric", month: "2-digit", day: "2-digit" }).format(d);
      var numStr = new Intl.NumberFormat().format(1234567.89);
      var curStr = "";
      try { curStr = new Intl.NumberFormat(undefined, { style: "currency", currency: "JPY" }).format(12345); } catch (e) {}
      var coll = "";
      try { coll = Intl.Collator().resolvedOptions().collation || ""; } catch (e) {}
      return {
        guess: "日付は「" + dateStr + "」、数字は「" + numStr + "」と表示する設定ですね",
        why: "暦は " + (ro.calendar || "gregory") + "、数字の体系は " + (ro.numberingSystem || "latn") +
          "、時刻は" + (ro.hourCycle === "h12" || ro.hourCycle === "h11" ? "12時間制" : "24時間制") +
          (curStr ? "、円の表示は「" + curStr + "」" : "") + (coll ? "、並び替え規則は " + coll : "") + " でした"
      };
    } catch (e) { return null; }
  }

  // JSエンジンと数学関数の個性
  function engineCard() {
    var engine = null;
    if (/Firefox\//.test(ua)) engine = "Gecko（Firefoxのエンジン）";
    else if (navigator.vendor && /Google/.test(navigator.vendor)) engine = "Blink / V8（Chrome系のエンジン）";
    else if (navigator.vendor && /Apple/.test(navigator.vendor)) engine = "WebKit / JavaScriptCore（Safari系のエンジン）";
    else if (/Safari\//.test(ua)) engine = "WebKit（Safari系のエンジン）";
    else if (/Chrome\//.test(ua)) engine = "Blink / V8（Chrome系のエンジン）";
    var mathVals = [Math.tan(-1e300), Math.sin(1e300), Math.acos(0.123456789), Math.pow(Math.PI, -100), Math.exp(1) / Math.PI];
    var mh = hashStr(mathVals.map(function (v) { return String(v); }).join("|"));
    if (!engine) return null;
    return {
      guess: "JavaScriptエンジンは " + engine + " ですね",
      why: "ブラウザの申告と挙動から判定しました。数学関数の計算結果の個性コードは #" + mh + " でした（表示のみ）"
    };
  }

  // メディアコーデック対応
  function codecCard() {
    try {
      var v = document.createElement("video");
      var a = document.createElement("audio");
      var tests = [
        ["H.264", v.canPlayType('video/mp4; codecs="avc1.42E01E"')],
        ["HEVC", v.canPlayType('video/mp4; codecs="hvc1.1.6.L93.90"') || v.canPlayType('video/mp4; codecs="hev1.1.6.L93.90"')],
        ["AV1", v.canPlayType('video/mp4; codecs="av01.0.05M.08"')],
        ["VP9", v.canPlayType('video/webm; codecs="vp9"')],
        ["AAC", a.canPlayType('audio/mp4; codecs="mp4a.40.2"')],
        ["Opus", a.canPlayType('audio/ogg; codecs="opus"')],
        ["FLAC", a.canPlayType("audio/flac")]
      ];
      var ok = tests.filter(function (t) { return t[1]; }).map(function (t) { return t[0]; });
      var ng = tests.filter(function (t) { return !t[1]; }).map(function (t) { return t[0]; });
      if (!ok.length) return null;
      return {
        guess: "動画・音声は " + ok.join(" / ") + " を再生できる環境ですね",
        why: "コーデック対応を1つずつ確認しました" + (ng.length ? "（" + ng.join(" / ") + " は未対応でした）" : "（調べたものは全部対応でした）")
      };
    } catch (e) { return null; }
  }

  // 簡易ベンチ（短時間）
  function benchCard() {
    try {
      var t0 = performance.now();
      var n = 0, acc = 0;
      while (performance.now() - t0 < 40) {
        for (var i = 0; i < 20000; i++) acc += Math.sqrt(i + n) * Math.sin(i);
        n += 20000;
      }
      var cpuMs = performance.now() - t0;
      var cpuScore = Math.round(n / cpuMs); // ops per ms (scaled)
      var c = document.createElement("canvas"); c.width = 300; c.height = 300;
      var x = c.getContext("2d");
      var t1 = performance.now();
      for (var j = 0; j < 3000; j++) {
        x.fillStyle = "hsl(" + (j % 360) + ",70%,50%)";
        x.fillRect((j * 37) % 280, (j * 53) % 280, 24, 24);
      }
      var drawMs = Math.max(1, Math.round(performance.now() - t1));
      var cls = cpuScore > 900 ? "ハイエンド級" : cpuScore > 450 ? "上位ミドル級" : cpuScore > 220 ? "ミドル級" : "控えめな性能";
      if (acc === 12345.678) cls += ""; // 最適化で消されないための参照
      return {
        guess: "計算速度は" + cls + "の端末ですね",
        why: "40msの計算テストで約" + (n / 10000).toFixed(0) + "万回分の演算、描画テスト（3000個の四角）は約" + drawMs + "msでした（その場の簡易測定です）",
        cpuScore: cpuScore
      };
    } catch (e) { return null; }
  }

  // CSS機能の新しさ
  function cssCard() {
    try {
      var feats = [
        [":has()セレクタ", "selector(:has(*))"],
        ["コンテナクエリ", "container-type: inline-size"],
        ["すりガラス（backdrop-filter）", "backdrop-filter: blur(4px)"],
        ["View Transitions", "view-transition-name: x"],
        ["スクロール駆動アニメーション", "animation-timeline: scroll()"],
        ["アンカーポジショニング", "anchor-name: --x"],
        ["color-mix()", "color: color-mix(in srgb, red 50%, blue)"],
        ["ネストCSS", "selector(&)"]
      ];
      var ok = feats.filter(function (f) {
        try { return CSS.supports(f[1]); } catch (e) { return false; }
      }).map(function (f) { return f[0]; });
      if (!ok.length) return null;
      var gen = ok.length >= 6 ? "かなり新しいブラウザ" : ok.length >= 4 ? "新しいブラウザ" : ok.length >= 2 ? "標準的な新しさのブラウザ" : "少し前の世代のブラウザ";
      return {
        guess: gen + "を使っていますね",
        why: "最新のCSS機能 " + ok.length + "/" + feats.length + " に対応していました（" + ok.slice(0, 4).join("、") + (ok.length > 4 ? " など" : "") + "）"
      };
    } catch (e) { return null; }
  }

  function fmtOneIn(n) {
    if (n >= 1e8) return "約" + (n / 1e8).toFixed(1).replace(/\.0$/, "") + "億人に1人";
    if (n >= 1e4) return "約" + Math.round(n / 1e4) + "万人に1人";
    if (n >= 1000) return "約" + (Math.round(n / 100) / 10) + "千人に1人";
    return "約" + Math.max(2, Math.round(n)) + "人に1人";
  }

  /* ---------- カード生成 ---------- */
  function buildCards(env) {
    var cards = [];
    var dev = guessDevice(env);
    cards.push({ id: "device", guess: dev.guess, why: dev.why, model: dev.name });

    // 画面スペック
    var ratio = (H / W).toFixed(2);
    var depth = screen.colorDepth || 24;
    cards.push({ id: "display",
      guess: "画面は約" + Math.round(screen.width * DPR) + "×" + Math.round(screen.height * DPR) + "ピクセル、縦横比は約" + ratio + ":1 ですね",
      why: "CSS寸法 " + screen.width + "×" + screen.height + " に密度 " + DPR + "倍を掛けた物理解像度の推定です。色深度は" + depth + "bitでした" });

    if (env.hz) {
      var hzLabel = env.hz >= 200 ? "かなり滑らかな高リフレッシュレート" :
                    env.hz >= 110 ? "滑らかな高リフレッシュレート" :
                    env.hz >= 80 ? "少し滑らかな画面" : "標準的な画面";
      cards.push({ id: "hz",
        guess: "画面は約" + env.hz + "Hzで描き替わる、" + hzLabel + "ですね",
        why: "描画タイミングを実測したところ、1秒に約" + env.hz + "回のペースでした" });
    }

    var ob = guessOSBrowser(env);
    if (ob) cards.push({ id: "os", guess: ob.guess, why: ob.why });

    var gpu = guessGPU();
    if (gpu) cards.push({ id: "gpu", guess: gpu.guess, why: gpu.why });

    var cpuParts = [];
    if (navigator.hardwareConcurrency) cpuParts.push("CPUは" + navigator.hardwareConcurrency + "スレッド");
    if (navigator.deviceMemory) cpuParts.push("メモリは約" + navigator.deviceMemory + "GBクラス");
    if (cpuParts.length)
      cards.push({ id: "cpu", guess: cpuParts.join("、") + "の端末ですね",
        why: "ブラウザが申告する論理コア数" + (navigator.deviceMemory ? "とメモリ量（概算値）" : "") + "です" });

    if (env.storage && env.storage.quota) {
      var quotaGB = env.storage.quota / 1e9;
      var tiers = [32, 64, 128, 256, 512, 1024, 2048];
      var est = quotaGB / 0.6;
      var tier = tiers[tiers.length - 1];
      for (var t = 0; t < tiers.length; t++) { if (est <= tiers[t] * 1.15) { tier = tiers[t]; break; } }
      var tierLabel = tier >= 1024 ? (tier / 1024) + "TB" : tier + "GB";
      cards.push({ id: "storage",
        guess: "ストレージは" + tierLabel + "クラスの端末ですね",
        why: "ブラウザが使える容量の上限が約" + quotaGB.toFixed(1) + "GBだったので、全体容量を逆算しました（概算です）" });
    }

    if (env.battery) {
      var pct = Math.round(env.battery.level * 100);
      var timeNote = "";
      if (env.battery.charging && isFinite(env.battery.chargingTime) && env.battery.chargingTime > 0)
        timeNote = "。満充電まであと約" + Math.round(env.battery.chargingTime / 60) + "分と申告されています";
      else if (!env.battery.charging && isFinite(env.battery.dischargingTime) && env.battery.dischargingTime > 0)
        timeNote = "。このペースだとあと約" + (env.battery.dischargingTime / 3600).toFixed(1) + "時間持つ計算です";
      cards.push({ id: "battery",
        guess: env.battery.charging
          ? "今、充電しながら見ていますね（残量" + pct + "%）"
          : "バッテリーは残り" + pct + "%くらいですね",
        why: "バッテリー状態が" + (env.battery.charging ? "充電中・残量" + pct + "%" : "残量" + pct + "%") + "と申告されていました" + timeNote });
    }

    var dark = mq("(prefers-color-scheme: dark)");
    cards.push({ id: "theme",
      guess: dark ? "画面はダークモード派ですね" : "画面はライトモード派ですね",
      why: "端末の明暗設定が「" + (dark ? "ダーク" : "ライト") + "」になっていました" });

    if (mq("(prefers-reduced-motion: reduce)"))
      cards.push({ id: "motion", guess: "アニメーションを控えめにする設定にしていますね",
        why: "端末の「視差効果を減らす」系の設定がオンでした" });
    if (mq("(prefers-contrast: more)") || mq("(forced-colors: active)"))
      cards.push({ id: "contrast", guess: "コントラストを強める表示設定にしていますね",
        why: "端末のコントラスト設定が強めになっていました" });

    var p3 = mq("(color-gamut: p3)");
    var hdr = mq("(dynamic-range: high)");
    if (p3 || hdr)
      cards.push({ id: "p3",
        guess: "色鮮やかな広色域" + (p3 ? "（Display P3）" : "") + (hdr ? "・HDR" : "") + "対応の画面ですね",
        why: "画面の色域" + (hdr ? "とダイナミックレンジ" : "") + "が対応と判定されました" });

    // 文字サイズ設定（1rem実測）
    try {
      var probe = document.createElement("div");
      probe.style.cssText = "position:absolute;visibility:hidden;width:1rem;height:1rem";
      document.body.appendChild(probe);
      var rem = probe.getBoundingClientRect().width;
      document.body.removeChild(probe);
      if (rem) {
        var remR = Math.round(rem * 10) / 10;
        cards.push({ id: "fontsize",
          guess: rem > 17 ? "文字サイズを標準より大きめに設定していますね" :
                 rem < 15 ? "文字サイズを標準より小さめに設定していますね" :
                 "文字サイズは標準設定のままですね",
          why: "基準の文字サイズ（1rem）が " + remR + "px でした（標準は16px）" });
      }
    } catch (e) {}

    // 言語・タイムゾーン
    var lang = (navigator.language || "").toLowerCase();
    var langs = (navigator.languages && navigator.languages.length) ? navigator.languages : [navigator.language];
    var tz = "";
    try { tz = Intl.DateTimeFormat().resolvedOptions().timeZone || ""; } catch (e) {}
    var offsetMin = -new Date().getTimezoneOffset();
    var offsetLabel = "UTC" + (offsetMin >= 0 ? "+" : "−") + Math.floor(Math.abs(offsetMin) / 60) +
      (Math.abs(offsetMin) % 60 ? ":" + ("0" + (Math.abs(offsetMin) % 60)).slice(-2) : "");
    if (lang.indexOf("ja") === 0 && tz === "Asia/Tokyo")
      cards.push({ id: "region", guess: "日本語設定で、日本時間の地域から見ていますね",
        why: "言語が日本語、タイムゾーンが Asia/Tokyo（" + offsetLabel + "）でした" });
    else if (lang)
      cards.push({ id: "region", guess: "言語設定は「" + navigator.language + "」" + (tz ? "、タイムゾーンは " + tz : "") + " ですね",
        why: "ブラウザの言語とタイムゾーン設定（" + offsetLabel + "）から読み取りました" });
    if (langs.length >= 2)
      cards.push({ id: "langs",
        guess: "ブラウザの言語リストに" + langs.length + "言語登録していますね（" + langs.slice(0, 3).join("、") + (langs.length > 3 ? " など" : "") + "）",
        why: "優先言語リストが " + langs.join(", ") + " でした" });

    // 回線
    var conn = navigator.connection;
    if (conn && conn.effectiveType) {
      var label = { "4g": "4G相当の速い回線", "3g": "3G相当の回線", "2g": "2G相当のゆっくりした回線", "slow-2g": "かなりゆっくりした回線" }[conn.effectiveType] || conn.effectiveType;
      var connWhy = "回線の推定速度クラスが " + conn.effectiveType;
      if (conn.downlink) connWhy += "、下りは約" + conn.downlink + "Mbps";
      if (conn.rtt) connWhy += "、応答速度（RTT）は約" + conn.rtt + "ms";
      cards.push({ id: "conn", guess: "今の回線は " + label + " ですね", why: connWhy + " でした" });
      if (conn.saveData)
        cards.push({ id: "savedata", guess: "データセーバー（通信量節約）をオンにしていますね",
          why: "ブラウザが節約モードを申告していました" });
    }

    if (env.net && (env.net.org || env.net.region)) {
      var parts = [];
      if (env.net.org) parts.push("回線は " + env.net.org);
      if (env.net.region) parts.push(env.net.region + "あたりから接続");
      cards.push({ id: "net", guess: parts.join("、") + " していますね",
        why: "接続元ネットワークの情報から推測しました（表示のみで、保存はしていません）" });
    }

    // 入力・向き
    var touch = navigator.maxTouchPoints > 0;
    var portrait = screen.height >= screen.width;
    var orient = "";
    try { orient = (screen.orientation && screen.orientation.type) || ""; } catch (e) {}
    var pointerFine = mq("(pointer: fine)");
    var hover = mq("(hover: hover)");
    cards.push({ id: "touch",
      guess: touch
        ? "タッチ操作できる端末で、" + (portrait ? "縦向き" : "横向き") + "で見ていますね"
        : "マウスやキーボードで操作していますね",
      why: (touch ? "タッチポイントが " + navigator.maxTouchPoints + " 点" : "タッチ入力が検出されず") +
        "、ポインタは" + (pointerFine ? "細かい操作向き（マウス/ペン級）" : "指タッチ向き") +
        (hover ? "、ホバーも使えます" : "") + (orient ? "。画面の向きは " + orient + " です" : "") });

    if (env.audio) {
      cards.push({ id: "audio",
        guess: "音声は" + (env.audio.sampleRate / 1000) + "kHz・" + env.audio.channels + "チャンネル出力の端末ですね",
        why: "音声エンジンのサンプルレートが " + env.audio.sampleRate + "Hz、出力が最大" + env.audio.channels + "チャンネルでした" });
    }

    if (navigator.doNotTrack === "1" || window.doNotTrack === "1")
      cards.push({ id: "dnt", guess: "「追跡しないで」というプライバシー設定を送っていますね",
        why: "ブラウザのDo Not Track設定がオンでした" });

    // 自サイト内記録
    try {
      var games = JSON.parse(localStorage.getItem("blayce.nearest-station.games.v1") || "[]");
      var learn = JSON.parse(localStorage.getItem("blayce.nearest-station.learning.v1") || "[]");
      if ((games && games.length) || (learn && learn.length))
        cards.push({ id: "station", guess: "この研究所の「最寄駅当てゲーム」を遊んだことがありますね",
          why: "このブラウザにプレイ記録が残っていました（記録は端末の中だけにあります）" });
      var plays = parseInt(localStorage.getItem("blayce.device-guess.plays.v1") || "0", 10);
      if (plays >= 1)
        cards.push({ id: "repeat", guess: "この端末あてゲーム、" + (plays + 1) + "回目の挑戦ですね",
          why: "このブラウザに過去" + plays + "回分のプレイ記録が残っていました" });
      localStorage.setItem("blayce.device-guess.plays.v1", String(plays + 1));
    } catch (e) {}

    var hour = new Date().getHours();
    if (hour >= 0 && hour < 5)
      cards.push({ id: "night", guess: "夜更かしして遊んでいますね", why: "今は深夜" + hour + "時台です" });
    else if (hour >= 5 && hour < 9)
      cards.push({ id: "morning", guess: "朝の時間に遊んでいますね", why: "今は朝" + hour + "時台です" });
    else if (hour >= 12 && hour < 13)
      cards.push({ id: "lunch", guess: "お昼休みに遊んでいますね", why: "今は昼の" + hour + "時台です" });
    else if (hour >= 21)
      cards.push({ id: "evening", guess: "夜のリラックスタイムに遊んでいますね", why: "今は夜" + hour + "時台です" });

    /* ----- 限界まで調べる: 追加カード ----- */
    var bits = 4; // ユニークさ推定用（目安）

    var bench = benchCard();
    if (bench) { cards.push({ id: "bench", guess: bench.guess, why: bench.why }); bits += 2; }

    // 画面の細部
    var gamut = mq("(color-gamut: rec2020)") ? "Rec.2020級の広い色域" :
                mq("(color-gamut: p3)") ? "Display P3の色域" : "sRGBの色域";
    var availDiff = Math.max(0, screen.height - (screen.availHeight || screen.height));
    var scrollbarW = Math.max(0, window.innerWidth - document.documentElement.clientWidth);
    var standalone = mq("(display-mode: standalone)") || window.navigator.standalone === true;
    cards.push({ id: "screenextra",
      guess: standalone ? "ホーム画面に追加したアプリとして開いていますね" :
             "画面は" + gamut + "で、ブラウザの表示領域は " + window.innerWidth + "×" + window.innerHeight + " ですね",
      why: "色域判定は" + gamut + "、使える画面高さとの差は約" + availDiff + "px" +
        (scrollbarW ? "、スクロールバー幅は" + scrollbarW + "px" : "、スクロールバーは重ね表示") +
        (mq("(update: slow)") ? "、画面更新はゆっくりめ（電子ペーパー級）" : "") +
        (mq("(inverted-colors: inverted)") ? "、色反転がオン" : "") +
        (mq("(forced-colors: active)") ? "、強制カラーモードがオン" : "") + " でした" });
    bits += 3;

    var eng = engineCard();
    if (eng) { cards.push({ id: "engine", guess: eng.guess, why: eng.why }); bits += 1; }

    var css = cssCard();
    if (css) cards.push({ id: "cssfeat", guess: css.guess, why: css.why });

    // プラグイン・PDF
    try {
      var plugN = navigator.plugins ? navigator.plugins.length : 0;
      var mimeN = navigator.mimeTypes ? navigator.mimeTypes.length : 0;
      cards.push({ id: "plugins",
        guess: navigator.pdfViewerEnabled
          ? "PDFをブラウザの中でそのまま開ける環境ですね"
          : "PDFは外部アプリで開くタイプの環境ですね",
        why: "プラグインは" + plugN + "個、扱えるファイル形式（MIME）は" + mimeN + "種類と申告されていました" });
    } catch (e) {}

    // 描画エンジンの個性
    var cp = canvasPersonality();
    if (cp) {
      cards.push({ id: "canvasfp",
        guess: "あなたの描画エンジンの個性コードは #" + cp.hash + " ですね",
        why: "同じ絵を描いても端末ごとに微妙に違う描画結果をハッシュ化しました。絵文字1個の幅は" + cp.emojiW + "pxでした（表示のみで保存・送信しません）" });
      bits += 4;
    }
    var gl = glInfo();
    if (gl) {
      cards.push({ id: "webgl",
        guess: "3D描画は" + (gl.webgl2 ? "WebGL2" : "WebGL1") + "対応、最大" + gl.maxTexture + "pxのテクスチャを扱えますね",
        why: "描画チップのベンダは「" + gl.vendor + "」、拡張機能は" + gl.extensions + "個" +
          (gl.precision ? "、シェーダの精度は" + gl.precision + "bit" : "") +
          "、アンチエイリアスは" + (gl.antialias ? "有効" : "無効") + "でした" });
      bits += 3;
    }
    if (env.webgpu) {
      cards.push({ id: "webgpu",
        guess: "次世代のWebGPUにも対応した、比較的新しい環境ですね",
        why: "GPUアダプタは" + [env.webgpu.vendor, env.webgpu.architecture, env.webgpu.device].filter(Boolean).join(" / ") + " と申告されていました" });
      bits += 2;
    }

    // 音声の個性
    if (env.audioFP) {
      cards.push({ id: "audiofp",
        guess: "音声エンジンの個性コードは #" + env.audioFP + " ですね",
        why: "無音のテスト信号を内部で合成したときの出力のクセをハッシュ化しました（音は出ていません。表示のみ）" });
      bits += 3;
    }
    if (env.audio && (env.audio.baseLatency != null || env.audio.outputLatency != null)) {
      var lat = env.audio.outputLatency != null ? env.audio.outputLatency : env.audio.baseLatency;
      cards.push({ id: "audiolat",
        guess: "音の遅延は約" + Math.round(lat * 1000) + "msの環境ですね",
        why: "音声出力のレイテンシ申告値から読み取りました" });
    }

    // フォント
    var fonts = detectFonts();
    if (fonts.length) {
      cards.push({ id: "fonts",
        guess: fontEnvGuess(fonts) + "ですね（" + fonts.slice(0, 5).join("、") + (fonts.length > 5 ? " など" : "") + "）",
        why: "代表的なフォントの有無を文字幅の計測で判定し、" + fonts.length + "種類見つけました: " + fonts.join("、") });
      bits += Math.min(4, fonts.length);
    }

    var intl = intlCard();
    if (intl) cards.push({ id: "intl", guess: intl.guess, why: intl.why });

    // メディア
    var codec = codecCard();
    if (codec) { cards.push({ id: "codecs", guess: codec.guess, why: codec.why }); bits += 2; }
    if (env.drm && env.drm.length) {
      cards.push({ id: "drm",
        guess: "有料配信の保護再生（" + env.drm.join(" / ") + "）に対応していますね",
        why: "DRM方式の対応を1つずつ確認しました" });
    }
    if (env.devices) {
      var d = env.devices;
      cards.push({ id: "devices",
        guess: "カメラ" + d.videoinput + "台・マイク" + d.audioinput + "台・スピーカー" + d.audiooutput + "台がつながっていますね",
        why: "デバイスの台数だけ数えました（名前は取得していません。権限も求めていません）" });
      bits += 2;
    }
    if (env.voices && env.voices.count) {
      cards.push({ id: "voices",
        guess: "音声読み上げは" + env.voices.count + "種類の声が使えますね",
        why: "対応言語は " + env.voices.langs.slice(0, 6).join("、") + (env.voices.langs.length > 6 ? " など" : "") + " でした" });
      bits += 1;
    }

    // 入力・センサー
    try {
      var pads = navigator.getGamepads ? Array.prototype.filter.call(navigator.getGamepads(), Boolean) : [];
      var sensors = [];
      if ("DeviceMotionEvent" in window) sensors.push("加速度・傾き");
      if ("Accelerometer" in window) sensors.push("加速度計");
      if ("Gyroscope" in window) sensors.push("ジャイロ");
      if ("Magnetometer" in window) sensors.push("地磁気");
      if ("AmbientLightSensor" in window) sensors.push("照度");
      if (pads.length)
        cards.push({ id: "gamepad", guess: "ゲームパッドが" + pads.length + "台つながっていますね",
          why: "接続中のゲームパッドを検出しました" });
      else if (sensors.length)
        cards.push({ id: "sensors", guess: sensors.join("・") + "センサーを搭載した端末ですね",
          why: "センサーAPIの有無だけ確認しました（値は読んでいません）" });
    } catch (e) {}
    if (env.kbLayout) {
      cards.push({ id: "keyboard",
        guess: env.kbLayout.jis ? "日本語JIS配列のキーボードを使っていますね" : "キーボード配列は" + env.kbLayout.label + "ですね",
        why: "キーボードレイアウト情報（" + env.kbLayout.size + "キー分）から判定しました" });
      bits += 1;
    }
    if (env.hintsArch) {
      cards.push({ id: "arch",
        guess: "CPUは" + env.hintsArch + "アーキテクチャ（" + (env.hintsBitness || "?") + "bit）ですね",
        why: "ブラウザの詳細申告（Client Hints）から読み取りました" +
          (env.hintsWow64 ? "。32bit版ブラウザが64bit環境で動いているようです" : "") +
          (env.hintsFormFactors && env.hintsFormFactors.length ? "。形態は " + env.hintsFormFactors.join("、") + " と申告されています" : "") });
    }

    // ネットワーク詳細
    var connType = (navigator.connection && navigator.connection.type) || null;
    var netBits = [];
    if (connType && connType !== "unknown")
      netBits.push({ wifi: "Wi-Fi", cellular: "モバイル回線", ethernet: "有線LAN", bluetooth: "Bluetooth接続", wimax: "WiMAX" }[connType] || connType);
    if (env.net && env.net.ipVersion) netBits.push("IPv" + env.net.ipVersion + "接続");
    if (env.net && env.net.httpProtocol) netBits.push(String(env.net.httpProtocol).toUpperCase());
    if (env.net && env.net.tlsVersion) netBits.push(env.net.tlsVersion);
    if (env.net && env.net.colo) netBits.push("最寄りの配信拠点は" + env.net.colo);
    if (netBits.length)
      cards.push({ id: "netextra",
        guess: "接続の内訳は「" + netBits.join("・") + "」ですね",
        why: "回線種別と、接続先サーバーが見た通信方式から読み取りました（IPアドレス自体は表示・保存していません）" });

    // ブラウザ設定
    try {
      var setBits = [];
      setBits.push(navigator.cookieEnabled ? "Cookieは有効" : "Cookieは無効");
      if (navigator.globalPrivacyControl) setBits.push("プライバシー保護信号（GPC）を送信中");
      if ("serviceWorker" in navigator) setBits.push("オフライン動作（Service Worker）対応");
      if (env.persisted != null) setBits.push(env.persisted ? "サイトデータの永続保存が許可済み" : "サイトデータは自動で消える設定");
      var ap = null;
      try { ap = navigator.getAutoplayPolicy && navigator.getAutoplayPolicy("mediaelement"); } catch (e) {}
      if (ap) setBits.push("動画の自動再生は「" + ({ allowed: "許可", "allowed-muted": "無音なら許可", disallowed: "不許可" }[ap] || ap) + "」");
      if ("Notification" in window) setBits.push("通知の許可状態は「" + ({ granted: "許可済み", denied: "拒否済み", default: "未回答" }[Notification.permission] || Notification.permission) + "」");
      cards.push({ id: "settings",
        guess: "ブラウザ設定は「" + setBits.slice(0, 3).join("、") + "」ですね",
        why: setBits.join("。") + " でした" });
      bits += 2;
    } catch (e) {}

    // 来訪経路・履歴
    try {
      var ref = document.referrer ? new URL(document.referrer).hostname : "";
      if (ref && ref !== location.hostname)
        cards.push({ id: "referrer", guess: ref + " からこのゲームに来ましたね",
          why: "遷移元のドメインだけ読み取りました" });
      else if (history.length > 1)
        cards.push({ id: "history", guess: "このタブで" + history.length + "ページ目くらいの閲覧ですね",
          why: "タブの履歴の長さが" + history.length + "でした（中身は読めません）" });
      var nav = performance.getEntriesByType && performance.getEntriesByType("navigation")[0];
      if (nav && nav.loadEventEnd)
        cards.push({ id: "loadtime",
          guess: "このページは約" + (nav.loadEventEnd / 1000).toFixed(1) + "秒で開きましたね",
          why: "読み込み完了までの実測時間です（遷移の種類: " + nav.type + "）" });
    } catch (e) {}

    // botチェック
    cards.push({ id: "human",
      guess: navigator.webdriver ? "自動操作ツールで開いている気配がありますね" : "人間が手で操作していますね",
      why: navigator.webdriver ? "自動化の兆候（webdriver）が申告されていました" : "自動化ツールの兆候はなく、言語やプラグインの申告も自然でした" });

    // ユニークさ診断（目安）
    bits = Math.min(bits, 23);
    var oneIn = Math.pow(2, bits);
    cards.push({ id: "unique",
      guess: "この組み合わせは " + fmtOneIn(oneIn) + " くらい珍しいかもしれません",
      why: "集めた手がかりの組み合わせから推定した目安です（正確な統計ではありません）。手がかりが多いほど、端末は特定されやすくなります" });

    // カテゴリ分けと並び替え（安定ソート）
    var CAT = {
      device: "端末", bench: "端末", cpu: "端末", storage: "端末", battery: "端末", arch: "端末",
      display: "画面", hz: "画面", screenextra: "画面", theme: "画面", motion: "画面",
      contrast: "画面", p3: "画面", fontsize: "画面",
      os: "OS・ブラウザ", engine: "OS・ブラウザ", cssfeat: "OS・ブラウザ", plugins: "OS・ブラウザ",
      settings: "OS・ブラウザ", dnt: "OS・ブラウザ", human: "OS・ブラウザ",
      gpu: "描画エンジン", webgl: "描画エンジン", canvasfp: "描画エンジン", webgpu: "描画エンジン",
      audio: "音声・メディア", audiofp: "音声・メディア", audiolat: "音声・メディア",
      codecs: "音声・メディア", drm: "音声・メディア", devices: "音声・メディア", voices: "音声・メディア",
      fonts: "フォント・言語", region: "フォント・言語", langs: "フォント・言語", intl: "フォント・言語",
      touch: "入力・センサー", gamepad: "入力・センサー", sensors: "入力・センサー", keyboard: "入力・センサー",
      conn: "ネットワーク", savedata: "ネットワーク", net: "ネットワーク", netextra: "ネットワーク",
      station: "記録・時間", repeat: "記録・時間", referrer: "記録・時間", history: "記録・時間",
      loadtime: "記録・時間", night: "記録・時間", morning: "記録・時間", lunch: "記録・時間", evening: "記録・時間",
      unique: "まとめ"
    };
    var CAT_ORDER = ["端末", "画面", "OS・ブラウザ", "描画エンジン", "音声・メディア",
      "フォント・言語", "入力・センサー", "ネットワーク", "記録・時間", "まとめ"];
    cards.forEach(function (c, i) { c.cat = CAT[c.id] || "まとめ"; c._i = i; });
    cards.sort(function (a, b) {
      var d = CAT_ORDER.indexOf(a.cat) - CAT_ORDER.indexOf(b.cat);
      return d !== 0 ? d : a._i - b._i;
    });

    return cards;
  }

  /* ---------- 環境情報の取得（権限ダイアログなし） ---------- */
  function measureHz() {
    return new Promise(function (resolve) {
      var stamps = [];
      var done = false;
      function finish() {
        if (done) return; done = true;
        if (stamps.length < 10) return resolve(null);
        var deltas = [];
        for (var i = 1; i < stamps.length; i++) {
          var d = stamps[i] - stamps[i - 1];
          if (d > 2 && d < 100) deltas.push(d);
        }
        if (deltas.length < 8) return resolve(null);
        deltas.sort(function (a, b) { return a - b; });
        var median = deltas[Math.floor(deltas.length / 2)];
        var hz = 1000 / median;
        var snaps = [30, 60, 90, 120, 144, 165, 240];
        var best = Math.round(hz);
        for (var s = 0; s < snaps.length; s++)
          if (Math.abs(hz - snaps[s]) / snaps[s] < 0.08) { best = snaps[s]; break; }
        resolve(best);
      }
      function frame(t) {
        stamps.push(t);
        if (stamps.length >= 45) return finish();
        requestAnimationFrame(frame);
      }
      requestAnimationFrame(frame);
      setTimeout(finish, 1500);
    });
  }

  function collectAudio() {
    try {
      var AC = window.AudioContext || window.webkitAudioContext;
      if (!AC) return null;
      var ctx = new AC();
      var info = { sampleRate: ctx.sampleRate, channels: ctx.destination.maxChannelCount || 2,
        baseLatency: ctx.baseLatency, outputLatency: ctx.outputLatency };
      if (ctx.close) ctx.close().catch(function () {});
      return info;
    } catch (e) { return null; }
  }

  function collectEnv() {
    var env = {};
    var jobs = [];
    if (navigator.userAgentData && navigator.userAgentData.getHighEntropyValues) {
      jobs.push(navigator.userAgentData.getHighEntropyValues(
        ["model", "platformVersion", "fullVersionList", "architecture", "bitness", "wow64", "formFactors"]
      ).then(function (v) {
        if (!v) return;
        if (v.model) env.hintsModel = v.model;
        if (v.platformVersion) env.hintsPlatformVersion = v.platformVersion;
        if (v.architecture) env.hintsArch = v.architecture;
        if (v.bitness) env.hintsBitness = v.bitness;
        if (v.wow64) env.hintsWow64 = true;
        if (v.formFactors) env.hintsFormFactors = v.formFactors;
        if (v.fullVersionList && v.fullVersionList.length)
          env.hintsBrands = v.fullVersionList.map(function (b) {
            return { brand: b.brand, version: String(b.version || "").split(".")[0] };
          });
      }).catch(function () {}));
    }
    if (navigator.getBattery) {
      jobs.push(navigator.getBattery().then(function (b) { env.battery = b; }).catch(function () {}));
    }
    if (navigator.storage && navigator.storage.estimate) {
      jobs.push(navigator.storage.estimate().then(function (s) { env.storage = s; }).catch(function () {}));
    }
    // WebGPUアダプタ情報
    if (navigator.gpu && navigator.gpu.requestAdapter) {
      jobs.push(navigator.gpu.requestAdapter().then(function (ad) {
        if (!ad) return null;
        if (ad.info) return ad.info;
        if (ad.requestAdapterInfo) return ad.requestAdapterInfo();
        return null;
      }).then(function (info) {
        if (info) env.webgpu = { vendor: info.vendor, architecture: info.architecture, device: info.device };
      }).catch(function () {}));
    }
    // DRM対応（権限ダイアログなし）
    if (navigator.requestMediaKeySystemAccess) {
      var drmSystems = [["Widevine", "com.widevine.alpha"], ["FairPlay", "com.apple.fps"], ["PlayReady", "com.microsoft.playready"]];
      jobs.push(Promise.all(drmSystems.map(function (pair) {
        return navigator.requestMediaKeySystemAccess(pair[1], [{
          initDataTypes: ["cenc"],
          videoCapabilities: [{ contentType: 'video/mp4; codecs="avc1.42E01E"' }]
        }]).then(function () { return pair[0]; }).catch(function () { return null; });
      })).then(function (r) {
        var ok = r.filter(Boolean);
        if (ok.length) env.drm = ok;
      }).catch(function () {}));
    }
    // カメラ・マイク・スピーカーの台数（ラベルは取得しない）
    if (navigator.mediaDevices && navigator.mediaDevices.enumerateDevices) {
      jobs.push(navigator.mediaDevices.enumerateDevices().then(function (list) {
        var counts = { videoinput: 0, audioinput: 0, audiooutput: 0 };
        list.forEach(function (d) { if (counts[d.kind] != null) counts[d.kind]++; });
        if (counts.videoinput + counts.audioinput + counts.audiooutput > 0) env.devices = counts;
      }).catch(function () {}));
    }
    // 音声合成ボイス
    if (window.speechSynthesis) {
      jobs.push(new Promise(function (resolve) {
        function grab() {
          try {
            var vs = speechSynthesis.getVoices() || [];
            if (vs.length) {
              var langs = [];
              vs.forEach(function (v) { if (langs.indexOf(v.lang) < 0) langs.push(v.lang); });
              env.voices = { count: vs.length, langs: langs };
            }
          } catch (e) {}
          resolve();
        }
        if ((speechSynthesis.getVoices() || []).length) grab();
        else {
          speechSynthesis.addEventListener("voiceschanged", grab, { once: true });
          setTimeout(grab, 900);
        }
      }));
    }
    // ストレージ永続化
    if (navigator.storage && navigator.storage.persisted) {
      jobs.push(navigator.storage.persisted().then(function (p) { env.persisted = p; }).catch(function () {}));
    }
    // キーボード配列（対応ブラウザのみ、権限なし）
    if (navigator.keyboard && navigator.keyboard.getLayoutMap) {
      jobs.push(Promise.race([
        navigator.keyboard.getLayoutMap(),
        new Promise(function (res) { setTimeout(function () { res(null); }, 900); })
      ]).then(function (map) {
        if (!map || !map.size) return;
        var jis = map.has("IntlYen") || map.has("IntlRo");
        var q = map.get("KeyQ"), a = map.get("KeyA"), z = map.get("KeyZ");
        var label = (q === "q" && a === "a") ? "QWERTY" : (a === "q" ? "AZERTY" : (z === "y" ? "QWERTZ" : "標準的"));
        env.kbLayout = { jis: jis, label: label, size: map.size };
      }).catch(function () {}));
    }
    // 音声フィンガープリント（OfflineAudioContext、音は出ない）
    try {
      var OAC = window.OfflineAudioContext || window.webkitOfflineAudioContext;
      if (OAC) {
        var octx = new OAC(1, 44100, 44100);
        var osc = octx.createOscillator(); osc.type = "triangle"; osc.frequency.value = 10000;
        var comp = octx.createDynamicsCompressor();
        comp.threshold.value = -50; comp.knee.value = 40; comp.ratio.value = 12;
        comp.attack.value = 0; comp.release.value = 0.25;
        osc.connect(comp); comp.connect(octx.destination); osc.start(0);
        jobs.push(octx.startRendering().then(function (buf) {
          var data = buf.getChannelData(0), sum = 0;
          for (var i = 4500; i < Math.min(5000, data.length); i++) sum += Math.abs(data[i]);
          env.audioFP = hashStr(String(sum));
        }).catch(function () {}));
      }
    } catch (e) {}
    jobs.push(measureHz().then(function (hz) { if (hz) env.hz = hz; }).catch(function () {}));
    jobs.push(fetch(WORKER + "/info", { credentials: "omit" }).then(function (r) {
      return r.ok ? r.json() : null;
    }).then(function (j) { if (j) env.net = j; }).catch(function () {}));
    var timeout = new Promise(function (res) { setTimeout(res, 4000); });
    return Promise.race([Promise.all(jobs), timeout]).then(function () { return env; });
  }

  /* ---------- 画面 ---------- */
  function esc(s) { return String(s).replace(/[&<>"]/g, function (c) {
    return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; }); }

  var envPromise = collectEnv();

  function showStart() {
    root.innerHTML =
      '<div style="text-align:center"><span class="dg-badge">BLAYCEゲーム研究所・展示第2弾</span>' +
      '<div class="dg-hero">🔍📱</div>' +
      '<h1 class="dg-title">端末あてゲーム</h1>' +
      '<p class="dg-lead">質問はしません。ブラウザがいつも公開している手がかりを限界まで集めて、<br>あなたの端末や環境を、細かいところまで言い当てにいきます。</p></div>' +
      '<button class="dg-btn" id="dg-start">当ててみて</button>' +
      '<div class="dg-notes"><b>使う手がかり</b><br>' +
      '画面サイズ・解像度・描画の滑らかさ・グラフィックスチップ・描画や音声の個性（ハッシュ化して表示）・入っているフォントの傾向・メモリやストレージの概算・バッテリー・明暗や文字サイズなどの設定・言語や書式・対応コーデック・カメラ等の台数・回線の種類など、権限ダイアログなしで読める情報だけを使います。位置情報は使いません。カメラ・マイクの中身や名前は取得しません。<br>' +
      '詳しい推測や個性コードはこの画面に表示するだけで、保存も送信もしません。回線事業者と地域の推測だけ、接続先サーバーが見るネットワーク情報を使います（表示のみで保存しません）。<br>' +
      '結果画面では、推測した機種名と当たり数だけを匿名で集計に送ります。スクリーンショットを共有すると推測内容がそのまま写るのでご注意ください。</div>';
    document.getElementById("dg-start").addEventListener("click", function () {
      root.innerHTML = '<p class="dg-progress">手がかりを集めています……</p>';
      var audio = collectAudio();
      envPromise.then(function (env) {
        if (audio) env.audio = audio;
        play(buildCards(env));
      });
    });
  }

  function play(cards) {
    var miss = {};
    root.innerHTML =
      '<p class="dg-progress">推測が' + cards.length + '件そろいました。違うものだけタップしてください（もう一度タップで取り消し）</p>' +
      '<button class="dg-btn sub dg-skip" id="dg-skip">全部表示する</button>' +
      '<div id="dg-cards"></div>' +
      '<button class="dg-btn" id="dg-done" style="display:none">答え合わせ</button>';
    var box = document.getElementById("dg-cards");
    var interval = cards.length > 30 ? 150 : cards.length > 14 ? 320 : 500;
    var timers = [], shown = 0, lastCat = null;
    function showCard(card, i) {
      if (card.cat && card.cat !== lastCat) {
        lastCat = card.cat;
        var h = document.createElement("h2");
        h.className = "dg-cat"; h.textContent = card.cat;
        box.appendChild(h);
      }
      {
        var el = document.createElement("div");
        el.className = "dg-card";
        el.setAttribute("role", "button");
        el.innerHTML = '<div class="dg-guess"><span class="dg-mark">○</span><span>' + esc(card.guess) + '</span></div>' +
          '<p class="dg-why">根拠: ' + esc(card.why) + '</p>';
        el.addEventListener("click", function () {
          miss[card.id] = !miss[card.id];
          el.classList.toggle("miss", !!miss[card.id]);
          el.querySelector(".dg-mark").textContent = miss[card.id] ? "×" : "○";
        });
        box.appendChild(el);
      }
      shown++;
      if (shown >= cards.length) {
        document.getElementById("dg-done").style.display = "block";
        var sk = document.getElementById("dg-skip");
        if (sk) sk.style.display = "none";
      }
    }
    cards.forEach(function (card, i) {
      timers.push(setTimeout(function () { showCard(card, i); }, 400 + i * interval));
    });
    document.getElementById("dg-skip").addEventListener("click", function () {
      timers.forEach(clearTimeout); timers = [];
      for (var i = shown; i < cards.length; i++) showCard(cards[i], i);
    });
    document.getElementById("dg-done").addEventListener("click", function () {
      var hits = cards.filter(function (c) { return !miss[c.id]; }).length;
      showResult(cards, hits);
    });
  }

  function commentFor(hits, total) {
    var r = total ? hits / total : 0;
    if (r === 1) return "全問的中。あなたの端末は、ブラウザ越しに丸見えでした。";
    if (r >= 0.8) return "ほぼ言い当てました。手がかりって、意外と多いんです。";
    if (r >= 0.6) return "半分以上は当たり。外れた分は、次回の研究材料にします。";
    if (r >= 0.4) return "五分五分でした。なかなか手強い端末ですね。";
    return "ほとんど外れました。あなたのブラウザ、かなり口が堅いです。";
  }

  function showResult(cards, hits) {
    var model = (cards[0] && cards[0].model) || "不明な端末";
    var total = cards.length;
    root.innerHTML =
      '<p class="dg-progress">答え合わせ</p>' +
      '<div class="dg-score"><span class="dg-num">' + hits + '</span> <span style="font-size:22px;font-weight:800">/ ' + total + ' 的中</span></div>' +
      '<p class="dg-model">' + esc(model) + '</p>' +
      '<p class="dg-comment">' + esc(commentFor(hits, total)) + '</p>' +
      '<div id="dg-stats"></div>' +
      '<div class="dg-row"><button class="dg-btn" id="dg-share">結果をシェア</button>' +
      '<button class="dg-btn sub" id="dg-again">もう一回</button></div>' +
      '<p class="dg-hint" style="margin-top:14px"><a href="/ja/game-lab/" style="color:#b06a2c">← ゲーム研究所</a>　<a href="/ja/game-lab/nearest-station/" style="color:#b06a2c">最寄駅当てゲームもどうぞ</a></p>';
    document.getElementById("dg-again").addEventListener("click", showStart);
    document.getElementById("dg-share").addEventListener("click", function () {
      var text = "端末あてゲームで「" + model + "」と推測されて、" + total + "問中" + hits + "問当てられました🔍📱";
      window.open("https://twitter.com/intent/tweet?text=" + encodeURIComponent(text) +
        "&url=" + encodeURIComponent(PAGE_URL) + "&hashtags=" + encodeURIComponent("端末あてゲーム"), "_blank", "noopener");
    });
    // 匿名統計: 機種名と当否だけ送り、集計を受け取る
    fetch(WORKER + "/result", {
      method: "POST", credentials: "omit",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ model: model, hits: hits, total: total })
    }).then(function (r) { return r.ok ? r.json() : null; }).then(function (s) {
      if (!s || !s.plays) return;
      var el = document.getElementById("dg-stats");
      if (!el) return;
      var html = '<div class="dg-stats"><b>みんなの記録</b><br>これまでのプレイ: ' + s.plays + '回';
      if (s.avgHits != null) html += '／平均的中: ' + s.avgHits + '問';
      if (s.topModels && s.topModels.length)
        html += '<br>よく推測される機種: ' + s.topModels.map(function (t) {
          return esc(t.model) + '（' + t.count + '回）'; }).join('、');
      el.innerHTML = html + '</div>';
    }).catch(function () {});
  }

  showStart();
})();
