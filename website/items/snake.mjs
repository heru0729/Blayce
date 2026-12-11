export default {
  slug: "snake",
  section: "games",
  title: { en: "Snake — BLAYCE Games", ja: "スネーク — BLAYCEゲーム" },
  desc: {
    en: "Play Snake in your browser: eat the food, grow longer, and don't bite yourself. Keyboard, swipe, and on-screen buttons supported.",
    ja: "ブラウザで遊べるスネーク。エサを食べて長くなり、自分にぶつからないよう生き延びよう。キー・スワイプ・画面ボタン対応。"
  },
  card: {
    en: "Eat, grow, survive. The classic snake game with keyboard, swipe, and button controls.",
    ja: "食べて、伸びて、生き延びる。キー・スワイプ・ボタン対応の定番スネーク。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← ゲーム一覧に戻る" : "← Back to Games"}</a></p>
<h1>${ja ? "スネーク" : "Snake"}</h1>
<p class="lead">${ja ? "エサを食べるたびに体が伸びて、少しずつ速くなります。壁や自分の体にぶつかったらゲームオーバー。" : "Every bite makes you longer and a little faster. Hit a wall or yourself and it's game over."}</p>
<style>
.sn-wrap{max-width:480px;margin:0 auto;text-align:center}
.sn-hud{display:flex;justify-content:space-between;gap:12px;margin:12px 0;font-size:15px;color:#eef2ff}
.sn-hud b{color:#56e1e9}
#sn-canvas{background:#0a0d16;border:1px solid #232946;border-radius:12px;max-width:100%;height:auto;touch-action:none;display:block;margin:0 auto}
.sn-status{min-height:24px;margin:10px 0;color:#96a0b5;font-size:15px}
.sn-pad{display:grid;grid-template-columns:64px 64px 64px;grid-template-rows:52px 52px 52px;gap:6px;justify-content:center;margin:14px auto 4px}
.sn-pad button{background:#12172a;color:#eef2ff;border:1px solid #2b3358;border-radius:10px;font-size:20px;min-height:44px;cursor:pointer;touch-action:manipulation}
.sn-pad button:active{background:#1d2547}
.sn-up{grid-column:2;grid-row:1}.sn-left{grid-column:1;grid-row:2}.sn-right{grid-column:3;grid-row:2}.sn-down{grid-column:2;grid-row:3}
.sn-start{min-height:44px;padding:10px 28px;font-size:16px}
</style>
<div class="sn-wrap">
<div class="sn-hud"><span>${ja ? "スコア" : "Score"}: <b id="sn-score">0</b></span><span>${ja ? "長さ" : "Length"}: <b id="sn-len">3</b></span><span>${ja ? "ベスト" : "Best"}: <b id="sn-best">0</b></span></div>
<canvas id="sn-canvas" width="400" height="400" aria-label="${ja ? "スネークのゲーム画面" : "Snake game board"}"></canvas>
<p class="sn-status" id="sn-status">${ja ? "スタートボタンを押して開始" : "Press Start to play"}</p>
<button class="btn sn-start" id="sn-start" type="button">${ja ? "スタート" : "Start"}</button>
<div class="sn-pad" aria-label="${ja ? "方向ボタン" : "Direction buttons"}">
<button class="sn-up" id="sn-up" type="button" aria-label="${ja ? "上" : "Up"}">▲</button>
<button class="sn-left" id="sn-left" type="button" aria-label="${ja ? "左" : "Left"}">◀</button>
<button class="sn-right" id="sn-right" type="button" aria-label="${ja ? "右" : "Right"}">▶</button>
<button class="sn-down" id="sn-down" type="button" aria-label="${ja ? "下" : "Down"}">▼</button>
</div>
</div>
<h2>${ja ? "遊び方" : "How to play"}</h2>
<p>${ja ? "矢印キーまたはWASD、スマホでは画面のスワイプか方向ボタンでヘビの向きを変えます。光るエサを食べると体が1マス伸びてスコアが増え、速度も少しずつ上がります。壁や自分の体に当たるとゲームオーバーです。スペースキーでもスタート／リスタートできます。" : "Steer with the arrow keys or WASD, or swipe on the board / tap the direction buttons on mobile. Eating the glowing food grows your snake by one segment, adds score, and slowly raises the speed. Crashing into a wall or your own body ends the game. Space also starts and restarts."}</p>
<script>
(function(){
var JA = ${ja};
var COLS = 20, ROWS = 20, CELL = 20;
var cv = document.getElementById('sn-canvas');
var ctx = cv.getContext('2d');
var scoreEl = document.getElementById('sn-score');
var lenEl = document.getElementById('sn-len');
var bestEl = document.getElementById('sn-best');
var statusEl = document.getElementById('sn-status');
var startBtn = document.getElementById('sn-start');
var snake, dir, nextDir, food, score, timer, speed, playing;
var best = 0;
try { best = parseInt(localStorage.getItem('blayce-snake-best') || '0', 10) || 0; } catch(e) { best = 0; }
bestEl.textContent = String(best);
function placeFood(){
  while(true){
    var x = Math.floor(Math.random() * COLS);
    var y = Math.floor(Math.random() * ROWS);
    var hit = false;
    for(var i = 0; i < snake.length; i++){ if(snake[i].x === x && snake[i].y === y){ hit = true; break; } }
    if(!hit){ food = {x:x, y:y}; return; }
  }
}
function draw(){
  ctx.fillStyle = '#0a0d16';
  ctx.fillRect(0, 0, cv.width, cv.height);
  ctx.strokeStyle = 'rgba(124,140,255,0.07)';
  ctx.lineWidth = 1;
  for(var i = 1; i < COLS; i++){ ctx.beginPath(); ctx.moveTo(i * CELL, 0); ctx.lineTo(i * CELL, cv.height); ctx.stroke(); }
  for(var j = 1; j < ROWS; j++){ ctx.beginPath(); ctx.moveTo(0, j * CELL); ctx.lineTo(cv.width, j * CELL); ctx.stroke(); }
  ctx.fillStyle = '#56e1e9';
  ctx.beginPath();
  ctx.arc(food.x * CELL + CELL / 2, food.y * CELL + CELL / 2, CELL * 0.34, 0, Math.PI * 2);
  ctx.fill();
  for(var k = snake.length - 1; k >= 0; k--){
    var s = snake[k];
    ctx.fillStyle = k === 0 ? '#aebaff' : '#7c8cff';
    var pad = k === 0 ? 1 : 2;
    ctx.fillRect(s.x * CELL + pad, s.y * CELL + pad, CELL - pad * 2, CELL - pad * 2);
  }
  ctx.fillStyle = '#06070c';
  var hx = snake[0].x * CELL, hy = snake[0].y * CELL;
  ctx.fillRect(hx + 5, hy + 6, 3, 3);
  ctx.fillRect(hx + 12, hy + 6, 3, 3);
}
function setStatus(t){ statusEl.textContent = t; }
function reset(){
  snake = [{x:10,y:10},{x:9,y:10},{x:8,y:10}];
  dir = {x:1,y:0}; nextDir = {x:1,y:0};
  score = 0; speed = 160;
  placeFood();
  scoreEl.textContent = '0';
  lenEl.textContent = String(snake.length);
  draw();
}
function gameOver(){
  playing = false;
  clearInterval(timer);
  if(score > best){
    best = score;
    bestEl.textContent = String(best);
    try { localStorage.setItem('blayce-snake-best', String(best)); } catch(e) {}
  }
  setStatus((JA ? 'ゲームオーバー！ スコア ' : 'Game over! Score ') + score);
  startBtn.textContent = JA ? 'もう一度' : 'Play again';
}
function step(){
  dir = nextDir;
  var head = {x: snake[0].x + dir.x, y: snake[0].y + dir.y};
  if(head.x < 0 || head.y < 0 || head.x >= COLS || head.y >= ROWS){ gameOver(); return; }
  for(var i = 0; i < snake.length; i++){
    if(snake[i].x === head.x && snake[i].y === head.y){ gameOver(); return; }
  }
  snake.unshift(head);
  if(head.x === food.x && head.y === food.y){
    score += 10;
    scoreEl.textContent = String(score);
    placeFood();
    if(speed > 70){
      speed = Math.max(70, speed - 4);
      clearInterval(timer);
      timer = setInterval(step, speed);
    }
  } else {
    snake.pop();
  }
  lenEl.textContent = String(snake.length);
  draw();
}
function start(){
  clearInterval(timer);
  reset();
  playing = true;
  setStatus(JA ? 'エサを食べよう！' : 'Go eat the food!');
  startBtn.textContent = JA ? 'リスタート' : 'Restart';
  timer = setInterval(step, speed);
}
function turn(x, y){
  if(!playing) return;
  if(dir.x === -x && dir.y === -y) return;
  if(nextDir.x === -x && nextDir.y === -y) return;
  nextDir = {x:x, y:y};
}
startBtn.addEventListener('click', start);
document.getElementById('sn-up').addEventListener('click', function(){ turn(0,-1); });
document.getElementById('sn-down').addEventListener('click', function(){ turn(0,1); });
document.getElementById('sn-left').addEventListener('click', function(){ turn(-1,0); });
document.getElementById('sn-right').addEventListener('click', function(){ turn(1,0); });
document.addEventListener('keydown', function(e){
  var t = e.target;
  if(t && (t.tagName === 'INPUT' || t.tagName === 'TEXTAREA' || t.tagName === 'SELECT')) return;
  var k = e.key;
  if(k === 'ArrowUp' || k === 'w' || k === 'W'){ e.preventDefault(); turn(0,-1); }
  else if(k === 'ArrowDown' || k === 's' || k === 'S'){ e.preventDefault(); turn(0,1); }
  else if(k === 'ArrowLeft' || k === 'a' || k === 'A'){ e.preventDefault(); turn(-1,0); }
  else if(k === 'ArrowRight' || k === 'd' || k === 'D'){ e.preventDefault(); turn(1,0); }
  else if(k === ' '){ e.preventDefault(); start(); }
});
var touchX = null, touchY = null;
cv.addEventListener('touchstart', function(e){
  var t = e.changedTouches[0];
  touchX = t.clientX; touchY = t.clientY;
}, {passive:true});
cv.addEventListener('touchmove', function(e){ e.preventDefault(); }, {passive:false});
cv.addEventListener('touchend', function(e){
  if(touchX === null) return;
  var t = e.changedTouches[0];
  var dx = t.clientX - touchX, dy = t.clientY - touchY;
  touchX = null; touchY = null;
  if(Math.abs(dx) < 18 && Math.abs(dy) < 18) return;
  if(Math.abs(dx) > Math.abs(dy)) turn(dx > 0 ? 1 : -1, 0);
  else turn(0, dy > 0 ? 1 : -1);
}, {passive:true});
reset();
})();
</script>
</div></section>`;
  }
};
