export default {
  slug: "reading-time",
  section: "tools",
  title: { en: "Reading Time Calculator — BLAYCE Tools", ja: "読了時間計算 — BLAYCE ツール集" },
  desc: {
    en: "Estimate how long a text takes to read or speak aloud, based on character and word counts. Runs entirely in your browser.",
    ja: "文章の文字数から、読むのにかかる時間と音読・朗読の所要時間を推定します。処理はすべてブラウザ内で完結します。"
  },
  card: {
    en: "Estimate reading and speaking time for a text.",
    ja: "文章の読了時間と音読時間を推定します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.rt-wrap{max-width:860px;margin:0 auto}
.rt-back{color:#0284c7;text-decoration:none;font-size:14px}
.rt-area{width:100%;box-sizing:border-box;min-height:200px;padding:14px;border-radius:12px;border:1px solid #d1d5db;background:#fff;color:#1f2937;font-size:16px;line-height:1.7;resize:vertical}
.rt-area:focus{outline:2px solid #2563eb;outline-offset:1px}
.rt-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:12px;margin:18px 0}
.rt-stat{background:#fff;border:1px solid #e5e7eb;border-radius:12px;padding:14px}
.rt-stat b{display:block;font-size:24px;color:#0284c7;font-variant-numeric:tabular-nums}
.rt-stat span{color:#6b7280;font-size:13px}
.rt-field label{display:block;font-size:14px;color:#374151;margin-bottom:6px;font-weight:600}
.rt-input{width:100%;box-sizing:border-box;min-height:48px;padding:10px 14px;border-radius:10px;border:1px solid #d1d5db;background:#fff;color:#1f2937;font-size:16px}
.rt-how{margin-top:36px;line-height:1.9;color:#374151}
.rt-how h2{color:#111827}
</style>
<div class="rt-wrap">
<a class="rt-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "読了時間計算" : "Reading Time Calculator"}</h1>
<p class="lead">${ja ? "文章を貼り付けると、読む時間と声に出して読む時間を推定します。" : "Paste a text to estimate silent reading time and speaking time."}</p>
<textarea id="rt-src" class="rt-area" placeholder="${ja ? "ここにテキストを入力または貼り付け…" : "Type or paste your text here…"}"></textarea>
<div class="rt-grid">
<div class="rt-stat"><b id="rt-chars">0</b><span>${ja ? "文字数（空白除く）" : "Characters (no spaces)"}</span></div>
<div class="rt-stat"><b id="rt-read">0${ja ? "秒" : "s"}</b><span>${ja ? "黙読の目安" : "Silent reading"}</span></div>
<div class="rt-stat"><b id="rt-speak">0${ja ? "秒" : "s"}</b><span>${ja ? "音読・朗読の目安" : "Reading aloud"}</span></div>
<div class="rt-stat"><b id="rt-slow">0${ja ? "秒" : "s"}</b><span>${ja ? "ゆっくり読む場合" : "Slow, careful reading"}</span></div>
</div>
<div class="rt-field" style="max-width:320px"><label for="rt-speed">${ja ? "読む速さ（文字/分）" : "Reading speed (chars/min)"}</label><input id="rt-speed" class="rt-input" type="number" min="50" step="50" value="${ja ? "600" : "1000"}"></div>
<div class="rt-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "日本語の黙読は一般に1分あたり400〜800文字程度、音読は300〜400文字程度が目安とされます。このツールでは黙読の速さを調整でき、音読はその約55%、ゆっくり読む場合は約70%の速さで計算します。ブログ記事の冒頭に「約◯分で読めます」と書くときや、スピーチ原稿の時間調整にどうぞ。入力はブラウザの中だけで処理されます。" : "Average silent reading is roughly 200–300 English words per minute; speaking aloud is slower. Here you can adjust the silent-reading speed in characters per minute, with reading aloud estimated at about 55% of it and slow reading at about 70%. Handy for “x-minute read” labels and speech timing. Your text never leaves your browser."}</p>
</div>
</div>
<script>
(function(){
  var JA=${ja};
  var src=document.getElementById('rt-src'),speed=document.getElementById('rt-speed');
  function fmt(sec){
    sec=Math.round(sec);
    if(sec<60)return sec+(JA?'秒':'s');
    var m=Math.floor(sec/60),s=sec%60;
    return JA?m+'分'+(s?s+'秒':''):m+'m '+(s?s+'s':'');
  }
  function update(){
    var chars=Array.from(src.value.replace(/\\s/g,'')).length;
    var perMin=parseFloat(speed.value);
    if(!(perMin>0))perMin=JA?600:1000;
    document.getElementById('rt-chars').textContent=chars.toLocaleString(JA?'ja-JP':'en-US');
    document.getElementById('rt-read').textContent=fmt(chars/perMin*60);
    document.getElementById('rt-speak').textContent=fmt(chars/(perMin*0.55)*60);
    document.getElementById('rt-slow').textContent=fmt(chars/(perMin*0.7)*60);
  }
  src.addEventListener('input',update);
  speed.addEventListener('input',update);
  update();
})();
</script>
</div></section>`;
  }
};
