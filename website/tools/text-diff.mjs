export default {
  slug: "text-diff",
  section: "tools",
  title: { en: "Text Diff Checker — BLAYCE Tools", ja: "テキスト比較（差分チェック） — BLAYCE ツール集" },
  desc: {
    en: "Compare two texts line by line and highlight added and removed lines. Your text never leaves your browser.",
    ja: "2つのテキストを行単位で比較し、追加・削除された行を色分け表示します。入力したテキストが端末の外に出ることはありません。"
  },
  card: {
    en: "Compare two texts and highlight added / removed lines.",
    ja: "2つのテキストの差分を行単位で色分け表示します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.td-wrap{max-width:960px;margin:0 auto}
.td-back{color:#0284c7;text-decoration:none;font-size:14px}
.td-grid{display:grid;grid-template-columns:1fr 1fr;gap:14px;margin:20px 0}
.td-field label{display:block;font-size:14px;color:#374151;margin-bottom:6px;font-weight:600}
.td-input{width:100%;box-sizing:border-box;min-height:200px;padding:12px 14px;border-radius:10px;border:1px solid #d1d5db;background:#ffffff;color:#1f2937;font-size:16px;line-height:1.6;resize:vertical;font-family:ui-monospace,Consolas,monospace}
.td-input:focus{outline:2px solid #2563eb;outline-offset:1px}
.td-summary{color:#374151;font-size:15px;margin:10px 0}
.td-summary .td-add-n{color:#15803d;font-weight:700}
.td-summary .td-del-n{color:#b91c1c;font-weight:700}
.td-out{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:8px 0;overflow-x:auto;font-family:ui-monospace,Consolas,monospace;font-size:14px;line-height:1.7}
.td-line{padding:2px 14px;white-space:pre-wrap;word-break:break-all;color:#374151}
.td-add{background:#dcfce7;color:#14532d}
.td-del{background:#fee2e2;color:#7f1d1d}
.td-empty{padding:14px;color:#6b7280}
.td-how{margin-top:36px;line-height:1.9;color:#374151}
.td-how h2{color:#111827}
@media(max-width:640px){.td-grid{grid-template-columns:1fr}}
</style>
<div class="td-wrap">
<a class="td-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "テキスト比較（差分チェック）" : "Text Diff Checker"}</h1>
<p class="lead">${ja ? "変更前と変更後のテキストを貼ると、追加された行（緑）と削除された行（赤）を色分け表示します。" : "Paste the before and after texts to see added lines in green and removed lines in red."}</p>
<div class="td-grid">
  <div class="td-field"><label for="td-a">${ja ? "変更前" : "Before"}</label><textarea id="td-a" class="td-input" placeholder="${ja ? "元のテキスト" : "Original text"}"></textarea></div>
  <div class="td-field"><label for="td-b">${ja ? "変更後" : "After"}</label><textarea id="td-b" class="td-input" placeholder="${ja ? "新しいテキスト" : "New text"}"></textarea></div>
</div>
<p class="td-summary" id="td-summary"></p>
<div class="td-out" id="td-out"><div class="td-empty">${ja ? "両方のテキストを入力すると差分が表示されます。" : "Enter both texts to see the diff."}</div></div>
<div class="td-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "文章の推敲前後、設定ファイルの変更、コードの修正箇所の確認などに使えます。比較は行単位で、入力するたびに自動で更新されます。テキストはブラウザ内でのみ処理され、どこにも送信されません。" : "Useful for checking edits to writing, config files, or code. Comparison is line-based and updates as you type. Your text is processed only in your browser and never sent anywhere."}</p>
</div>
</div>
<script>
(function(){
  var aEl=document.getElementById('td-a'),bEl=document.getElementById('td-b');
  var out=document.getElementById('td-out'),sum=document.getElementById('td-summary');
  var ja=${ja ? "true" : "false"};
  function esc(s){ return s.replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;'); }
  function diff(a,b){
    var n=a.length,m=b.length,i,j;
    var dp=[]; for(i=0;i<=n;i++){ dp.push(new Array(m+1).fill(0)); }
    for(i=n-1;i>=0;i--){ for(j=m-1;j>=0;j--){ dp[i][j]= a[i]===b[j] ? dp[i+1][j+1]+1 : Math.max(dp[i+1][j],dp[i][j+1]); } }
    var res=[]; i=0; j=0;
    while(i<n&&j<m){
      if(a[i]===b[j]){ res.push({t:' ',s:a[i]}); i++; j++; }
      else if(dp[i+1][j]>=dp[i][j+1]){ res.push({t:'-',s:a[i]}); i++; }
      else { res.push({t:'+',s:b[j]}); j++; }
    }
    while(i<n){ res.push({t:'-',s:a[i]}); i++; }
    while(j<m){ res.push({t:'+',s:b[j]}); j++; }
    return res;
  }
  function update(){
    var a=aEl.value,b=bEl.value;
    if(!a&&!b){ out.innerHTML='<div class="td-empty">'+(ja?'両方のテキストを入力すると差分が表示されます。':'Enter both texts to see the diff.')+'</div>'; sum.textContent=''; return; }
    var lines=diff(a.split('\\n'),b.split('\\n'));
    var adds=0,dels=0,html='';
    lines.forEach(function(l){
      if(l.t==='+'){ adds++; html+='<div class="td-line td-add">+ '+esc(l.s)+'</div>'; }
      else if(l.t==='-'){ dels++; html+='<div class="td-line td-del">- '+esc(l.s)+'</div>'; }
      else { html+='<div class="td-line">  '+esc(l.s)+'</div>'; }
    });
    out.innerHTML=html;
    sum.innerHTML= ja
      ? '<span class="td-add-n">追加 '+adds+' 行</span> ／ <span class="td-del-n">削除 '+dels+' 行</span>'
      : '<span class="td-add-n">+'+adds+' added</span> / <span class="td-del-n">-'+dels+' removed</span>';
  }
  aEl.addEventListener('input',update); bEl.addEventListener('input',update);
  update();
})();
</script>
</div></section>`;
  }
};
