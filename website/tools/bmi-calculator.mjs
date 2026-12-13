export default {
  slug: "bmi-calculator",
  section: "tools",
  title: { en: "BMI Calculator — BLAYCE Tools", ja: "BMI計算 — BLAYCE ツール集" },
  desc: {
    en: "Calculate your BMI from height and weight, see your category, and find your standard weight (BMI 22). Runs entirely in your browser.",
    ja: "身長と体重からBMIと判定（低体重・普通・肥満度）を計算し、標準体重（BMI 22）も表示します。処理はブラウザ内で完結します。"
  },
  card: {
    en: "BMI, category and standard weight from height and weight.",
    ja: "身長・体重からBMI・判定・標準体重を計算します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.bmi-wrap{max-width:860px;margin:0 auto}
.bmi-back{color:#56e1e9;text-decoration:none;font-size:14px}
.bmi-panel{background:rgba(17,22,38,.74);border:1px solid rgba(150,160,181,.25);border-radius:12px;padding:18px;margin:18px 0}
.bmi-row{display:flex;gap:12px;flex-wrap:wrap}
.bmi-field{display:flex;flex-direction:column;gap:6px}
.bmi-field label{color:#96a0b5;font-size:13px}
.bmi-input{box-sizing:border-box;width:170px;min-height:44px;padding:10px 14px;border-radius:10px;border:1px solid rgba(150,160,181,.35);background:#0a0d16;color:#eef2ff;font-size:16px;font-variant-numeric:tabular-nums}
.bmi-input:focus{outline:2px solid #7c8cff;outline-offset:2px}
.bmi-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:12px;margin:18px 0}
.bmi-stat{background:rgba(17,22,38,.74);border:1px solid rgba(150,160,181,.25);border-radius:12px;padding:14px}
.bmi-stat b{display:block;font-size:24px;color:#56e1e9;font-variant-numeric:tabular-nums;word-break:break-all}
.bmi-stat span{color:#96a0b5;font-size:13px}
.bmi-bar{position:relative;height:14px;border-radius:7px;margin:26px 0 8px;background:linear-gradient(to right,#56e1e9 0%,#56e1e9 18.5%,#7c8cff 18.5%,#7c8cff 40%,#ffb454 40%,#ffb454 55%,#ff7a7a 55%,#ff7a7a 100%)}
.bmi-marker{position:absolute;top:-6px;width:4px;height:26px;border-radius:2px;background:#eef2ff;box-shadow:0 0 6px rgba(0,0,0,.6);transform:translateX(-50%);display:none}
.bmi-scale{display:flex;justify-content:space-between;color:#96a0b5;font-size:12px;font-variant-numeric:tabular-nums}
.bmi-note{color:#96a0b5;font-size:14px;line-height:1.8}
.bmi-how{margin-top:36px;line-height:1.9;color:#dbe2f5}
.bmi-how h2{color:#eef2ff}
</style>
<div class="bmi-wrap">
<a class="bmi-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "BMI計算" : "BMI Calculator"}</h1>
<p class="lead">${ja ? "身長と体重を入れるだけで、BMI・判定・標準体重が分かります。" : "Enter your height and weight to see your BMI, category, and standard weight."}</p>
<div class="bmi-panel">
<div class="bmi-row">
<div class="bmi-field"><label for="bmi-height">${ja ? "身長（cm）" : "Height (cm)"}</label><input type="number" id="bmi-height" class="bmi-input" value="170" min="0" step="any"></div>
<div class="bmi-field"><label for="bmi-weight">${ja ? "体重（kg）" : "Weight (kg)"}</label><input type="number" id="bmi-weight" class="bmi-input" value="65" min="0" step="any"></div>
</div>
<div class="bmi-bar"><div class="bmi-marker" id="bmi-marker"></div></div>
<div class="bmi-scale"><span>10</span><span>18.5</span><span>25</span><span>30</span><span>40</span></div>
</div>
<div class="bmi-grid">
<div class="bmi-stat"><b id="bmi-value">—</b><span>BMI</span></div>
<div class="bmi-stat"><b id="bmi-cat">—</b><span>${ja ? "判定" : "Category"}</span></div>
<div class="bmi-stat"><b id="bmi-std">—</b><span>${ja ? "標準体重（BMI 22）" : "Standard weight (BMI 22)"}</span></div>
<div class="bmi-stat"><b id="bmi-diff">—</b><span>${ja ? "標準体重との差" : "Difference from standard"}</span></div>
</div>
<p class="bmi-note">${ja ? "BMIは身長と体重から求める体格の目安で、筋肉量などは考慮されません。判定は日本肥満学会の基準（18.5未満: 低体重、18.5〜25未満: 普通、25以上: 肥満）に基づいています。健康状態の判断は医療機関にご相談ください。" : "BMI is a rough index based on height and weight only; it does not account for muscle mass. Categories follow the standard ranges (under 18.5: underweight, 18.5–25: normal, 25–30: overweight, 30+: obese). Consult a medical professional for health advice."}</p>
<div class="bmi-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>身長（cm）と体重（kg）を入力すると、BMI＝体重(kg)÷身長(m)² で計算した値と判定、標準体重（BMIが22になる体重）がその場で表示されます。バーの白いマーカーが現在のBMIの位置です。</p>
<ul>
<li>判定の目安: 18.5未満は低体重、18.5〜25未満は普通、25〜30未満は肥満1度、30〜35未満は肥満2度、35〜40未満は肥満3度、40以上は肥満4度です。</li>
<li>BMI 22は統計的に最も病気になりにくいとされる値で、標準体重の計算に使われます。</li>
<li>入力した数値はブラウザの中だけで処理され、サーバーへ送信されることは一切ありません。</li>
</ul>` : `
<p>Enter your height in centimeters and weight in kilograms. Your BMI (weight in kg divided by height in meters squared), its category, and your standard weight at BMI 22 appear instantly. The white marker on the bar shows where your BMI falls.</p>
<ul>
<li>Category guide: under 18.5 underweight, 18.5–25 normal, 25–30 overweight, 30 and above obese.</li>
<li>BMI 22 is the value statistically associated with the lowest health risk, used for the standard weight.</li>
<li>Your numbers are processed only inside your browser and are never sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var heightEl = document.getElementById("bmi-height");
  var weightEl = document.getElementById("bmi-weight");
  function val(el) {
    if (el.value === "") { return null; }
    var n = Number(el.value);
    return isFinite(n) && n > 0 ? n : null;
  }
  function set(id, text) { document.getElementById(id).textContent = text; }
  function category(bmi) {
    if (JA) {
      if (bmi < 18.5) { return "低体重"; }
      if (bmi < 25) { return "普通"; }
      if (bmi < 30) { return "肥満1度"; }
      if (bmi < 35) { return "肥満2度"; }
      if (bmi < 40) { return "肥満3度"; }
      return "肥満4度";
    }
    if (bmi < 18.5) { return "Underweight"; }
    if (bmi < 25) { return "Normal"; }
    if (bmi < 30) { return "Overweight"; }
    return "Obese";
  }
  function update() {
    var h = val(heightEl);
    var w = val(weightEl);
    var marker = document.getElementById("bmi-marker");
    if (h === null || w === null) {
      set("bmi-value", "—"); set("bmi-cat", "—"); set("bmi-std", "—"); set("bmi-diff", "—");
      marker.style.display = "none";
      return;
    }
    var m = h / 100;
    var bmi = w / (m * m);
    var std = 22 * m * m;
    var diff = w - std;
    set("bmi-value", bmi.toFixed(1));
    set("bmi-cat", category(bmi));
    set("bmi-std", std.toFixed(1) + " kg");
    set("bmi-diff", (diff > 0 ? "+" : "") + diff.toFixed(1) + " kg");
    var pct = (Math.min(40, Math.max(10, bmi)) - 10) / 30 * 100;
    marker.style.left = pct + "%";
    marker.style.display = "block";
  }
  heightEl.addEventListener("input", update);
  weightEl.addEventListener("input", update);
  update();
})();
</script>
</div></section>`;
  }
};
