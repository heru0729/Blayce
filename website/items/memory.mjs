export default {
  slug: "memory",
  section: "games",
  title: { en: "Memory Match — BLAYCE Games", ja: "神経衰弱 — BLAYCEゲーム" },
  desc: {
    en: "Flip the cards and find all eight matching emoji pairs in as few moves as you can.",
    ja: "カードをめくって8組の絵文字ペアをそろえる神経衰弱ゲームです。"
  },
  card: {
    en: "Find all the matching pairs with the fewest moves.",
    ja: "少ない手数で全ペアをそろえよう。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← ゲーム一覧に戻る" : "← Back to Games"}</a></p>
<h1>${ja ? "神経衰弱" : "Memory Match"}</h1>
<p class="lead">${ja
      ? "16枚のカードの中から、同じ絵文字のペアを8組すべて見つけましょう。手数とタイムのベスト更新を目指してください。"
      : "Find all eight matching emoji pairs hidden among 16 cards. Aim for the fewest moves and the fastest time."}</p>

<style>
.mm-wrap{max-width:480px;margin:0 auto;text-align:center}
.mm-hud{display:flex;justify-content:space-between;gap:12px;margin:12px 0;color:#96a0b5;font-size:15px}
.mm-hud b{color:#eef2ff;font-size:20px}
.mm-grid{display:grid;grid-template-columns:repeat(4,1fr);gap:10px}
.mm-card{aspect-ratio:3/4;perspective:600px;background:none;border:none;padding:0;cursor:pointer;min-height:44px}
.mm-inner{position:relative;width:100%;height:100%;transition:transform .45s;transform-style:preserve-3d}
.mm-card.mm-open .mm-inner{transform:rotateY(180deg)}
.mm-face{position:absolute;inset:0;display:flex;align-items:center;justify-content:center;border-radius:12px;backface-visibility:hidden;-webkit-backface-visibility:hidden;font-size:clamp(30px,9vw,46px)}
.mm-back{background:linear-gradient(135deg,#232842,#141830);border:1px solid #39406e;color:#7c8cff}
.mm-front{background:#141830;border:1px solid #56e1e9;transform:rotateY(180deg)}
.mm-card.mm-done{cursor:default}
.mm-card.mm-done .mm-front{background:#0e2a24;border-color:#2fae5f;opacity:.75}
.mm-btn{min-height:44px;padding:10px 28px;margin-top:16px;background:#7c8cff;color:#06070c;border:none;border-radius:10px;font-size:16px;font-weight:700;cursor:pointer}
.mm-btn:hover{background:#56e1e9}
.mm-msg{min-height:26px;margin-top:12px;color:#56e1e9;font-size:17px;font-weight:700}
</style>

<div class="mm-wrap">
  <div class="mm-hud">
    <span>${ja ? "手数" : "Moves"} <b id="mm-moves">0</b></span>
    <span>${ja ? "ペア" : "Pairs"} <b id="mm-pairs">0 / 8</b></span>
    <span>${ja ? "タイム" : "Time"} <b id="mm-time">0.0</b>${ja ? "秒" : "s"}</span>
  </div>
  <div class="mm-grid" id="mm-grid"></div>
  <div class="mm-msg" id="mm-msg"></div>
  <button class="mm-btn" id="mm-restart" type="button">${ja ? "シャッフルして再開" : "Shuffle & Restart"}</button>
</div>

<h2>${ja ? "遊び方" : "How to play"}</h2>
<ul>
  <li>${ja ? "カードを2枚めくります。同じ絵文字ならペア成立で、そのまま表向きに残ります。" : "Flip two cards. If the emoji match, the pair stays face up."}</li>
  <li>${ja ? "違う絵文字なら少し待って裏返ります。場所を覚えて次の手に活かしましょう。" : "If they differ, they flip back after a moment. Remember their positions for your next move."}</li>
  <li>${ja ? "2枚めくるごとに手数が1増えます。8組すべてそろえたらクリアです。" : "Each pair of flips counts as one move. Match all eight pairs to clear the game."}</li>
</ul>

<script>
(function () {
  var JA = ${ja};
  var EMOJI = ["🍎", "🚀", "🐱", "🎸", "🌸", "⚽", "🍩", "🦉"];
  var grid = document.getElementById("mm-grid");
  var movesEl = document.getElementById("mm-moves");
  var pairsEl = document.getElementById("mm-pairs");
  var timeEl = document.getElementById("mm-time");
  var msgEl = document.getElementById("mm-msg");
  var first = null;
  var lock = false;
  var moves = 0;
  var pairs = 0;
  var startedAt = 0;
  var timerId = null;
  var finished = false;

  function shuffle(arr) {
    for (var i = arr.length - 1; i > 0; i--) {
      var j = Math.floor(Math.random() * (i + 1));
      var t = arr[i]; arr[i] = arr[j]; arr[j] = t;
    }
    return arr;
  }

  function tick() {
    if (!startedAt || finished) return;
    var sec = (Date.now() - startedAt) / 1000;
    timeEl.textContent = sec.toFixed(1);
  }

  function startTimer() {
    if (startedAt) return;
    startedAt = Date.now();
    timerId = setInterval(tick, 100);
  }

  function stopTimer() {
    if (timerId) clearInterval(timerId);
    timerId = null;
    tick();
  }

  function onCard(btn) {
    if (lock || finished) return;
    if (btn.classList.contains("mm-open")) return;
    startTimer();
    btn.classList.add("mm-open");
    if (!first) {
      first = btn;
      return;
    }
    moves++;
    movesEl.textContent = String(moves);
    var a = first;
    var b = btn;
    first = null;
    if (a.getAttribute("data-emoji") === b.getAttribute("data-emoji")) {
      a.classList.add("mm-done");
      b.classList.add("mm-done");
      pairs++;
      pairsEl.textContent = pairs + " / 8";
      if (pairs === 8) {
        finished = true;
        stopTimer();
        var sec = ((Date.now() - startedAt) / 1000).toFixed(1);
        msgEl.textContent = JA
          ? "🎉 クリア！ " + moves + "手 / " + sec + "秒"
          : "🎉 Cleared in " + moves + " moves / " + sec + "s!";
      }
    } else {
      lock = true;
      setTimeout(function () {
        a.classList.remove("mm-open");
        b.classList.remove("mm-open");
        lock = false;
      }, 800);
    }
  }

  function setup() {
    if (timerId) clearInterval(timerId);
    timerId = null;
    first = null;
    lock = false;
    moves = 0;
    pairs = 0;
    startedAt = 0;
    finished = false;
    movesEl.textContent = "0";
    pairsEl.textContent = "0 / 8";
    timeEl.textContent = "0.0";
    msgEl.textContent = "";
    grid.innerHTML = "";
    var deck = shuffle(EMOJI.concat(EMOJI));
    deck.forEach(function (emoji) {
      var btn = document.createElement("button");
      btn.type = "button";
      btn.className = "mm-card";
      btn.setAttribute("data-emoji", emoji);
      btn.setAttribute("aria-label", JA ? "カード" : "card");
      var inner = document.createElement("span");
      inner.className = "mm-inner";
      inner.style.display = "block";
      var back = document.createElement("span");
      back.className = "mm-face mm-back";
      back.textContent = "?";
      var front = document.createElement("span");
      front.className = "mm-face mm-front";
      front.textContent = emoji;
      inner.appendChild(back);
      inner.appendChild(front);
      btn.appendChild(inner);
      btn.addEventListener("click", function () { onCard(btn); });
      grid.appendChild(btn);
    });
  }

  document.getElementById("mm-restart").addEventListener("click", setup);
  setup();
})();
</script>
</div></section>
`;
  }
};
