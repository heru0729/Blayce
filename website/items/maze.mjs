export default {
  slug: "maze",
  section: "games",
  title: { en: "Maze — BLAYCE Games", ja: "迷路 — BLAYCEゲーム" },
  desc: {
    en: "Race through a randomly generated maze to the goal in this browser game with three difficulty levels.",
    ja: "ランダム生成の迷路を抜けてゴールを目指す、難易度3段階のブラウザゲームです。"
  },
  card: {
    en: "A fresh maze every time. Reach the goal as fast as you can.",
    ja: "毎回ちがう迷路。最速でゴールにたどり着けるか？"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← ゲーム一覧に戻る" : "← Back to Games"}</a></p>
<h1>${ja ? "迷路" : "Maze"}</h1>
<p class="lead">${ja ? "毎回ランダムに生成される迷路を抜けて、右下のゴールを目指しましょう。" : "Find your way through a freshly generated maze to the goal in the bottom-right corner."}</p>

<style>
.mz-wrap{max-width:560px;margin:0 auto}
.mz-canvas{display:block;width:100%;max-width:100%;height:auto;background:#0a0d16;border:1px solid #232a3d;border-radius:14px;touch-action:none}
.mz-bar{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin:12px 0}
.mz-btn{min-height:44px;padding:10px 16px;border:1px solid #2b3550;border-radius:10px;background:#141a2c;color:#eef2ff;font-weight:700;font-size:14px;cursor:pointer}
.mz-btn:active{transform:scale(.97)}
.mz-btn.mz-main{background:#7c8cff;color:#06070c;border-color:#7c8cff}
.mz-btn.mz-on{border-color:#56e1e9;color:#56e1e9}
.mz-stat{color:#96a0b5;font-size:15px}
.mz-stat b{color:#eef2ff;font-variant-numeric:tabular-nums}
.mz-msg{min-height:28px;text-align:center;font-size:19px;font-weight:700;color:#56e1e9;margin:8px 0}
.mz-pad{display:grid;grid-template-columns:repeat(3,64px);grid-template-rows:repeat(3,64px);gap:6px;justify-content:center;margin:14px auto 4px}
.mz-pad button{border:1px solid #2b3550;border-radius:12px;background:#141a2c;color:#eef2ff;font-size:24px;cursor:pointer;min-height:44px;touch-action:none;user-select:none;-webkit-user-select:none}
.mz-pad button:active{background:#232c47}
.mz-pad .mz-blank{visibility:hidden}
</style>

<div class="mz-wrap">
  <div class="mz-bar">
    <button class="mz-btn mz-diff" data-size="9" type="button">${ja ? "かんたん" : "Easy"}</button>
    <button class="mz-btn mz-diff mz-on" data-size="14" type="button">${ja ? "ふつう" : "Normal"}</button>
    <button class="mz-btn mz-diff" data-size="21" type="button">${ja ? "むずかしい" : "Hard"}</button>
    <button class="mz-btn mz-main" id="mz-new" type="button">${ja ? "新しい迷路" : "New Maze"}</button>
    <span class="mz-stat">${ja ? "タイム" : "Time"}: <b id="mz-time">0.0</b>${ja ? "秒" : "s"}</span>
  </div>
  <canvas class="mz-canvas" id="mz-canvas" width="620" height="620" aria-label="${ja ? "迷路" : "Maze"}"></canvas>
  <p class="mz-msg" id="mz-msg" aria-live="polite"></p>
  <div class="mz-pad" aria-label="${ja ? "方向ボタン" : "Direction pad"}">
    <span class="mz-blank"></span>
    <button type="button" data-dir="0,-1" aria-label="${ja ? "上" : "Up"}">▲</button>
    <span class="mz-blank"></span>
    <button type="button" data-dir="-1,0" aria-label="${ja ? "左" : "Left"}">◀</button>
    <button type="button" data-dir="0,1" aria-label="${ja ? "下" : "Down"}">▼</button>
    <button type="button" data-dir="1,0" aria-label="${ja ? "右" : "Right"}">▶</button>
  </div>
</div>

<h2>${ja ? "遊び方" : "How to play"}</h2>
<p>${ja
  ? "矢印キーまたはWASDで、水色の丸を動かして右下のゴール（緑のマス）を目指します。スマホでは画面下の方向ボタンが使えます。迷路は毎回ランダムに生成され、難易度を上げるとマスが細かくなります。最初の一歩からタイマーが動き出すので、最速クリアを目指しましょう。"
  : "Move the cyan dot with the arrow keys or WASD and reach the green goal in the bottom-right. On a phone, use the direction pad below the maze. Every maze is generated at random, and higher difficulties use a finer grid. The timer starts on your first step, so go for a fast clear."}</p>

<script>
(function(){
  var JA = ${ja};
  var canvas = document.getElementById('mz-canvas');
  var ctx = canvas.getContext('2d');
  var timeEl = document.getElementById('mz-time');
  var msgEl = document.getElementById('mz-msg');
  var cells = 14, tiles = 0, grid = [], px = 1, py = 1;
  var startAt = 0, timerId = 0, playing = false, cleared = false;

  function generate(){
    tiles = cells*2+1;
    grid = [];
    for(var y=0;y<tiles;y++){ grid.push(new Array(tiles).fill(1)); }
    var stack = [[0,0]];
    grid[1][1] = 0;
    var visited = {};
    visited['0,0'] = true;
    while(stack.length){
      var cur = stack[stack.length-1];
      var cx = cur[0], cy = cur[1];
      var dirs = [[1,0],[-1,0],[0,1],[0,-1]].filter(function(d){
        var nx = cx+d[0], ny = cy+d[1];
        return nx>=0 && ny>=0 && nx<cells && ny<cells && !visited[nx+','+ny];
      });
      if(!dirs.length){ stack.pop(); continue; }
      var d = dirs[Math.floor(Math.random()*dirs.length)];
      var nx = cx+d[0], ny = cy+d[1];
      grid[cy*2+1+d[1]][cx*2+1+d[0]] = 0;
      grid[ny*2+1][nx*2+1] = 0;
      visited[nx+','+ny] = true;
      stack.push([nx,ny]);
    }
    px = 1; py = 1;
    playing = false; cleared = false;
    cancelAnimationFrame(timerId);
    timeEl.textContent = '0.0';
    msgEl.textContent = '';
    draw();
  }

  function draw(){
    var s = canvas.width / tiles;
    ctx.fillStyle = '#0a0d16';
    ctx.fillRect(0,0,canvas.width,canvas.height);
    for(var y=0;y<tiles;y++) for(var x=0;x<tiles;x++){
      if(grid[y][x]===1){
        ctx.fillStyle = '#26304d';
        ctx.fillRect(x*s, y*s, s+0.5, s+0.5);
      }
    }
    ctx.fillStyle = '#3ddc84';
    ctx.fillRect((tiles-2)*s+1, (tiles-2)*s+1, s-2, s-2);
    ctx.fillStyle = '#56e1e9';
    ctx.beginPath();
    ctx.arc((px+0.5)*s, (py+0.5)*s, s*0.36, 0, Math.PI*2);
    ctx.fill();
  }

  function tick(){
    if(!playing) return;
    timeEl.textContent = ((Date.now()-startAt)/1000).toFixed(1);
    timerId = requestAnimationFrame(tick);
  }

  function move(dx, dy){
    if(cleared) return;
    var nx = px+dx, ny = py+dy;
    if(nx<0||ny<0||nx>=tiles||ny>=tiles||grid[ny][nx]===1) return;
    if(!playing){ playing = true; startAt = Date.now(); tick(); }
    px = nx; py = ny;
    draw();
    if(px===tiles-2 && py===tiles-2){
      cleared = true; playing = false;
      cancelAnimationFrame(timerId);
      var t = ((Date.now()-startAt)/1000).toFixed(1);
      timeEl.textContent = t;
      msgEl.textContent = JA ? ('ゴール！ ' + t + '秒') : ('Goal! ' + t + 's');
    }
  }

  document.addEventListener('keydown', function(e){
    var k = e.key.toLowerCase();
    var map = { arrowup:[0,-1], w:[0,-1], arrowdown:[0,1], s:[0,1], arrowleft:[-1,0], a:[-1,0], arrowright:[1,0], d:[1,0] };
    if(map[k]){
      e.preventDefault();
      move(map[k][0], map[k][1]);
    }
  });

  document.querySelectorAll('.mz-pad button').forEach(function(b){
    var parts = b.getAttribute('data-dir').split(',');
    var dx = Number(parts[0]), dy = Number(parts[1]);
    var repeatId = 0;
    function start(e){
      e.preventDefault();
      move(dx,dy);
      repeatId = setInterval(function(){ move(dx,dy); }, 160);
    }
    function stop(){ clearInterval(repeatId); }
    b.addEventListener('pointerdown', start);
    b.addEventListener('pointerup', stop);
    b.addEventListener('pointerleave', stop);
    b.addEventListener('pointercancel', stop);
  });

  document.querySelectorAll('.mz-diff').forEach(function(b){
    b.addEventListener('click', function(){
      document.querySelectorAll('.mz-diff').forEach(function(o){ o.classList.remove('mz-on'); });
      b.classList.add('mz-on');
      cells = Number(b.getAttribute('data-size'));
      generate();
    });
  });
  document.getElementById('mz-new').addEventListener('click', generate);
  generate();
})();
</script>
</div></section>`;
  }
};
