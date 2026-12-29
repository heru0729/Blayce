(function () {
  "use strict";
  var root = document.getElementById("dt-root");
  if (!root) return;

  // ---- story data -------------------------------------------------------
  // Owner: みなと (fictional). Truth: she left early to prepare a surprise
  // solo exhibition / announcement event for her friend そら, not a crime.
  var CLUES = {
    memo: "アイデアメモ:「12/30、そらに内緒で発表会。会場は下見済み」",
    photo: "写真: 会場の下見写真。看板には「そら生誕祭＆作品発表会」",
    history: "ブラウザ履歴: 会場予約・花束注文・引っ越し業者は「友達の引っ越し手伝い」検索",
    chat: "チャット: そらへの最後の送信は「30日、絶対空けといて」",
    calendar: "カレンダー: 12/30「本番（朝から会場入り）」、3/14「むぎの誕生日」",
    trash: "ゴミ箱: 消した下書きは退職届ではなく「発表会の挨拶文」の書き直し",
    secret: "ひみつメモ: 発表会の進行表と、そらへの手紙の下書き",
    hidden: "隠しフォルダ: そら宛ての招待状データ（完成版）",
    mail: "メール: 会場の予約確定と、花束の配送手配が12/30朝で確定している",
    budget: "書類の奥: 発表会の予算表。会場・花・ケーキ・印刷に自腹で積み立てていた",
    diary: "古いメモの奥: 去年の日記。「来年こそ、そらの作品をみんなに見せたい」",
    restored: "ゴミ箱から復元: 消したはずの手紙の下書き第1稿。気持ちが一番素直に書いてある",
    letter: "隠しフォルダの奥: パスワード付きの手紙完成版。合言葉は当日の日付だった",
    hanaya: "チャット（花屋）: 花束のメッセージカード文面を何度も相談していた"
  };
  var NEED = 10;
  var TOTAL = Object.keys(CLUES).length;
  var found = {};
  try { found = JSON.parse(localStorage.getItem("dt-clues") || "{}"); } catch (e) { found = {}; }

  var zTop = 10, winSeq = 0, openWins = {};
  var soundOn = false;
  try { soundOn = localStorage.getItem("dt-sound") === "1"; } catch (e) {}
  var usedApps = {};
  try { usedApps = JSON.parse(localStorage.getItem("dt-apps") || "{}"); } catch (e) {}
  var audioCtx = null;
  function beep(freq, dur, delay) {
    if (!soundOn) return;
    try {
      audioCtx = audioCtx || new (window.AudioContext || window.webkitAudioContext)();
      var t = audioCtx.currentTime + (delay || 0);
      var o = audioCtx.createOscillator(), g = audioCtx.createGain();
      o.type = "sine"; o.frequency.value = freq;
      g.gain.setValueAtTime(0.08, t); g.gain.exponentialRampToValueAtTime(0.001, t + dur);
      o.connect(g); g.connect(audioCtx.destination); o.start(t); o.stop(t + dur);
    } catch (e) {}
  }
  function markApp(id) {
    if (usedApps[id]) return; usedApps[id] = true;
    try { localStorage.setItem("dt-apps", JSON.stringify(usedApps)); } catch (e) {}
  }

  root.innerHTML =
    '<div class="dt-desktop" id="dt-desktop">' +
      '<div class="dt-progress" id="dt-progress"></div>' +
      '<div class="dt-icons" id="dt-icons"></div>' +
      '<div id="dt-wins"></div>' +
      '<div class="dt-toast" id="dt-toast"></div>' +
      '<div class="dt-taskbar">' +
        '<button class="dt-start" id="dt-start" type="button" aria-label="スタートメニュー">' +
        '<svg width="26" height="26" viewBox="0 0 48 48" aria-hidden="true">' +
        '<defs><linearGradient id="dt-lg" x1="0" y1="0" x2="1" y2="1">' +
        '<stop offset="0" stop-color="#fff"/><stop offset="1" stop-color="#fde68a"/></linearGradient></defs>' +
        '<path fill="url(#dt-lg)" d="M24 24c0-8 3-15 11-19-1 9-4 15-11 19z"/>' +
        '<path fill="url(#dt-lg)" opacity=".82" d="M24 24c8 0 15 3 19 11-9-1-15-4-19-11z"/>' +
        '<path fill="url(#dt-lg)" opacity=".64" d="M24 24c0 8-3 15-11 19 1-9 4-15 11-19z"/>' +
        '<path fill="url(#dt-lg)" opacity=".46" d="M24 24c-8 0-15-3-19-11 9 1 15 4 19 11z"/>' +
        '<circle cx="24" cy="24" r="3.4" fill="#fff"/></svg>スタート</button>' +
        '<div class="dt-tasks" id="dt-tasks"></div>' +
        '<button class="dt-tray" id="dt-bell" type="button" aria-label="通知">🔔</button>' +
        '<button class="dt-tray" id="dt-sound" type="button" aria-label="音のオンオフ"></button>' +
        '<div class="dt-clock" id="dt-clock"></div>' +
      '</div>' +
    '</div>';

  var desktop = document.getElementById("dt-desktop");
  var iconsEl = document.getElementById("dt-icons");
  var winsEl = document.getElementById("dt-wins");
  var tasksEl = document.getElementById("dt-tasks");
  var toastEl = document.getElementById("dt-toast");
  var progressEl = document.getElementById("dt-progress");

  function esc(s) { return String(s).replace(/[&<>"']/g, function (c) {
    return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]; }); }
  function toast(msg) {
    toastEl.textContent = msg; toastEl.classList.add("show");
    clearTimeout(toast._t); toast._t = setTimeout(function () { toastEl.classList.remove("show"); }, 2600);
  }
  function progress() {
    var n = Object.keys(found).length;
    progressEl.textContent = "🔎 手がかり " + n + " / " + TOTAL;
  }
  function addClue(key) {
    if (!CLUES[key] || found[key]) return;
    found[key] = true;
    try { localStorage.setItem("dt-clues", JSON.stringify(found)); } catch (e) {}
    progress(); beep(880, .18); beep(1320, .25, .12);
    toast("手がかりを入手！（" + Object.keys(found).length + "/" + TOTAL + "）");
    if (Object.keys(found).length >= NEED) setTimeout(function () {
      toast("手がかりが揃ってきた。スタートメニューから「推理する」ができるよ");
    }, 2800);
  }
  function clueBox(key) {
    return '<div class="dt-clue"><b>🔎 手がかり</b><br>' + esc(CLUES[key]) + "</div>";
  }
  var IMG = "/assets/game/dt-img/";
  function photo(file, alt, caption, tall) {
    return '<figure class="dt-photo' + (tall ? " tall" : "") + '"><img src="' + IMG + file +
      '" alt="' + esc(alt) + '" loading="lazy">' +
      (caption ? "<figcaption>" + esc(caption) + "</figcaption>" : "") + "</figure>";
  }
  function avatar(file, name) {
    return '<span class="who"><img class="dt-avatar" src="' + IMG + file + '" alt="">' + esc(name) + "</span>";
  }

  // ---- window manager ---------------------------------------------------
  function focusWin(id) {
    Object.keys(openWins).forEach(function (k) {
      openWins[k].task.classList.toggle("active", k === id);
    });
    if (openWins[id]) openWins[id].el.style.zIndex = ++zTop;
  }
  function closeWin(id) {
    var w = openWins[id]; if (!w) return; beep(440, .09);
    w.el.classList.add("closing");
    setTimeout(function () { w.el.remove(); w.task.remove(); delete openWins[id]; }, 160);
  }
  function openWin(id, title, icon, bodyHtml, onOpen) {
    if (openWins[id]) {
      openWins[id].el.classList.remove("minimized");
      focusWin(id); return openWins[id];
    }
    var el = document.createElement("section");
    el.className = "dt-window";
    var vw = desktop.clientWidth, vh = desktop.clientHeight;
    var w = Math.min(480, vw - 16);
    var off = (winSeq++ % 5) * 26;
    el.style.left = Math.max(8, Math.min(vw - w - 8, (vw - w) / 2 + off - 52)) + "px";
    el.style.top = Math.max(8, Math.min(vh - 220, 42 + off)) + "px";
    el.innerHTML =
      '<div class="dt-titlebar"><span aria-hidden="true">' + icon + "</span><b>" + esc(title) + "</b>" +
      '<button class="dt-wbtn" data-act="max" type="button" aria-label="最大化">□</button>' +
      '<button class="dt-wbtn" data-act="min" type="button" aria-label="最小化">−</button>' +
      '<button class="dt-wbtn close" data-act="close" type="button" aria-label="閉じる">✕</button></div>' +
      '<div class="dt-body">' + bodyHtml + "</div>";
    winsEl.appendChild(el); beep(740, .07);

    var task = document.createElement("button");
    task.type = "button"; task.className = "dt-task";
    task.textContent = icon + " " + title;
    task.addEventListener("click", function () {
      if (el.classList.contains("minimized")) { el.classList.remove("minimized"); focusWin(id); }
      else if (Number(el.style.zIndex) === zTop) el.classList.add("minimized");
      else focusWin(id);
    });
    tasksEl.appendChild(task);
    openWins[id] = { el: el, task: task };
    focusWin(id);

    el.addEventListener("pointerdown", function () { focusWin(id); });
    el.querySelector('[data-act="close"]').addEventListener("click", function () { closeWin(id); });
    el.querySelector('[data-act="min"]').addEventListener("click", function () { el.classList.add("minimized"); beep(520, .08); });
    function toggleMax() {
      if (el.classList.contains("dt-max")) {
        el.classList.remove("dt-max");
        el.style.left = el.dataset.px; el.style.top = el.dataset.py; el.style.width = "";
      } else {
        el.dataset.px = el.style.left; el.dataset.py = el.style.top;
        el.classList.add("dt-max"); el.style.left = "8px"; el.style.top = "8px";
      }
      beep(660, .08);
    }
    el.querySelector('[data-act="max"]').addEventListener("click", toggleMax);
    el.querySelector(".dt-titlebar").addEventListener("dblclick", function (e) {
      if (!e.target.closest(".dt-wbtn")) toggleMax();
    });

    // drag by titlebar
    var bar = el.querySelector(".dt-titlebar");
    bar.addEventListener("pointerdown", function (ev) {
      if (ev.target.closest(".dt-wbtn")) return;
      var sx = ev.clientX - el.offsetLeft, sy = ev.clientY - el.offsetTop;
      bar.setPointerCapture(ev.pointerId);
      function move(e) {
        var x = e.clientX - sx, y = e.clientY - sy;
        x = Math.max(-el.offsetWidth + 90, Math.min(desktop.clientWidth - 70, x));
        y = Math.max(0, Math.min(desktop.clientHeight - 110, y));
        el.style.left = x + "px"; el.style.top = y + "px";
      }
      function up() {
        if (el.offsetTop <= 2 && !el.classList.contains("dt-max")) {
          el.dataset.px = el.style.left; el.dataset.py = "42px";
          el.classList.add("dt-max"); el.style.left = "8px"; el.style.top = "8px";
          toast("窓を最大化したよ（タイトルバーをダブルクリックで戻る）");
        }
        bar.removeEventListener("pointermove", move);
        bar.removeEventListener("pointerup", up);
        bar.removeEventListener("pointercancel", up);
      }
      bar.addEventListener("pointermove", move);
      bar.addEventListener("pointerup", up);
      bar.addEventListener("pointercancel", up);
    });
    if (onOpen) onOpen(el.querySelector(".dt-body"));
    return openWins[id];
  }

  function folderHtml(items) {
    return '<div class="dt-filelist">' + items.map(function (it) {
      return '<button class="dt-file" type="button" data-open="' + it.id + '">' +
        '<span class="ic">' + it.icon + '</span><span class="lb">' + esc(it.label) + "</span></button>";
    }).join("") + "</div>";
  }
  function bindFiles(body) {
    body.querySelectorAll("[data-open]").forEach(function (b) {
      b.addEventListener("click", function () { openItem(b.getAttribute("data-open")); });
    });
  }

  // ---- contents ---------------------------------------------------------
  var ITEMS = {
    readme: { icon: "📄", label: "はじめに.txt", title: "はじめに.txt", body: function () {
      return "<h2>持ち主のみなとが、いない。</h2>" +
        "<p>友達のみなとの部屋に来たら、本人の姿がなく、PCだけが点きっぱなしだった。机には「探さないで」のメモが1枚。</p>" +
        "<p>デスクトップのファイルやアプリを自由に開いて、手がかりを集めよう。集まったら<b>スタートメニュー → 推理する</b>で真相に挑戦できる。</p>" +
        '<p class="muted">窓はドラッグで動かせる。右クリック（長押し）でデスクトップのメニューも開くよ。</p>';
    }},
    memoFolder: { icon: "🗂️", label: "メモ", title: "メモ", body: function () {
      return folderHtml([
        { id: "shopping", icon: "🛒", label: "買い物メモ.txt" },
        { id: "idea", icon: "💡", label: "アイデアメモ.txt" },
        { id: "cat", icon: "🐱", label: "むぎの記録.txt" },
        { id: "oldMemo", icon: "📦", label: "ふるいメモ" }
      ]);
    }, onOpen: bindFiles },
    shopping: { icon: "🛒", label: "買い物メモ", title: "買い物メモ.txt", body: function () {
      return "<p>・花束（白とピンク）<br>・風船 30個<br>・ケーキ予約の電話<br>・テープ、はさみ、延長コード<br>・そらの好きな紅茶</p>" +
        '<p class="muted">誰かのお祝いの準備みたいだ。</p>';
    }},
    idea: { icon: "💡", label: "アイデアメモ", title: "アイデアメモ.txt", clue: "memo", body: function () {
      return "<p><b>12/30、そらに内緒で発表会。</b></p>" +
        "<p>そらの作品と、わたしの作品を並べて展示する小さな会場を借りた。下見済み。当日は朝から会場入りして飾り付け。そらには「絶対空けといて」とだけ言ってある。</p>" +
        "<p>驚く顔が見たい。絶対に成功させる。</p>" + clueBox("memo");
    }},
    cat: { icon: "🐱", label: "むぎの記録", title: "むぎの記録.txt", body: function () {
      return "<p>うちの猫、むぎ。保護猫カフェから来た。</p><p>誕生日は3月14日で決めた。その日がうちに来た日だから。</p>" +
        '<p class="muted">パスワードはだいたい「名前＋誕生日」にする癖がある、と前に言っていた気がする。</p>';
    }},
    photoFolder: { icon: "🖼️", label: "写真", title: "写真", body: function () {
      return folderHtml([
        { id: "photoCat", icon: "🐱", label: "むぎ.jpg" },
        { id: "photoVenue", icon: "🏛️", label: "IMG_2041.jpg" },
        { id: "photoSea", icon: "🌊", label: "うみ.jpg" },
        { id: "photo2025", icon: "🗄️", label: "2025" }
      ]);
    }, onOpen: bindFiles },
    photoCat: { icon: "🐱", label: "むぎ.jpg", title: "むぎ.jpg", body: function () {
      return photo("cat.webp", "窓辺で眠る猫むぎ", "🐱 むぎ、窓辺でお昼寝") +
        "<p>キャプション:「むぎ 3/14で4歳。ケーキは猫用」</p>";
    }},
    photoVenue: { icon: "🏛️", label: "IMG_2041", title: "IMG_2041.jpg", clue: "photo", body: function () {
      return photo("venue.webp", "小さなギャラリーの入口", "🏛️ 小さなギャラリーの入口") +
        "<p>入口の看板を拡大すると――<b>「そら生誕祭＆作品発表会」</b>と書いてある。下見のときに撮った写真だ。</p>" + clueBox("photo");
    }},
    photoSea: { icon: "🌊", label: "うみ.jpg", title: "うみ.jpg", body: function () {
      return photo("sea.webp", "夏の海と砂浜", "🌊 夏の海") +
        '<p class="muted">そらと行った旅行の写真。関係なさそう。</p>';
    }},
    browser: { icon: "🌐", label: "ブラウザ履歴", title: "ブラウザ履歴", clue: "history", body: function () {
      return '<p class="crumb dt-crumb">履歴の項目を押すと、そのページを開ける</p><ul class="dt-hist">' +
        '<li><button type="button" data-open="venuePage"><b>ギャラリー 会場予約 12月30日</b><span>予約完了ページ</span></button></li>' +
        '<li><button type="button" data-open="flowerPage"><b>花束 当日配送 白 ピンク</b><span>注文確認</span></button></li>' +
        "<li><b>引っ越し業者 見積もり</b><span>検索メモ:「そらの引っ越し手伝い用」</span></li>" +
        "<li><b>猫用ケーキ 誕生日 3月</b><span>むぎ用らしい</span></li>" +
        "<li><b>サプライズ 成功させるコツ</b><span>何度も開いている</span></li></ul>" + clueBox("history");
    }, onOpen: bindFiles },
    chat: { icon: "💬", label: "チャット", title: "チャット", body: function () {
      return folderHtml([
        { id: "chatSora", icon: "🌌", label: "そら" },
        { id: "chatHanaya", icon: "💐", label: "花屋さん" },
        { id: "chatVenue", icon: "🏛️", label: "ギャラリー担当" }
      ]);
    }, onOpen: bindFiles },
    chatSora: { icon: "🌌", label: "そら", title: "チャット — そら", clue: "chat", body: function () {
      return '<div class="dt-chat">' +
        '<div class="dt-msg them">'+ avatar("avatar-sora.webp", "そら") +'最近なにしてるの？全然会えてない</div>' +
        '<div class="dt-msg me">'+ avatar("avatar-minato.webp", "みなと") +'ひみつ。でも悪いことじゃない</div>' +
        '<div class="dt-msg them">'+ avatar("avatar-sora.webp", "そら") +'えー、気になる</div>' +
        '<div class="dt-msg me">'+ avatar("avatar-minato.webp", "みなと") +'<b>30日、絶対空けといて。</b>朝から空けといて</div>' +
        '<div class="dt-msg them">'+ avatar("avatar-sora.webp", "そら") +'わかった、空けとく。楽しみにしてる</div>' +
        "</div>" + clueBox("chat");
    }},
    chatHanaya: { icon: "💐", label: "花屋さん", title: "チャット — 花屋さん", clue: "hanaya", body: function () {
      return '<div class="dt-chat">' +
        '<div class="dt-msg me">'+ avatar("avatar-minato.webp", "みなと") +'メッセージカード、「いつもありがとう」だけじゃ弱いですかね…</div>' +
        '<div class="dt-msg them">'+ avatar("avatar-hanaya.webp", "花屋さん") +'短い方が、気持ちは伝わりますよ</div>' +
        '<div class="dt-msg me">'+ avatar("avatar-minato.webp", "みなと") +'じゃあ「今日はあなたの日です」で。12/30の朝、会場へお願いします</div>' +
        '<div class="dt-msg them">'+ avatar("avatar-hanaya.webp", "花屋さん") +'承知しました。白とピンクで束ねますね</div>' +
        "</div>" + clueBox("hanaya");
    }},
    chatVenue: { icon: "🏛️", label: "ギャラリー", title: "チャット — ギャラリー担当", body: function () {
      return '<div class="dt-chat">' +
        '<div class="dt-msg them">'+ avatar("avatar-venue-staff.webp", "担当") +'12/30は9時から入館できます。飾り付けのテープは養生テープでお願いします</div>' +
        '<div class="dt-msg me">'+ avatar("avatar-minato.webp", "みなと") +'ありがとうございます。当日は本人を11時ごろ連れて行きます</div>' +
        "</div>";
    }},
    calendar: { icon: "📅", label: "カレンダー", title: "カレンダー", clue: "calendar", body: function () {
      return '<ul class="dt-hist">' +
        "<li><b>12/30 本番（朝から会場入り）</b><span>終日・場所: ギャラリー</span></li>" +
        "<li><b>12/29 飾り付けの買い出し</b><span>花束・風船・ケーキ予約</span></li>" +
        "<li><b>3/14 むぎの誕生日</b><span>毎年繰り返し</span></li></ul>" + clueBox("calendar");
    }},
    trash: { icon: "🗑️", label: "ゴミ箱", title: "ゴミ箱", body: function () {
      return folderHtml([
        { id: "trashDraft", icon: "📄", label: "挨拶文_下書き.txt" },
        { id: "trashLetter", icon: "✉️", label: "てがみ_第1稿.txt" }
      ]) + '<p class="muted" style="margin-top:10px">消されたファイルが残っている。開くと中身を読める。</p>';
    }, onOpen: bindFiles },
    trashDraft: { icon: "📄", label: "挨拶文", title: "挨拶文_下書き.txt", clue: "trash", body: function () {
      return "<p>「今日は来てくれてありがとう。そらと出会ってから――」</p>" +
        "<p>何度も書き直した跡がある。退職届でも別れの手紙でもなく、<b>発表会の挨拶文</b>の下書きだ。</p>" + clueBox("trash");
    }},
    secret: { icon: "🔒", label: "ひみつメモ", title: "ひみつメモ（パスワード付き）", body: function () {
      return "<p>🔒 このファイルはパスワードで保護されています。</p>" +
        '<p class="muted">ヒント: 持ち主の癖は、どこかのメモに書いてあった。</p>' +
        '<input class="dt-input" id="dt-pw" type="text" placeholder="パスワード" autocomplete="off">' +
        '<p style="margin-top:12px"><button class="dt-btn" id="dt-pw-btn" type="button">開く</button></p>' +
        '<p class="muted" id="dt-pw-msg"></p>';
    }, onOpen: function (body) {
      var input = body.querySelector("#dt-pw"), btn = body.querySelector("#dt-pw-btn"),
          msg = body.querySelector("#dt-pw-msg");
      function tryOpen() {
        var v = input.value.trim().toLowerCase().replace(/[\s\-_/]/g, "");
        if (["むぎ0314", "mugi0314", "むぎ314", "mugi314"].indexOf(v) >= 0) {
          body.innerHTML = "<h2>ひみつメモ</h2>" +
            "<p><b>発表会 進行表</b><br>9:00 会場入り・飾り付け<br>11:00 そらを迎えに行く（目隠し）<br>11:30 サプライズ開始<br>12:00 挨拶と作品紹介</p>" +
            "<p>そらへの手紙の下書きも入っていた。「いつもありがとう。今日はあなたの日です」</p>" + clueBox("secret");
          addClue("secret");
        } else {
          msg.textContent = "パスワードが違うみたい。猫の名前と誕生日、組み合わせは…？";
          input.classList.remove("dt-shake"); void input.offsetWidth;
        }
      }
      btn.addEventListener("click", tryOpen);
      input.addEventListener("keydown", function (e) { if (e.key === "Enter") tryOpen(); });
    }},
    hiddenFolder: { icon: "📁", label: ".かくしもの", title: ".かくしもの", body: function () {
      return '<p class="dt-crumb">.かくしもの</p>' + folderHtml([
        { id: "invite", icon: "💌", label: "招待状_完成版.png" },
        { id: "worksFolder", icon: "🎨", label: "さくひん" }
      ]);
    }, onOpen: bindFiles },
    invite: { icon: "💌", label: "招待状", title: "招待状_完成版.png", clue: "hidden", body: function () {
      return '<figure class="dt-photo tall"><img src="' + IMG + 'invite.webp" alt="招待状のデザイン">' +
        '<figcaption class="dt-card-text"><b>そら生誕祭<br>＆作品発表会</b><span>12月30日 11:30<br>小さなギャラリー</span></figcaption></figure>' +
        "<p>完成版の招待状データ。宛名は<b>そら</b>、日付は12月30日、場所は下見写真のギャラリー。</p>" + clueBox("hidden");
    }},
    oldMemo: { icon: "📦", label: "ふるいメモ", title: "ふるいメモ", body: function () {
      return '<p class="dt-crumb">メモ / ふるいメモ</p>' + folderHtml([
        { id: "old2025", icon: "🗄️", label: "2025" },
        { id: "recipe", icon: "🍳", label: "レシピ.txt" }
      ]);
    }, onOpen: bindFiles },
    old2025: { icon: "🗄️", label: "2025", title: "2025", body: function () {
      return '<p class="dt-crumb">メモ / ふるいメモ / 2025</p>' + folderHtml([
        { id: "diary", icon: "📔", label: "にっき_12月.txt" }
      ]);
    }, onOpen: bindFiles },
    diary: { icon: "📔", label: "にっき", title: "にっき_12月.txt", clue: "diary", body: function () {
      return "<p>そらの作品、もっとたくさんの人に見てほしい。本人は「わたしなんて」って言うけど、絶対ちがう。</p>" +
        "<p><b>来年こそ、そらの作品をみんなに見せたい。</b>小さくてもいい、会場を借りて、ちゃんと展示したい。</p>" + clueBox("diary");
    }},
    recipe: { icon: "🍳", label: "レシピ", title: "レシピ.txt", body: function () {
      return "<p>紅茶のシフォンケーキ。そらの好物。30日にも焼いていく。</p>";
    }},
    photo2025: { icon: "🗄️", label: "2025", title: "写真 / 2025", body: function () {
      return '<p class="dt-crumb">写真 / 2025</p>' + folderHtml([
        { id: "photoWork", icon: "🎨", label: "そらの作品.jpg" },
        { id: "photoRoom", icon: "🛋️", label: "へや.jpg" }
      ]);
    }, onOpen: bindFiles },
    photoWork: { icon: "🎨", label: "そらの作品", title: "そらの作品.jpg", body: function () {
      return photo("work.webp", "壁いっぱいに貼られたそらの作品", "🎨 そらの作品、壁いっぱい") +
        "<p>キャプション:「これを、みんなに見せたい」</p>";
    }},
    photoRoom: { icon: "🛋️", label: "へや", title: "へや.jpg", body: function () {
      return photo("room.webp", "風船とガーランドで飾り付けした部屋", "🛋️ 飾り付けの練習をした部屋") +
        '<p class="muted">壁にテープの跡。練習していたみたい。</p>';
    }},
    venuePage: { icon: "🏛️", label: "予約完了", title: "ギャラリー予約完了", body: function () {
      return "<h2>ご予約が確定しました</h2><p>12月30日 9:00〜15:00<br>小さなギャラリー 全室<br>用途: 作品発表会</p>" +
        '<p class="muted">キャンセルは前日まで無料、と書いてある。逃げる気配はない。</p>';
    }},
    flowerPage: { icon: "💐", label: "花束注文", title: "花束 注文確認", body: function () {
      return photo("cake.webp", "白とピンクの花束とホールケーキ", "💐 白とピンクの花束") +
        "<h2>ご注文ありがとうございます</h2><p>白とピンクの花束<br>12月30日 朝、ギャラリーへ配送<br>カード:「今日はあなたの日です」</p>";
    }},
    mail: { icon: "✉️", label: "メール", title: "メール", body: function () {
      return '<ul class="dt-hist">' +
        '<li><button type="button" data-open="mailVenue"><b>【予約確定】12/30 ギャラリーご利用</b><span>ギャラリー事務局</span></button></li>' +
        '<li><button type="button" data-open="mailCake"><b>ケーキのご予約を承りました</b><span>洋菓子店</span></button></li>' +
        "<li><b>むぎのワクチン接種のお知らせ</b><span>動物病院</span></li></ul>";
    }, onOpen: bindFiles },
    mailVenue: { icon: "✉️", label: "予約確定", title: "【予約確定】12/30 ギャラリー", clue: "mail", body: function () {
      return "<p>みなと様<br>12月30日 9時からのご利用が確定いたしました。当日は朝から飾り付けが可能です。</p>" +
        "<p>花束の配送も同日朝で手配済みとの連絡を受けております。</p>" + clueBox("mail");
    }},
    mailCake: { icon: "🎂", label: "ケーキ予約", title: "ケーキのご予約", body: function () {
      return photo("cake.webp", "いちごのホールケーキと花束", "🎂 ホールケーキ") +
        "<p>12月30日 10時受け取り。ホールケーキ、プレートの文字は「そら生誕祭」。</p>";
    }},
    docsFolder: { icon: "📂", label: "書類", title: "書類", body: function () {
      return folderHtml([
        { id: "workFolder", icon: "💼", label: "しごと" },
        { id: "planFolder", icon: "🗓️", label: "けいかく" }
      ]);
    }, onOpen: bindFiles },
    workFolder: { icon: "💼", label: "しごと", title: "しごと", body: function () {
      return '<p class="dt-crumb">書類 / しごと</p>' + folderHtml([
        { id: "work2026", icon: "🗄️", label: "2026" }
      ]);
    }, onOpen: bindFiles },
    work2026: { icon: "🗄️", label: "2026", title: "2026", body: function () {
      return '<p class="dt-crumb">書類 / しごと / 2026</p>' + folderHtml([
        { id: "budget", icon: "📊", label: "よさん表.xlsx" },
        { id: "shift", icon: "🕐", label: "シフト.txt" }
      ]);
    }, onOpen: bindFiles },
    budget: { icon: "📊", label: "よさん表", title: "よさん表.xlsx", clue: "budget", body: function () {
      return '<table class="dt-table"><tr><th>項目</th><th>金額</th></tr>' +
        "<tr><td>会場費</td><td>18,000円</td></tr><tr><td>花束</td><td>5,500円</td></tr>" +
        "<tr><td>ケーキ</td><td>4,800円</td></tr><tr><td>招待状印刷</td><td>2,300円</td></tr>" +
        "<tr><td><b>積み立て合計</b></td><td><b>30,600円（達成）</b></td></tr></table>" +
        "<p>毎月少しずつ積み立てていた記録だ。</p>" + clueBox("budget");
    }},
    shift: { icon: "🕐", label: "シフト", title: "シフト.txt", body: function () {
      return "<p>12/30は有休取得済み。12/29は早上がり。</p>";
    }},
    planFolder: { icon: "🗓️", label: "けいかく", title: "けいかく", body: function () {
      return '<p class="dt-crumb">書類 / けいかく</p>' + folderHtml([
        { id: "checklist", icon: "✅", label: "チェックリスト.txt" }
      ]);
    }, onOpen: bindFiles },
    checklist: { icon: "✅", label: "チェック", title: "チェックリスト.txt", body: function () {
      return "<p>☑ 会場予約<br>☑ 花束<br>☑ ケーキ<br>☑ 招待状<br>☑ そらの予定を押さえる<br>☐ 当日、泣かない</p>";
    }},
    trashLetter: { icon: "✉️", label: "てがみ第1稿", title: "てがみ_第1稿.txt（ゴミ箱）", body: function () {
      return "<p>消された手紙の下書き。復元すると読めるようになる。</p>" +
        '<p><button class="dt-btn" id="dt-restore" type="button">復元して読む</button></p>';
    }, onOpen: function (body) {
      var b = body.querySelector("#dt-restore");
      if (b) b.addEventListener("click", function () {
        body.innerHTML = "<h2>てがみ_第1稿（復元済み）</h2>" +
          "<p>「そらへ。あなたの作品が大好きです。だから今日、みんなに見てもらう場所を作りました。怒らないでね」</p>" +
          "<p>恥ずかしくて消したのだろう。一番素直な文章だ。</p>" + clueBox("restored");
        addClue("restored");
      });
    }},
    worksFolder: { icon: "🎨", label: "さくひん", title: "さくひん", body: function () {
      return '<p class="dt-crumb">.かくしもの / さくひん</p>' + folderHtml([
        { id: "letterLocked", icon: "🔐", label: "てがみ_完成版.txt" },
        { id: "poster", icon: "🖼️", label: "ポスター.png" }
      ]);
    }, onOpen: bindFiles },
    poster: { icon: "🖼️", label: "ポスター", title: "ポスター.png", body: function () {
      return '<figure class="dt-photo tall"><img src="' + IMG + 'poster.webp" alt="発表会ポスターのデザイン">' +
        '<figcaption class="dt-card-text"><b>そら生誕祭<br>＆作品発表会</b><span>12/30</span></figcaption></figure>';
    }},
    letterLocked: { icon: "🔐", label: "てがみ完成版", title: "てがみ_完成版（パスワード付き）", body: function () {
      return "<p>🔐 もう一つの鍵。今度は<b>当日の日付</b>が合言葉らしい。</p>" +
        '<input class="dt-input" id="dt-pw2" type="text" placeholder="パスワード（数字4桁）" autocomplete="off" inputmode="numeric">' +
        '<p style="margin-top:12px"><button class="dt-btn" id="dt-pw2-btn" type="button">開く</button></p>' +
        '<p class="muted" id="dt-pw2-msg"></p>';
    }, onOpen: function (body) {
      var input = body.querySelector("#dt-pw2"), btn = body.querySelector("#dt-pw2-btn"),
          msg = body.querySelector("#dt-pw2-msg");
      function tryOpen() {
        var v = input.value.trim().replace(/[^0-9]/g, "");
        if (v === "1230") {
          body.innerHTML = "<h2>てがみ_完成版</h2>" +
            "<p>「そらへ。今日はあなたの日です。あなたの作品を、みんなに見てほしかった。それだけです。――みなと」</p>" + clueBox("letter");
          addClue("letter");
        } else msg.textContent = "違うみたい。発表会の日付は…？";
      }
      btn.addEventListener("click", tryOpen);
      input.addEventListener("keydown", function (e) { if (e.key === "Enter") tryOpen(); });
    }},

    calc: { icon: "🧮", label: "電卓", title: "電卓", body: function () {
      return '<div class="dt-calc"><div class="dt-calc-disp" id="dt-calc-disp">0</div><div class="dt-calc-keys">' +
        ["C","(",")","÷","7","8","9","×","4","5","6","−","1","2","3","+","0",".","⌫","="].map(function(k){
          return '<button type="button" data-k="'+k+'">'+k+'</button>'; }).join("") + "</div></div>";
    }, onOpen: function (body) {
      markApp("calc");
      var disp = body.querySelector("#dt-calc-disp"), expr = "";
      body.querySelectorAll("[data-k]").forEach(function (b) {
        b.addEventListener("click", function () {
          var k = b.getAttribute("data-k"); beep(980, .04);
          if (k === "C") expr = "";
          else if (k === "⌫") expr = expr.slice(0, -1);
          else if (k === "=") {
            try {
              var js = expr.replace(/×/g,"*").replace(/÷/g,"/").replace(/−/g,"-");
              if (!/^[0-9+\-*/(). ]+$/.test(js)) throw 0;
              var v = Function('"use strict";return(' + js + ")")();
              expr = String(Math.round(v * 1e10) / 1e10); beep(1180, .12);
            } catch (e) { disp.textContent = "エラー"; expr = ""; return; }
          } else expr += k;
          disp.textContent = expr || "0";
        });
      });
    }},
    notepad: { icon: "📝", label: "メモ帳", title: "メモ帳（自分のメモ）", body: function () {
      var v = ""; try { v = localStorage.getItem("dt-notepad") || ""; } catch (e) {}
      return '<textarea class="dt-notepad" id="dt-notepad" placeholder="推理メモを書こう。自動で保存されるよ">' + esc(v) + "</textarea>" +
        '<p class="muted" id="dt-notepad-msg">この端末にだけ保存されます</p>';
    }, onOpen: function (body) {
      markApp("notepad");
      var ta = body.querySelector("#dt-notepad"), msg = body.querySelector("#dt-notepad-msg");
      ta.addEventListener("input", function () {
        try { localStorage.setItem("dt-notepad", ta.value); } catch (e) {}
        msg.textContent = "保存したよ（" + ta.value.length + "文字）";
      });
    }},
    paint: { icon: "🎨", label: "ペイント", title: "ペイント", body: function () {
      return '<div class="dt-paint-tools">' +
        ["#1f2430","#ef4444","#f59e0b","#22c55e","#3b82f6","#a855f7","#ec4899"].map(function(c,i){
          return '<button type="button" class="dt-color'+(i===0?" sel":"")+'" data-c="'+c+'" style="background:'+c+'" aria-label="色"></button>'; }).join("") +
        '<button type="button" class="dt-btn ghost" id="dt-paint-clear">消す</button>' +
        '<a class="dt-btn" id="dt-paint-save" download="paint.png">保存</a></div>' +
        '<canvas class="dt-paint" id="dt-paint" width="640" height="440"></canvas>';
    }, onOpen: function (body) {
      markApp("paint");
      var cv = body.querySelector("#dt-paint"), ctx = cv.getContext("2d");
      if (!ctx) return;
      ctx.fillStyle = "#ffffff"; ctx.fillRect(0,0,cv.width,cv.height);
      ctx.lineCap = "round"; ctx.lineJoin = "round"; ctx.lineWidth = 7; ctx.strokeStyle = "#1f2430";
      var drawing = false, last = null;
      function pos(e) { var r = cv.getBoundingClientRect();
        return { x: (e.clientX-r.left)*cv.width/r.width, y: (e.clientY-r.top)*cv.height/r.height }; }
      cv.addEventListener("pointerdown", function(e){ drawing=true; last=pos(e); cv.setPointerCapture(e.pointerId); });
      cv.addEventListener("pointermove", function(e){ if(!drawing) return; var p=pos(e);
        ctx.beginPath(); ctx.moveTo(last.x,last.y); ctx.lineTo(p.x,p.y); ctx.stroke(); last=p; });
      ["pointerup","pointercancel"].forEach(function(t){ cv.addEventListener(t,function(){drawing=false;}); });
      body.querySelectorAll(".dt-color").forEach(function(b){ b.addEventListener("click",function(){
        ctx.strokeStyle=b.getAttribute("data-c");
        body.querySelectorAll(".dt-color").forEach(function(x){x.classList.remove("sel");}); b.classList.add("sel"); }); });
      body.querySelector("#dt-paint-clear").addEventListener("click",function(){
        ctx.fillStyle="#ffffff"; ctx.fillRect(0,0,cv.width,cv.height); });
      body.querySelector("#dt-paint-save").addEventListener("click",function(){
        this.href = cv.toDataURL("image/png"); });
    }},
    clockApp: { icon: "🕐", label: "時計", title: "時計", body: function () {
      return '<div class="dt-clockapp"><div class="dt-clockapp-time" id="dt-clockapp-time">--:--:--</div>' +
        '<div class="dt-clockapp-date" id="dt-clockapp-date"></div>' +
        '<p><button class="dt-btn" id="dt-stopwatch" type="button">ストップウォッチ開始</button></p>' +
        '<div class="dt-clockapp-sw" id="dt-sw">0.0秒</div></div>';
    }, onOpen: function (body) {
      markApp("clockApp");
      var tEl = body.querySelector("#dt-clockapp-time"), dEl = body.querySelector("#dt-clockapp-date");
      function tick2(){ if(!document.body.contains(tEl)) return; var d=new Date();
        tEl.textContent=[d.getHours(),d.getMinutes(),d.getSeconds()].map(function(n){return String(n).padStart(2,"0");}).join(":");
        dEl.textContent=d.getFullYear()+"年"+(d.getMonth()+1)+"月"+d.getDate()+"日";
        setTimeout(tick2,500); }
      tick2();
      var swBtn=body.querySelector("#dt-stopwatch"), swEl=body.querySelector("#dt-sw"), start=0, timer=null;
      swBtn.addEventListener("click",function(){
        if(timer){ clearInterval(timer); timer=null; swBtn.textContent="ストップウォッチ開始"; }
        else { start=Date.now(); swBtn.textContent="止める";
          timer=setInterval(function(){ swEl.textContent=((Date.now()-start)/1000).toFixed(1)+"秒"; },100); }
      });
    }},
    search: { icon: "🔍", label: "ファイル検索", title: "ファイル検索", body: function () {
      return '<input class="dt-input" id="dt-search" type="search" placeholder="ファイル名で検索（例: 写真、メモ、手紙）">' +
        '<div id="dt-search-results" style="margin-top:10px"></div>';
    }, onOpen: function (body) {
      markApp("search");
      var input=body.querySelector("#dt-search"), res=body.querySelector("#dt-search-results");
      function render(){
        var q=input.value.trim();
        var ids=Object.keys(ITEMS).filter(function(id){
          return id!=="search" && (!q || ITEMS[id].label.indexOf(q)>=0 || ITEMS[id].title.indexOf(q)>=0); });
        res.innerHTML = ids.length ? folderHtml(ids.map(function(id){
          return {id:id, icon:ITEMS[id].icon, label:ITEMS[id].label}; }))
          : '<p class="muted">見つからなかった。隠しファイルは検索に出ないよ。</p>';
        bindFiles(res);
      }
      input.addEventListener("input",render); render();
    }},
    notes: { icon: "🔎", label: "手がかりノート", title: "手がかりノート", body: function () {
      var keys = Object.keys(CLUES).filter(function (k) { return found[k]; });
      if (!keys.length) return "<p>まだ手がかりがない。デスクトップのアイコンを開いてみよう。</p>";
      var badges = [];
      if (keys.length >= 1) badges.push("🔎 初めての手がかり");
      if (keys.length >= 7) badges.push("🗂️ 半分まで掘った");
      if (keys.length >= NEED) badges.push("🧠 推理できる");
      if (keys.length >= TOTAL) badges.push("🏆 全手がかり制覇");
      if (found.secret) badges.push("🔓 パスワード突破");
      if (found.hidden) badges.push("👀 隠しファイル発見");
      if (found.restored) badges.push("♻️ ゴミ箱から復元");
      if (Object.keys(usedApps).length >= 3) badges.push("🖥️ アプリ使い");
      return "<p><b>集めた手がかり（" + keys.length + "/" + TOTAL + "）</b></p>" +
        (badges.length ? '<p class="dt-badges">' + badges.map(function(b){return "<span>"+esc(b)+"</span>";}).join("") + "</p>" : "") +
        '<p><button class="dt-btn ghost" id="dt-hint" type="button">💡 ヒント</button></p><p class="muted" id="dt-hint-msg"></p><ul>' +
        keys.map(function (k) { return "<li>" + esc(CLUES[k]) + "</li>"; }).join("") + "</ul>" +
        (keys.length >= NEED
          ? '<p><button class="dt-btn" data-open="quiz" type="button">推理する</button></p>'
          : '<p class="muted">あと' + (NEED - keys.length) + "個集まると推理できる。</p>");
    }, onOpen: function (body) {
      bindFiles(body);
      var hb = body.querySelector("#dt-hint");
      if (hb) hb.addEventListener("click", function () {
        var HINTS = {
          memo: "メモフォルダのアイデアメモを開いてみよう",
          photo: "写真フォルダに、会場の下見写真がある",
          history: "ブラウザ履歴を見てみよう",
          chat: "チャットで、そらとのやり取りを読もう",
          calendar: "カレンダーに当日の予定がある",
          trash: "ゴミ箱の中身を開いてみよう",
          secret: "ひみつメモの鍵は、猫の名前と誕生日。むぎの記録に書いてある",
          hidden: "デスクトップを右クリック（長押し）すると…",
          mail: "メールアプリの予約確定メールを読もう",
          budget: "書類の奥深く、しごと→2026の中",
          diary: "メモ→ふるいメモ→2025の奥",
          restored: "ゴミ箱の手紙は、復元すると読める",
          letter: "隠しフォルダ→さくひんの奥。合言葉は当日の日付",
          hanaya: "チャットで花屋さんとの相談を読もう"
        };
        var next = Object.keys(CLUES).filter(function(k){ return !found[k]; })[0];
        body.querySelector("#dt-hint-msg").textContent = next
          ? "ヒント: " + HINTS[next] : "全部見つけた！推理しよう";
        beep(1040, .1);
      });
    } }
  };

  function openItem(id) {
    if (id === "quiz") return openQuiz();
    var it = ITEMS[id]; if (!it) return;
    openWin(id, it.title, it.icon, it.body(), it.onOpen);
    if (it.clue) addClue(it.clue);
  }

  // ---- quiz / clear -----------------------------------------------------
  var QUIZ = [
    { q: "みなとは今、どこにいる？", choices: ["引っ越しして姿を消した", "発表会の準備で会場にいる", "旅行に出かけた"], answer: 1 },
    { q: "12月30日に何が起きる？", choices: ["そらへのサプライズ発表会", "みなとの退職パーティー", "むぎの誕生日会"], answer: 0 },
    { q: "「探さないで」のメモの意味は？", choices: ["もう会いたくない", "サプライズを内緒にしたい", "事件に巻き込まれた"], answer: 1 },
    { q: "この計画はいつから始まっていた？", choices: ["昨日の思いつき", "去年の日記の頃から", "そらに頼まれて"], answer: 1 }
  ];
  function openQuiz() {
    var n = Object.keys(found).length;
    if (n < NEED) { toast("手がかりがあと" + (NEED - n) + "個必要だよ"); openItem("notes"); return; }
    var step = 0;
    var w = openWin("quiz", "推理する", "🧠", "");
    function render() {
      var body = w.el.querySelector(".dt-body");
      if (step >= QUIZ.length) return renderClear(body);
      var item = QUIZ[step];
      body.innerHTML = '<p class="muted">推理 ' + (step + 1) + " / " + QUIZ.length + "</p>" +
        '<p class="dt-quiz-q">' + esc(item.q) + "</p>" +
        item.choices.map(function (c, i) {
          return '<button class="dt-choice" type="button" data-i="' + i + '">' + esc(c) + "</button>";
        }).join("");
      body.querySelectorAll(".dt-choice").forEach(function (b) {
        b.addEventListener("click", function () {
          var i = Number(b.getAttribute("data-i"));
          if (i === item.answer) {
            b.classList.add("right");
            setTimeout(function () { step++; render(); }, 450);
          } else {
            b.classList.add("wrong");
            toast("うーん、手がかりと合わない…");
          }
        });
      });
    }
    function renderClear(body) {
      var total = Object.keys(found).length;
      var shareText = "デスクトップ探検クリア！手がかり" + total + "/" + TOTAL +
        "個で、消えた持ち主の真相に辿り着いた。 #デスクトップ探検 #ブラウザゲーム";
      var shareUrl = "https://twitter.com/intent/tweet?text=" + encodeURIComponent(shareText) +
        "&url=" + encodeURIComponent("https://blayce.f5.si/ja/game-lab/desktop-tanken/");
      body.innerHTML = '<div class="dt-clear"><img class="dt-clear-img" src="' + IMG + 'cat.webp" alt="窓辺で眠る猫むぎ"><div class="big">🎉</div>' +
        "<h2>真相に辿り着いた！</h2>" +
        "<p>みなとは消えたのではなく、そらへのサプライズ発表会の準備で朝から会場入りしていた。「探さないで」は、驚かせたい一心の内緒だった。</p>" +
        "<p>集めた手がかり: <b>" + total + " / " + TOTAL + "</b>" +
        (total < TOTAL ? "<br>まだ見つけていない手がかりがあるみたい。右クリックメニューも試してみて。" : "<br>全部見つけた。完璧な探検！") + "</p>" +
        '<p><a class="dt-btn" href="' + shareUrl + '" target="_blank" rel="noopener">Xでシェア</a> ' +
        '<button class="dt-btn ghost" id="dt-again" type="button">もう一度探検する</button></p></div>';
      body.querySelector("#dt-again").addEventListener("click", function () {
        found = {};
        try { localStorage.removeItem("dt-clues"); } catch (e) {}
        progress(); closeWin("quiz"); toast("手がかりをリセットしたよ");
      });
    }
    render();
  }

  // ---- desktop icons ----------------------------------------------------
  var ICONS = ["readme", "memoFolder", "photoFolder", "docsFolder", "browser", "chat",
               "mail", "calendar", "secret", "trash", "notes",
               "calc", "notepad", "paint", "clockApp", "search"];
  ICONS.forEach(function (id) {
    var it = ITEMS[id];
    var b = document.createElement("button");
    b.type = "button"; b.className = "dt-icon";
    b.innerHTML = '<span class="ic">' + it.icon + '</span><span class="lb">' + esc(it.label) + "</span>";
    b.addEventListener("click", function () { openItem(id); });
    iconsEl.appendChild(b);
  });
  var hiddenBtn = document.createElement("button");
  hiddenBtn.type = "button"; hiddenBtn.className = "dt-icon dt-hidden-icon";
  hiddenBtn.innerHTML = '<span class="ic">📁</span><span class="lb">.かくしもの</span>';
  hiddenBtn.addEventListener("click", function () { openItem("hiddenFolder"); });
  iconsEl.appendChild(hiddenBtn);

  // ---- menus ------------------------------------------------------------
  var menuEl = null;
  function closeMenu() { if (menuEl) { menuEl.remove(); menuEl = null; } }
  function showMenu(html, x, y, cls) {
    closeMenu();
    menuEl = document.createElement("div");
    menuEl.className = "dt-menu " + (cls || "");
    menuEl.innerHTML = html;
    desktop.appendChild(menuEl);
    var mw = menuEl.offsetWidth, mh = menuEl.offsetHeight;
    menuEl.style.left = Math.max(6, Math.min(x, desktop.clientWidth - mw - 6)) + "px";
    menuEl.style.top = Math.max(6, Math.min(y, desktop.clientHeight - mh - 6)) + "px";
    menuEl.addEventListener("pointerdown", function (e) { e.stopPropagation(); });
    return menuEl;
  }
  desktop.addEventListener("pointerdown", function (e) {
    if (menuEl && !menuEl.contains(e.target)) closeMenu();
  });

  var wallpaper = 0;
  desktop.addEventListener("contextmenu", function (e) {
    if (e.target.closest(".dt-window") || e.target.closest(".dt-taskbar")) return;
    e.preventDefault();
    var showing = desktop.classList.contains("dt-show-hidden");
    var m = showMenu(
      '<button type="button" data-m="wall">🖼️ 壁紙を変更</button>' +
      '<button type="button" data-m="hidden">' + (showing ? "🙈 隠しファイルを隠す" : "👀 隠しファイルを表示") + "</button>" +
      '<button type="button" data-m="notes">🔎 手がかりノート</button>' +
      '<button type="button" data-m="search">🔍 ファイル検索</button>' +
      '<button type="button" data-m="arrange">🪟 窓を整列</button>' +
      '<button type="button" data-m="closeall">✕ 窓を全部閉じる</button>' +
      '<button type="button" data-m="sound">' + (soundOn ? "🔇 音をオフ" : "🔊 音をオン") + "</button>" +
      '<button type="button" data-m="lock">🔒 ロック</button>',
      e.clientX - desktop.getBoundingClientRect().left,
      e.clientY - desktop.getBoundingClientRect().top);
    m.querySelectorAll("button").forEach(function (b) {
      b.addEventListener("click", function () {
        var act = b.getAttribute("data-m"); closeMenu();
        if (act === "wall") {
          wallpaper = (wallpaper + 1) % 3;
          desktop.classList.remove("wp2", "wp3");
          if (wallpaper) desktop.classList.add("wp" + (wallpaper + 1));
          toast("壁紙を変えたよ");
        } else if (act === "hidden") {
          desktop.classList.toggle("dt-show-hidden");
          toast(desktop.classList.contains("dt-show-hidden")
            ? "隠しファイルを表示した" : "隠しファイルを隠した");
        } else if (act === "notes") openItem("notes");
        else if (act === "search") openItem("search");
        else if (act === "arrange") {
          var i = 0;
          Object.keys(openWins).forEach(function (k) {
            var el = openWins[k].el; el.classList.remove("dt-max","minimized");
            el.style.left = (24 + i * 34) + "px"; el.style.top = (24 + i * 30) + "px";
            el.style.zIndex = ++zTop; i++;
          });
          toast(i ? "窓を整列したよ" : "開いている窓がないよ");
        }
        else if (act === "closeall") {
          Object.keys(openWins).slice().forEach(closeWin); toast("全部閉じたよ");
        }
        else if (act === "sound") setSound(!soundOn);
        else if (act === "lock") showLock();
      });
    });
  });
  // long-press = context menu on touch
  var pressTimer = null;
  desktop.addEventListener("pointerdown", function (e) {
    if (e.pointerType !== "touch") return;
    if (e.target.closest(".dt-window,.dt-taskbar,.dt-icon,.dt-menu")) return;
    pressTimer = setTimeout(function () {
      desktop.dispatchEvent(new MouseEvent("contextmenu",
        { bubbles: true, cancelable: true, clientX: e.clientX, clientY: e.clientY }));
    }, 550);
  });
  ["pointerup", "pointermove", "pointercancel"].forEach(function (t) {
    desktop.addEventListener(t, function () { clearTimeout(pressTimer); });
  });

  document.getElementById("dt-start").addEventListener("click", function () {
    if (menuEl && menuEl.classList.contains("dt-startmenu")) { closeMenu(); return; }
    var n = Object.keys(found).length;
    var m = showMenu(
      '<h3 class="dt-user"><img class="dt-avatar big" src="' + IMG + 'avatar-minato.webp" alt="">みなとのPC</h3>' +
      '<button type="button" data-s="notes">🔎 手がかりノート（' + n + "/" + TOTAL + "）</button>" +
      '<button type="button" data-s="quiz">🧠 推理する' + (n < NEED ? "（手がかりあと" + (NEED - n) + "個）" : "") + "</button>" +
      '<button type="button" data-s="readme">📄 はじめに.txt</button>' +
      '<button type="button" data-s="search">🔍 ファイル検索</button>' +
      '<button type="button" data-s="calc">🧮 電卓</button>' +
      '<button type="button" data-s="notepad">📝 メモ帳</button>' +
      '<button type="button" data-s="paint">🎨 ペイント</button>' +
      '<button type="button" data-s="lock">🔒 ロック</button>' +
      '<button type="button" data-s="reset">↺ 最初からやり直す</button>',
      10, desktop.clientHeight - 280, "dt-startmenu");
    m.style.top = ""; m.style.bottom = "76px";
    m.querySelectorAll("button").forEach(function (b) {
      b.addEventListener("click", function () {
        var act = b.getAttribute("data-s"); closeMenu();
        if (act === "reset") {
          found = {};
          try { localStorage.removeItem("dt-clues"); } catch (e) {}
          progress(); toast("最初からやり直すよ");
        } else if (act === "lock") showLock();
        else openItem(act);
      });
    });
  });

  // ---- tray, lock screen, icon drag to trash ----------------------------
  var soundBtn = document.getElementById("dt-sound");
  function setSound(on) {
    soundOn = on;
    try { localStorage.setItem("dt-sound", on ? "1" : "0"); } catch (e) {}
    soundBtn.textContent = on ? "🔊" : "🔇";
    if (on) { beep(880, .12); toast("音をオンにしたよ"); } else toast("音をオフにしたよ");
  }
  soundBtn.textContent = soundOn ? "🔊" : "🔇";
  soundBtn.addEventListener("click", function () { setSound(!soundOn); });
  document.getElementById("dt-bell").addEventListener("click", function () {
    var n = Object.keys(found).length;
    openWin("notify", "通知", "🔔",
      "<p><b>みなとのPCからの通知</b></p><ul>" +
      "<li>手がかり " + n + " / " + TOTAL + " 個" + (n >= NEED ? "（推理できる！）" : "（あと" + (NEED - n) + "個で推理）") + "</li>" +
      "<li>12/30 本番（朝から会場入り）</li>" +
      "<li>むぎのワクチン接種のお知らせ</li></ul>");
    beep(1175, .12);
  });

  var lockEl = null;
  function showLock() {
    if (lockEl) return;
    closeMenu();
    lockEl = document.createElement("div");
    lockEl.className = "dt-lock";
    var d = new Date();
    lockEl.innerHTML =
      '<div class="dt-lock-time">' + String(d.getHours()).padStart(2,"0") + ":" + String(d.getMinutes()).padStart(2,"0") + "</div>" +
      '<img class="dt-lock-avatar" src="' + IMG + 'avatar-minato.webp" alt="">' +
      "<div class=\"dt-lock-name\">みなと</div>" +
      '<button class="dt-btn" id="dt-unlock" type="button">ログイン</button>' +
      '<p class="dt-lock-hint">パスワードなしで入れるみたい</p>';
    desktop.appendChild(lockEl);
    lockEl.querySelector("#dt-unlock").addEventListener("click", function () {
      lockEl.classList.add("unlocking"); beep(880,.12); beep(1320,.18,.1);
      setTimeout(function(){ if(lockEl){lockEl.remove(); lockEl=null;} }, 320);
    });
  }

  // drag desktop icons; dropping on trash bounces back with a message
  iconsEl.querySelectorAll(".dt-icon").forEach(function (icon) {
    var sx=0, sy=0, dragging=false, moved=false;
    icon.addEventListener("pointerdown", function (e) {
      sx=e.clientX; sy=e.clientY; dragging=true; moved=false;
    });
    icon.addEventListener("pointermove", function (e) {
      if (!dragging) return;
      var dx=e.clientX-sx, dy=e.clientY-sy;
      if (Math.abs(dx)+Math.abs(dy) > 14) {
        moved=true; icon.classList.add("dt-dragging");
        icon.style.transform="translate("+dx+"px,"+dy+"px) scale(1.08)";
      }
    });
    icon.addEventListener("pointerup", function (e) {
      if (!dragging) return; dragging=false;
      icon.classList.remove("dt-dragging"); icon.style.transform="";
      if (!moved) return;
      icon.dataset.suppress="1";
      var trashBtn=[].filter.call(iconsEl.querySelectorAll(".dt-icon"),function(b){
        return b.textContent.indexOf("ゴミ箱")>=0; })[0];
      if (trashBtn && icon!==trashBtn) {
        var r=trashBtn.getBoundingClientRect();
        if (e.clientX>=r.left&&e.clientX<=r.right&&e.clientY>=r.top&&e.clientY<=r.bottom) {
          toast("大事な手がかりかもしれないから、戻しておいたよ");
          beep(392,.15);
        }
      }
    });
    icon.addEventListener("click", function (e) {
      if (icon.dataset.suppress) { delete icon.dataset.suppress; e.stopImmediatePropagation(); e.preventDefault(); }
    }, true);
  });

  // ---- clock ------------------------------------------------------------
  var clockEl = document.getElementById("dt-clock");
  function tick() {
    var d = new Date();
    var hh = String(d.getHours()).padStart(2, "0"), mm = String(d.getMinutes()).padStart(2, "0");
    clockEl.innerHTML = hh + ":" + mm + "<small>" +
      (d.getMonth() + 1) + "/" + d.getDate() + "</small>";
  }
  tick(); setInterval(tick, 20000);

  progress();
  openItem("readme");
  showLock();
})();
