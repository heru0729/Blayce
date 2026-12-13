export default {
  slug: "random-picker",
  section: "tools",
  title: { en: "Random Picker — BLAYCE Tools", ja: "ランダム抽選 — BLAYCE ツール集" },
  desc: {
    en: "Pick random winners from a list without duplicates, with a shuffle animation and an option to exclude previous winners. Uses cryptographic randomness, all in your browser.",
    ja: "リストから重複なしでランダムに当選者を抽選します。シャッフルアニメーション付き、前回の当選者を除外する設定も可能。暗号論的乱数を使用し、処理はブラウザ内で完結します。"
  },
  card: {
    en: "Draw random winners from a list, no duplicates.",
    ja: "リストから重複なしで当選者をランダム抽選します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.rp-wrap{max-width:860px;margin:0 auto}
.rp-back{color:#0284c7;text-decoration:none;font-size:14px}
.rp-input{width:100%;box-sizing:border-box;min-height:180px;padding:14px;border-radius:12px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px;line-height:1.7;resize:vertical}
.rp-input:focus{outline:2px solid #2563eb;outline-offset:2px}
.rp-controls{display:flex;gap:14px;flex-wrap:wrap;align-items:center;margin:14px 0}
.rp-controls label{color:#374151;font-size:15px;display:flex;align-items:center;gap:8px}
.rp-num{width:84px;min-height:44px;padding:8px 10px;border-radius:10px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px}
.rp-check{width:20px;height:20px}
.rp-btn{min-height:48px;padding:12px 28px;border-radius:10px;border:1px solid #2563eb;background:#2563eb;color:#ffffff;font-size:16px;font-weight:600;cursor:pointer}
.rp-btn:hover{background:#1d4ed8}
.rp-btn:disabled{background:#93c5fd;border-color:#93c5fd;cursor:default}
.rp-btn-sub{min-height:44px;padding:10px 18px;border-radius:10px;border:1px solid #93c5fd;background:#eff6ff;color:#1f2937;font-size:15px;cursor:pointer}
.rp-stage{min-height:110px;border:1px solid #e5e7eb;border-radius:14px;background:#f9fafb;display:flex;flex-wrap:wrap;gap:10px;align-items:center;justify-content:center;padding:20px;margin:14px 0}
.rp-winner{background:#ffffff;border:2px solid #2563eb;color:#1f2937;border-radius:12px;padding:12px 20px;font-size:22px;font-weight:700}
.rp-spin{color:#6b7280;font-size:22px;font-weight:600}
.rp-note{color:#6b7280;font-size:14px;line-height:1.8}
.rp-history{color:#374151;line-height:1.9}
.rp-how{margin-top:36px;line-height:1.9;color:#374151}
.rp-how h2{color:#111827}
</style>
<div class="rp-wrap">
<a class="rp-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "ランダム抽選" : "Random Picker"}</h1>
<p class="lead">${ja ? "候補を1行に1つ入力して、重複なしで当選者を抽選します。" : "Enter candidates one per line and draw winners with no duplicates."}</p>
<textarea id="rp-input" class="rp-input" placeholder="${ja ? "候補を1行に1つ入力" : "One candidate per line"}">${ja ? "田中\n佐藤\n鈴木\n高橋\n渡辺" : "Alice\nBob\nCarol\nDave\nErin"}</textarea>
<div class="rp-controls">
<label>${ja ? "当選者数" : "Winners"} <input type="number" id="rp-count" class="rp-num" value="1" min="1" max="100"></label>
<label><input type="checkbox" id="rp-exclude" class="rp-check"> ${ja ? "前回までの当選者を除外" : "Exclude previous winners"}</label>
</div>
<div class="rp-controls">
<button type="button" class="rp-btn" id="rp-draw">${ja ? "抽選する" : "Draw"}</button>
<button type="button" class="rp-btn-sub" id="rp-reset">${ja ? "履歴をリセット" : "Reset history"}</button>
</div>
<div class="rp-stage" id="rp-stage"><span class="rp-spin">${ja ? "ここに結果が表示されます" : "Results appear here"}</span></div>
<p class="rp-note" id="rp-msg" aria-live="polite"></p>
<div class="rp-history" id="rp-history"></div>
<div class="rp-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "候補を1行に1つずつ入力し、当選者数を決めて「抽選する」を押してください。同じ人が2回当たることはありません。「前回までの当選者を除外」にチェックを入れると、連続で抽選しても過去の当選者は候補から外れます。乱数には暗号論的に安全な crypto.getRandomValues を使っているので、プレゼント企画や席決め、発表順決めなどにも使えます。" : "Enter candidates one per line, choose how many winners to draw, and press Draw. Nobody can win twice in one draw. With \"Exclude previous winners\" checked, past winners are removed from the pool for later draws. Randomness comes from the cryptographically secure crypto.getRandomValues, so it works for giveaways, seat assignments, and presentation order."}</p>
</div>
</div>
<script>
(function(){
var ja=${ja ? "true" : "false"};
var input=document.getElementById('rp-input');
var countEl=document.getElementById('rp-count');
var excludeEl=document.getElementById('rp-exclude');
var stage=document.getElementById('rp-stage');
var msg=document.getElementById('rp-msg');
var historyEl=document.getElementById('rp-history');
var drawBtn=document.getElementById('rp-draw');
var pastWinners=[];
var round=0;
function esc(s){return s.replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;');}
function randInt(n){
  var limit=Math.floor(4294967296/n)*n;
  var buf=new Uint32Array(1);
  do{crypto.getRandomValues(buf);}while(buf[0]>=limit);
  return buf[0]%n;
}
function candidates(){
  var lines=input.value.split('\\n').map(function(s){return s.trim();}).filter(function(s){return s.length>0;});
  if(excludeEl.checked){
    lines=lines.filter(function(s){return pastWinners.indexOf(s)<0;});
  }
  return lines;
}
function showHistory(){
  if(pastWinners.length===0){historyEl.innerHTML='';return;}
  historyEl.innerHTML='<strong>'+(ja?'これまでの当選者':'Previous winners')+':</strong> '+pastWinners.map(esc).join(', ');
}
drawBtn.addEventListener('click',function(){
  var pool=candidates();
  var n=Math.max(1,Math.min(100,Number(countEl.value)||1));
  if(pool.length===0){
    msg.textContent=ja?'候補がありません。入力するか、履歴をリセットしてください。':'No candidates left. Add some, or reset the history.';
    return;
  }
  if(n>pool.length){n=pool.length;}
  msg.textContent='';
  drawBtn.disabled=true;
  var ticks=0;
  var timer=setInterval(function(){
    ticks++;
    stage.innerHTML='<span class="rp-spin">'+esc(pool[randInt(pool.length)])+'</span>';
    if(ticks>=14){
      clearInterval(timer);
      var copy=pool.slice();
      var winners=[];
      for(var i=0;i<n;i++){
        var idx=randInt(copy.length);
        winners.push(copy[idx]);
        copy.splice(idx,1);
      }
      stage.innerHTML=winners.map(function(w){return '<span class="rp-winner">'+esc(w)+'</span>';}).join('');
      round++;
      pastWinners=pastWinners.concat(winners);
      showHistory();
      drawBtn.disabled=false;
    }
  },70);
});
document.getElementById('rp-reset').addEventListener('click',function(){
  pastWinners=[];round=0;showHistory();msg.textContent='';
  stage.innerHTML='<span class="rp-spin">'+(ja?'ここに結果が表示されます':'Results appear here')+'</span>';
});
})();
</script>
</div></section>`;
  }
};
