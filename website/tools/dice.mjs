export default {
  slug: "dice",
  section: "tools",
  title: { en: "Dice Roller — BLAYCE Tools", ja: "サイコロ — BLAYCE ツール集" },
  desc: {
    en: "Roll up to 10 dice with 4 to 100 sides, see each result and the total. Great for board games and TRPGs. Everything runs in your browser.",
    ja: "4面から100面まで、最大10個のサイコロを振って出目と合計を表示します。ボードゲームやTRPGに。処理はすべてブラウザ内で完結します。"
  },
  card: {
    en: "Roll 1–10 dice with 4–100 sides and see the total.",
    ja: "1〜10個・4〜100面のサイコロを振って合計を表示。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.di-wrap{max-width:720px;margin:0 auto}
.di-back{color:#56e1e9;text-decoration:none;font-size:14px}
.di-panel{background:rgba(17,22,38,.74);border:1px solid rgba(150,160,181,.25);border-radius:16px;padding:24px 20px;margin:18px 0}
.di-controls{display:flex;gap:14px;flex-wrap:wrap;align-items:flex-end}
.di-field{display:flex;flex-direction:column;gap:6px}
.di-field label{color:#96a0b5;font-size:13px}
.di-select{min-height:48px;padding:10px 14px;border-radius:10px;border:1px solid rgba(150,160,181,.35);background:#0a0d16;color:#eef2ff;font-size:16px}
.di-select:focus{outline:2px solid #7c8cff;outline-offset:2px}
.di-btn{min-height:48px;padding:12px 32px;border-radius:10px;border:1px solid rgba(86,225,233,.7);background:rgba(86,225,233,.15);color:#eef2ff;font-size:16px;cursor:pointer}
.di-btn:hover{background:rgba(86,225,233,.3)}
.di-btn:disabled{opacity:.4;cursor:default}
.di-dice{display:flex;gap:12px;flex-wrap:wrap;justify-content:center;margin:26px 0 6px;min-height:76px}
.di-die{width:72px;height:72px;border-radius:14px;border:1px solid rgba(124,140,255,.6);background:rgba(124,140,255,.12);display:flex;align-items:center;justify-content:center;font-size:30px;font-weight:700;color:#eef2ff;font-variant-numeric:tabular-nums}
.di-die.di-rolling{animation:di-shake .12s infinite}
@keyframes di-shake{0%{transform:translate(0,0) rotate(0deg)}25%{transform:translate(2px,-3px) rotate(4deg)}50%{transform:translate(-2px,2px) rotate(-4deg)}75%{transform:translate(3px,1px) rotate(2deg)}100%{transform:translate(0,0) rotate(0deg)}}
.di-total{text-align:center;font-size:20px;color:#dbe2f5;margin-top:14px}
.di-total b{color:#56e1e9;font-size:28px;font-variant-numeric:tabular-nums}
.di-note{color:#96a0b5;font-size:14px;line-height:1.8}
.di-how{margin-top:36px;line-height:1.9;color:#dbe2f5}
.di-how h2{color:#eef2ff}
</style>
<div class="di-wrap">
<a class="di-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "サイコロ" : "Dice Roller"}</h1>
<p class="lead">${ja ? "個数と面数を選んで振るだけ。出目と合計をその場で表示します。" : "Pick how many dice and how many sides, then roll. Each result and the total appear instantly."}</p>
<div class="di-panel">
<div class="di-controls">
<div class="di-field">
<label for="di-count">${ja ? "個数" : "Number of dice"}</label>
<select class="di-select" id="di-count">
<option value="1">1</option><option value="2" selected>2</option><option value="3">3</option><option value="4">4</option><option value="5">5</option><option value="6">6</option><option value="7">7</option><option value="8">8</option><option value="9">9</option><option value="10">10</option>
</select>
</div>
<div class="di-field">
<label for="di-sides">${ja ? "面数" : "Sides"}</label>
<select class="di-select" id="di-sides">
<option value="4">4</option><option value="6" selected>6</option><option value="8">8</option><option value="10">10</option><option value="12">12</option><option value="20">20</option><option value="100">100</option>
</select>
</div>
<button type="button" class="di-btn" id="di-roll">${ja ? "振る" : "Roll"}</button>
</div>
<div class="di-dice" id="di-dice"></div>
<p class="di-total" id="di-total"></p>
</div>
<p class="di-note">${ja ? "TRPGでいう「2D6」「1D100」のような振り方ができます。個数×面数の表記も結果に表示されます。" : "This covers tabletop notation like 2D6 or 1D100, which is shown with the result."}</p>
<div class="di-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>サイコロの個数（1〜10個）と面数（4・6・8・10・12・20・100面）を選んで「振る」を押すと、アニメーションのあとにそれぞれの出目と合計が表示されます。</p>
<ul>
<li>ボードゲームの代わりや、TRPGの判定、抽選・順番決めなどに使えます。</li>
<li>出目はブラウザの乱数で決まります。細工は一切ありません。</li>
<li>処理はすべてブラウザの中で行われ、データがサーバーへ送信されることはありません。</li>
</ul>` : `
<p>Choose the number of dice (1 to 10) and the number of sides (4, 6, 8, 10, 12, 20 or 100), then press Roll. After a short animation, each die result and the total are shown.</p>
<ul>
<li>Useful as a stand-in for physical dice in board games, tabletop RPG checks, draws and turn order.</li>
<li>Results come from your browser's random number generator. Nothing is rigged.</li>
<li>Everything runs inside your browser; no data is sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var countSel = document.getElementById("di-count");
  var sidesSel = document.getElementById("di-sides");
  var rollBtn = document.getElementById("di-roll");
  var diceBox = document.getElementById("di-dice");
  var totalEl = document.getElementById("di-total");
  var rolling = false;
  function oneDie(sides) {
    if (window.crypto && crypto.getRandomValues) {
      var limit = Math.floor(4294967296 / sides) * sides;
      var buf = new Uint32Array(1);
      do { crypto.getRandomValues(buf); } while (buf[0] >= limit);
      return (buf[0] % sides) + 1;
    }
    return Math.floor(Math.random() * sides) + 1;
  }
  function showDice(values) {
    diceBox.innerHTML = "";
    values.forEach(function (v) {
      var d = document.createElement("div");
      d.className = "di-die";
      d.textContent = v;
      diceBox.appendChild(d);
    });
  }
  function roll() {
    if (rolling) return;
    rolling = true;
    rollBtn.disabled = true;
    var count = parseInt(countSel.value, 10);
    var sides = parseInt(sidesSel.value, 10);
    var finalValues = [];
    for (var i = 0; i < count; i++) finalValues.push(oneDie(sides));
    var frames = 0;
    var timer = setInterval(function () {
      frames += 1;
      var temp = [];
      for (var j = 0; j < count; j++) temp.push(oneDie(sides));
      showDice(temp);
      var nodes = diceBox.children;
      for (var k = 0; k < nodes.length; k++) nodes[k].classList.add("di-rolling");
      if (frames >= 8) {
        clearInterval(timer);
        showDice(finalValues);
        var total = finalValues.reduce(function (a, b) { return a + b; }, 0);
        var notation = count + "D" + sides;
        totalEl.innerHTML = "";
        var label = document.createElement("span");
        label.textContent = notation + (JA ? " の合計: " : " total: ");
        var num = document.createElement("b");
        num.textContent = total;
        totalEl.appendChild(label);
        totalEl.appendChild(num);
        rolling = false;
        rollBtn.disabled = false;
      }
    }, 70);
  }
  rollBtn.addEventListener("click", roll);
  showDice([1, 1]);
  totalEl.textContent = JA ? "「振る」を押してください" : "Press Roll to start";
})();
</script>
</div></section>`;
  }
};
