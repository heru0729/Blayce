export default {
  slug: "amidakuji",
  section: "tools",
  title: { en: "Amidakuji (Ghost Leg Lottery) — BLAYCE Tools", ja: "あみだくじ — BLAYCE ツール集" },
  desc: {
    en: "Free online amidakuji (ghost leg) lottery. Enter names and prizes, generate the ladder, and trace each path with animation.",
    ja: "無料のあみだくじツール。名前と項目を入力してあみだを生成し、線をたどるアニメーションで結果を確認できます。"
  },
  card: {
    en: "Draw an amidakuji ladder and trace the results.",
    ja: "あみだくじを生成して結果をアニメーション表示。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "あみだくじ" : "Amidakuji (Ghost Leg)"}</h1>
<p class="lead">${ja ? "名前と項目を入力してあみだを生成。名前をクリックすると線をたどって結果を表示します。" : "Enter names and prizes, generate the ladder, then click a name to trace its path to the result."}</p>
<style>
.am-grid{display:grid;grid-template-columns:1fr 1fr;gap:20px;margin:24px 0 16px}
@media(max-width:760px){.am-grid{grid-template-columns:1fr}}
.am-field label{display:block;margin:0 0 8px;font-size:14px;color:#6b7280}
.am-area{width:100%;box-sizing:border-box;min-height:130px;padding:12px;font-size:16px;line-height:1.6;color:#1f2937;background:#ffffff;border:1px solid #bfdbfe;border-radius:12px;resize:vertical}
.am-row{display:flex;flex-wrap:wrap;gap:10px;margin-top:8px}
.am-btn{min-height:44px;padding:10px 20px;font-size:16px;border-radius:999px;border:1px solid #93c5fd;background:#dbeafe;color:#1f2937;cursor:pointer}
.am-btn:hover{background:#bfdbfe}
.am-btn-main{background:#2563eb;color:#f3f4f6;font-weight:700;border-color:#2563eb}
.am-btn-main:hover{background:#2563eb}
.am-names{display:flex;flex-wrap:wrap;gap:10px;margin:20px 0 12px}
.am-name-btn{min-height:44px;padding:10px 18px;font-size:16px;border-radius:999px;border:1px solid #93c5fd;background:#ffffff;color:#1f2937;cursor:pointer}
.am-name-btn:hover{background:#dbeafe}
.am-name-btn.am-done{background:#dbeafe;font-weight:700}
.am-board{border:1px solid #bfdbfe;border-radius:16px;background:#ffffff;padding:16px;overflow-x:auto;text-align:center}
.am-board canvas{max-width:100%;height:auto}
.am-results{margin-top:16px;font-size:16px;color:#1f2937;line-height:1.9}
.am-results b{color:#2563eb}
.am-error{display:none;margin-top:14px;padding:12px 16px;border-radius:12px;background:rgba(225,29,72,.12);border:1px solid rgba(225,29,72,.5);color:#be123c;font-size:15px}
.am-how{margin-top:40px;color:#4b5563;line-height:1.9}
.am-how h2{color:#1f2937}
</style>
<div class="am-grid">
  <div class="am-field">
    <label for="am-names-input">${ja ? "名前（1行に1人、2〜12人）" : "Names (one per line, 2-12 people)"}</label>
    <textarea id="am-names-input" class="am-area" spellcheck="false">${ja ? "たろう\nはなこ\nじろう\nさくら" : "Alice\nBob\nCarol\nDave"}</textarea>
  </div>
  <div class="am-field">
    <label for="am-prizes-input">${ja ? "項目（1行に1つ、人数分）" : "Prizes (one per line, same count)"}</label>
    <textarea id="am-prizes-input" class="am-area" spellcheck="false">${ja ? "当たり\nはずれ\nはずれ\nはずれ" : "Winner\nLoser\nLoser\nLoser"}</textarea>
  </div>
</div>
<div class="am-row">
  <button id="am-generate" class="am-btn am-btn-main" type="button">${ja ? "あみだを生成" : "Generate ladder"}</button>
  <button id="am-all" class="am-btn" type="button">${ja ? "全員の結果を表示" : "Show all results"}</button>
</div>
<div id="am-error" class="am-error"></div>
<div id="am-names" class="am-names"></div>
<div class="am-board"><canvas id="am-canvas" width="720" height="460"></canvas></div>
<div id="am-results" class="am-results"></div>
<div class="am-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>左に名前、右に項目を1行ずつ入力して「あみだを生成」を押してください。名前のボタンをクリックすると、その人の線をアニメーションでたどって到達した項目を表示します。「全員の結果を表示」で一括確認もできます。</p>
<ul>
<li>人数は2〜12人まで。項目が足りない場合は空欄として扱われ、多い場合は人数分だけ使われます。</li>
<li>横線はランダムに配置され、同じ高さで隣り合う横線が重ならないよう生成されます。</li>
<li>生成し直すたびに新しいあみだになります。公平に決めたいときは、生成後に名前を選ぶ順番を決めておくのがおすすめです。</li>
</ul>` : `
<p>Enter names on the left and prizes on the right, one per line, then press "Generate ladder". Click a name button to trace that person's path with animation and reveal their prize, or show all results at once.</p>
<ul>
<li>Supports 2 to 12 people. Missing prizes are treated as blank; extra prizes are ignored.</li>
<li>Horizontal rungs are placed randomly, never overlapping at the same height.</li>
<li>Each generation creates a fresh ladder. For fairness, decide the picking order after generating.</li>
</ul>`}
</div>
<script>
(function(){
var JA = ${ja};
var canvas = document.getElementById("am-canvas");
var ctx = canvas.getContext("2d");
var errorEl = document.getElementById("am-error");
var namesEl = document.getElementById("am-names");
var resultsEl = document.getElementById("am-results");
var names = [];
var prizes = [];
var rungs = [];
var ROWS = 14;
var animId = 0;
var traced = {};

function lines(id){
  return document.getElementById(id).value.split("\\n").map(function(s){ return s.trim(); }).filter(function(s){ return s.length > 0; });
}
function geometry(){
  var w = canvas.width, h = canvas.height;
  var top = 56, bottom = h - 56;
  var left = 70, right = w - 70;
  var stepX = names.length > 1 ? (right - left) / (names.length - 1) : 0;
  var stepY = (bottom - top) / ROWS;
  return { top: top, bottom: bottom, left: left, stepX: stepX, stepY: stepY };
}
function xOf(col){ var g = geometry(); return g.left + col * g.stepX; }
function yOf(row){ var g = geometry(); return g.top + row * g.stepY; }
function generate(){
  errorEl.style.display = "none";
  names = lines("am-names-input");
  prizes = lines("am-prizes-input");
  if (names.length < 2 || names.length > 12){
    errorEl.textContent = JA ? "名前は2〜12人で入力してください。" : "Please enter between 2 and 12 names.";
    errorEl.style.display = "block";
    return;
  }
  while (prizes.length < names.length) prizes.push("");
  prizes = prizes.slice(0, names.length);
  rungs = [];
  for (var row = 1; row < ROWS; row++){
    var col = 0;
    while (col < names.length - 1){
      if (Math.random() < 0.42){
        rungs.push({ row: row, col: col });
        col += 2;
      } else {
        col += 1;
      }
    }
  }
  traced = {};
  resultsEl.innerHTML = "";
  namesEl.innerHTML = "";
  names.forEach(function(name, i){
    var b = document.createElement("button");
    b.type = "button";
    b.className = "am-name-btn";
    b.textContent = name;
    b.addEventListener("click", function(){ trace(i, b); });
    namesEl.appendChild(b);
  });
  draw(null, 0);
}
function draw(path, progress){
  var g = geometry();
  ctx.clearRect(0, 0, canvas.width, canvas.height);
  ctx.fillStyle = "#ffffff";
  ctx.fillRect(0, 0, canvas.width, canvas.height);
  ctx.strokeStyle = "#93c5fd";
  ctx.lineWidth = 3;
  ctx.lineCap = "round";
  for (var c = 0; c < names.length; c++){
    ctx.beginPath();
    ctx.moveTo(xOf(c), g.top);
    ctx.lineTo(xOf(c), g.bottom);
    ctx.stroke();
  }
  rungs.forEach(function(r){
    ctx.beginPath();
    ctx.moveTo(xOf(r.col), yOf(r.row));
    ctx.lineTo(xOf(r.col + 1), yOf(r.row));
    ctx.stroke();
  });
  ctx.fillStyle = "#1f2937";
  ctx.font = "bold 17px sans-serif";
  ctx.textAlign = "center";
  names.forEach(function(name, i){ ctx.fillText(name, xOf(i), g.top - 18); });
  ctx.fillStyle = "#2563eb";
  prizes.forEach(function(prize, i){ ctx.fillText(prize || "—", xOf(i), g.bottom + 34); });
  if (path && path.length > 1){
    var total = 0;
    var segs = [];
    for (var i = 1; i < path.length; i++){
      var dx = path[i].x - path[i - 1].x;
      var dy = path[i].y - path[i - 1].y;
      var len = Math.sqrt(dx * dx + dy * dy);
      segs.push(len);
      total += len;
    }
    var remain = total * progress;
    ctx.strokeStyle = "#e11d48";
    ctx.lineWidth = 5;
    ctx.beginPath();
    ctx.moveTo(path[0].x, path[0].y);
    for (var s = 0; s < segs.length && remain > 0; s++){
      var take = Math.min(segs[s], remain);
      var ratio = segs[s] === 0 ? 0 : take / segs[s];
      ctx.lineTo(
        path[s].x + (path[s + 1].x - path[s].x) * ratio,
        path[s].y + (path[s + 1].y - path[s].y) * ratio
      );
      remain -= take;
    }
    ctx.stroke();
  }
}
function pathFor(startCol){
  var col = startCol;
  var points = [{ x: xOf(col), y: geometry().top }];
  for (var row = 1; row < ROWS; row++){
    var hit = null;
    for (var i = 0; i < rungs.length; i++){
      if (rungs[i].row === row && (rungs[i].col === col || rungs[i].col === col - 1)) hit = rungs[i];
    }
    points.push({ x: xOf(col), y: yOf(row) });
    if (hit){
      col = hit.col === col ? col + 1 : col - 1;
      points.push({ x: xOf(col), y: yOf(row) });
    }
  }
  points.push({ x: xOf(col), y: geometry().bottom });
  return { points: points, endCol: col };
}
function esc(s){
  return String(s).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
}
function showResult(startCol, endCol){
  traced[startCol] = endCol;
  var html = "";
  Object.keys(traced).sort(function(a, b){ return a - b; }).forEach(function(k){
    html += esc(names[k]) + (JA ? " → " : " -> ") + "<b>" + esc(prizes[traced[k]] || "—") + "</b><br>";
  });
  resultsEl.innerHTML = html;
}
function trace(startCol, btn){
  var result = pathFor(startCol);
  var start = null;
  cancelAnimationFrame(animId);
  function frame(ts){
    if (!start) start = ts;
    var progress = Math.min(1, (ts - start) / 1400);
    draw(result.points, progress);
    if (progress < 1){
      animId = requestAnimationFrame(frame);
    } else {
      if (btn) btn.classList.add("am-done");
      showResult(startCol, result.endCol);
    }
  }
  animId = requestAnimationFrame(frame);
}
document.getElementById("am-generate").addEventListener("click", generate);
document.getElementById("am-all").addEventListener("click", function(){
  if (!names.length) generate();
  if (!names.length) return;
  cancelAnimationFrame(animId);
  draw(null, 0);
  var buttons = namesEl.querySelectorAll(".am-name-btn");
  names.forEach(function(_, i){
    var result = pathFor(i);
    showResult(i, result.endCol);
    if (buttons[i]) buttons[i].classList.add("am-done");
  });
});
generate();
})();
</script>
</div></section>`;
  }
};
