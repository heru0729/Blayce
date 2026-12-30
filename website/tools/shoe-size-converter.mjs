export default {
  slug: "shoe-size-converter",
  section: "tools",
  title: { en: "Shoe Size Converter (cm / US / EU / UK) — BLAYCE Tools", ja: "靴サイズ変換（cm・US・EU・UK） — BLAYCE ツール集" },
  desc: {
    en: "Convert shoe sizes between Japanese cm, US, EU and UK for men and women, with a full size chart. Runs entirely in your browser.",
    ja: "靴のサイズを日本のcm表記とUS・EU・UK表記の間で変換します。メンズ・レディース対応、サイズ早見表付き。"
  },
  card: {
    en: "Convert shoe sizes between cm, US, EU and UK.",
    ja: "靴サイズをcm・US・EU・UK間で変換します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.ss-wrap{max-width:860px;margin:0 auto}
.ss-back{color:#0284c7;text-decoration:none;font-size:14px}
.ss-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:14px;margin:20px 0}
.ss-field label{display:block;font-size:14px;color:#374151;margin-bottom:6px;font-weight:600}
.ss-input{width:100%;box-sizing:border-box;min-height:48px;padding:10px 14px;border-radius:10px;border:1px solid #d1d5db;background:#fff;color:#1f2937;font-size:16px}
.ss-input:focus{outline:2px solid #2563eb;outline-offset:1px}
.ss-result{background:#eff6ff;border:1px solid #dbeafe;border-radius:12px;padding:18px;margin:18px 0;text-align:center;font-size:18px;color:#1f2937;line-height:1.9}
.ss-result b{color:#2563eb;font-size:22px}
.ss-table{width:100%;border-collapse:collapse;background:#fff;border:1px solid #e5e7eb;border-radius:12px;overflow:hidden;margin:14px 0}
.ss-table th,.ss-table td{padding:10px 14px;border-bottom:1px solid #e5e7eb;text-align:center;font-size:15px;color:#374151}
.ss-table th{background:#f9fafb;color:#111827}
.ss-table tr:last-child td{border-bottom:none}
.ss-table tr.ss-current td{background:#eff6ff;color:#0284c7;font-weight:700}
.ss-how{margin-top:36px;line-height:1.9;color:#374151}
.ss-how h2{color:#111827}
</style>
<div class="ss-wrap">
<a class="ss-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "靴サイズ変換" : "Shoe Size Converter"}</h1>
<p class="lead">${ja ? "cm表記からUS・EU・UK表記へ、またその逆へ変換します。海外通販のサイズ選びに。" : "Convert between cm, US, EU and UK shoe sizes for international shopping."}</p>
<div class="ss-grid">
<div class="ss-field"><label for="ss-gender">${ja ? "区分" : "Category"}</label>
<select id="ss-gender" class="ss-input"><option value="men">${ja ? "メンズ" : "Men"}</option><option value="women">${ja ? "レディース" : "Women"}</option></select></div>
<div class="ss-field"><label for="ss-from">${ja ? "変換元の表記" : "From"}</label>
<select id="ss-from" class="ss-input"><option value="cm">cm (JP)</option><option value="us">US</option><option value="eu">EU</option><option value="uk">UK</option></select></div>
<div class="ss-field"><label for="ss-value">${ja ? "サイズ" : "Size"}</label><input id="ss-value" class="ss-input" type="number" step="0.5" min="15" max="50" value="27"></div>
</div>
<div class="ss-result" id="ss-result"></div>
<h2 style="font-size:20px">${ja ? "サイズ早見表" : "Size chart"}</h2>
<table class="ss-table" id="ss-table"></table>
<div class="ss-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "区分と表記を選んでサイズを入力すると、他の表記での目安が表示されます。変換は一般的な対応表に基づく目安で、ブランドやモデルによって実際のフィット感は変わります。幅の広い靴やランニングシューズは0.5cm大きめが選ばれることも多いので、購入先のサイズガイドもあわせて確認してください。" : "Pick a category and notation, enter a size, and the equivalents in the other systems are shown. Conversions follow common size charts and are approximate — fit varies by brand and model, so check the retailer's own size guide too."}</p>
</div>
</div>
<script>
(function(){
  var JA=${ja};
  // rows: [cm, menUS, menEU, menUK, womenUS, womenEU, womenUK]
  var ROWS=[
    [22,4,36,3.5,5,35.5,3],[22.5,4.5,36.5,4,5.5,36,3.5],[23,5,37,4.5,6,36.5,4],
    [23.5,5.5,37.5,5,6.5,37.5,4.5],[24,6,38,5.5,7,38,5],[24.5,6.5,39,6,7.5,38.5,5.5],
    [25,7,40,6.5,8,39,6],[25.5,7.5,40.5,7,8.5,40,6.5],[26,8,41,7.5,9,40.5,7],
    [26.5,8.5,42,8,9.5,41,7.5],[27,9,42.5,8.5,10,42,8],[27.5,9.5,43,9,10.5,42.5,8.5],
    [28,10,44,9.5,11,43,9],[28.5,10.5,44.5,10,11.5,44,9.5],[29,11,45,10.5,12,44.5,10],
    [29.5,11.5,45.5,11,12.5,45,10.5],[30,12,46,11.5,13,46,11],[31,13,47.5,12.5,14,47,12]
  ];
  var gender=document.getElementById('ss-gender'),from=document.getElementById('ss-from'),value=document.getElementById('ss-value');
  var result=document.getElementById('ss-result'),table=document.getElementById('ss-table');
  function cols(){return gender.value==='men'?{cm:0,us:1,eu:2,uk:3}:{cm:0,us:4,eu:5,uk:6};}
  function nearest(){
    var c=cols(),idx=c[from.value],v=parseFloat(value.value);
    if((v!==v))return null;
    var best=null,bd=1e9;
    ROWS.forEach(function(r){var d=Math.abs(r[idx]-v);if(d<bd){bd=d;best=r;}});
    return best;
  }
  function update(){
    var c=cols(),row=nearest();
    var head='<tr><th>cm (JP)</th><th>US</th><th>EU</th><th>UK</th></tr>';
    table.innerHTML=head+ROWS.map(function(r){
      var cur=row&&r[0]===row[0]?' class="ss-current"':'';
      return '<tr'+cur+'><td>'+r[0]+'</td><td>'+r[c.us]+'</td><td>'+r[c.eu]+'</td><td>'+r[c.uk]+'</td></tr>';
    }).join('');
    if(!row){result.textContent='-';return;}
    result.innerHTML=(JA?'目安： ':'Approx: ')+'<b>'+row[0]+' cm</b> = US <b>'+row[c.us]+'</b> = EU <b>'+row[c.eu]+'</b> = UK <b>'+row[c.uk]+'</b>';
  }
  [gender,from].forEach(function(el){el.addEventListener('change',update);});
  value.addEventListener('input',update);
  update();
})();
</script>
</div></section>`;
  }
};
