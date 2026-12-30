export default {
  slug: "text-replacer",
  section: "tools",
  title: { en: "Find & Replace Text — BLAYCE Tools", ja: "テキスト一括置換 — BLAYCE ツール集" },
  desc: {
    en: "Replace words or phrases throughout a text at once, with optional regular expressions and case-sensitive matching. Runs entirely in your browser.",
    ja: "テキスト中の単語やフレーズをまとめて置換します。正規表現や大文字・小文字の区別にも対応。処理はすべてブラウザ内で完結します。"
  },
  card: {
    en: "Replace every occurrence of a word or phrase at once.",
    ja: "単語やフレーズをまとめて置換します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.tr-wrap{max-width:860px;margin:0 auto}
.tr-back{color:#0284c7;text-decoration:none;font-size:14px}
.tr-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(220px,1fr));gap:14px;margin:18px 0}
.tr-field label{display:block;font-size:14px;color:#374151;margin-bottom:6px;font-weight:600}
.tr-input{width:100%;box-sizing:border-box;min-height:48px;padding:10px 14px;border-radius:10px;border:1px solid #d1d5db;background:#fff;color:#1f2937;font-size:16px}
.tr-area{width:100%;box-sizing:border-box;min-height:170px;padding:14px;border-radius:12px;border:1px solid #d1d5db;background:#fff;color:#1f2937;font-size:16px;line-height:1.7;resize:vertical}
.tr-input:focus,.tr-area:focus{outline:2px solid #2563eb;outline-offset:1px}
.tr-opts{display:flex;gap:18px;flex-wrap:wrap;margin:12px 0;color:#374151;font-size:15px}
.tr-btn{min-height:44px;padding:10px 20px;border-radius:10px;border:1px solid #93c5fd;background:#dbeafe;color:#1f2937;font-size:15px;cursor:pointer}
.tr-btn:hover{background:#bfdbfe}
.tr-note{color:#0284c7;font-weight:600;min-height:24px}
.tr-how{margin-top:36px;line-height:1.9;color:#374151}
.tr-how h2{color:#111827}
</style>
<div class="tr-wrap">
<a class="tr-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "テキスト一括置換" : "Find & Replace Text"}</h1>
<p class="lead">${ja ? "文章の中の言葉を、まとめて別の言葉に置き換えます。" : "Replace every occurrence of a word or phrase in your text at once."}</p>
<div class="tr-grid">
<div class="tr-field"><label for="tr-find">${ja ? "検索する文字列" : "Find"}</label><input id="tr-find" class="tr-input" type="text"></div>
<div class="tr-field"><label for="tr-repl">${ja ? "置換後の文字列" : "Replace with"}</label><input id="tr-repl" class="tr-input" type="text"></div>
</div>
<div class="tr-opts">
<label><input type="checkbox" id="tr-case"> ${ja ? "大文字・小文字を区別" : "Match case"}</label>
<label><input type="checkbox" id="tr-regex"> ${ja ? "正規表現を使う" : "Regular expression"}</label>
</div>
<textarea id="tr-src" class="tr-area" placeholder="${ja ? "置換したいテキストを入力または貼り付け…" : "Type or paste the text to process…"}"></textarea>
<p class="tr-note" id="tr-note"></p>
<textarea id="tr-out" class="tr-area" readonly placeholder="${ja ? "置換結果がここに表示されます" : "The result appears here"}"></textarea>
<p><button type="button" class="tr-btn" id="tr-copy">${ja ? "結果をコピー" : "Copy result"}</button></p>
<div class="tr-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "検索する文字列と置換後の文字列を入れて、本文を貼り付けると結果がその場で表示されます。固有名詞の表記ゆれ統一や、定型文の差し替えに便利です。正規表現をONにすると、数字の並びや空白の連続などパターンでの置換もできます（置換側では $1 などの後方参照が使えます）。入力したテキストはブラウザの中だけで処理されます。" : "Enter what to find and what to replace it with, then paste your text — the result updates instantly. Handy for unifying spelling variants or updating boilerplate. Turn on regular expressions to replace patterns such as runs of digits or spaces (back-references like $1 work in the replacement). Your text never leaves your browser."}</p>
</div>
</div>
<script>
(function(){
  var JA=${ja};
  var find=document.getElementById('tr-find'),repl=document.getElementById('tr-repl'),src=document.getElementById('tr-src'),out=document.getElementById('tr-out'),note=document.getElementById('tr-note');
  var caseBox=document.getElementById('tr-case'),regexBox=document.getElementById('tr-regex');
  function esc(s){return s.replace(/[.*+?^$\\{\\}()|[\\]\\\\]/g,'\\\\$&');}
  function update(){
    var f=find.value;
    if(!f){out.value=src.value;note.textContent='';return;}
    try{
      var pattern=regexBox.checked?f:esc(f);
      var flags='g'+(caseBox.checked?'':'i');
      var re=new RegExp(pattern,flags);
      var count=0;
      var result=src.value.replace(re,function(m){
        count++;
        if(regexBox.checked){
          var args=arguments;
          return repl.value.replace(/\\$(\\d+|&)/g,function(_,g){return g==='&'?m:(args[parseInt(g,10)]||'');});
        }
        return repl.value;
      });
      out.value=result;
      note.textContent=JA?count+' 件を置換しました':count+' replacement(s) made';
    }catch(e){
      out.value='';
      note.textContent=JA?'正規表現の書き方が正しくありません':'Invalid regular expression';
    }
  }
  [find,repl,src].forEach(function(el){el.addEventListener('input',update);});
  [caseBox,regexBox].forEach(function(el){el.addEventListener('change',update);});
  document.getElementById('tr-copy').addEventListener('click',function(){
    var btn=this,old=btn.textContent;
    function done(){btn.textContent=JA?'コピーしました':'Copied';setTimeout(function(){btn.textContent=old;},1500);}
    if(navigator.clipboard&&navigator.clipboard.writeText){navigator.clipboard.writeText(out.value).then(done,function(){out.select();document.execCommand('copy');done();});}
    else{out.select();document.execCommand('copy');done();}
  });
  update();
})();
</script>
</div></section>`;
  }
};
