export default {
  slug: "breakout",
  section: "games",
  title: { en: "Breakout — BLAYCE Games", ja: "ブロック崩し — BLAYCEゲーム" },
  desc: {
    en: "Play Breakout in your browser: bounce the ball with your paddle and smash every brick. Mouse and touch supported.",
    ja: "ブラウザで遊べるブロック崩し。パドルでボールを跳ね返して全ブロックを壊そう。マウス・タッチ対応。"
  },
  card: {
    en: "Bounce the ball, smash the bricks. Mouse or touch paddle control with lives and stages.",
    ja: "ボールを跳ね返してブロックを壊す。ライフとステージ付き、マウス・タッチ対応。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← ゲーム一覧に戻る" : "← Back to Games"}</a></p>
<h1>${ja ? "ブロック崩し" : "Breakout"}</h1>
<p class="lead">${ja ? "パドルでボールを跳ね返して、すべてのブロックを壊しましょう。ボールを取りこぼすとライフが減ります。" : "Bounce the ball off your paddle and break every brick. Drop the ball and you lose a life."}</p>
<style>
.br-wrap{max-width:560px;margin:0 auto;text-align:center}
.br-hud{display:flex;justify-content:space-between;gap:12px;margin:12px 0;font-size:15px;color:#eef2ff}
.br-hud b{color:#56e1e9}
#br-canvas{background:#0a0d16;border:1px solid #232946;border-radius:12px;max-width:100%;height:auto;touch-action:none;display:block;margin:0 auto;cursor:pointer}
.br-status{min-height:24px;margin:10px 0;color:#96a0b5;font-size:15px}
.br-start{min-height:44px;padding:10px 28px;font-size:16px}
</style>
<div class="br-wrap">
<div class="br-hud"><span>${ja ? "スコア" : "Score"}: <b id="br-score">0</b></span><span>${ja ? "ライフ" : "Lives"}: <b id="br-lives">3</b></span><span>${ja ? "ステージ" : "Stage"}: <b id="br-stage">1</b></span></div>
<canvas id="br-canvas" width="480" height="420" aria-label="${ja ? "ブロック崩しのゲーム画面" : "Breakout game board"}"></canvas>
<p class="br-status" id="br-status">${ja ? "スタートボタンを押して開始。クリック／タップでもボール発射" : "Press Start, then click or tap to launch the ball"}</p>
<button class="btn br-start" id="br-start" type="button">${ja ? "スタート" : "Start"}</button>
</div>
<h2>${ja ? "遊び方" : "How to play"}</h2>
<p>${ja ? "マウスを動かすか、画面をタッチ＆ドラッグしてパドルを操作します（矢印キーでも移動できます）。パドルの端に当てるほどボールは斜めに飛びます。全ブロックを壊すとステージクリアで、次のステージはボールが速くなります。ライフが尽きたらゲームオーバーです。" : "Move the paddle with your mouse, touch-drag, or the arrow keys. Hitting the ball near the paddle edge sends it off at a sharper angle. Clear all bricks to advance to a faster stage. Lose all lives and it's game over."}</p>
<script>
(function(){
var JA = ${ja};
var cv = document.getElementById('br-canvas');
var ctx = cv.getContext('2d');
var W = cv.width, H = cv.height;
var scoreEl = document.getElementById('br-score');
var livesEl = document.getElementById('br-lives');
var stageEl = document.getElementById('br-stage');
var statusEl = document.getElementById('br-status');
var startBtn = document.getElementById('br-start');
var COLS = 8, ROWS = 5, BW = 52, BH = 18, GAP = 6, TOP = 48;
var LEFT = (W - (COLS * BW + (COLS - 1) * GAP)) / 2;
var COLORS = ['#7c8cff', '#56e1e9', '#8affc1', '#ffd166', '#ff8fab'];
var paddle, ball, bricks, score, lives, stage, playing, launched, raf, keys;
function buildBricks(){
  bricks = [];
  for(var r = 0; r < ROWS; r++){
    for(var c = 0; c < COLS; c++){
      bricks.push({x: LEFT + c * (BW + GAP), y: TOP + r * (BH + GAP), row: r, alive: true});
    }
  }
}
function resetBall(){
  ball = {x: paddle.x + paddle.w / 2, y: paddle.y - 9, vx: 0, vy: 0, r: 7};
  launched = false;
}
function resetAll(){
  paddle = {w: 84, h: 12, x: (W - 84) / 2, y: H - 28};
  score = 0; lives = 3; stage = 1;
  buildBricks();
  resetBall();
  syncHud();
  draw();
}
function syncHud(){
  scoreEl.textContent = String(score);
  livesEl.textContent = String(lives);
  stageEl.textContent = String(stage);
}
function draw(){
  ctx.fillStyle = '#0a0d16';
  ctx.fillRect(0, 0, W, H);
  for(var i = 0; i < bricks.length; i++){
    var b = bricks[i];
    if(!b.alive) continue;
    ctx.fillStyle = COLORS[b.row % COLORS.length];
    ctx.fillRect(b.x, b.y, BW, BH);
  }
  ctx.fillStyle = '#eef2ff';
  ctx.fillRect(paddle.x, paddle.y, paddle.w, paddle.h);
  ctx.fillStyle = '#56e1e9';
  ctx.beginPath();
  ctx.arc(ball.x, ball.y, ball.r, 0, Math.PI * 2);
  ctx.fill();
}
function launch(){
  if(!playing || launched) return;
  var sp = 3.4 + (stage - 1) * 0.5;
  var ang = (Math.random() * 0.7 - 0.35);
  ball.vx = Math.sin(ang) * sp * 1.6;
  ball.vy = -sp * 1.6;
  launched = true;
  statusEl.textContent = JA ? '全ブロックを壊そう！' : 'Break them all!';
}
function stageClear(){
  stage += 1;
  buildBricks();
  resetBall();
  syncHud();
  statusEl.textContent = (JA ? 'ステージクリア！ 次はステージ ' : 'Stage clear! Next: stage ') + stage + (JA ? '。クリック／タップで発射' : '. Click or tap to launch');
  draw();
}
function gameOver(){
  playing = false;
  cancelAnimationFrame(raf);
  statusEl.textContent = (JA ? 'ゲームオーバー！ スコア ' : 'Game over! Score ') + score;
  startBtn.textContent = JA ? 'もう一度' : 'Play again';
  draw();
}
function update(){
  if(keys.left) paddle.x -= 6;
  if(keys.right) paddle.x += 6;
  paddle.x = Math.max(0, Math.min(W - paddle.w, paddle.x));
  if(!launched){
    ball.x = paddle.x + paddle.w / 2;
    ball.y = paddle.y - ball.r - 2;
    draw();
    raf = requestAnimationFrame(update);
    return;
  }
  ball.x += ball.vx;
  ball.y += ball.vy;
  if(ball.x < ball.r){ ball.x = ball.r; ball.vx = Math.abs(ball.vx); }
  if(ball.x > W - ball.r){ ball.x = W - ball.r; ball.vx = -Math.abs(ball.vx); }
  if(ball.y < ball.r){ ball.y = ball.r; ball.vy = Math.abs(ball.vy); }
  if(ball.vy > 0 && ball.y + ball.r >= paddle.y && ball.y - ball.r <= paddle.y + paddle.h &&
     ball.x >= paddle.x - ball.r && ball.x <= paddle.x + paddle.w + ball.r){
    var rel = (ball.x - (paddle.x + paddle.w / 2)) / (paddle.w / 2);
    rel = Math.max(-1, Math.min(1, rel));
    var sp = Math.sqrt(ball.vx * ball.vx + ball.vy * ball.vy);
    var ang = rel * 1.05;
    ball.vx = Math.sin(ang) * sp;
    ball.vy = -Math.cos(ang) * sp;
    ball.y = paddle.y - ball.r - 1;
  }
  var remaining = 0;
  for(var i = 0; i < bricks.length; i++){
    var b = bricks[i];
    if(!b.alive) continue;
    remaining += 1;
    if(ball.x + ball.r > b.x && ball.x - ball.r < b.x + BW &&
       ball.y + ball.r > b.y && ball.y - ball.r < b.y + BH){
      b.alive = false;
      remaining -= 1;
      score += 10;
      syncHud();
      var overlapX = Math.min(ball.x + ball.r - b.x, b.x + BW - (ball.x - ball.r));
      var overlapY = Math.min(ball.y + ball.r - b.y, b.y + BH - (ball.y - ball.r));
      if(overlapX < overlapY) ball.vx = -ball.vx;
      else ball.vy = -ball.vy;
      break;
    }
  }
  if(remaining === 0){ stageClear(); raf = requestAnimationFrame(update); return; }
  if(ball.y - ball.r > H){
    lives -= 1;
    syncHud();
    if(lives <= 0){ gameOver(); return; }
    resetBall();
    statusEl.textContent = (JA ? '落とした！ 残りライフ ' : 'Dropped it! Lives left: ') + lives + (JA ? '。クリック／タップで発射' : '. Click or tap to launch');
  }
  draw();
  raf = requestAnimationFrame(update);
}
function start(){
  cancelAnimationFrame(raf);
  resetAll();
  playing = true;
  statusEl.textContent = JA ? 'クリック／タップでボール発射' : 'Click or tap to launch the ball';
  startBtn.textContent = JA ? 'リスタート' : 'Restart';
  raf = requestAnimationFrame(update);
}
function movePaddleTo(clientX){
  var rect = cv.getBoundingClientRect();
  var x = (clientX - rect.left) * (W / rect.width);
  paddle.x = Math.max(0, Math.min(W - paddle.w, x - paddle.w / 2));
  if(!playing) draw();
}
cv.addEventListener('mousemove', function(e){ movePaddleTo(e.clientX); });
cv.addEventListener('mousedown', function(){ if(playing) launch(); });
cv.addEventListener('touchstart', function(e){
  e.preventDefault();
  movePaddleTo(e.changedTouches[0].clientX);
  if(playing) launch();
}, {passive:false});
cv.addEventListener('touchmove', function(e){
  e.preventDefault();
  movePaddleTo(e.changedTouches[0].clientX);
}, {passive:false});
keys = {left:false, right:false};
document.addEventListener('keydown', function(e){
  var t = e.target;
  if(t && (t.tagName === 'INPUT' || t.tagName === 'TEXTAREA' || t.tagName === 'SELECT')) return;
  if(e.key === 'ArrowLeft'){ e.preventDefault(); keys.left = true; }
  else if(e.key === 'ArrowRight'){ e.preventDefault(); keys.right = true; }
  else if(e.key === ' '){ e.preventDefault(); if(playing && !launched) launch(); else start(); }
});
document.addEventListener('keyup', function(e){
  if(e.key === 'ArrowLeft') keys.left = false;
  if(e.key === 'ArrowRight') keys.right = false;
});
startBtn.addEventListener('click', start);
playing = false;
resetAll();
})();
</script>
</div></section>`;
  }
};
