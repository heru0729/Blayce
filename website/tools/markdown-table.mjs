export default {
  slug: "markdown-table",
  section: "tools",
  title: { en: "Markdown Table Generator — BLAYCE Tools", ja: "Markdown表作成 — BLAYCE ツール集" },
  desc: {
    en: "Build Markdown tables in an editable grid with per-column alignment. Add or remove rows and columns and copy the result. Everything runs in your browser.",
    ja: "表を直接編集しながらMarkdown記法の表を作成できます。行・列の追加削除、列ごとの寄せ方向指定、コピーに対応。処理はすべてブラウザ内で完結します。"
  },
  card: {
    en: "Edit a grid and get Markdown table code instantly.",
    ja: "表を編集するだけでMarkdownの表コードを生成します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.mt-wrap{max-width:860px;margin:0 auto}
.mt-back{color:#0284c7;text-decoration:none;font-size:14px}
.mt-scroll{overflow-x:auto;margin:16px 0}
.mt-grid{border-collapse:collapse;min-width:100%}
.mt-grid th,.mt-grid td{border:1px solid #e5e7eb;padding:4px;background:#ffffff}
.mt-grid th{background:#f3f4f6}
.mt-cell{width:100%;box-sizing:border-box;min-width:110px;padding:10px;border:0;background:transparent;color:#1f2937;font-size:16px}
.mt-cell:focus{outline:2px solid #2563eb;outline-offset:-2px}
.mt-align{width:100%;min-height:40px;border:1px solid #e5e7eb;border-radius:8px;background:#ffffff;color:#1f2937;font-size:14px}
.mt-actions{display:flex;gap:10px;flex-wrap:wrap;margin:12px 0}
.mt-btn{min-height:44px;padding:10px 18px;border-radius:10px;border:1px solid #93c5fd;background:#eff6ff;color:#1f2937;font-size:15px;cursor:pointer}
.mt-btn:hover{background:#dbeafe}
.mt-btn-main{background:#2563eb;border-color:#2563eb;color:#ffffff}
.mt-btn-main:hover{background:#1d4ed8}
.mt-out{width:100%;box-sizing:border-box;min-height:160px;padding:14px;border-radius:12px;border:1px solid #e5e7eb;background:#f9fafb;color:#1f2937;font-size:14px;line-height:1.7;font-family:ui-monospace,Consolas,monospace;resize:vertical}
.mt-note{color:#6b7280;font-size:14px;line-height:1.8}
.mt-how{margin-top:36px;line-height:1.9;color:#374151}
.mt-how h2{color:#111827}
</style>
<div class="mt-wrap">
<a class="mt-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "Markdown表作成" : "Markdown Table Generator"}</h1>
<p class="lead">${ja ? "セルを直接編集すると、Markdown記法の表がその場で生成されます。" : "Edit the cells directly and the Markdown table code is generated as you type."}</p>
<div class="mt-actions">
<button type="button" class="mt-btn" id="mt-add-row">${ja ? "行を追加" : "Add row"}</button>
<button type="button" class="mt-btn" id="mt-del-row">${ja ? "行を削除" : "Remove row"}</button>
<button type="button" class="mt-btn" id="mt-add-col">${ja ? "列を追加" : "Add column"}</button>
<button type="button" class="mt-btn" id="mt-del-col">${ja ? "列を削除" : "Remove column"}</button>
</div>
<div class="mt-scroll"><table class="mt-grid" id="mt-grid"></table></div>
<label for="mt-out"><strong>${ja ? "Markdown出力" : "Markdown output"}</strong></label>
<textarea id="mt-out" class="mt-out" readonly></textarea>
<div class="mt-actions">
<button type="button" class="mt-btn mt-btn-main" id="mt-copy">${ja ? "コピー" : "Copy"}</button>
<span class="mt-note" id="mt-copied" aria-live="polite"></span>
</div>
<div class="mt-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "1行目が見出し行です。セルに入力すると下のMarkdownが自動で更新されます。見出しの下のプルダウンで、列ごとに左寄せ・中央寄せ・右寄せを指定できます。セル内の「|」は自動でエスケープされます。生成されたコードをGitHubやZenn、QiitaなどのMarkdownに貼り付けるだけで表が表示されます。" : "The first row is the header. Typing in a cell updates the Markdown below automatically. Use the dropdown under each header to set left, center, or right alignment per column. Pipe characters in cells are escaped for you. Paste the generated code into GitHub, Zenn, Qiita, or any Markdown document."}</p>
</div>
</div>
<script>
(function(){
var ja=${ja ? "true" : "false"};
var grid=document.getElementById('mt-grid');
var out=document.getElementById('mt-out');
var data=${ja ? '[["名前","値段","備考"],["りんご","100円","青森産"],["みかん","80円","愛媛産"]]' : '[["Name","Price","Note"],["Apple","$1.00","Fuji"],["Orange","$0.80","Navel"]]'};
var aligns=['left','left','left'];
function esc(s){return s.replace(/\\|/g,'\\\\|').replace(/\\n/g,' ');}
function render(){
  var html='<tr>';
  for(var c=0;c<data[0].length;c++){
    html+='<th><input class="mt-cell" data-r="0" data-c="'+c+'" value="'+data[0][c].replace(/"/g,'&quot;')+'" aria-label="'+(ja?'見出し':'Header')+' '+(c+1)+'"></th>';
  }
  html+='</tr><tr>';
  for(var c2=0;c2<data[0].length;c2++){
    html+='<td><select class="mt-align" data-c="'+c2+'" aria-label="'+(ja?'寄せ方向':'Alignment')+' '+(c2+1)+'">'
      +'<option value="left"'+(aligns[c2]==='left'?' selected':'')+'>'+(ja?'左寄せ':'Left')+'</option>'
      +'<option value="center"'+(aligns[c2]==='center'?' selected':'')+'>'+(ja?'中央':'Center')+'</option>'
      +'<option value="right"'+(aligns[c2]==='right'?' selected':'')+'>'+(ja?'右寄せ':'Right')+'</option>'
      +'</select></td>';
  }
  html+='</tr>';
  for(var r=1;r<data.length;r++){
    html+='<tr>';
    for(var c3=0;c3<data[r].length;c3++){
      html+='<td><input class="mt-cell" data-r="'+r+'" data-c="'+c3+'" value="'+data[r][c3].replace(/"/g,'&quot;')+'"></td>';
    }
    html+='</tr>';
  }
  grid.innerHTML=html;
  var cells=grid.querySelectorAll('.mt-cell');
  for(var i=0;i<cells.length;i++){
    cells[i].addEventListener('input',function(){
      data[Number(this.getAttribute('data-r'))][Number(this.getAttribute('data-c'))]=this.value;
      update();
    });
  }
  var sels=grid.querySelectorAll('.mt-align');
  for(var j=0;j<sels.length;j++){
    sels[j].addEventListener('change',function(){
      aligns[Number(this.getAttribute('data-c'))]=this.value;
      update();
    });
  }
  update();
}
function update(){
  var lines=[];
  lines.push('| '+data[0].map(esc).join(' | ')+' |');
  lines.push('| '+aligns.map(function(a){return a==='center'?':---:':(a==='right'?'---:':':---');}).join(' | ')+' |');
  for(var r=1;r<data.length;r++){
    lines.push('| '+data[r].map(esc).join(' | ')+' |');
  }
  out.value=lines.join('\\n');
}
document.getElementById('mt-add-row').addEventListener('click',function(){
  data.push(data[0].map(function(){return '';}));render();
});
document.getElementById('mt-del-row').addEventListener('click',function(){
  if(data.length>2){data.pop();render();}
});
document.getElementById('mt-add-col').addEventListener('click',function(){
  for(var r=0;r<data.length;r++){data[r].push(r===0?(ja?'見出し':'Header'):'');}
  aligns.push('left');render();
});
document.getElementById('mt-del-col').addEventListener('click',function(){
  if(data[0].length>1){
    for(var r=0;r<data.length;r++){data[r].pop();}
    aligns.pop();render();
  }
});
document.getElementById('mt-copy').addEventListener('click',function(){
  var done=function(){document.getElementById('mt-copied').textContent=ja?'コピーしました':'Copied';};
  if(navigator.clipboard&&navigator.clipboard.writeText){
    navigator.clipboard.writeText(out.value).then(done,function(){out.select();document.execCommand('copy');done();});
  }else{out.select();document.execCommand('copy');done();}
});
render();
})();
</script>
</div></section>`;
  }
};
