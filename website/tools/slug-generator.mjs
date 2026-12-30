export default {
  slug: "slug-generator",
  section: "tools",
  title: { en: "URL Slug Generator — BLAYCE Tools", ja: "URLスラッグ生成 — BLAYCE ツール集" },
  desc: {
    en: "Turn titles into clean URL slugs: lowercase, hyphenated, with accents and symbols removed. Runs entirely in your browser.",
    ja: "記事タイトルなどを、英小文字とハイフンのURLスラッグに変換します。記号やアクセントの除去にも対応。"
  },
  card: {
    en: "Turn titles into clean, hyphenated URL slugs.",
    ja: "タイトルをURL用のスラッグに変換します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.sg-wrap{max-width:860px;margin:0 auto}
.sg-back{color:#0284c7;text-decoration:none;font-size:14px}
.sg-area{width:100%;box-sizing:border-box;min-height:130px;padding:14px;border-radius:12px;border:1px solid #d1d5db;background:#fff;color:#1f2937;font-size:16px;line-height:1.7;resize:vertical}
.sg-area:focus{outline:2px solid #2563eb;outline-offset:1px}
.sg-opts{display:flex;gap:18px;flex-wrap:wrap;margin:12px 0;color:#374151;font-size:15px}
.sg-btn{min-height:44px;padding:10px 20px;border-radius:10px;border:1px solid #93c5fd;background:#dbeafe;color:#1f2937;font-size:15px;cursor:pointer}
.sg-btn:hover{background:#bfdbfe}
.sg-how{margin-top:36px;line-height:1.9;color:#374151}
.sg-how h2{color:#111827}
.sg-how code{background:#f3f4f6;padding:2px 6px;border-radius:6px}
</style>
<div class="sg-wrap">
<a class="sg-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "URLスラッグ生成" : "URL Slug Generator"}</h1>
<p class="lead">${ja ? "タイトルを1行ずつ入れると、URLに使えるスラッグに変換します。" : "Enter titles, one per line, to get clean URL slugs."}</p>
<textarea id="sg-src" class="sg-area" placeholder="${ja ? "例：Hello World! My First Post" : "e.g. Hello World! My First Post"}"></textarea>
<div class="sg-opts">
<label><input type="checkbox" id="sg-underscore"> ${ja ? "ハイフンの代わりにアンダースコア" : "Underscores instead of hyphens"}</label>
<label><input type="checkbox" id="sg-keepcase"> ${ja ? "大文字を残す" : "Keep uppercase"}</label>
</div>
<textarea id="sg-out" class="sg-area" readonly placeholder="${ja ? "スラッグがここに表示されます" : "Slugs appear here"}"></textarea>
<p><button type="button" class="sg-btn" id="sg-copy">${ja ? "結果をコピー" : "Copy result"}</button></p>
<div class="sg-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "ブログ記事やページのURL末尾（スラッグ）を作るためのツールです。空白はハイフンに、記号は除去され、é のようなアクセント付き文字は e に変換されます。日本語のタイトルはそのままではスラッグにならないため、英語のタイトルやローマ字で入力してください。入力はブラウザの中だけで処理されます。" : "Make the tail end of a blog or page URL. Spaces become hyphens, symbols are removed, and accented letters like é become plain e. Your input never leaves your browser."}</p>
</div>
</div>
<script>
(function(){
  var JA=${ja};
  var src=document.getElementById('sg-src'),out=document.getElementById('sg-out');
  var under=document.getElementById('sg-underscore'),keep=document.getElementById('sg-keepcase');
  function slugify(line){
    var s=line.normalize('NFKD').replace(/[\\u0300-\\u036f]/g,'');
    if(!keep.checked)s=s.toLowerCase();
    s=s.replace(/[^A-Za-z0-9]+/g,'-').replace(/^-+|-+$/g,'');
    if(under.checked)s=s.replace(/-/g,'_');
    return s;
  }
  function update(){
    out.value=src.value.split('\\n').map(slugify).join('\\n');
  }
  src.addEventListener('input',update);
  [under,keep].forEach(function(el){el.addEventListener('change',update);});
  document.getElementById('sg-copy').addEventListener('click',function(){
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
