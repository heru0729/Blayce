export default {
  slug: "minesweeper",
  section: "tools",
  title: { en: "Minesweeper — BLAYCE Tools", ja: "マインスイーパー — BLAYCE ツール集" },
  desc: {
    en: "Play Minesweeper in your browser with three difficulty levels. First click is always safe, flag mode works on touch screens. Everything runs in your browser.",
    ja: "ブラウザで遊べるマインスイーパーです。難易度3段階、最初のクリックは必ず安全、タッチ操作用の旗モード付き。処理はすべてブラウザ内で完結します。"
  },
  card: { en: "Classic Minesweeper with three difficulties.", ja: "難易度3段階のマインスイーパー。" },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.ms-wrap{max-width:760px;margin:0 auto}.ms-back{color:#0284c7;text-decoration:none;font-size:14px}
.ms-panel{background:#fff;border:1px solid #e5e7eb;border-radius:16px;padding:24px 20px;margin:18px 0;overflow-x:auto}
.ms-controls{display:flex;gap:12px;flex-wrap:wrap;align-items:center;margin-bottom:16px}
.ms-select{min-height:48px;padding:10px 14px;border-radius:10px;border:1px solid #e5e7eb;background:#fff;color:#1f2937;font-size:16px}
.ms-btn{min-height:48px;padding:12px 22px;border-radius:10px;border:1px solid #7dd3fc;background:#e0f2fe;color:#1f2937;font-size:16px;cursor:pointer}
.ms-btn:hover{background:#bae6fd}
.ms-btn.on{background:#2563eb;color:#fff;border-color:#2563eb}
.ms-board{display:grid;gap:3px;justify-content:center}
.ms-cell{width:36px;height:36px;border-radius:6px;border:1px solid #93c5fd;background:#dbeafe;font-size:17px;font-weight:700;cursor:pointer;padding:0;color:#1e40af}
.ms-cell.open{background:#f8fafc;border-color:#e5e7eb;cursor:default}
.ms-cell.mine{background:#fecaca;border-color:#fca5a5}
.ms-cell.flag{background:#fef3c7}
.ms-stats{display:flex;gap:24px;flex-wrap:wrap;margin-top:16px;color:#374151}
.ms-stats b{color:#0284c7;font-size:22px;font-variant-numeric:tabular-nums}
.ms-msg{font-size:18px;font-weight:700;margin-top:12px;min-height:28px}
.ms-how{margin-top:36px;line-height:1.9;color:#374151}.ms-how h2{color:#1f2937}
</style>
<div class="ms-wrap">
<a class="ms-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "マインスイーパー" : "Minesweeper"}</h1>
<p class="lead">${ja ? "数字は周囲8マスにある地雷の数です。地雷を避けて、すべての安全なマスを開けてください。" : "Numbers show how many mines touch that square. Open every safe square without hitting a mine."}</p>
<div class="ms-panel">
<div class="ms-controls">
<label for="ms-level">${ja ? "難易度" : "Difficulty"}</label>
<select class="ms-select" id="ms-level">
<option value="easy" selected>${ja ? "初級 9×9・地雷10" : "Easy 9×9, 10 mines"}</option>
<option value="normal">${ja ? "中級 12×12・地雷24" : "Normal 12×12, 24 mines"}</option>
<option value="hard">${ja ? "上級 16×16・地雷40" : "Hard 16×16, 40 mines"}</option>
</select>
<button type="button" class="ms-btn" id="ms-restart">${ja ? "最初から" : "Restart"}</button>
<button type="button" class="ms-btn" id="ms-flagmode">${ja ? "旗モード: OFF" : "Flag mode: OFF"}</button>
</div>
<div class="ms-board" id="ms-board"></div>
<p class="ms-msg" id="ms-msg"></p>
<div class="ms-stats" id="ms-stats"></div>
</div>
<div class="ms-how"><h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `<p>マスをクリック（タップ）すると開きます。右クリック、または旗モードONでタップすると旗を立てられます。数字が周囲の地雷数と一致したら、その周りは安全です。</p>
<ul><li>最初のクリックは必ず安全で、周囲も含めて地雷が置かれません。</li>
<li>地雷以外のマスをすべて開けるとクリアです。</li></ul>`
: `<p>Click or tap a square to open it. Right-click, or tap with flag mode on, to place a flag. If a number equals the flags around it, the rest are safe.</p>
<ul><li>The first click is always safe; no mines are placed around it either.</li>
<li>Open every non-mine square to win.</li></ul>`}
</div></div>
<script>
(function () {
  var JA = ${ja};
  var LEVELS = { easy: { size: 9, mines: 10 }, normal: { size: 12, mines: 24 }, hard: { size: 16, mines: 40 } };
  var COLORS = ["", "#2563eb", "#16a34a", "#dc2626", "#1e3a8a", "#92400e", "#0e7490", "#111827", "#6b7280"];
  var levelSel = document.getElementById("ms-level");
  var board = document.getElementById("ms-board");
  var msg = document.getElementById("ms-msg");
  var stats = document.getElementById("ms-stats");
  var restartBtn = document.getElementById("ms-restart");
  var flagBtn = document.getElementById("ms-flagmode");
  var size = 9, mineCount = 10, cells = [], started = false, over = false, flagMode = false;
  var startTime = null, timerId = null, flags = 0;
  function idx(x, y) { return y * size + x; }
  function neighbors(x, y) {
    var list = [];
    for (var dy = -1; dy <= 1; dy++) for (var dx = -1; dx <= 1; dx++) {
      if (dx === 0 && dy === 0) continue;
      var nx = x + dx, ny = y + dy;
      if (nx >= 0 && ny >= 0 && nx < size && ny < size) list.push([nx, ny]);
    }
    return list;
  }
  function elapsed() { return startTime === null ? 0 : Math.floor((Date.now() - startTime) / 1000); }
  function renderStats() {
    stats.innerHTML = "";
    var items = JA ? [["地雷", mineCount], ["旗", flags], ["時間", elapsed() + "秒"]]
      : [["Mines", mineCount], ["Flags", flags], ["Time", elapsed() + "s"]];
    items.forEach(function (item) {
      var d = document.createElement("div");
      d.appendChild(document.createTextNode(item[0] + " "));
      var b = document.createElement("b"); b.textContent = item[1]; d.appendChild(b);
      stats.appendChild(d);
    });
  }
  function start() {
    var level = LEVELS[levelSel.value];
    size = level.size; mineCount = level.mines;
    cells = [];
    for (var i = 0; i < size * size; i++) cells.push({ mine: false, open: false, flag: false, count: 0 });
    started = false; over = false; flags = 0; startTime = null;
    if (timerId) clearInterval(timerId);
    timerId = setInterval(renderStats, 500);
    msg.textContent = "";
    board.innerHTML = "";
    board.style.gridTemplateColumns = "repeat(" + size + ", 36px)";
    cells.forEach(function (cell, i) {
      var btn = document.createElement("button");
      btn.type = "button"; btn.className = "ms-cell"; btn.textContent = "";
      var x = i % size, y = Math.floor(i / size);
      btn.addEventListener("click", function () { onCell(x, y); });
      btn.addEventListener("contextmenu", function (e) { e.preventDefault(); toggleFlag(x, y); });
      board.appendChild(btn);
    });
    renderStats();
  }
  function placeMines(safeX, safeY) {
    var safe = {};
    safe[idx(safeX, safeY)] = true;
    neighbors(safeX, safeY).forEach(function (p) { safe[idx(p[0], p[1])] = true; });
    var placed = 0;
    while (placed < mineCount) {
      var i = Math.floor(Math.random() * size * size);
      if (cells[i].mine || safe[i]) continue;
      cells[i].mine = true; placed += 1;
    }
    for (var y = 0; y < size; y++) for (var x = 0; x < size; x++) {
      cells[idx(x, y)].count = neighbors(x, y).filter(function (p) { return cells[idx(p[0], p[1])].mine; }).length;
    }
  }
  function drawCell(x, y) {
    var cell = cells[idx(x, y)];
    var btn = board.children[idx(x, y)];
    btn.className = "ms-cell" + (cell.open ? " open" : "") + (cell.flag && !cell.open ? " flag" : "") + (cell.open && cell.mine ? " mine" : "");
    btn.textContent = cell.open ? (cell.mine ? "✹" : cell.count > 0 ? String(cell.count) : "") : cell.flag ? "⚑" : "";
    btn.style.color = cell.open && !cell.mine ? COLORS[cell.count] : "";
  }
  function openCell(x, y) {
    var stack = [[x, y]];
    while (stack.length > 0) {
      var p = stack.pop();
      var cell = cells[idx(p[0], p[1])];
      if (cell.open || cell.flag) continue;
      cell.open = true;
      drawCell(p[0], p[1]);
      if (cell.count === 0 && !cell.mine) {
        neighbors(p[0], p[1]).forEach(function (n) { stack.push(n); });
      }
    }
  }
  function checkWin() {
    var opened = cells.filter(function (c) { return c.open; }).length;
    if (opened === size * size - mineCount) {
      over = true;
      clearInterval(timerId);
      msg.style.color = "#166534";
      msg.textContent = JA ? "クリア！ " + elapsed() + "秒でした。" : "You win! Time: " + elapsed() + "s.";
    }
  }
  function onCell(x, y) {
    if (over) return;
    if (flagMode) { toggleFlag(x, y); return; }
    var cell = cells[idx(x, y)];
    if (cell.open || cell.flag) return;
    if (!started) { placeMines(x, y); started = true; startTime = Date.now(); }
    if (cell.mine) {
      over = true;
      clearInterval(timerId);
      cells.forEach(function (c, i) { if (c.mine) { c.open = true; drawCell(i % size, Math.floor(i / size)); } });
      msg.style.color = "#dc2626";
      msg.textContent = JA ? "地雷を踏みました…「最初から」で再挑戦。" : "Boom. Press Restart to try again.";
      return;
    }
    openCell(x, y);
    checkWin();
    renderStats();
  }
  function toggleFlag(x, y) {
    if (over) return;
    var cell = cells[idx(x, y)];
    if (cell.open) return;
    cell.flag = !cell.flag;
    flags += cell.flag ? 1 : -1;
    drawCell(x, y);
    renderStats();
  }
  flagBtn.addEventListener("click", function () {
    flagMode = !flagMode;
    flagBtn.classList.toggle("on", flagMode);
    flagBtn.textContent = (JA ? "旗モード: " : "Flag mode: ") + (flagMode ? "ON" : "OFF");
  });
  restartBtn.addEventListener("click", start);
  levelSel.addEventListener("change", start);
  start();
})();
</script>
</div></section>`;
  }
};
