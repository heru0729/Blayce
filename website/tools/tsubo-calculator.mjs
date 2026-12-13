export default {
  slug: "tsubo-calculator",
  section: "tools",
  title: { en: "Tsubo Calculator — BLAYCE Tools", ja: "坪数計算 — BLAYCE ツール集" },
  desc: {
    en: "Convert between tsubo, square meters and tatami mats (1 tsubo = 3.30579 m²), and work out tsubo from width × depth in meters.",
    ja: "坪・平方メートル（㎡）・畳を相互に換算します（1坪＝3.30579㎡）。縦×横（m）から坪数を求める計算にも対応しています。"
  },
  card: {
    en: "Convert tsubo ⇄ m² ⇄ tatami, or compute tsubo from width × depth.",
    ja: "坪⇔㎡⇔畳を換算。縦×横（m）からの坪数計算もできます。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.tb-wrap{max-width:860px;margin:0 auto;color:#1f2937}
.tb-back{color:#0284c7;text-decoration:none;font-size:14px}
.tb-panel{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:18px;margin:18px 0}
.tb-panel h2{font-size:17px;margin:0 0 14px;color:#1f2937}
.tb-row{display:flex;flex-wrap:wrap;gap:14px}
.tb-field{flex:1 1 160px}
.tb-field label{display:block;color:#6b7280;font-size:14px;margin-bottom:8px}
.tb-input{width:100%;box-sizing:border-box;min-height:44px;padding:10px 14px;border-radius:10px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px}
.tb-input:focus{outline:2px solid #2563eb;outline-offset:2px}
.tb-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:12px;margin:18px 0}
.tb-stat{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:14px}
.tb-stat b{display:block;font-size:24px;color:#2563eb;font-variant-numeric:tabular-nums;word-break:break-all}
.tb-stat span{color:#6b7280;font-size:13px}
.tb-note{color:#6b7280;font-size:14px;line-height:1.8}
.tb-how{margin-top:36px;line-height:1.9;color:#374151}
.tb-how h2{color:#1f2937}
.tb-table{width:100%;border-collapse:collapse;margin:14px 0;font-size:15px}
.tb-table th,.tb-table td{border:1px solid #e5e7eb;padding:8px 12px;text-align:left}
.tb-table th{background:#f9fafb;color:#1f2937}
</style>
<div class="tb-wrap">
<a class="tb-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "坪数計算" : "Tsubo Calculator"}</h1>
<p class="lead">${ja ? "坪・平方メートル（㎡）・畳を相互に換算します。部屋や土地の広さを、縦×横の長さから求めることもできます。" : "Convert between tsubo, square meters and tatami mats, or compute the area from a width and depth in meters."}</p>
<div class="tb-panel">
<h2>${ja ? "広さの換算" : "Convert an area"}</h2>
<div class="tb-row">
<div class="tb-field">
<label for="tb-tsubo">${ja ? "坪" : "Tsubo"}</label>
<input type="number" id="tb-tsubo" class="tb-input" inputmode="decimal" min="0" step="any" value="10">
</div>
<div class="tb-field">
<label for="tb-sqm">${ja ? "平方メートル（㎡）" : "Square meters (m²)"}</label>
<input type="number" id="tb-sqm" class="tb-input" inputmode="decimal" min="0" step="any">
</div>
<div class="tb-field">
<label for="tb-tatami">${ja ? "畳（江戸間）" : "Tatami mats (Edoma)"}</label>
<input type="number" id="tb-tatami" class="tb-input" inputmode="decimal" min="0" step="any">
</div>
</div>
</div>
<div class="tb-panel">
<h2>${ja ? "縦×横から計算" : "From width × depth"}</h2>
<div class="tb-row">
<div class="tb-field">
<label for="tb-width">${ja ? "横（m）" : "Width (m)"}</label>
<input type="number" id="tb-width" class="tb-input" inputmode="decimal" min="0" step="any" value="5">
</div>
<div class="tb-field">
<label for="tb-depth">${ja ? "縦（m）" : "Depth (m)"}</label>
<input type="number" id="tb-depth" class="tb-input" inputmode="decimal" min="0" step="any" value="4">
</div>
</div>
<div class="tb-grid">
<div class="tb-stat"><b id="tb-area-sqm">—</b><span>${ja ? "面積（㎡）" : "Area (m²)"}</span></div>
<div class="tb-stat"><b id="tb-area-tsubo">—</b><span>${ja ? "坪数" : "Tsubo"}</span></div>
<div class="tb-stat"><b id="tb-area-tatami">—</b><span>${ja ? "畳数（江戸間）" : "Tatami (Edoma)"}</span></div>
</div>
</div>
<p class="tb-note">${ja ? "1坪＝3.30579㎡（約3.3㎡）、1畳は江戸間（約1.62㎡）で計算しています。畳の大きさは地域や規格で異なるため、目安としてご利用ください。" : "1 tsubo = 3.30579 m² (about 3.3 m²); 1 tatami uses the Edoma size (about 1.62 m²). Tatami sizes vary by region and standard, so treat results as a guide."}</p>
<div class="tb-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>坪・㎡・畳のどれか1つに数値を入れると、残りの2つが自動で換算されます。不動産の物件情報で「専有面積○○㎡」と書かれていても、坪に直すと広さのイメージがつかみやすくなります。</p>
<table class="tb-table">
<tr><th>坪</th><th>㎡</th><th>畳（江戸間）</th></tr>
<tr><td>1坪</td><td>約3.31㎡</td><td>約2.04畳</td></tr>
<tr><td>10坪</td><td>約33.06㎡</td><td>約20.4畳</td></tr>
<tr><td>30坪</td><td>約99.17㎡</td><td>約61.2畳</td></tr>
</table>
<ul>
<li>「縦×横から計算」では、部屋や土地の辺の長さ（m）を入れると面積・坪数・畳数を表示します。</li>
<li>畳は江戸間（約1.62㎡）基準です。京間（約1.82㎡）や中京間（約1.66㎡）では数値が変わります。</li>
<li>入力した数値はブラウザの中だけで処理され、サーバーへ送信されることは一切ありません。</li>
</ul>` : `
<p>Type a value into any one of tsubo, m² or tatami and the other two convert automatically. Japanese listings often give floor area in m²; converting to tsubo makes the size easier to picture.</p>
<table class="tb-table">
<tr><th>Tsubo</th><th>m²</th><th>Tatami (Edoma)</th></tr>
<tr><td>1</td><td>≈3.31 m²</td><td>≈2.04</td></tr>
<tr><td>10</td><td>≈33.06 m²</td><td>≈20.4</td></tr>
<tr><td>30</td><td>≈99.17 m²</td><td>≈61.2</td></tr>
</table>
<ul>
<li>The width × depth section computes area, tsubo and tatami from side lengths in meters.</li>
<li>Tatami uses the Edoma size (≈1.62 m²). Kyoma (≈1.82 m²) and Chukyoma (≈1.66 m²) give different counts.</li>
<li>Values you enter are processed only inside your browser and are never sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var TSUBO = 3.30579;
  var TATAMI = 1.62;
  var tsuboEl = document.getElementById("tb-tsubo");
  var sqmEl = document.getElementById("tb-sqm");
  var tatamiEl = document.getElementById("tb-tatami");
  var widthEl = document.getElementById("tb-width");
  var depthEl = document.getElementById("tb-depth");
  function trim(n) {
    if (!isFinite(n)) { return ""; }
    return String(Math.round(n * 10000) / 10000);
  }
  function fromSqm(sqm, source) {
    if (source !== "tsubo") { tsuboEl.value = trim(sqm / TSUBO); }
    if (source !== "sqm") { sqmEl.value = trim(sqm); }
    if (source !== "tatami") { tatamiEl.value = trim(sqm / TATAMI); }
  }
  function onConvert(source) {
    var v;
    if (source === "tsubo") { v = parseFloat(tsuboEl.value) * TSUBO; }
    else if (source === "sqm") { v = parseFloat(sqmEl.value); }
    else { v = parseFloat(tatamiEl.value) * TATAMI; }
    if (!isFinite(v) || v < 0) { return; }
    fromSqm(v, source);
  }
  function onRect() {
    var w = parseFloat(widthEl.value);
    var d = parseFloat(depthEl.value);
    var sqm = w * d;
    function set(id, text) { document.getElementById(id).textContent = text; }
    if (!isFinite(sqm) || sqm < 0) {
      set("tb-area-sqm", "—"); set("tb-area-tsubo", "—"); set("tb-area-tatami", "—");
      return;
    }
    set("tb-area-sqm", trim(sqm) + " ㎡");
    set("tb-area-tsubo", trim(sqm / TSUBO) + " ${ja ? "坪" : "tsubo"}");
    set("tb-area-tatami", trim(sqm / TATAMI) + " ${ja ? "畳" : "tatami"}");
  }
  tsuboEl.addEventListener("input", function () { onConvert("tsubo"); });
  sqmEl.addEventListener("input", function () { onConvert("sqm"); });
  tatamiEl.addEventListener("input", function () { onConvert("tatami"); });
  widthEl.addEventListener("input", onRect);
  depthEl.addEventListener("input", onRect);
  onConvert("tsubo");
  onRect();
})();
</script>
</div></section>`;
  }
};
