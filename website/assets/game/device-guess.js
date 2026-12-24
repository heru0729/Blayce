/* 端末あてゲーム — Blayceゲーム研究所 第2弾
   ブラウザが公開している情報（画面サイズ・UA・設定など）から
   端末や環境を推測するゲーム。位置情報などの権限は使わない。
   回線情報と匿名統計だけ Cloudflare Worker を経由する（保存は集計のみ）。 */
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

  /* ---------- 機種推測 ---------- */
  // iPhone: CSS寸法(短辺x長辺)@DPR -> 候補
  var IPHONES = {
    "320x568@2": ["iPhone SE（第1世代）あたり", "iPhone 5s / SE（第1世代）あたり"],
    "375x667@2": ["iPhone SE（第2・3世代）あたり", "iPhone 6 / 7 / 8 / SE（第2・3世代）あたり"],
    "414x736@3": ["iPhone 8 Plusあたり", "iPhone 6 Plus / 7 Plus / 8 Plusあたり"],
    "375x812@3": ["iPhone 13 miniあたり", "iPhone X / XS / 11 Pro / 12 mini / 13 miniあたり"],
    "414x896@2": ["iPhone 11あたり", "iPhone XR / 11あたり"],
    "414x896@3": ["iPhone 11 Pro Maxあたり", "iPhone XS Max / 11 Pro Maxあたり"],
    "390x844@3": ["iPhone 14あたり", "iPhone 12 / 13 / 14 / 16eあたり"],
    "428x926@3": ["iPhone 14 Plusあたり", "iPhone 12 Pro Max / 13 Pro Max / 14 Plusあたり"],
    "393x852@3": ["iPhone 16あたり", "iPhone 14 Pro / 15 / 15 Pro / 16あたり"],
    "430x932@3": ["iPhone 16 Plusあたり", "iPhone 14 Pro Max / 15 Plus / 15 Pro Max / 16 Plusあたり"],
    "402x874@3": ["iPhone 17あたり", "iPhone 16 Pro / 17 / 17 Proあたり"],
    "440x956@3": ["iPhone 17 Pro Maxあたり", "iPhone 16 Pro Max / 17 Pro Maxあたり"],
    "420x912@3": ["iPhone Airあたり", "iPhone Airあたり"]
  };
  var IPADS = {
    "768x1024": "iPad（第6〜9世代）あたり", "810x1080": "iPad（第7〜9世代）あたり",
    "820x1180": "iPad Air / iPad（第10世代）あたり", "834x1112": "iPad Air（第3世代）/ Pro 10.5あたり",
    "834x1194": "iPad Pro 11インチあたり", "1024x1366": "iPad Pro 12.9インチあたり",
    "744x1133": "iPad mini（第6世代）あたり", "768x1004": "iPad miniあたり"
  };
  // Galaxy 型番（主要モデル）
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

  function guessDevice(hintsModel) {
    var key = W + "x" + H + "@" + DPR;
    var isIPhone = /iPhone/.test(ua) || (/Macintosh/.test(ua) && navigator.maxTouchPoints > 1 && W < 500);
    var isIPad = /iPad/.test(ua) || (/Macintosh/.test(ua) && navigator.maxTouchPoints > 1 && W >= 500);
    if (isIPhone) {
      var c = IPHONES[key];
      if (c) return { name: c[0], guess: "あなたの端末は " + c[1] + " ですね",
        why: "画面が " + W + "×" + H + "（密度 " + DPR + "倍）で、この世代のiPhoneと一致しました" };
      return { name: "iPhone", guess: "あなたの端末は iPhone ですね",
        why: "画面 " + W + "×" + H + "（密度 " + DPR + "倍）のiPhoneです。世代までは絞り切れませんでした" };
    }
    if (isIPad) {
      var ip = IPADS[W + "x" + H] || "iPad";
      return { name: ip, guess: "あなたの端末は " + ip + " ですね",
        why: "画面が " + W + "×" + H + " で、iPadの寸法と一致しました" };
    }
    if (/Android/.test(ua)) {
      var model = hintsModel || androidModelFromUA();
      if (model) return { name: model, guess: "あなたの端末は " + model + " ですね",
        why: "ブラウザが名乗る機種情報と、画面 " + W + "×" + H + "（密度 " + DPR + "倍）から推測しました" };
      return { name: "Androidスマホ", guess: "あなたの端末は Androidスマホ ですね",
        why: "画面 " + W + "×" + H + "（密度 " + DPR + "倍）のAndroid端末です。機種名は伏せられていました" };
    }
    if (/Windows/.test(ua)) return { name: "Windows PC", guess: "あなたは Windows PC から見ていますね",
      why: "画面 " + W + "×" + H + " のデスクトップ環境です。スマホのつもりで開いたら外れにしてください" };
    if (/Macintosh/.test(ua)) return { name: "Mac", guess: "あなたは Mac から見ていますね",
      why: "画面 " + W + "×" + H + " のデスクトップ環境です" };
    if (/CrOS/.test(ua)) return { name: "Chromebook", guess: "あなたは Chromebook から見ていますね", why: "ChromeOSのブラウザからアクセスしています" };
    if (/Linux/.test(ua)) return { name: "Linux PC", guess: "あなたは Linux PC から見ていますね", why: "画面 " + W + "×" + H + " のデスクトップ環境です" };
    return { name: "不明な端末", guess: "端末の種類までは分かりませんでした", why: "ブラウザの自己紹介が控えめでした" };
  }

  function guessOSBrowser() {
    var os = null, m;
    if ((m = ua.match(/iPhone OS ([0-9_]+)/))) os = "iOS " + m[1].replace(/_/g, ".");
    else if ((m = ua.match(/CPU OS ([0-9_]+)/))) os = "iPadOS " + m[1].replace(/_/g, ".");
    else if ((m = ua.match(/Android ([0-9.]+)/))) os = "Android " + m[1];
    else if (/Windows NT 10/.test(ua)) os = "Windows 10 / 11";
    else if ((m = ua.match(/Mac OS X ([0-9_]+)/))) os = "macOS " + m[1].replace(/_/g, ".");
    else if (/CrOS/.test(ua)) os = "ChromeOS";
    else if (/Linux/.test(ua)) os = "Linux";
    var br = null;
    if (/Edg\//.test(ua)) br = "Microsoft Edge";
    else if (/OPR\/|Opera/.test(ua)) br = "Opera";
    else if (/CriOS/.test(ua)) br = "Chrome（iOS版）";
    else if (/FxiOS/.test(ua)) br = "Firefox（iOS版）";
    else if (/SamsungBrowser/.test(ua)) br = "Samsung Internet";
    else if (/Chrome\//.test(ua)) br = "Chrome";
    else if (/Firefox\//.test(ua)) br = "Firefox";
    else if (/Safari\//.test(ua)) br = "Safari";
    if (!os && !br) return null;
    return { guess: (os ? os + " で" : "") + (br ? " " + br + " を使っていますね" : "使っていますね"),
      why: "ブラウザの自己紹介文（User-Agent）から読み取りました" };
  }

  /* ---------- カード生成 ---------- */
  function buildCards(env) {
    var cards = [];
    var dev = guessDevice(env.hintsModel);
    cards.push({ id: "device", guess: dev.guess, why: dev.why, model: dev.name });

    var ob = guessOSBrowser();
    if (ob) cards.push({ id: "os", guess: ob.guess, why: ob.why });

    var dark = window.matchMedia && matchMedia("(prefers-color-scheme: dark)").matches;
    cards.push({ id: "theme",
      guess: dark ? "画面はダークモード派ですね" : "画面はライトモード派ですね",
      why: "端末の明暗設定が「" + (dark ? "ダーク" : "ライト") + "」になっていました" });

    var lang = (navigator.language || "").toLowerCase();
    var tz = "";
    try { tz = Intl.DateTimeFormat().resolvedOptions().timeZone || ""; } catch (e) {}
    if (lang.indexOf("ja") === 0 && tz === "Asia/Tokyo")
      cards.push({ id: "region", guess: "日本語設定で、日本時間の地域から見ていますね",
        why: "言語が日本語、タイムゾーンが Asia/Tokyo でした" });
    else if (lang)
      cards.push({ id: "region", guess: "言語設定は「" + navigator.language + "」" + (tz ? "、タイムゾーンは " + tz : "") + " ですね",
        why: "ブラウザの言語とタイムゾーン設定から読み取りました" });

    var conn = navigator.connection;
    if (conn && conn.effectiveType) {
      var label = { "4g": "4G相当の速い回線", "3g": "3G相当の回線", "2g": "2G相当のゆっくりした回線", "slow-2g": "かなりゆっくりした回線" }[conn.effectiveType] || conn.effectiveType;
      cards.push({ id: "conn", guess: "今の回線は " + label + " ですね",
        why: "回線の推定速度クラスが " + conn.effectiveType + (conn.downlink ? "（下り約" + conn.downlink + "Mbps）" : "") + " でした" });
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

    var touch = navigator.maxTouchPoints > 0;
    var portrait = screen.height >= screen.width;
    cards.push({ id: "touch",
      guess: touch ? "タッチ操作できる端末で、" + (portrait ? "縦向き" : "横向き") + "で見ていますね"
                   : "マウスやキーボードで操作していますね",
      why: touch ? "タッチポイントが " + navigator.maxTouchPoints + " 点検出されました" : "タッチ入力が検出されませんでした" });

    if (navigator.hardwareConcurrency)
      cards.push({ id: "cpu", guess: "CPUは " + navigator.hardwareConcurrency + " スレッド動く端末ですね",
        why: "ブラウザが申告する論理コア数です" });

    if (env.battery) {
      var pct = Math.round(env.battery.level * 100);
      cards.push({ id: "battery",
        guess: env.battery.charging ? "今、充電しながら見ていますね" : "バッテリーは残り" + pct + "%くらいですね",
        why: "バッテリー状態が" + (env.battery.charging ? "充電中" : "残量" + pct + "%") + "と申告されていました" });
    }

    if (window.matchMedia && matchMedia("(color-gamut: p3)").matches)
      cards.push({ id: "p3", guess: "色鮮やかな広色域（Display P3）対応の画面ですね",
        why: "画面の色域がP3対応と判定されました" });

    try {
      var games = JSON.parse(localStorage.getItem("blayce.nearest-station.games.v1") || "[]");
      var learn = JSON.parse(localStorage.getItem("blayce.nearest-station.learning.v1") || "[]");
      if ((games && games.length) || (learn && learn.length))
        cards.push({ id: "station", guess: "この研究所の「最寄駅当てゲーム」を遊んだことがありますね",
          why: "このブラウザにプレイ記録が残っていました（記録は端末の中だけにあります）" });
    } catch (e) {}

    var hour = new Date().getHours();
    if (hour >= 0 && hour < 5)
      cards.push({ id: "night", guess: "夜更かしして遊んでいますね", why: "今は深夜" + hour + "時台です" });
    else if (hour >= 5 && hour < 9)
      cards.push({ id: "morning", guess: "朝の時間に遊んでいますね", why: "今は朝" + hour + "時台です" });

    return cards;
  }

  /* ---------- 環境情報の取得（権限ダイアログなし） ---------- */
  function collectEnv() {
    var env = {};
    var jobs = [];
    if (navigator.userAgentData && navigator.userAgentData.getHighEntropyValues) {
      jobs.push(navigator.userAgentData.getHighEntropyValues(["model"]).then(function (v) {
        if (v && v.model) env.hintsModel = v.model;
      }).catch(function () {}));
    }
    if (navigator.getBattery) {
      jobs.push(navigator.getBattery().then(function (b) { env.battery = b; }).catch(function () {}));
    }
    jobs.push(fetch(WORKER + "/info", { credentials: "omit" }).then(function (r) {
      return r.ok ? r.json() : null;
    }).then(function (j) { if (j) env.net = j; }).catch(function () {}));
    var timeout = new Promise(function (res) { setTimeout(res, 2500); });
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
      '<p class="dg-lead">質問はしません。ブラウザがいつも公開している手がかりだけで、<br>あなたの端末や環境を言い当てにいきます。</p></div>' +
      '<button class="dg-btn" id="dg-start">当ててみて</button>' +
      '<div class="dg-notes"><b>使う手がかり</b><br>' +
      '画面サイズ・ブラウザの自己紹介・明暗設定・言語・回線の種類など、権限ダイアログなしで読める情報だけを使います。位置情報は使いません。<br>' +
      '回線事業者と地域の推測だけ、接続先サーバーが見るネットワーク情報を使います（表示のみで保存しません）。<br>' +
      '結果画面では、推測した機種名と当たり数だけを匿名で集計に送ります。</div>';
    document.getElementById("dg-start").addEventListener("click", function () {
      root.innerHTML = '<p class="dg-progress">手がかりを集めています……</p>';
      envPromise.then(function (env) { play(buildCards(env)); });
    });
  }

  function play(cards) {
    var miss = {};
    root.innerHTML =
      '<p class="dg-progress">推測がそろいました。違うものだけタップしてください（もう一度タップで取り消し）</p>' +
      '<div id="dg-cards"></div>' +
      '<button class="dg-btn" id="dg-done" style="display:none">答え合わせ</button>';
    var box = document.getElementById("dg-cards");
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
      }, 500 + i * 650);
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
