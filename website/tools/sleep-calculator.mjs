export default {
  slug: "sleep-calculator",
  section: "tools",
  title: { en: "Sleep Cycle Calculator — BLAYCE Tools", ja: "睡眠サイクル計算 — BLAYCE ツール集" },
  desc: {
    en: "Work out bedtimes and wake-up times in 90-minute sleep cycles so you wake up refreshed. Runs entirely in your browser.",
    ja: "90分の睡眠サイクルから、すっきり起きやすい就寝時刻と起床時刻を計算します。処理はすべてブラウザ内で完結します。"
  },
  card: {
    en: "Find bedtimes and wake-up times in 90-minute cycles.",
    ja: "90分サイクルで就寝・起床時刻を計算します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.sl-wrap{max-width:860px;margin:0 auto}
.sl-back{color:#0284c7;text-decoration:none;font-size:14px}
.sl-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(220px,1fr));gap:14px;margin:20px 0}
.sl-field label{display:block;font-size:14px;color:#374151;margin-bottom:6px;font-weight:600}
.sl-input{width:100%;box-sizing:border-box;min-height:48px;padding:10px 14px;border-radius:10px;border:1px solid #d1d5db;background:#fff;color:#1f2937;font-size:16px}
.sl-input:focus{outline:2px solid #2563eb;outline-offset:1px}
.sl-list{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:12px;margin:16px 0}
.sl-item{background:#fff;border:1px solid #e5e7eb;border-radius:12px;padding:14px;text-align:center}
.sl-item b{display:block;font-size:26px;color:#0284c7;font-variant-numeric:tabular-nums}
.sl-item span{color:#6b7280;font-size:13px}
.sl-item.sl-best{background:#eff6ff;border-color:#bfdbfe}
.sl-how{margin-top:36px;line-height:1.9;color:#374151}
.sl-how h2{color:#111827}
</style>
<div class="sl-wrap">
<a class="sl-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "睡眠サイクル計算" : "Sleep Cycle Calculator"}</h1>
<p class="lead">${ja ? "起きたい時刻から逆算して、すっきり起きやすい就寝時刻を表示します。" : "Work backwards from your wake-up time to find good bedtimes."}</p>
<div class="sl-grid">
<div class="sl-field"><label for="sl-wake">${ja ? "起きたい時刻" : "Wake-up time"}</label><input id="sl-wake" class="sl-input" type="time" value="07:00"></div>
<div class="sl-field"><label for="sl-fall">${ja ? "寝付くまでの時間（分）" : "Time to fall asleep (min)"}</label><input id="sl-fall" class="sl-input" type="number" min="0" max="120" step="5" value="15"></div>
</div>
<h2 style="font-size:20px">${ja ? "おすすめの就寝時刻" : "Suggested bedtimes"}</h2>
<div class="sl-list" id="sl-bed"></div>
<div class="sl-grid">
<div class="sl-field"><label for="sl-sleep">${ja ? "今から寝る場合の起床時刻（就寝時刻）" : "Or: bedtime"}</label><input id="sl-sleep" class="sl-input" type="time" value="23:00"></div>
</div>
<h2 style="font-size:20px">${ja ? "起きやすい起床時刻" : "Suggested wake-up times"}</h2>
<div class="sl-list" id="sl-up"></div>
<div class="sl-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "睡眠は浅い眠りと深い眠りをおよそ90分周期で繰り返すとされ、サイクルの境目で起きるとすっきりしやすいと言われます。ここでは4〜6サイクル（6〜9時間）を目安に表示し、5〜6サイクルをおすすめとして強調しています。周期には個人差があるので、あくまで目安として使ってください。" : "Sleep runs in cycles of roughly 90 minutes, and waking near the end of a cycle tends to feel easier. This shows 4–6 cycles (6–9 hours), highlighting 5–6 cycles. Cycle length varies by person, so treat the times as a guide."}</p>
</div>
</div>
<script>
(function(){
  var JA=${ja};
  var wake=document.getElementById('sl-wake'),fall=document.getElementById('sl-fall'),sleep=document.getElementById('sl-sleep');
  function parse(t){var p=(t||'').split(':');if(p.length<2)return null;return parseInt(p[0],10)*60+parseInt(p[1],10);}
  function fmt(min){min=((min%1440)+1440)%1440;var h=Math.floor(min/60),m=min%60;return (h<10?'0':'')+h+':'+(m<10?'0':'')+m;}
  function render(el,base,dir){
    var f=parseInt(fall.value,10);if((f!==f)||f<0)f=0;
    var html='';
    [6,5,4].forEach(function(cycles){
      var t=dir<0?base-cycles*90-f:base+cycles*90+f;
      html+='<div class="sl-item'+(cycles>=5?' sl-best':'')+'"><b>'+fmt(t)+'</b><span>'+cycles+(JA?'サイクル（約':' cycles (about ')+(cycles*1.5)+(JA?'時間）':'h)')+'</span></div>';
    });
    el.innerHTML=html;
  }
  function update(){
    var w=parse(wake.value),s=parse(sleep.value);
    if(w!==null)render(document.getElementById('sl-bed'),w,-1);
    if(s!==null)render(document.getElementById('sl-up'),s,1);
  }
  [wake,sleep].forEach(function(el){el.addEventListener('input',update);el.addEventListener('change',update);});
  fall.addEventListener('input',update);
  update();
})();
</script>
</div></section>`;
  }
};
