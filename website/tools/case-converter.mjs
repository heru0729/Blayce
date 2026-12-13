export default {
  slug: "case-converter",
  section: "tools",
  title: { en: "Case Converter — BLAYCE Tools", ja: "大文字小文字変換 — BLAYCE ツール集" },
  desc: {
    en: "Convert text between UPPER, lower, Title Case, Sentence case, camelCase, snake_case and kebab-case, with a copy button for each. Everything runs in your browser.",
    ja: "テキストを大文字・小文字・Title Case・Sentence case・camelCase・snake_case・kebab-caseに一括変換。各形式にコピーボタン付き。処理はすべてブラウザ内で完結します。"
  },
  card: {
    en: "Convert between upper, lower, camelCase, snake_case and more.",
    ja: "大文字・小文字・camelCase・snake_caseなどに変換します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.cs-wrap{max-width:860px;margin:0 auto}
.cs-back{color:#0284c7;text-decoration:none;font-size:14px}
.cs-input{width:100%;box-sizing:border-box;min-height:120px;padding:14px;border-radius:12px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px;line-height:1.7;resize:vertical}
.cs-input:focus{outline:2px solid #2563eb;outline-offset:2px}
.cs-row{display:flex;gap:10px;align-items:stretch;margin:12px 0}
.cs-label{flex:0 0 150px;display:flex;align-items:center;font-weight:600;color:#374151;font-size:14px}
.cs-out{flex:1;box-sizing:border-box;padding:12px 14px;border-radius:10px;border:1px solid #e5e7eb;background:#f9fafb;color:#1f2937;font-size:15px;line-height:1.6;word-break:break-all;white-space:pre-wrap;min-height:48px}
.cs-copy{flex:0 0 auto;min-height:44px;padding:10px 16px;border-radius:10px;border:1px solid #93c5fd;background:#eff6ff;color:#1f2937;font-size:14px;cursor:pointer}
.cs-copy:hover{background:#dbeafe}
.cs-note{color:#6b7280;font-size:14px;line-height:1.8}
.cs-how{margin-top:36px;line-height:1.9;color:#374151}
.cs-how h2{color:#111827}
@media(max-width:560px){.cs-row{flex-wrap:wrap}.cs-label{flex-basis:100%}}
</style>
<div class="cs-wrap">
<a class="cs-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "大文字小文字変換" : "Case Converter"}</h1>
<p class="lead">${ja ? "テキストを入力すると、7つの形式に同時変換されます。" : "Type text and see it converted into seven case styles at once."}</p>
<textarea id="cs-input" class="cs-input" placeholder="${ja ? "ここにテキストを入力（例: hello world example）" : "Type text here (e.g. hello world example)"}">hello world example</textarea>
<div id="cs-results"></div>
<p class="cs-note" id="cs-copied" aria-live="polite"></p>
<div class="cs-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "入力欄にテキストを入れると、大文字（UPPER）・小文字（lower）・各単語の先頭だけ大文字（Title Case）・文頭だけ大文字（Sentence case）に加え、プログラミングで使う camelCase・snake_case・kebab-case へ変換されます。camelCaseなどは空白や記号で単語を区切って判定するので、「user name」や「user-name」からでも変換できます。" : "Enter text to convert it to UPPER, lower, Title Case and Sentence case, plus the programming styles camelCase, snake_case and kebab-case. The programming styles split words on spaces and symbols, so inputs like \"user name\" or \"user-name\" convert cleanly."}</p>
</div>
</div>
<script>
(function(){
var ja=${ja ? "true" : "false"};
var input=document.getElementById('cs-input');
var results=document.getElementById('cs-results');
function words(s){
  return s.replace(/([a-z0-9])([A-Z])/g,'$1 $2').split(/[^A-Za-z0-9]+/).filter(function(w){return w.length>0;});
}
function cap(w){return w.charAt(0).toUpperCase()+w.slice(1).toLowerCase();}
var styles=[
  ['UPPER',function(s){return s.toUpperCase();}],
  ['lower',function(s){return s.toLowerCase();}],
  ['Title Case',function(s){return s.toLowerCase().replace(/(^|\\s)(\\S)/g,function(m,p,c){return p+c.toUpperCase();});}],
  ['Sentence case',function(s){var t=s.toLowerCase();return t.replace(/(^|[.!?]\\s+)(\\S)/g,function(m,p,c){return p+c.toUpperCase();});}],
  ['camelCase',function(s){var w=words(s);return w.map(function(x,i){return i===0?x.toLowerCase():cap(x);}).join('');}],
  ['PascalCase',function(s){return words(s).map(cap).join('');}],
  ['snake_case',function(s){return words(s).map(function(x){return x.toLowerCase();}).join('_');}],
  ['kebab-case',function(s){return words(s).map(function(x){return x.toLowerCase();}).join('-');}]
];
function esc(s){return s.replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;');}
function render(){
  var s=input.value;
  var html='';
  for(var i=0;i<styles.length;i++){
    html+='<div class="cs-row"><div class="cs-label">'+styles[i][0]+'</div>'
      +'<div class="cs-out" id="cs-out-'+i+'">'+esc(styles[i][1](s))+'</div>'
      +'<button type="button" class="cs-copy" data-i="'+i+'">'+(ja?'コピー':'Copy')+'</button></div>';
  }
  results.innerHTML=html;
  var btns=results.querySelectorAll('.cs-copy');
  for(var j=0;j<btns.length;j++){
    btns[j].addEventListener('click',function(){
      var text=document.getElementById('cs-out-'+this.getAttribute('data-i')).textContent;
      var done=function(){document.getElementById('cs-copied').textContent=ja?'コピーしました':'Copied';};
      if(navigator.clipboard&&navigator.clipboard.writeText){
        navigator.clipboard.writeText(text).then(done,function(){});
      }
    });
  }
}
input.addEventListener('input',render);
render();
})();
</script>
</div></section>`;
  }
};
