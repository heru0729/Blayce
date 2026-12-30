export default {
  slug: "download-time-calculator",
  section: "tools",
  title: { en: "Download Time Calculator — BLAYCE Tools", ja: "ダウンロード時間計算 — BLAYCE ツール集" },
  desc: {
    en: "Estimate how long a download or upload takes from file size and connection speed (Mbps). Runs entirely in your browser.",
    ja: "ファイルサイズと回線速度（Mbps）から、ダウンロード・アップロードにかかる時間を推定します。処理はすべてブラウザ内で完結します。"
  },
  card: {
    en: "Estimate download time from file size and speed.",
    ja: "ファイルサイズと回線速度から所要時間を推定します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.dt-wrap{max-width:860px;margin:0 auto}
.dt-back{color:#0284c7;text-decoration:none;font-size:14px}
.dt-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(190px,1fr));gap:14px;margin:20px 0}
.dt-field label{display:block;font-size:14px;color:#374151;margin-bottom:6px;font-weight:600}
.dt-input{width:100%;box-sizing:border-box;min-height:48px;padding:10px 14px;border-radius:10px;border:1px solid #d1d5db;background:#fff;color:#1f2937;font-size:16px}
.dt-input:focus{outline:2px solid #2563eb;outline-offset:1px}
.dt-result{background:#eff6ff;border:1px solid #dbeafe;border-radius:12px;padding:20px;margin:18px 0;text-align:center}
.dt-result b{display:block;font-size:34px;color:#2563eb;font-variant-numeric:tabular-nums}
.dt-result span{color:#6b7280;font-size:13px}
.dt-table{width:100%;border-collapse:collapse;background:#fff;border:1px solid #e5e7eb;border-radius:12px;overflow:hidden;margin:14px 0}
.dt-table th,.dt-table td{padding:10px 14px;border-bottom:1px solid #e5e7eb;text-align:left;font-size:15px;color:#374151}
.dt-table th{background:#f9fafb;color:#111827}
.dt-table tr:last-child td{border-bottom:none}
.dt-how{margin-top:36px;line-height:1.9;color:#374151}
.dt-how h2{color:#111827}
</style>
<div class="dt-wrap">
<a class="dt-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "ダウンロード時間計算" : "Download Time Calculator"}</h1>
<p class="lead">${ja ? "ファイルサイズと回線速度を入れると、ダウンロードにかかる時間の目安が分かります。" : "Enter a file size and connection speed to estimate transfer time."}</p>
<div class="dt-grid">
<div class="dt-field"><label for="dt-size">${ja ? "ファイルサイズ" : "File size"}</label><input id="dt-size" class="dt-input" type="number" min="0" step="any" value="10"></div>
<div class="dt-field"><label for="dt-unit">${ja ? "単位" : "Unit"}</label>
<select id="dt-unit" class="dt-input"><option value="1048576">MB</option><option value="1073741824" selected>GB</option><option value="1099511627776">TB</option><option value="1024">KB</option></select></div>
<div class="dt-field"><label for="dt-speed">${ja ? "回線速度（Mbps）" : "Speed (Mbps)"}</label><input id="dt-speed" class="dt-input" type="number" min="0" step="any" value="100"></div>
</div>
<div class="dt-result"><b id="dt-time">-</b><span id="dt-sub"></span></div>
<h2 style="font-size:20px">${ja ? "速度別の目安（このファイルの場合）" : "At other speeds (for this file)"}</h2>
<table class="dt-table" id="dt-table"></table>
<div class="dt-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "計算は「ファイルサイズ（ビット）÷ 回線速度」で行います。実際の速度は混雑やサーバー側の制限で表示速度より遅くなることが多く、実効速度は契約速度の5〜8割程度になることも珍しくありません。ゲームのダウンロードや動画のアップロード前の目安にどうぞ。" : "The estimate divides the file size in bits by the connection speed. Real transfers are often slower than the headline speed due to congestion and server limits — 50–80% of the nominal rate is common. Use it as a rough guide before large downloads or uploads."}</p>
</div>
</div>
<script>
(function(){
  var JA=${ja};
  var size=document.getElementById('dt-size'),unit=document.getElementById('dt-unit'),speed=document.getElementById('dt-speed');
  var timeEl=document.getElementById('dt-time'),sub=document.getElementById('dt-sub'),table=document.getElementById('dt-table');
  function fmt(sec){
    if(!isFinite(sec))return '-';
    if(sec<1)return JA?'1秒未満':'under 1s';
    sec=Math.round(sec);
    var h=Math.floor(sec/3600),m=Math.floor(sec%3600/60),s=sec%60,parts=[];
    if(h)parts.push(h+(JA?'時間':'h'));
    if(m)parts.push(m+(JA?'分':'m'));
    if(s||!parts.length)parts.push(s+(JA?'秒':'s'));
    return parts.join(JA?'':' ');
  }
  function bytes(){var v=parseFloat(size.value);return v>0?v*parseFloat(unit.value):0;}
  function update(){
    var b=bytes(),mbps=parseFloat(speed.value);
    if(b>0&&mbps>0){
      var sec=b*8/(mbps*1000000);
      timeEl.textContent=fmt(sec);
      sub.textContent=JA?'実効速度が半分なら約 '+fmt(sec*2):'About '+fmt(sec*2)+' at half the nominal speed';
    }else{timeEl.textContent='-';sub.textContent='';}
    var speeds=[10,50,100,300,1000,10000];
    table.innerHTML='<tr><th>'+(JA?'回線速度':'Speed')+'</th><th>'+(JA?'所要時間の目安':'Estimated time')+'</th></tr>'+speeds.map(function(sp){
      return '<tr><td>'+(sp>=1000?(sp/1000)+' Gbps':sp+' Mbps')+'</td><td>'+(b>0?fmt(b*8/(sp*1000000)):'-')+'</td></tr>';
    }).join('');
  }
  [size,speed].forEach(function(el){el.addEventListener('input',update);});
  unit.addEventListener('change',update);
  update();
})();
</script>
</div></section>`;
  }
};
