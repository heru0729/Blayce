export default {
  slug: "life-game",
  section: "games",
  title: { en: "Game of Life — BLAYCE Games", ja: "ライフゲーム — BLAYCEゲーム" },
  desc: {
    en: "Draw cells and watch patterns evolve in Conway's Game of Life, running right in your browser.",
    ja: "セルを描いて模様の進化を眺める、ブラウザで動くコンウェイのライフゲームです。"
  },
  card: {
    en: "Simple rules, endless patterns. Draw cells and press play.",
    ja: "単純なルールから無限の模様。セルを描いて再生しよう。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← ゲーム一覧に戻る" : "← Back to Games"}</a></p>
<h1>${ja ? "ライフゲーム" : "Game of Life"}</h1>
<p class="lead">${ja ? "生と死の単純なルールだけで、模様が生き物のように進化していくシミュレーションです。" : "A simulation where patterns evolve like living things, driven by nothing but simple rules of birth and death."}</p>

<style>
.lg-wrap{max-width:760px;margin:0 auto}
.lg-canvas{display:block;width:100%;max-width:100%;height:auto;background:#0a0d16;border:1px solid #232a3d;border-radius:14px;touch-action:none;cursor:crosshair}
.lg-bar{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin:12px 0}
.lg-btn{min-height:44px;padding:10px 16px;border:1px solid #2b3550;border-radius:10px;background:#141a2c;color:#eef2ff;font-weight:700;font-size:14px;cursor:pointer}
.lg-btn:active{transform:scale(.97)}
.lg-btn.lg-main{background:#7c8cff;color:#06070c;border-color:#7c8cff}
.lg-stat{color:#96a0b5;font-size:14px}
.lg-stat b{color:#eef2ff;font-variant-numeric:tabular-nums}
.lg-speed{display:flex;align-items:center;gap:8px;color:#96a0b5;font-size:14px}
.lg-speed input[type=range]{width:120px;min-height:44px;accent-color:#56e1e9}
.lg-label{color:#96a0b5;font-size:13px;margin-right:2px}
</style>

<div class="lg-wrap">
  <canvas class="lg-canvas" id="lg-canvas" width="672" height="432" aria-label="${ja ? "ライフゲームの盤面" : "Game of Life board"}"></canvas>
  <div class="lg-bar">
    <button class="lg-btn lg-main" id="lg-play" type="button">${ja ? "▶ 再生" : "▶ Play"}</button>
    <button class="lg-btn" id="lg-step" type="button">${ja ? "1ステップ" : "Step"}</button>
    <button class="lg-btn" id="lg-clear" type="button">${ja ? "クリア" : "Clear"}</button>
    <button class="lg-btn" id="lg-random" type="button">${ja ? "ランダム" : "Random"}</button>
    <label class="lg-speed">${ja ? "速度" : "Speed"}<input type="range" id="lg-speed" min="1" max="30" value="10"></label>
    <span class="lg-stat">${ja ? "世代" : "Generation"}: <b id="lg-gen">0</b></span>
    <span class="lg-stat">${ja ? "セル" : "Cells"}: <b id="lg-pop">0</b></span>
  </div>
  <div class="lg-bar">
    <span class="lg-label">${ja ? "プリセット:" : "Presets:"}</span>
    <button class="lg-btn" id="lg-glider" type="button">${ja ? "グライダー" : "Glider"}</button>
    <button class="lg-btn" id="lg-pulsar" type="button">${ja ? "パルサー" : "Pulsar"}</button>
    <button class="lg-btn" id="lg-gun" type="button">${ja ? "グライダー銃" : "Glider Gun"}</button>
  </div>
</div>

<h2>${ja ? "遊び方" : "How to play"}</h2>
<p>${ja
  ? "盤面をタップ・ドラッグするとセルを描けます（生きているセルから始めると消しゴムになります）。再生ボタンを押すと、「周囲に仲間が3ついると誕生、2〜3つなら生存、それ以外は死滅」というルールで世代が進みます。端は反対側とつながっています。プリセットのグライダー銃は、グライダーを無限に撃ち出し続ける有名な模様です。ランダムからどんな模様が残るか眺めるのもおすすめです。"
  : "Tap or drag on the board to draw cells (starting on a live cell erases instead). Press Play and generations advance by one rule: a dead cell with exactly three neighbours is born, a live cell with two or three neighbours survives, everything else dies. The edges wrap around. The Glider Gun preset famously fires gliders forever, and starting from Random is a great way to watch order emerge from noise."}</p>

<script>
(function(){
  var JA = ${ja};
  var COLS = 56, ROWS = 36, CELL = 12;
  var canvas = document.getElementById('lg-canvas');
  var ctx = canvas.getContext('2d');
  var genEl = document.getElementById('lg-gen');
  var popEl = document.getElementById('lg-pop');
  var playBtn = document.getElementById('lg-play');
  var speedEl = document.getElementById('lg-speed');
  var grid = new Uint8Array(COLS*ROWS);
  var gen = 0, playing = false, lastTime = 0, acc = 0;

  function idx(x,y){ return ((y+ROWS)%ROWS)*COLS + ((x+COLS)%COLS); }
  function draw(){
    ctx.fillStyle = '#0a0d16';
    ctx.fillRect(0,0,canvas.width,canvas.height);
    ctx.strokeStyle = 'rgba(124,140,255,0.07)';
    ctx.lineWidth = 1;
    ctx.beginPath();
    for(var x=1;x<COLS;x++){ ctx.moveTo(x*CELL+0.5,0); ctx.lineTo(x*CELL+0.5,canvas.height); }
    for(var y=1;y<ROWS;y++){ ctx.moveTo(0,y*CELL+0.5); ctx.lineTo(canvas.width,y*CELL+0.5); }
    ctx.stroke();
    var pop = 0;
    for(var yy=0;yy<ROWS;yy++) for(var xx=0;xx<COLS;xx++){
      if(grid[yy*COLS+xx]){
        pop++;
        ctx.fillStyle = '#56e1e9';
        ctx.fillRect(xx*CELL+1, yy*CELL+1, CELL-2, CELL-2);
      }
    }
    genEl.textContent = gen;
    popEl.textContent = pop;
  }
  function step(){
    var next = new Uint8Array(COLS*ROWS);
    for(var y=0;y<ROWS;y++) for(var x=0;x<COLS;x++){
      var n = 0;
      for(var dy=-1;dy<=1;dy++) for(var dx=-1;dx<=1;dx++){
        if(dx===0 && dy===0) continue;
        n += grid[idx(x+dx,y+dy)];
      }
      var alive = grid[y*COLS+x] === 1;
      next[y*COLS+x] = (alive && (n===2||n===3)) || (!alive && n===3) ? 1 : 0;
    }
    grid = next; gen++;
    draw();
  }
  function loop(t){
    if(!playing) return;
    if(!lastTime) lastTime = t;
    acc += t - lastTime; lastTime = t;
    var interval = 1000 / Number(speedEl.value);
    while(acc >= interval){ step(); acc -= interval; }
    requestAnimationFrame(loop);
  }
  function setPlaying(on){
    playing = on; lastTime = 0; acc = 0;
    playBtn.textContent = on ? (JA ? '⏸ 停止' : '⏸ Pause') : (JA ? '▶ 再生' : '▶ Play');
    if(on) requestAnimationFrame(loop);
  }
  playBtn.addEventListener('click', function(){ setPlaying(!playing); });
  document.getElementById('lg-step').addEventListener('click', function(){ setPlaying(false); step(); });
  document.getElementById('lg-clear').addEventListener('click', function(){
    setPlaying(false); grid = new Uint8Array(COLS*ROWS); gen = 0; draw();
  });
  document.getElementById('lg-random').addEventListener('click', function(){
    for(var i=0;i<grid.length;i++) grid[i] = Math.random() < 0.22 ? 1 : 0;
    gen = 0; draw();
  });

  function place(cells, ox, oy){
    setPlaying(false);
    grid = new Uint8Array(COLS*ROWS); gen = 0;
    cells.forEach(function(c){ grid[idx(ox+c[0], oy+c[1])] = 1; });
    draw();
  }
  document.getElementById('lg-glider').addEventListener('click', function(){
    place([[1,0],[2,1],[0,2],[1,2],[2,2]], 4, 4);
  });
  document.getElementById('lg-pulsar').addEventListener('click', function(){
    var rows = ['..OOO...OOO..','.............','O....O.O....O','O....O.O....O','O....O.O....O','..OOO...OOO..','.............','..OOO...OOO..','O....O.O....O','O....O.O....O','O....O.O....O','.............','..OOO...OOO..'];
    var cells = [];
    rows.forEach(function(row,y){ for(var x=0;x<row.length;x++) if(row[x]==='O') cells.push([x,y]); });
    place(cells, 21, 11);
  });
  document.getElementById('lg-gun').addEventListener('click', function(){
    var gun = [[24,0],[22,1],[24,1],[12,2],[13,2],[20,2],[21,2],[34,2],[35,2],[11,3],[15,3],[20,3],[21,3],[34,3],[35,3],[0,4],[1,4],[10,4],[16,4],[20,4],[21,4],[0,5],[1,5],[10,5],[14,5],[16,5],[17,5],[22,5],[24,5],[10,6],[16,6],[24,6],[11,7],[15,7],[12,8],[13,8]];
    place(gun, 8, 12);
  });

  var painting = false, paintValue = 1;
  function cellFromEvent(e){
    var rect = canvas.getBoundingClientRect();
    var x = Math.floor((e.clientX-rect.left) / rect.width * COLS);
    var y = Math.floor((e.clientY-rect.top) / rect.height * ROWS);
    if(x<0||x>=COLS||y<0||y>=ROWS) return null;
    return [x,y];
  }
  canvas.addEventListener('pointerdown', function(e){
    e.preventDefault();
    canvas.setPointerCapture(e.pointerId);
    var c = cellFromEvent(e); if(!c) return;
    paintValue = grid[c[1]*COLS+c[0]] ? 0 : 1;
    painting = true;
    grid[c[1]*COLS+c[0]] = paintValue;
    draw();
  });
  canvas.addEventListener('pointermove', function(e){
    if(!painting) return;
    var c = cellFromEvent(e); if(!c) return;
    grid[c[1]*COLS+c[0]] = paintValue;
    draw();
  });
  function stopPaint(){ painting = false; }
  canvas.addEventListener('pointerup', stopPaint);
  canvas.addEventListener('pointercancel', stopPaint);

  place([[1,0],[2,1],[0,2],[1,2],[2,2]], 4, 4);
})();
</script>
</div></section>`;
  }
};
