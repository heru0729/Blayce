export default {
  slug: "sliding-puzzle",
  section: "games",
  title: { en: "Sliding Puzzle — BLAYCE Games", ja: "15パズル — BLAYCEゲーム" },
  desc: {
    en: "Slide the numbered tiles into order in this classic 15 puzzle you can play in your browser.",
    ja: "数字タイルをスライドさせて順番に並べる、ブラウザで遊べる定番の15パズルです。"
  },
  card: {
    en: "Slide tiles 1–15 into order. How few moves can you do it in?",
    ja: "1〜15のタイルを順番に並べよう。何手で解ける？"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← ゲーム一覧に戻る" : "← Back to Games"}</a></p>
<h1>${ja ? "15パズル" : "Sliding Puzzle"}</h1>
<p class="lead">${ja ? "空きマスを使ってタイルをスライドさせ、1から15まで順番に並べるパズルです。" : "Slide the tiles using the empty space and line up the numbers from 1 to 15."}</p>

<style>
.sp-wrap{max-width:440px;margin:0 auto}
.sp-board{display:grid;grid-template-columns:repeat(4,1fr);gap:8px;background:#0a0d16;border:1px solid #232a3d;border-radius:14px;padding:10px;touch-action:none}
.sp-tile{aspect-ratio:1;border:0;border-radius:10px;background:linear-gradient(145deg,#2a3350,#1a2138);color:#eef2ff;font-size:clamp(20px,6vw,30px);font-weight:700;cursor:pointer;min-height:56px;transition:transform .08s,background .15s}
.sp-tile:hover{background:linear-gradient(145deg,#35406a,#222b47)}
.sp-tile:active{transform:scale(.96)}
.sp-tile.sp-home{background:linear-gradient(145deg,#2c4a6e,#1d3550);color:#56e1e9}
.sp-tile.sp-empty{background:transparent;cursor:default;box-shadow:inset 0 0 0 1px #1c2336}
.sp-bar{display:flex;flex-wrap:wrap;gap:10px;align-items:center;justify-content:space-between;margin:14px 0}
.sp-stat{color:#96a0b5;font-size:15px}
.sp-stat b{color:#eef2ff;font-variant-numeric:tabular-nums}
.sp-btn{min-height:44px;padding:10px 20px;border:0;border-radius:10px;background:#7c8cff;color:#06070c;font-weight:700;font-size:15px;cursor:pointer}
.sp-btn:active{transform:scale(.97)}
.sp-msg{min-height:28px;text-align:center;font-size:19px;font-weight:700;color:#56e1e9;margin:8px 0}
</style>

<div class="sp-wrap">
  <div class="sp-bar">
    <span class="sp-stat">${ja ? "手数" : "Moves"}: <b id="sp-moves">0</b></span>
    <span class="sp-stat">${ja ? "タイム" : "Time"}: <b id="sp-time">0.0</b>${ja ? "秒" : "s"}</span>
    <button class="sp-btn" id="sp-shuffle" type="button">${ja ? "シャッフル" : "Shuffle"}</button>
  </div>
  <div class="sp-board" id="sp-board" role="grid" aria-label="${ja ? "15パズルの盤面" : "Sliding puzzle board"}"></div>
  <p class="sp-msg" id="sp-msg" aria-live="polite"></p>
</div>

<h2>${ja ? "遊び方" : "How to play"}</h2>
<p>${ja
  ? "空きマスの隣にあるタイルをタップ（クリック）すると、そのタイルが空きマスへスライドします。左上から右下へ、1・2・3…15の順に並べばクリアです。正しい位置にあるタイルは水色に光ります。シャッフルは必ず解ける配置だけが出るので安心してください。少ない手数・短いタイムを目指しましょう。"
  : "Tap or click a tile next to the empty space to slide it in. Arrange the tiles from 1 to 15, left to right and top to bottom, to clear the puzzle. Tiles in their correct spot glow cyan. Every shuffle is guaranteed solvable, so chase a low move count and a fast time."}</p>

<script>
(function(){
  var JA = ${ja};
  var boardEl = document.getElementById('sp-board');
  var movesEl = document.getElementById('sp-moves');
  var timeEl = document.getElementById('sp-time');
  var msgEl = document.getElementById('sp-msg');
  var tiles = [], moves = 0, startAt = 0, timerId = 0, playing = false, cleared = false;

  function solved(){ var a=[]; for(var i=1;i<16;i++)a.push(i); a.push(0); return a; }
  function isSolved(){ for(var i=0;i<15;i++){ if(tiles[i]!==i+1) return false; } return tiles[15]===0; }

  function shuffle(){
    tiles = solved();
    var empty = 15, last = -1;
    for(var step=0; step<220; step++){
      var r = Math.floor(empty/4), c = empty%4, opts = [];
      if(r>0) opts.push(empty-4);
      if(r<3) opts.push(empty+4);
      if(c>0) opts.push(empty-1);
      if(c<3) opts.push(empty+1);
      opts = opts.filter(function(o){ return o!==last; });
      var pick = opts[Math.floor(Math.random()*opts.length)];
      tiles[empty] = tiles[pick]; tiles[pick] = 0;
      last = empty; empty = pick;
    }
    if(isSolved()) shuffle();
  }

  function render(){
    boardEl.innerHTML = '';
    tiles.forEach(function(v, i){
      var b = document.createElement('button');
      b.type = 'button';
      if(v===0){ b.className='sp-tile sp-empty'; b.textContent=''; b.setAttribute('aria-label', JA?'空きマス':'Empty'); }
      else{
        b.className = 'sp-tile' + (v===i+1 ? ' sp-home' : '');
        b.textContent = v;
        b.setAttribute('aria-label', String(v));
        b.addEventListener('click', function(){ move(i); });
      }
      boardEl.appendChild(b);
    });
    movesEl.textContent = moves;
  }

  function tick(){
    if(!playing) return;
    timeEl.textContent = ((Date.now()-startAt)/1000).toFixed(1);
    timerId = requestAnimationFrame(tick);
  }

  function move(i){
    if(cleared) return;
    var empty = tiles.indexOf(0);
    var r1=Math.floor(i/4), c1=i%4, r2=Math.floor(empty/4), c2=empty%4;
    if(Math.abs(r1-r2)+Math.abs(c1-c2)!==1) return;
    if(!playing){ playing=true; startAt=Date.now(); tick(); }
    tiles[empty]=tiles[i]; tiles[i]=0;
    moves++;
    render();
    if(isSolved()){
      cleared=true; playing=false; cancelAnimationFrame(timerId);
      var t=((Date.now()-startAt)/1000).toFixed(1);
      timeEl.textContent=t;
      msgEl.textContent = JA ? ('クリア！ ' + moves + '手 / ' + t + '秒') : ('Cleared! ' + moves + ' moves / ' + t + 's');
    }
  }

  function reset(){
    shuffle(); moves=0; playing=false; cleared=false;
    cancelAnimationFrame(timerId);
    timeEl.textContent='0.0'; msgEl.textContent='';
    render();
  }
  document.getElementById('sp-shuffle').addEventListener('click', reset);
  reset();
})();
</script>
</div></section>`;
  }
};
