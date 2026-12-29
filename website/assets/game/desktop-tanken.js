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
    progress();
    toast("手がかりを入手！（" + Object.keys(found).length + "/" + TOTAL + "）");
    if (Object.keys(found).length >= NEED) setTimeout(function () {
      toast("手がかりが揃ってきた。スタートメニューから「推理する」ができるよ");
    }, 2800);
  }
  function clueBox(key) {
    return '<div class="dt-clue"><b>🔎 手がかり</b><br>' + esc(CLUES[key]) + "</div>";
  }

  // ---- window manager ---------------------------------------------------
  function focusWin(id) {
    Object.keys(openWins).forEach(function (k) {
      openWins[k].task.classList.toggle("active", k === id);
    });
    if (openWins[id]) openWins[id].el.style.zIndex = ++zTop;
  }
  function closeWin(id) {
    var w = openWins[id]; if (!w) return;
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
      '<button class="dt-wbtn" data-act="min" type="button" aria-label="最小化">−</button>' +
      '<button class="dt-wbtn close" data-act="close" type="button" aria-label="閉じる">✕</button></div>' +
      '<div class="dt-body">' + bodyHtml + "</div>";
    winsEl.appendChild(el);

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
    el.querySelector('[data-act="min"]').addEventListener("click", function () { el.classList.add("minimized"); });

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
      return '<div class="dt-photo" style="background:linear-gradient(160deg,#fbbf24,#f472b6)"><span>🐱 むぎ、窓辺でお昼寝</span></div>' +
        "<p>キャプション:「むぎ 3/14で4歳。ケーキは猫用」</p>";
    }},
    photoVenue: { icon: "🏛️", label: "IMG_2041", title: "IMG_2041.jpg", clue: "photo", body: function () {
      return '<div class="dt-photo" style="background:linear-gradient(160deg,#38bdf8,#6366f1)"><span>🏛️ 小さなギャラリーの入口</span></div>' +
        "<p>入口の看板を拡大すると――<b>「そら生誕祭＆作品発表会」</b>と書いてある。下見のときに撮った写真だ。</p>" + clueBox("photo");
    }},
    photoSea: { icon: "🌊", label: "うみ.jpg", title: "うみ.jpg", body: function () {
      return '<div class="dt-photo" style="background:linear-gradient(160deg,#0ea5e9,#22d3ee)"><span>🌊 夏の海</span></div>' +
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
        '<div class="dt-msg them"><span class="who">そら</span>最近なにしてるの？全然会えてない</div>' +
        '<div class="dt-msg me"><span class="who">みなと</span>ひみつ。でも悪いことじゃない</div>' +
        '<div class="dt-msg them"><span class="who">そら</span>えー、気になる</div>' +
        '<div class="dt-msg me"><span class="who">みなと</span><b>30日、絶対空けといて。</b>朝から空けといて</div>' +
        '<div class="dt-msg them"><span class="who">そら</span>わかった、空けとく。楽しみにしてる</div>' +
        "</div>" + clueBox("chat");
    }},
    chatHanaya: { icon: "💐", label: "花屋さん", title: "チャット — 花屋さん", clue: "hanaya", body: function () {
      return '<div class="dt-chat">' +
        '<div class="dt-msg me"><span class="who">みなと</span>メッセージカード、「いつもありがとう」だけじゃ弱いですかね…</div>' +
        '<div class="dt-msg them"><span class="who">花屋さん</span>短い方が、気持ちは伝わりますよ</div>' +
        '<div class="dt-msg me"><span class="who">みなと</span>じゃあ「今日はあなたの日です」で。12/30の朝、会場へお願いします</div>' +
        '<div class="dt-msg them"><span class="who">花屋さん</span>承知しました。白とピンクで束ねますね</div>' +
        "</div>" + clueBox("hanaya");
    }},
    chatVenue: { icon: "🏛️", label: "ギャラリー", title: "チャット — ギャラリー担当", body: function () {
      return '<div class="dt-chat">' +
        '<div class="dt-msg them"><span class="who">担当</span>12/30は9時から入館できます。飾り付けのテープは養生テープでお願いします</div>' +
        '<div class="dt-msg me"><span class="who">みなと</span>ありがとうございます。当日は本人を11時ごろ連れて行きます</div>' +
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
      return '<div class="dt-photo" style="background:linear-gradient(160deg,#ec4899,#f59e0b)"><span>💌 そら生誕祭＆作品発表会</span></div>' +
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
      return '<div class="dt-photo" style="background:linear-gradient(160deg,#a78bfa,#38bdf8)"><span>🎨 そらの作品、壁いっぱい</span></div>' +
        "<p>キャプション:「これを、みんなに見せたい」</p>";
    }},
    photoRoom: { icon: "🛋️", label: "へや", title: "へや.jpg", body: function () {
      return '<div class="dt-photo" style="background:linear-gradient(160deg,#f59e0b,#ef4444)"><span>🛋️ 飾り付けの練習をした部屋</span></div>' +
        '<p class="muted">壁にテープの跡。練習していたみたい。</p>';
    }},
    venuePage: { icon: "🏛️", label: "予約完了", title: "ギャラリー予約完了", body: function () {
      return "<h2>ご予約が確定しました</h2><p>12月30日 9:00〜15:00<br>小さなギャラリー 全室<br>用途: 作品発表会</p>" +
        '<p class="muted">キャンセルは前日まで無料、と書いてある。逃げる気配はない。</p>';
    }},
    flowerPage: { icon: "💐", label: "花束注文", title: "花束 注文確認", body: function () {
      return "<h2>ご注文ありがとうございます</h2><p>白とピンクの花束<br>12月30日 朝、ギャラリーへ配送<br>カード:「今日はあなたの日です」</p>";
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
      return "<p>12月30日 10時受け取り。ホールケーキ、プレートの文字は「そら生誕祭」。</p>";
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
      return '<div class="dt-photo" style="background:linear-gradient(160deg,#db2777,#7c3aed)"><span>🖼️ そら生誕祭＆作品発表会 12/30</span></div>';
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
    notes: { icon: "🔎", label: "手がかりノート", title: "手がかりノート", body: function () {
      var keys = Object.keys(CLUES).filter(function (k) { return found[k]; });
      if (!keys.length) return "<p>まだ手がかりがない。デスクトップのアイコンを開いてみよう。</p>";
      return "<p><b>集めた手がかり（" + keys.length + "/" + TOTAL + "）</b></p><ul>" +
        keys.map(function (k) { return "<li>" + esc(CLUES[k]) + "</li>"; }).join("") + "</ul>" +
        (keys.length >= NEED
          ? '<p><button class="dt-btn" data-open="quiz" type="button">推理する</button></p>'
          : '<p class="muted">あと' + (NEED - keys.length) + "個集まると推理できる。</p>");
    }, onOpen: bindFiles }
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
      body.innerHTML = '<div class="dt-clear"><div class="big">🎉</div>' +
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
               "mail", "calendar", "secret", "trash", "notes"];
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
      '<button type="button" data-m="notes">🔎 手がかりノート</button>',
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
      "<h3>みなとのPC</h3>" +
      '<button type="button" data-s="notes">🔎 手がかりノート（' + n + "/" + TOTAL + "）</button>" +
      '<button type="button" data-s="quiz">🧠 推理する' + (n < NEED ? "（手がかりあと" + (NEED - n) + "個）" : "") + "</button>" +
      '<button type="button" data-s="readme">📄 はじめに.txt</button>' +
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
        } else openItem(act);
      });
    });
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
})();
