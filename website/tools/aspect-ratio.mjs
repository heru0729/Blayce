export default {
  slug: "aspect-ratio",
  section: "tools",
  title: { en: "Aspect Ratio Calculator — BLAYCE Tools", ja: "アスペクト比計算 — BLAYCE ツール集" },
  desc: {
    en: "Simplify a width × height into an aspect ratio, scale dimensions while keeping the ratio, and check common ratios like 16:9 and 4:3. Runs entirely in your browser.",
    ja: "横×縦のサイズからアスペクト比を約分し、比率を保ったまま拡大・縮小したサイズを計算します。16:9や4:3など代表的な比率の一覧付き。"
  },
  card: {
    en: "Simplify ratios and scale sizes while keeping proportions.",
    ja: "比率の約分と、比率を保ったサイズ換算ができます。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.ar-wrap{max-width:860px;margin:0 auto}
.ar-back{color:#0284c7;text-decoration:none;font-size:14px}
.ar-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:14px;margin:20px 0}
.ar-field label{display:block;font-size:14px;color:#374151;margin-bottom:6px;font-weight:600}
.ar-input{width:100%;box-sizing:border-box;min-height:48px;padding:10px 14px;border-radius:10px;border:1px solid #d1d5db;background:#ffffff;color:#1f2937;font-size:16px}
.ar-input:focus{outline:2px solid #2563eb;outline-offset:1px}
.ar-result{background:#eff6ff;border:1px solid #dbeafe;border-radius:12px;padding:18px;margin:18px 0;text-align:center}
.ar-result b{font-size:34px;color:#2563eb;font-variant-numeric:tabular-nums}
.ar-result span{display:block;color:#6b7280;font-size:13px;margin-top:4px}
.ar-table{width:100%;border-collapse:collapse;background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;overflow:hidden;margin:14px 0}
.ar-table th,.ar-table td{padding:11px 14px;border-bottom:1px solid #e5e7eb;text-align:left;font-size:15px;color:#374151}
.ar-table th{background:#f9fafb;color:#111827}
.ar-table tr:last-child td{border-bottom:none}
.ar-how{margin-top:36px;line-height:1.9;color:#374151}
.ar-how h2{color:#111827}
</style>
<div class="ar-wrap">
<a class="ar-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "アスペクト比計算" : "Aspect Ratio Calculator"}</h1>
<p class="lead">${ja ? "横と縦のサイズを入れると比率を約分します。新しい横幅（または縦幅）を入れれば、比率を保ったもう一方のサイズも計算します。" : "Enter width and height to simplify the ratio. Enter a new width or height to scale while keeping proportions."}</p>
<div class="ar-grid">
  <div class="ar-field"><label for="ar-w">${ja ? "横（幅）" : "Width"}</label><input id="ar-w" class="ar-input" type="number" min="1" step="1" value="1920"></div>
  <div class="ar-field"><label for="ar-h">${ja ? "縦（高さ）" : "Height"}</label><input id="ar-h" class="ar-input" type="number" min="1" step="1" value="1080"></div>
</div>
<div class="ar-result"><b id="ar-ratio">16 : 9</b><span id="ar-decimal"></span></div>
<div class="ar-grid">
  <div class="ar-field"><label for="ar-nw">${ja ? "新しい横幅" : "New width"}</label><input id="ar-nw" class="ar-input" type="number" min="1" step="1" placeholder="1280"></div>
  <div class="ar-field"><label for="ar-nh">${ja ? "新しい縦幅" : "New height"}</label><input id="ar-nh" class="ar-input" type="number" min="1" step="1" placeholder="720"></div>
</div>
<h2 style="font-size:20px">${ja ? "代表的なアスペクト比" : "Common aspect ratios"}</h2>
<table class="ar-table">
<tr><th>${ja ? "比率" : "Ratio"}</th><th>${ja ? "主な用途" : "Typical use"}</th><th>${ja ? "例" : "Example"}</th></tr>
<tr><td>16 : 9</td><td>${ja ? "動画・モニター" : "Video / monitors"}</td><td>1920×1080</td></tr>
<tr><td>9 : 16</td><td>${ja ? "縦動画・ストーリー" : "Vertical video / stories"}</td><td>1080×1920</td></tr>
<tr><td>4 : 3</td><td>${ja ? "写真・旧モニター" : "Photos / older displays"}</td><td>1600×1200</td></tr>
<tr><td>3 : 4</td><td>${ja ? "縦写真・投稿" : "Portrait photos / posts"}</td><td>1080×1440</td></tr>
<tr><td>1 : 1</td><td>${ja ? "正方形投稿・アイコン" : "Square posts / icons"}</td><td>1080×1080</td></tr>
<tr><td>4 : 5</td><td>${ja ? "Instagram縦投稿" : "Instagram portrait posts"}</td><td>1080×1350</td></tr>
<tr><td>21 : 9</td><td>${ja ? "ウルトラワイド・映画" : "Ultrawide / cinema"}</td><td>2560×1080</td></tr>
<tr><td>3 : 2</td><td>${ja ? "カメラ写真" : "Camera photos"}</td><td>3000×2000</td></tr>
</table>
<div class="ar-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "画像や動画の横・縦サイズを入力すると、約分した比率と小数表記が表示されます。リサイズしたい場合は「新しい横幅」か「新しい縦幅」のどちらか一方を入れると、比率を保ったもう一方を自動で計算します。サムネイルやSNS投稿のサイズ決めに便利です。" : "Enter an image or video size to see the simplified ratio and its decimal form. To resize, type either a new width or a new height and the other side is calculated to keep the ratio — handy for thumbnails and social media sizes."}</p>
</div>
</div>
<script>
(function(){
  var w=document.getElementById('ar-w'),h=document.getElementById('ar-h'),nw=document.getElementById('ar-nw'),nh=document.getElementById('ar-nh');
  var ratio=document.getElementById('ar-ratio'),dec=document.getElementById('ar-decimal');
  function gcd(a,b){ while(b){ var t=a%b; a=b; b=t; } return a; }
  function vals(){ return [parseFloat(w.value),parseFloat(h.value)]; }
  function update(){
    var v=vals(),W=v[0],H=v[1];
    if(!(W>0)||!(H>0)){ ratio.textContent='-'; dec.textContent=''; return; }
    if(Math.floor(W)===W&&Math.floor(H)===H){ var g=gcd(W,H); ratio.textContent=(W/g)+' : '+(H/g); }
    else { ratio.textContent=(W/H).toFixed(3)+' : 1'; }
    dec.textContent=${ja ? "'横÷縦 = '" : "'width / height = '"}+(W/H).toFixed(4);
  }
  w.addEventListener('input',update); h.addEventListener('input',update);
  nw.addEventListener('input',function(){ var v=vals(); if(v[0]>0&&v[1]>0&&parseFloat(nw.value)>0){ nh.value=Math.round(parseFloat(nw.value)*v[1]/v[0]); } });
  nh.addEventListener('input',function(){ var v=vals(); if(v[0]>0&&v[1]>0&&parseFloat(nh.value)>0){ nw.value=Math.round(parseFloat(nh.value)*v[0]/v[1]); } });
  update();
})();
</script>
</div></section>`;
  }
};
