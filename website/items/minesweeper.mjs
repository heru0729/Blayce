export default {
  slug: "minesweeper",
  section: "games",
  title: { en: "Minesweeper — BLAYCE Games", ja: "マインスイーパー — BLAYCEゲーム" },
  desc: {
    en: "Play Minesweeper in your browser: 9x9 board with 10 mines, flags, a timer, and a guaranteed safe first click.",
    ja: "ブラウザで遊べるマインスイーパー。9×9・地雷10個、旗とタイマー付き、初手は必ず安全。"
  },
  card: {
    en: "Classic 9x9 minesweeper with flags, timer, and a safe first click. Touch friendly.",
    ja: "9×9・地雷10個の定番マインスイーパー。旗・タイマー・初手安全、タッチ対応。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← ゲーム一覧に戻る" : "← Back to Games"}</a></p>
<h1>${ja ? "マインスイーパー" : "Minesweeper"}</h1>
<p class="lead">${ja ? "数字は周囲8マスにある地雷の数です。地雷を避けて、すべての安全なマスを開きましょう。最初の1手は必ず安全です。" : "Numbers tell you how many mines touch that square. Open every safe square without hitting a mine. Your first click is always safe."}</p>
<style>
.ms-wrap{max-width:440px;margin:0 auto;text-align:center}
.ms-hud{display:flex;justify-content:space-between;gap:12px;margin:12px 0;font-size:15px;color:#eef2ff}
.ms-hud b{color:#56e1e9}
#ms-board{background:#0a0d16;border:1px solid #232946;border-radius:12px;padding:8px;display:grid;grid-template-columns:repeat(9,1fr);gap:4px;max-width:100%;box-sizing:border-box}
.ms-cell{aspect-ratio:1;border-radius:6px;border:1px solid #2b3358;background:#1a2140;color:#eef2ff;font-weight:700;font-size:clamp(14px,4.5vw,20px);cursor:pointer;padding:0;min-height:36px;touch-action:manipulation;user-select:none;-webkit-user-select:none}
.ms-cell:active{background:#232c55}
.ms-open{background:#0d1120;border-color:#1c2342;cursor:default}
.ms-mine{background:#5a1f2b}
.ms-boom{background:#c0392b;color:#fff}
.ms-n1{color:#7c8cff}.ms-n2{color:#8affc1}.ms-n3{color:#ff8fab}.ms-n4{color:#b39dff}
.ms-n5{color:#ffd166}.ms-n6{color:#56e1e9}.ms-n7{color:#eef2ff}.ms-n8{color:#96a0b5}
.ms-status{min-height:24px;margin:10px 0;color:#96a0b5;font-size:15px}
.ms-controls{display:flex;gap:10px;justify-content:center;flex-wrap:wrap}
.ms-controls button{min-height:44px;padding:10px 22px;font-size:15px}
.ms-flag-on{background:#7c8cff!important;color:#06070c!important}
</style>
<div class="ms-wrap">
<div class="ms-hud"><span>💣 <b id="ms-left">10</b></span><span>⏱ <b id="ms-time">0</b>${ja ? "秒" : "s"}</span></div>
<div id="ms-board" aria-label="${ja ? "マインスイーパーの盤面" : "Minesweeper board"}"></div>
<p class="ms-status" id="ms-status">${ja ? "マスをクリック／タップして開始" : "Click or tap a square to start"}</p>
<div class="ms-controls">
<button class="btn" id="ms-start" type="button">${ja ? "新しいゲーム" : "New game"}</button>
<button class="btn" id="ms-flagmode" type="button" aria-pressed="false">🚩 ${ja ? "旗モード" : "Flag mode"}</button>
</div>
</div>
<h2>${ja ? "遊び方" : "How to play"}</h2>
<p>${ja ? "左クリック（タップ）でマスを開き、右クリックで旗を立てます。スマホではマスの長押し、または「旗モード」をONにしてタップでも旗を立てられます。数字はそのマスの周囲8マスにある地雷の数です。地雷以外の全マスを開けばクリア、地雷を開いてしまったらゲームオーバーです。最初の1手では地雷を踏まないようになっています。" : "Left-click (or tap) to open a square, right-click to plant a flag. On mobile, long-press a square or turn on Flag mode and tap. A number counts the mines in the eight surrounding squares. Open every non-mine square to win; open a mine and it's game over. The first click never hits a mine."}</p>
<script>
(function(){
var JA = ${ja};
var N = 9, MINES = 10;
var boardEl = document.getElementById('ms-board');
var leftEl = document.getElementById('ms-left');
var timeEl = document.getElementById('ms-time');
var statusEl = document.getElementById('ms-status');
var startBtn = document.getElementById('ms-start');
var flagBtn = document.getElementById('ms-flagmode');
var mine, open, flag, started, over, openedCount, flagCount, flagMode, seconds, timer;
function idx(r, c){ return r * N + c; }
function neighbors(r, c){
  var out = [];
  for(var dr = -1; dr <= 1; dr++){
    for(var dc = -1; dc <= 1; dc++){
      if(dr === 0 && dc === 0) continue;
      var nr = r + dr, nc = c + dc;
      if(nr >= 0 && nr < N && nc >= 0 && nc < N) out.push([nr, nc]);
    }
  }
  return out;
}
function countAround(r, c){
  var n = 0;
  var list = neighbors(r, c);
  for(var i = 0; i < list.length; i++) if(mine[idx(list[i][0], list[i][1])]) n += 1;
  return n;
}
function plantMines(safeR, safeC){
  var banned = {};
  banned[idx(safeR, safeC)] = true;
  var list = neighbors(safeR, safeC);
  for(var i = 0; i < list.length; i++) banned[idx(list[i][0], list[i][1])] = true;
  var placed = 0;
  while(placed < MINES){
    var p = Math.floor(Math.random() * N * N);
    if(banned[p] || mine[p]) continue;
    mine[p] = true;
    placed += 1;
  }
}
function render(){
  boardEl.innerHTML = '';
  for(var r = 0; r < N; r++){
    for(var c = 0; c < N; c++){
      (function(r, c){
        var i = idx(r, c);
        var b = document.createElement('button');
        b.type = 'button';
        b.className = 'ms-cell';
        if(open[i]){
          b.classList.add('ms-open');
          if(mine[i]){
            b.classList.add('ms-mine');
            b.textContent = '💣';
          } else {
            var n = countAround(r, c);
            if(n > 0){ b.textContent = String(n); b.classList.add('ms-n' + n); }
          }
        } else if(flag[i]){
          b.textContent = '🚩';
        }
        b.setAttribute('aria-label', (JA ? 'マス ' : 'Square ') + (r + 1) + '-' + (c + 1));
        b.addEventListener('click', function(){ onTap(r, c); });
        b.addEventListener('contextmenu', function(e){ e.preventDefault(); toggleFlag(r, c); });
        var pressTimer = null, longPressed = false;
        b.addEventListener('touchstart', function(){
          longPressed = false;
          pressTimer = setTimeout(function(){
            longPressed = true;
            toggleFlag(r, c);
          }, 450);
        }, {passive:true});
        b.addEventListener('touchend', function(e){
          if(pressTimer) clearTimeout(pressTimer);
          if(longPressed) e.preventDefault();
        }, {passive:false});
        b.addEventListener('touchmove', function(){
          if(pressTimer) clearTimeout(pressTimer);
        }, {passive:true});
        boardEl.appendChild(b);
      })(r, c);
    }
  }
  leftEl.textContent = String(MINES - flagCount);
}
function stopTimer(){ if(timer) clearInterval(timer); timer = null; }
function endGame(wonGame, boomIdx){
  over = true;
  stopTimer();
  for(var i = 0; i < N * N; i++) if(mine[i]) open[i] = true;
  render();
  if(boomIdx !== null && boomIdx >= 0){
    var cell = boardEl.children[boomIdx];
    if(cell) cell.classList.add('ms-boom');
  }
  statusEl.textContent = wonGame
    ? (JA ? 'クリア！ タイム ' : 'You win! Time: ') + seconds + (JA ? '秒' : 's')
    : (JA ? 'ドカーン！ ゲームオーバー' : 'Boom! Game over');
}
function openCell(r, c){
  var i = idx(r, c);
  if(open[i] || flag[i]) return;
  open[i] = true;
  openedCount += 1;
  if(countAround(r, c) === 0){
    var list = neighbors(r, c);
    for(var k = 0; k < list.length; k++) openCell(list[k][0], list[k][1]);
  }
}
function onTap(r, c){
  if(over) return;
  if(flagMode){ toggleFlag(r, c); return; }
  var i = idx(r, c);
  if(open[i] || flag[i]) return;
  if(!started){
    started = true;
    plantMines(r, c);
    seconds = 0;
    timeEl.textContent = '0';
    timer = setInterval(function(){
      seconds += 1;
      timeEl.textContent = String(seconds);
    }, 1000);
    statusEl.textContent = JA ? '地雷を避けて全マス開こう' : 'Open every safe square';
  }
  if(mine[i]){
    open[i] = true;
    endGame(false, i);
    return;
  }
  openCell(r, c);
  render();
  if(openedCount === N * N - MINES) endGame(true, -1);
}
function toggleFlag(r, c){
  if(over) return;
  var i = idx(r, c);
  if(open[i]) return;
  flag[i] = !flag[i];
  flagCount += flag[i] ? 1 : -1;
  render();
}
function start(){
  mine = []; open = []; flag = [];
  for(var i = 0; i < N * N; i++){ mine.push(false); open.push(false); flag.push(false); }
  started = false; over = false;
  openedCount = 0; flagCount = 0; seconds = 0;
  stopTimer();
  timeEl.textContent = '0';
  statusEl.textContent = JA ? 'マスをクリック／タップして開始' : 'Click or tap a square to start';
  render();
}
startBtn.addEventListener('click', start);
flagBtn.addEventListener('click', function(){
  flagMode = !flagMode;
  flagBtn.classList.toggle('ms-flag-on', flagMode);
  flagBtn.setAttribute('aria-pressed', flagMode ? 'true' : 'false');
});
flagMode = false;
start();
})();
</script>
</div></section>`;
  }
};
