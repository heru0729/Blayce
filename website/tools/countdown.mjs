export default {
  slug: "countdown",
  section: "tools",
  title: { en: "Countdown Timer — BLAYCE Tools", ja: "カウントダウン — BLAYCE ツール集" },
  desc: {
    en: "Count down to any date and time in days, hours, minutes and seconds, updated live. Includes a New Year preset. Runs entirely in your browser.",
    ja: "目標の日時までの残り時間を、日・時間・分・秒でリアルタイム表示します。元日までのプリセット付き。処理はすべてブラウザ内で完結します。"
  },
  card: {
    en: "Days, hours, minutes and seconds until your target date.",
    ja: "目標日時までの残りを日・時間・分・秒で表示します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.cd-wrap{max-width:860px;margin:0 auto}
.cd-back{color:#0284c7;text-decoration:none;font-size:14px}
.cd-field{margin:20px 0}
.cd-field label{display:block;font-size:14px;color:#374151;margin-bottom:6px;font-weight:600}
.cd-input{width:100%;box-sizing:border-box;min-height:48px;padding:10px 14px;border-radius:10px;border:1px solid #d1d5db;background:#ffffff;color:#1f2937;font-size:16px}
.cd-input:focus{outline:2px solid #2563eb;outline-offset:1px}
.cd-actions{display:flex;gap:10px;flex-wrap:wrap;margin:12px 0}
.cd-btn{min-height:44px;padding:10px 20px;border-radius:10px;border:1px solid #93c5fd;background:#eff6ff;color:#1d4ed8;font-size:15px;cursor:pointer}
.cd-btn:hover{background:#dbeafe}
.cd-grid{display:grid;grid-template-columns:repeat(4,1fr);gap:12px;margin:22px 0}
.cd-cell{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:18px 8px;text-align:center}
.cd-cell b{display:block;font-size:40px;color:#2563eb;font-variant-numeric:tabular-nums;line-height:1.1}
.cd-cell span{color:#6b7280;font-size:13px}
.cd-msg{text-align:center;color:#374151;font-size:16px;min-height:24px}
.cd-how{margin-top:36px;line-height:1.9;color:#374151}
.cd-how h2{color:#111827}
@media(max-width:560px){.cd-cell b{font-size:28px}}
</style>
<div class="cd-wrap">
<a class="cd-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "カウントダウン" : "Countdown Timer"}</h1>
<p class="lead">${ja ? "目標の日時を選ぶと、残り時間をリアルタイムで表示します。" : "Pick a target date and time to see the remaining time, updated every second."}</p>
<div class="cd-field"><label for="cd-target">${ja ? "目標日時" : "Target date & time"}</label><input id="cd-target" class="cd-input" type="datetime-local"></div>
<div class="cd-actions">
  <button class="cd-btn" id="cd-newyear" type="button">${ja ? "元日まで" : "Until New Year"}</button>
  <button class="cd-btn" id="cd-week" type="button">${ja ? "1週間後まで" : "One week from now"}</button>
</div>
<div class="cd-grid">
  <div class="cd-cell"><b id="cd-d">-</b><span>${ja ? "日" : "days"}</span></div>
  <div class="cd-cell"><b id="cd-h">-</b><span>${ja ? "時間" : "hours"}</span></div>
  <div class="cd-cell"><b id="cd-m">-</b><span>${ja ? "分" : "minutes"}</span></div>
  <div class="cd-cell"><b id="cd-s">-</b><span>${ja ? "秒" : "seconds"}</span></div>
</div>
<p class="cd-msg" id="cd-msg"></p>
<div class="cd-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "試験日・発売日・旅行の出発日・締切など、目標の日時を入力するだけです。「元日まで」ボタンで次の1月1日0時までのカウントダウンもすぐ表示できます。時刻はお使いの端末のタイムゾーンで計算します。" : "Enter any target — an exam, a release date, a trip, a deadline. The New Year preset jumps straight to the next January 1st at midnight. Times use your device's timezone."}</p>
</div>
</div>
<script>
(function(){
  var input=document.getElementById('cd-target'),msg=document.getElementById('cd-msg');
  var dEl=document.getElementById('cd-d'),hEl=document.getElementById('cd-h'),mEl=document.getElementById('cd-m'),sEl=document.getElementById('cd-s');
  function pad(n){ return (n<10?'0':'')+n; }
  function toLocalValue(d){
    return d.getFullYear()+'-'+pad(d.getMonth()+1)+'-'+pad(d.getDate())+'T'+pad(d.getHours())+':'+pad(d.getMinutes());
  }
  function setTarget(d){ input.value=toLocalValue(d); tick(); }
  function tick(){
    var t=new Date(input.value).getTime();
    if(!isFinite(t)){ dEl.textContent='-'; hEl.textContent='-'; mEl.textContent='-'; sEl.textContent='-'; msg.textContent=''; return; }
    var diff=t-Date.now();
    if(diff<=0){
      dEl.textContent='0'; hEl.textContent='0'; mEl.textContent='0'; sEl.textContent='0';
      msg.textContent=${ja ? "'目標時刻になりました！'" : "'The target time has arrived!'"};
      return;
    }
    msg.textContent='';
    var sec=Math.floor(diff/1000);
    dEl.textContent=Math.floor(sec/86400);
    hEl.textContent=Math.floor(sec%86400/3600);
    mEl.textContent=Math.floor(sec%3600/60);
    sEl.textContent=sec%60;
  }
  document.getElementById('cd-newyear').addEventListener('click',function(){
    var now=new Date(); setTarget(new Date(now.getFullYear()+1,0,1,0,0,0));
  });
  document.getElementById('cd-week').addEventListener('click',function(){
    setTarget(new Date(Date.now()+7*86400000));
  });
  input.addEventListener('input',tick);
  var now=new Date(); setTarget(new Date(now.getFullYear()+1,0,1,0,0,0));
  setInterval(tick,1000);
})();
</script>
</div></section>`;
  }
};
