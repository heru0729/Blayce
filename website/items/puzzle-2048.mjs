export default {
  slug: "puzzle-2048",
  section: "games",
  title: { en: "2048 Puzzle — BLAYCE Games", ja: "2048パズル — BLAYCEゲーム" },
  desc: {
    en: "Play the 2048 sliding tile puzzle in your browser. Merge matching numbers and aim for the 2048 tile.",
    ja: "ブラウザで遊べる2048パズル。同じ数字を合体させて2048タイルを目指そう。"
  },
  card: {
    en: "Slide and merge number tiles to reach 2048. Arrow keys and swipe supported.",
    ja: "数字タイルを滑らせて合体、2048を目指す。矢印キー・スワイプ対応。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← ゲーム一覧に戻る" : "← Back to Games"}</a></p>
<h1>${ja ? "2048パズル" : "2048 Puzzle"}</h1>
<p class="lead">${ja ? "タイルを上下左右に滑らせて、同じ数字同士を合体させましょう。2048のタイルを作れたらクリアです。" : "Slide the tiles up, down, left, or right to merge matching numbers. Make a 2048 tile to win."}</p>
<style>
.pz-wrap{max-width:440px;margin:0 auto;text-align:center}
.pz-hud{display:flex;justify-content:space-between;gap:12px;margin:12px 0;font-size:15px;color:#eef2ff}
.pz-hud b{color:#56e1e9}
#pz-board{background:#0a0d16;border:1px solid #232946;border-radius:12px;padding:10px;display:grid;grid-template-columns:repeat(4,1fr);gap:10px;touch-action:none;max-width:100%;box-sizing:border-box}
.pz-cell{aspect-ratio:1;border-radius:8px;background:#141a2e;display:flex;align-items:center;justify-content:center;font-weight:700;font-size:clamp(18px,6vw,30px);color:#eef2ff;user-select:none}
.pz-v2{background:#2a3358}.pz-v4{background:#33406e}.pz-v8{background:#3d4f9e}.pz-v16{background:#4a5fc4}
.pz-v32{background:#5a6fe0;color:#fff}.pz-v64{background:#7c8cff;color:#06070c}
.pz-v128{background:#3fb6c9;color:#06070c}.pz-v256{background:#56e1e9;color:#06070c}
.pz-v512{background:#8affc1;color:#06070c}.pz-v1024{background:#ffd166;color:#06070c}
.pz-v2048{background:#ff8fab;color:#06070c}.pz-vbig{background:#eef2ff;color:#06070c}
.pz-status{min-height:24px;margin:10px 0;color:#96a0b5;font-size:15px}
.pz-start{min-height:44px;padding:10px 28px;font-size:16px}
</style>
<div class="pz-wrap">
<div class="pz-hud"><span>${ja ? "スコア" : "Score"}: <b id="pz-score">0</b></span><span>${ja ? "ベスト" : "Best"}: <b id="pz-best">0</b></span></div>
<div id="pz-board" aria-label="${ja ? "2048パズルの盤面" : "2048 puzzle board"}"></div>
<p class="pz-status" id="pz-status">${ja ? "矢印キーまたはスワイプでタイルを動かそう" : "Use arrow keys or swipe to move the tiles"}</p>
<button class="btn pz-start" id="pz-start" type="button">${ja ? "新しいゲーム" : "New game"}</button>
</div>
<h2>${ja ? "遊び方" : "How to play"}</h2>
<p>${ja ? "矢印キー（またはWASD）、スマホでは盤面のスワイプで全タイルがその方向へ滑ります。同じ数字のタイル同士がぶつかると合体して2倍になり、その分スコアが増えます。動かすたびに新しいタイル（2か4）が1枚現れます。盤面が埋まってどこにも動かせなくなったらゲームオーバー。2048を作っても、そのまま続けて遊べます。" : "Press the arrow keys (or WASD), or swipe the board on mobile, to slide every tile in that direction. Two tiles with the same number merge into one worth double, adding to your score. A new tile (2 or 4) appears after each move. If the board fills up with no moves left, it's game over. Reaching 2048 wins, and you can keep going."}</p>
<script>
(function(){
var JA = ${ja};
var boardEl = document.getElementById('pz-board');
var scoreEl = document.getElementById('pz-score');
var bestEl = document.getElementById('pz-best');
var statusEl = document.getElementById('pz-status');
var startBtn = document.getElementById('pz-start');
var grid, score, over, won;
var best = 0;
try { best = parseInt(localStorage.getItem('blayce-2048-best') || '0', 10) || 0; } catch(e) { best = 0; }
bestEl.textContent = String(best);
function emptyCells(){
  var cells = [];
  for(var r = 0; r < 4; r++) for(var c = 0; c < 4; c++) if(grid[r][c] === 0) cells.push([r, c]);
  return cells;
}
function addTile(){
  var cells = emptyCells();
  if(cells.length === 0) return;
  var pick = cells[Math.floor(Math.random() * cells.length)];
  grid[pick[0]][pick[1]] = Math.random() < 0.9 ? 2 : 4;
}
function render(){
  boardEl.innerHTML = '';
  for(var r = 0; r < 4; r++){
    for(var c = 0; c < 4; c++){
      var v = grid[r][c];
      var d = document.createElement('div');
      d.className = 'pz-cell' + (v === 0 ? '' : (v > 2048 ? ' pz-vbig' : ' pz-v' + v));
      d.textContent = v === 0 ? '' : String(v);
      boardEl.appendChild(d);
    }
  }
  scoreEl.textContent = String(score);
  if(score > best){
    best = score;
    bestEl.textContent = String(best);
    try { localStorage.setItem('blayce-2048-best', String(best)); } catch(e) {}
  }
}
function slideLine(line){
  var nums = line.filter(function(v){ return v !== 0; });
  var out = [];
  for(var i = 0; i < nums.length; i++){
    if(i + 1 < nums.length && nums[i] === nums[i + 1]){
      var merged = nums[i] * 2;
      out.push(merged);
      score += merged;
      if(merged === 2048 && !won){
        won = true;
        statusEl.textContent = JA ? '2048達成！ そのまま続けられます' : 'You made 2048! Keep going if you like';
      }
      i += 1;
    } else {
      out.push(nums[i]);
    }
  }
  while(out.length < 4) out.push(0);
  return out;
}
function canMove(){
  if(emptyCells().length > 0) return true;
  for(var r = 0; r < 4; r++){
    for(var c = 0; c < 4; c++){
      if(c + 1 < 4 && grid[r][c] === grid[r][c + 1]) return true;
      if(r + 1 < 4 && grid[r][c] === grid[r + 1][c]) return true;
    }
  }
  return false;
}
function move(dx, dy){
  if(over) return;
  var before = JSON.stringify(grid);
  var r, c, line, slid;
  if(dx !== 0){
    for(r = 0; r < 4; r++){
      line = grid[r].slice();
      if(dx > 0) line.reverse();
      slid = slideLine(line);
      if(dx > 0) slid.reverse();
      grid[r] = slid;
    }
  } else {
    for(c = 0; c < 4; c++){
      line = [grid[0][c], grid[1][c], grid[2][c], grid[3][c]];
      if(dy > 0) line.reverse();
      slid = slideLine(line);
      if(dy > 0) slid.reverse();
      for(r = 0; r < 4; r++) grid[r][c] = slid[r];
    }
  }
  if(JSON.stringify(grid) === before) return;
  addTile();
  render();
  if(!canMove()){
    over = true;
    statusEl.textContent = (JA ? 'ゲームオーバー！ スコア ' : 'Game over! Score ') + score;
  }
}
function start(){
  grid = [[0,0,0,0],[0,0,0,0],[0,0,0,0],[0,0,0,0]];
  score = 0; over = false; won = false;
  addTile(); addTile();
  statusEl.textContent = JA ? '矢印キーまたはスワイプでタイルを動かそう' : 'Use arrow keys or swipe to move the tiles';
  render();
}
startBtn.addEventListener('click', start);
document.addEventListener('keydown', function(e){
  var t = e.target;
  if(t && (t.tagName === 'INPUT' || t.tagName === 'TEXTAREA' || t.tagName === 'SELECT')) return;
  var k = e.key;
  if(k === 'ArrowUp' || k === 'w' || k === 'W'){ e.preventDefault(); move(0, -1); }
  else if(k === 'ArrowDown' || k === 's' || k === 'S'){ e.preventDefault(); move(0, 1); }
  else if(k === 'ArrowLeft' || k === 'a' || k === 'A'){ e.preventDefault(); move(-1, 0); }
  else if(k === 'ArrowRight' || k === 'd' || k === 'D'){ e.preventDefault(); move(1, 0); }
});
var touchX = null, touchY = null;
boardEl.addEventListener('touchstart', function(e){
  var t = e.changedTouches[0];
  touchX = t.clientX; touchY = t.clientY;
}, {passive:true});
boardEl.addEventListener('touchmove', function(e){ e.preventDefault(); }, {passive:false});
boardEl.addEventListener('touchend', function(e){
  if(touchX === null) return;
  var t = e.changedTouches[0];
  var dx = t.clientX - touchX, dy = t.clientY - touchY;
  touchX = null; touchY = null;
  if(Math.abs(dx) < 24 && Math.abs(dy) < 24) return;
  if(Math.abs(dx) > Math.abs(dy)) move(dx > 0 ? 1 : -1, 0);
  else move(0, dy > 0 ? 1 : -1);
}, {passive:true});
start();
})();
</script>
</div></section>`;
  }
};
