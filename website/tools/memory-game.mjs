export default {
  slug: "memory-game",
  section: "tools",
  title: { en: "Memory Matching Game — BLAYCE Tools", ja: "神経衰弱 — BLAYCE ツール集" },
  desc: {
    en: "Play a memory matching game in your browser: flip cards and find all 8 pairs. Shows your moves and time. Everything runs in your browser.",
    ja: "ブラウザで遊べる神経衰弱です。カードをめくって8組のペアをそろえましょう。手数と時間を表示。処理はすべてブラウザ内で完結します。"
  },
  card: { en: "Flip cards and match all 8 pairs.", ja: "カードをめくって8組のペアをそろえる。" },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.mg-wrap{max-width:620px;margin:0 auto}.mg-back{color:#0284c7;text-decoration:none;font-size:14px}
.mg-panel{background:#fff;border:1px solid #e5e7eb;border-radius:16px;padding:24px 20px;margin:18px 0}
.mg-grid{display:grid;grid-template-columns:repeat(4,1fr);gap:10px}
.mg-card{aspect-ratio:3/4;border-radius:12px;border:1px solid #93c5fd;background:#2563eb;color:#fff;font-size:34px;cursor:pointer;display:flex;align-items:center;justify-content:center;min-height:64px}
.mg-card.open{background:#eff6ff;color:#1e40af;cursor:default}
.mg-card.done{background:#dcfce7;border-color:#86efac;color:#166534;cursor:default}
.mg-btn{min-height:48px;padding:12px 28px;border-radius:10px;border:1px solid #7dd3fc;background:#e0f2fe;color:#1f2937;font-size:16px;cursor:pointer;margin-top:16px}
.mg-btn:hover{background:#bae6fd}
.mg-stats{display:flex;gap:24px;flex-wrap:wrap;margin-top:16px;color:#374151}
.mg-stats b{color:#0284c7;font-size:22px;font-variant-numeric:tabular-nums}
.mg-msg{font-size:18px;font-weight:700;color:#166534;margin-top:12px;min-height:28px}
.mg-how{margin-top:36px;line-height:1.9;color:#374151}.mg-how h2{color:#1f2937}
</style>
<div class="mg-wrap">
<a class="mg-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "神経衰弱" : "Memory Matching Game"}</h1>
<p class="lead">${ja ? "カードを2枚めくって、同じ絵柄のペアを8組すべてそろえてください。" : "Flip two cards at a time and match all 8 pairs."}</p>
<div class="mg-panel">
<div class="mg-grid" id="mg-grid"></div>
<p class="mg-msg" id="mg-msg"></p>
<div class="mg-stats" id="mg-stats"></div>
<button type="button" class="mg-btn" id="mg-restart">${ja ? "最初から" : "Restart"}</button>
</div>
<div class="mg-how"><h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `<p>カードをクリックすると絵柄が見えます。2枚めくって同じ絵柄ならペア成立、違えば裏に戻ります。少ない手数と短い時間で全ペアをそろえるのが目標です。</p>
<ul><li>めくったカードの位置を覚えるのがコツです。</li>
<li>「最初から」でシャッフルし直せます。</li></ul>`
: `<p>Click a card to reveal its symbol. Flip two matching symbols to keep the pair; otherwise they turn back. Finish in as few moves and as little time as you can.</p>
<ul><li>Remembering positions you have seen is the key.</li>
<li>Use Restart to shuffle again.</li></ul>`}
</div></div>
<script>
(function () {
  var JA = ${ja};
  var SYMBOLS = ["★","♥","◆","●","▲","■","✿","☀"];
  var grid = document.getElementById("mg-grid");
  var msg = document.getElementById("mg-msg");
  var stats = document.getElementById("mg-stats");
  var restartBtn = document.getElementById("mg-restart");
  var cards = [], openIdx = [], lock = false, moves = 0, pairs = 0, startTime = null, timerId = null;
  function shuffle(arr) {
    for (var i = arr.length - 1; i > 0; i--) {
      var j = Math.floor(Math.random() * (i + 1));
      var t = arr[i]; arr[i] = arr[j]; arr[j] = t;
    }
    return arr;
  }
  function elapsed() { return startTime === null ? 0 : Math.floor((Date.now() - startTime) / 1000); }
  function renderStats() {
    stats.innerHTML = "";
    var items = JA ? [["手数", moves], ["ペア", pairs + " / 8"], ["時間", elapsed() + "秒"]]
      : [["Moves", moves], ["Pairs", pairs + " / 8"], ["Time", elapsed() + "s"]];
    items.forEach(function (item) {
      var d = document.createElement("div");
      d.appendChild(document.createTextNode(item[0] + " "));
      var b = document.createElement("b"); b.textContent = item[1]; d.appendChild(b);
      stats.appendChild(d);
    });
  }
  function start() {
    cards = shuffle(SYMBOLS.concat(SYMBOLS).map(function (s) { return { symbol: s, open: false, done: false }; }));
    openIdx = []; lock = false; moves = 0; pairs = 0; startTime = null;
    if (timerId) clearInterval(timerId);
    timerId = setInterval(renderStats, 500);
    msg.textContent = "";
    grid.innerHTML = "";
    cards.forEach(function (card, idx) {
      var btn = document.createElement("button");
      btn.type = "button"; btn.className = "mg-card"; btn.textContent = "?";
      btn.setAttribute("aria-label", (JA ? "カード" : "Card") + " " + (idx + 1));
      btn.addEventListener("click", function () { flip(idx, btn); });
      grid.appendChild(btn);
    });
    renderStats();
  }
  function flip(idx, btn) {
    var card = cards[idx];
    if (lock || card.open || card.done) return;
    if (startTime === null) startTime = Date.now();
    card.open = true;
    btn.classList.add("open"); btn.textContent = card.symbol;
    openIdx.push(idx);
    if (openIdx.length < 2) return;
    moves += 1;
    var a = cards[openIdx[0]], b = cards[openIdx[1]];
    var btnA = grid.children[openIdx[0]], btnB = grid.children[openIdx[1]];
    if (a.symbol === b.symbol) {
      a.done = true; b.done = true; pairs += 1;
      btnA.classList.add("done"); btnB.classList.add("done");
      openIdx = [];
      if (pairs === 8) {
        clearInterval(timerId);
        msg.textContent = JA ? "クリア！ " + moves + "手・" + elapsed() + "秒でした。" : "Cleared in " + moves + " moves and " + elapsed() + " seconds!";
      }
    } else {
      lock = true;
      setTimeout(function () {
        a.open = false; b.open = false;
        btnA.classList.remove("open"); btnB.classList.remove("open");
        btnA.textContent = "?"; btnB.textContent = "?";
        openIdx = []; lock = false;
      }, 800);
    }
    renderStats();
  }
  restartBtn.addEventListener("click", start);
  start();
})();
</script>
</div></section>`;
  }
};
