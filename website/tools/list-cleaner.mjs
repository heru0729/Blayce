export default {
  slug: "list-cleaner",
  section: "tools",
  title: { en: "List Sorter & Duplicate Remover — BLAYCE Tools", ja: "リスト並び替え・重複削除 — BLAYCE ツール集" },
  desc: {
    en: "Sort a list alphabetically or numerically, remove duplicate lines, trim blanks and reverse order. Runs entirely in your browser.",
    ja: "1行1項目のリストを五十音・ABC順や数値順に並び替え、重複行や空行を取り除きます。処理はすべてブラウザ内で完結します。"
  },
  card: {
    en: "Sort lines and remove duplicates from a list.",
    ja: "リストの並び替えと重複削除ができます。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.lc-wrap{max-width:860px;margin:0 auto}
.lc-back{color:#0284c7;text-decoration:none;font-size:14px}
.lc-area{width:100%;box-sizing:border-box;min-height:190px;padding:14px;border-radius:12px;border:1px solid #d1d5db;background:#fff;color:#1f2937;font-size:16px;line-height:1.7;resize:vertical}
.lc-area:focus{outline:2px solid #2563eb;outline-offset:1px}
.lc-actions{display:flex;gap:10px;flex-wrap:wrap;margin:14px 0}
.lc-btn{min-height:44px;padding:10px 18px;border-radius:10px;border:1px solid #93c5fd;background:#dbeafe;color:#1f2937;font-size:15px;cursor:pointer}
.lc-btn:hover{background:#bfdbfe}
.lc-opts{display:flex;gap:18px;flex-wrap:wrap;margin:10px 0;color:#374151;font-size:15px}
.lc-note{color:#0284c7;font-weight:600;min-height:24px}
.lc-how{margin-top:36px;line-height:1.9;color:#374151}
.lc-how h2{color:#111827}
</style>
<div class="lc-wrap">
<a class="lc-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "リスト並び替え・重複削除" : "List Sorter & Duplicate Remover"}</h1>
<p class="lead">${ja ? "1行に1項目のリストを、並び替えたり重複を取り除いたりできます。" : "Sort a one-item-per-line list and remove duplicate lines."}</p>
<textarea id="lc-src" class="lc-area" placeholder="${ja ? "1行に1項目で入力または貼り付け…" : "One item per line…"}"></textarea>
<div class="lc-opts">
<label><input type="checkbox" id="lc-trim" checked> ${ja ? "前後の空白を取り除く" : "Trim spaces"}</label>
<label><input type="checkbox" id="lc-blank" checked> ${ja ? "空行を取り除く" : "Remove blank lines"}</label>
<label><input type="checkbox" id="lc-case"> ${ja ? "重複判定で大文字・小文字を区別" : "Case-sensitive duplicates"}</label>
</div>
<div class="lc-actions">
<button type="button" class="lc-btn" data-op="sort">${ja ? "昇順に並び替え" : "Sort A → Z"}</button>
<button type="button" class="lc-btn" data-op="sort-desc">${ja ? "降順に並び替え" : "Sort Z → A"}</button>
<button type="button" class="lc-btn" data-op="sort-num">${ja ? "数値順に並び替え" : "Sort numerically"}</button>
<button type="button" class="lc-btn" data-op="dedupe">${ja ? "重複を削除" : "Remove duplicates"}</button>
<button type="button" class="lc-btn" data-op="reverse">${ja ? "順序を逆にする" : "Reverse order"}</button>
</div>
<p class="lc-note" id="lc-note"></p>
<textarea id="lc-out" class="lc-area" readonly placeholder="${ja ? "結果がここに表示されます" : "The result appears here"}"></textarea>
<p><button type="button" class="lc-btn" id="lc-copy">${ja ? "結果をコピー" : "Copy result"}</button></p>
<div class="lc-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "名簿やキーワード一覧など、1行1項目のリストを貼り付けてボタンを押すだけです。並び替えは日本語の読み順にも配慮した比較を行い、数値順では「2」と「10」が正しい順序になります。重複削除は最初の出現を残します。入力はブラウザの中だけで処理されます。" : "Paste a one-item-per-line list such as names or keywords and press a button. Sorting uses locale-aware comparison, numeric sort puts 2 before 10, and duplicate removal keeps the first occurrence. Everything runs in your browser."}</p>
</div>
</div>
<script>
(function(){
  var JA=${ja};
  var src=document.getElementById('lc-src'),out=document.getElementById('lc-out'),note=document.getElementById('lc-note');
  function lines(){
    var arr=src.value.split('\\n');
    if(document.getElementById('lc-trim').checked)arr=arr.map(function(s){return s.trim();});
    if(document.getElementById('lc-blank').checked)arr=arr.filter(function(s){return s!=='';});
    return arr;
  }
  function show(arr,before){
    out.value=arr.join('\\n');
    note.textContent=JA?before+' 行 → '+arr.length+' 行':before+' lines → '+arr.length+' lines';
  }
  document.querySelectorAll('[data-op]').forEach(function(btn){
    btn.addEventListener('click',function(){
      var arr=lines(),before=arr.length,op=btn.getAttribute('data-op');
      if(op==='sort')arr.sort(function(a,b){return a.localeCompare(b,JA?'ja':'en',{numeric:true});});
      else if(op==='sort-desc')arr.sort(function(a,b){return b.localeCompare(a,JA?'ja':'en',{numeric:true});});
      else if(op==='sort-num')arr.sort(function(a,b){var x=parseFloat(a),y=parseFloat(b);if((x!==x))return 1;if((y!==y))return -1;return x-y;});
      else if(op==='reverse')arr.reverse();
      else if(op==='dedupe'){
        var seen={},caseSensitive=document.getElementById('lc-case').checked;
        arr=arr.filter(function(s){var k=caseSensitive?s:s.toLowerCase();if(seen[k])return false;seen[k]=1;return true;});
      }
      show(arr,before);
    });
  });
  document.getElementById('lc-copy').addEventListener('click',function(){
    var btn=this,old=btn.textContent;
    function done(){btn.textContent=JA?'コピーしました':'Copied';setTimeout(function(){btn.textContent=old;},1500);}
    if(navigator.clipboard&&navigator.clipboard.writeText){navigator.clipboard.writeText(out.value).then(done,function(){out.select();document.execCommand('copy');done();});}
    else{out.select();document.execCommand('copy');done();}
  });
})();
</script>
</div></section>`;
  }
};
