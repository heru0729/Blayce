export default {
  slug: "roulette",
  section: "tools",
  title: { en: "Roulette Picker — BLAYCE Tools", ja: "抽選ルーレット — BLAYCE ツール集" },
  desc: {
    en: "Free online roulette picker. Enter your candidates, spin the wheel, and let chance decide. Great for giveaways, lunch choices, and turn order.",
    ja: "無料の抽選ルーレット。候補を入力してルーレットを回すだけで当選者を決定。プレゼント企画、ランチ決め、順番決めに。"
  },
  card: {
    en: "Enter candidates and spin the wheel to pick a winner.",
    ja: "候補を入れて回すだけ。当選者をランダムに決定。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "抽選ルーレット" : "Roulette Picker"}</h1>
<p class="lead">${ja ? "候補を1行ずつ入れて、ルーレットを回して当選者を決めよう。" : "Enter your candidates, spin the wheel, and let chance pick the winner."}</p>
<style>
.rl-wrap{display:grid;grid-template-columns:1fr 1fr;gap:24px;align-items:start;margin-top:24px}
@media(max-width:760px){.rl-wrap{grid-template-columns:1fr}}
.rl-stage{text-align:center}
.rl-canvas{max-width:100%;height:auto;background:#0a0d16;border:1px solid rgba(124,140,255,.25);border-radius:16px}
.rl-result{min-height:56px;margin:16px 0 8px;font-size:28px;font-weight:700;color:#56e1e9;word-break:break-word}
.rl-result small{display:block;font-size:13px;font-weight:400;color:#96a0b5}
.rl-panel label{display:block;margin:0 0 8px;font-size:14px;color:#96a0b5}
.rl-textarea{width:100%;box-sizing:border-box;min-height:180px;padding:12px;font-size:16px;line-height:1.6;color:#eef2ff;background:#0a0d16;border:1px solid rgba(124,140,255,.35);border-radius:12px;resize:vertical}
.rl-row{display:flex;flex-wrap:wrap;gap:10px;margin-top:12px}
.rl-btn{min-height:44px;padding:10px 20px;font-size:16px;border-radius:999px;border:1px solid rgba(124,140,255,.5);background:rgba(124,140,255,.15);color:#eef2ff;cursor:pointer}
.rl-btn:hover{background:rgba(124,140,255,.3)}
.rl-btn:disabled{opacity:.45;cursor:default}
.rl-btn-main{background:#7c8cff;color:#06070c;font-weight:700;border-color:#7c8cff}
.rl-btn-main:hover{background:#93a2ff}
.rl-count{margin-top:10px;font-size:14px;color:#96a0b5}
.rl-history{margin-top:20px}
.rl-history h3{margin:0 0 8px;font-size:16px;color:#eef2ff}
.rl-history ol{margin:0;padding-left:22px;color:#96a0b5;line-height:1.9}
.rl-history li b{color:#eef2ff}
.rl-how{margin-top:40px;color:#c6cde0;line-height:1.9}
.rl-how h2{color:#eef2ff}
</style>
<div class="rl-wrap">
  <div class="rl-stage">
    <canvas id="rl-canvas" class="rl-canvas" width="480" height="480"></canvas>
    <div id="rl-result" class="rl-result"></div>
    <button id="rl-spin" class="rl-btn rl-btn-main" type="button">${ja ? "🎡 ルーレットを回す" : "🎡 Spin the wheel"}</button>
  </div>
  <div class="rl-panel">
    <label for="rl-input">${ja ? "候補（1行に1つ）" : "Candidates (one per line)"}</label>
    <textarea id="rl-input" class="rl-textarea" spellcheck="false">${ja ? "ラーメン\n寿司\nカレー\nパスタ\n焼肉\nそば" : "Pizza\nSushi\nBurgers\nPasta\nSalad\nTacos"}</textarea>
    <div class="rl-row">
      <button id="rl-shuffle" class="rl-btn" type="button">${ja ? "候補をシャッフル" : "Shuffle candidates"}</button>
      <button id="rl-remove" class="rl-btn" type="button" disabled>${ja ? "当選者を候補から外す" : "Remove winner"}</button>
      <button id="rl-clear" class="rl-btn" type="button">${ja ? "履歴をクリア" : "Clear history"}</button>
    </div>
    <div id="rl-count" class="rl-count"></div>
    <div class="rl-history">
      <h3>${ja ? "抽選履歴" : "History"}</h3>
      <ol id="rl-history"></ol>
    </div>
  </div>
</div>
<div class="rl-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>候補をテキスト欄に1行ずつ入力し、「ルーレットを回す」ボタンを押すだけです。ルーレットが止まった位置（上部のポインターが指すマス）が当選者になります。候補は2件以上必要で、行を増減すればそのままマスの数に反映されます。</p>
<ul>
<li>プレゼント企画の当選者決め、ランチのお店決め、発表やゲームの順番決めなどに使えます。</li>
<li>「当選者を候補から外す」を押すと、直近の当選者を候補リストから削除して次の抽選に進めます（重複当選なしの抽選に便利）。</li>
<li>抽選結果は履歴に残るので、あとから確認できます。すべてブラウザ内で処理され、入力内容がサーバーに送信されることはありません。</li>
</ul>` : `
<p>Type your candidates into the box, one per line, then press the spin button. The segment under the pointer at the top when the wheel stops is the winner. You need at least two candidates, and adding or removing lines updates the wheel right away.</p>
<ul>
<li>Handy for giveaway winners, deciding where to eat, or picking turn order for presentations and games.</li>
<li>Use "Remove winner" to drop the latest winner from the list before the next draw, so nobody wins twice.</li>
<li>Every result is kept in the history list. Everything runs in your browser; nothing you type is sent to a server.</li>
</ul>`}
</div>
<script>
(function(){
var JA = ${ja};
var canvas = document.getElementById("rl-canvas");
var ctx = canvas.getContext("2d");
var input = document.getElementById("rl-input");
var spinBtn = document.getElementById("rl-spin");
var shuffleBtn = document.getElementById("rl-shuffle");
var removeBtn = document.getElementById("rl-remove");
var clearBtn = document.getElementById("rl-clear");
var resultEl = document.getElementById("rl-result");
var countEl = document.getElementById("rl-count");
var historyEl = document.getElementById("rl-history");
var COLORS = ["#7c8cff","#56e1e9","#a78bfa","#34d399","#fbbf24","#fb7185","#60a5fa","#f472b6","#4ade80","#facc15","#38bdf8","#c084fc"];
var rotation = -Math.PI / 2;
var spinning = false;
var lastWinner = null;
var drawCount = 0;

function candidates(){
  return input.value.split("\\n").map(function(s){ return s.trim(); }).filter(function(s){ return s.length > 0; });
}
function draw(){
  var list = candidates();
  var W = canvas.width, H = canvas.height;
  var cx = W / 2, cy = H / 2, r = Math.min(W, H) / 2 - 14;
  ctx.clearRect(0, 0, W, H);
  if (list.length === 0){
    ctx.fillStyle = "#96a0b5";
    ctx.font = "20px sans-serif";
    ctx.textAlign = "center";
    ctx.fillText(JA ? "候補を入力してください" : "Enter some candidates", cx, cy);
    return;
  }
  var seg = Math.PI * 2 / list.length;
  for (var i = 0; i < list.length; i++){
    var a0 = rotation + i * seg;
    var a1 = a0 + seg;
    ctx.beginPath();
    ctx.moveTo(cx, cy);
    ctx.arc(cx, cy, r, a0, a1);
    ctx.closePath();
    ctx.fillStyle = COLORS[i % COLORS.length];
    ctx.fill();
    ctx.strokeStyle = "#06070c";
    ctx.lineWidth = 2;
    ctx.stroke();
    ctx.save();
    ctx.translate(cx, cy);
    ctx.rotate(a0 + seg / 2);
    ctx.fillStyle = "#06070c";
    ctx.font = "bold " + (list.length > 14 ? 13 : list.length > 8 ? 16 : 19) + "px sans-serif";
    ctx.textAlign = "right";
    ctx.textBaseline = "middle";
    var label = list[i];
    if (label.length > 14) label = label.slice(0, 13) + "…";
    ctx.fillText(label, r - 14, 0);
    ctx.restore();
  }
  ctx.beginPath();
  ctx.arc(cx, cy, 34, 0, Math.PI * 2);
  ctx.fillStyle = "#111726";
  ctx.fill();
  ctx.strokeStyle = "rgba(124,140,255,.6)";
  ctx.lineWidth = 2;
  ctx.stroke();
  ctx.fillStyle = "#eef2ff";
  ctx.font = "bold 15px sans-serif";
  ctx.textAlign = "center";
  ctx.textBaseline = "middle";
  ctx.fillText(JA ? "抽選" : "SPIN", cx, cy);
  ctx.beginPath();
  ctx.moveTo(cx - 16, 2);
  ctx.lineTo(cx + 16, 2);
  ctx.lineTo(cx, 34);
  ctx.closePath();
  ctx.fillStyle = "#fbbf24";
  ctx.fill();
}
function updateCount(){
  var n = candidates().length;
  countEl.textContent = JA ? ("候補 " + n + " 件") : (n + " candidates");
  spinBtn.disabled = spinning || n < 2;
}
function winnerIndex(list){
  var seg = Math.PI * 2 / list.length;
  var rel = (-Math.PI / 2 - rotation) % (Math.PI * 2);
  if (rel < 0) rel += Math.PI * 2;
  var idx = Math.floor(rel / seg);
  if (idx >= list.length) idx = list.length - 1;
  return idx;
}
function spin(){
  var list = candidates();
  if (spinning || list.length < 2) return;
  spinning = true;
  lastWinner = null;
  removeBtn.disabled = true;
  resultEl.innerHTML = "";
  updateCount();
  var start = rotation;
  var turns = Math.PI * 2 * (5 + Math.random() * 3);
  var target = start + turns + Math.random() * Math.PI * 2;
  var duration = 4200;
  var t0 = performance.now();
  function frame(now){
    var p = (now - t0) / duration;
    if (p >= 1) p = 1;
    var eased = 1 - Math.pow(1 - p, 3);
    rotation = start + (target - start) * eased;
    draw();
    if (p < 1){
      requestAnimationFrame(frame);
    } else {
      spinning = false;
      var idx = winnerIndex(list);
      lastWinner = list[idx];
      drawCount++;
      resultEl.innerHTML = "";
      var small = document.createElement("small");
      small.textContent = JA ? "🎉 当選" : "🎉 Winner";
      resultEl.appendChild(small);
      resultEl.appendChild(document.createTextNode(lastWinner));
      var li = document.createElement("li");
      var b = document.createElement("b");
      b.textContent = lastWinner;
      li.appendChild(b);
      historyEl.appendChild(li);
      removeBtn.disabled = false;
      updateCount();
    }
  }
  requestAnimationFrame(frame);
}
spinBtn.addEventListener("click", spin);
input.addEventListener("input", function(){ if (!spinning){ draw(); updateCount(); } });
shuffleBtn.addEventListener("click", function(){
  var list = candidates();
  for (var i = list.length - 1; i > 0; i--){
    var j = Math.floor(Math.random() * (i + 1));
    var tmp = list[i]; list[i] = list[j]; list[j] = tmp;
  }
  input.value = list.join("\\n");
  draw(); updateCount();
});
removeBtn.addEventListener("click", function(){
  if (!lastWinner) return;
  var list = candidates();
  var idx = list.indexOf(lastWinner);
  if (idx >= 0) list.splice(idx, 1);
  input.value = list.join("\\n");
  lastWinner = null;
  removeBtn.disabled = true;
  draw(); updateCount();
});
clearBtn.addEventListener("click", function(){
  historyEl.innerHTML = "";
  resultEl.innerHTML = "";
  drawCount = 0;
});
draw();
updateCount();
})();
</script>
</div></section>`;
  }
};
