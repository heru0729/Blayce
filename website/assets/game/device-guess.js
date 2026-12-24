/* 端末あてゲーム — Blayceゲーム研究所 第2弾
   ブラウザが公開している情報（画面サイズ・UA・設定など）から
   端末や環境を推測するゲーム。位置情報などの権限は使わない。
   詳しい推測は表示のみ。回線情報と匿名統計だけ Cloudflare Worker を
   経由する（統計の保存は機種名と当否の集計のみ）。 */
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

  function guessOSBrowser(env) {
    var os = null, m;
    var pv = env.hintsPlatformVersion || "";
    if ((m = ua.match(/iPhone OS ([0-9_]+)/))) os = "iOS " + m[1].replace(/_/g, ".");
    else if ((m = ua.match(/CPU OS ([0-9_]+)/))) os = "iPadOS " + m[1].replace(/_/g, ".");
    else if (/Android/.test(ua)) os = "Android " + (pv ? pv.split(".")[0] : ((m = ua.match(/Android ([0-9.]+)/)) ? m[1] : ""));
    else if (/Windows NT 10/.test(ua)) os = pv ? (parseInt(pv, 10) >= 13 ? "Windows 11" : "Windows 10") : "Windows 10 / 11";
    else if (/Macintosh/.test(ua)) os = "macOS" + (pv ? " " + pv.split(".").slice(0, 2).join(".") : ((m = ua.match(/Mac OS X ([0-9_]+)/)) ? " " + m[1].replace(/_/g, ".") : ""));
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
      why: "ブラウザの自己紹介文（User-Agent" + (env.hintsPlatformVersion || env.hintsBrands ? "とClient Hints" : "") + "）から読み取りました" };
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
      var info = { sampleRate: ctx.sampleRate, channels: ctx.destination.maxChannelCount || 2 };
      if (ctx.close) ctx.close().catch(function () {});
      return info;
    } catch (e) { return null; }
  }

  function collectEnv() {
    var env = {};
    var jobs = [];
    if (navigator.userAgentData && navigator.userAgentData.getHighEntropyValues) {
      jobs.push(navigator.userAgentData.getHighEntropyValues(
        ["model", "platformVersion", "fullVersionList", "architecture", "bitness"]
      ).then(function (v) {
        if (!v) return;
        if (v.model) env.hintsModel = v.model;
        if (v.platformVersion) env.hintsPlatformVersion = v.platformVersion;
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
    jobs.push(measureHz().then(function (hz) { if (hz) env.hz = hz; }).catch(function () {}));
    jobs.push(fetch(WORKER + "/info", { credentials: "omit" }).then(function (r) {
      return r.ok ? r.json() : null;
    }).then(function (j) { if (j) env.net = j; }).catch(function () {}));
    var timeout = new Promise(function (res) { setTimeout(res, 3000); });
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
      '<p class="dg-lead">質問はしません。ブラウザがいつも公開している手がかりだけで、<br>あなたの端末や環境を、細かいところまで言い当てにいきます。</p></div>' +
      '<button class="dg-btn" id="dg-start">当ててみて</button>' +
      '<div class="dg-notes"><b>使う手がかり</b><br>' +
      '画面サイズ・解像度・描画の滑らかさ・グラフィックスチップ・メモリやストレージの概算・バッテリー・明暗や文字サイズなどの設定・言語・回線の種類・音声の仕様など、権限ダイアログなしで読める情報だけを使います。位置情報は使いません。<br>' +
      '詳しい推測はこの画面に表示するだけで、どこにも送りません。回線事業者と地域の推測だけ、接続先サーバーが見るネットワーク情報を使います（表示のみで保存しません）。<br>' +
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
      '<div id="dg-cards"></div>' +
      '<button class="dg-btn" id="dg-done" style="display:none">答え合わせ</button>';
    var box = document.getElementById("dg-cards");
    var interval = cards.length > 14 ? 320 : 500;
    cards.forEach(function (card, i) {
      setTimeout(function () {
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
        if (i === cards.length - 1) document.getElementById("dg-done").style.display = "block";
      }, 400 + i * interval);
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
