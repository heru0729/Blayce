export default {
  slug: "css-gradient",
  section: "tools",
  title: { en: "CSS Gradient Generator — BLAYCE Tools", ja: "グラデーション生成 — BLAYCE ツール集" },
  desc: {
    en: "Create CSS linear and radial gradients with 2-3 color stops, positions and angle, preview them live, and copy the CSS code.",
    ja: "2〜3色のカラーストップ・位置・角度を指定してCSSの線形・放射グラデーションを生成し、プレビューしながらCSSコードをコピーできます。"
  },
  card: {
    en: "Build linear/radial CSS gradients and copy the code.",
    ja: "線形・放射グラデーションを作ってCSSコードをコピーします。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.gr-wrap{max-width:860px;margin:0 auto;color:#1f2937}
.gr-back{color:#0284c7;text-decoration:none;font-size:14px}
.gr-preview{height:220px;border-radius:14px;border:1px solid #e5e7eb;margin:18px 0}
.gr-panel{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:18px;margin:14px 0}
.gr-row{display:flex;gap:12px;flex-wrap:wrap;align-items:center;margin:10px 0}
.gr-row label{color:#6b7280;font-size:14px;min-width:110px}
.gr-stop{display:flex;gap:10px;align-items:center;flex-wrap:wrap;padding:10px 0;border-bottom:1px solid #e5e7eb}
.gr-stop:last-child{border-bottom:0}
.gr-stop b{font-size:14px;min-width:64px}
.gr-color{width:56px;height:44px;padding:2px;border:1px solid #e5e7eb;border-radius:8px;background:#ffffff;cursor:pointer}
.gr-hex{width:110px;box-sizing:border-box;min-height:44px;padding:8px 10px;border-radius:8px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px;font-family:monospace;text-transform:uppercase}
.gr-range{flex:1;min-width:140px;height:44px;accent-color:#2563eb}
.gr-val{font-variant-numeric:tabular-nums;color:#6b7280;font-size:14px;min-width:52px;text-align:right}
.gr-select{min-height:44px;padding:8px 12px;border-radius:8px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px}
.gr-btn{min-height:44px;padding:10px 18px;border-radius:10px;border:1px solid #2563eb;background:#2563eb;color:#ffffff;font-size:15px;cursor:pointer}
.gr-btn:hover{background:#1d4ed8}
.gr-btn-sub{background:#ffffff;color:#2563eb}
.gr-btn-sub:hover{background:#eff6ff}
.gr-out{width:100%;box-sizing:border-box;min-height:76px;padding:12px;border-radius:10px;border:1px solid #e5e7eb;background:#f9fafb;color:#1f2937;font-size:14px;font-family:monospace;resize:vertical}
.gr-note{color:#6b7280;font-size:14px}
.gr-how{margin-top:36px;line-height:1.9;color:#374151}
.gr-how h2{color:#1f2937}
</style>
<div class="gr-wrap">
<a class="gr-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "グラデーション生成" : "CSS Gradient Generator"}</h1>
<p class="lead">${ja ? "色と位置、角度を選ぶだけでCSSグラデーションを生成します。プレビューを見ながら調整して、コードをコピーしてください。" : "Pick colors, positions and an angle to generate a CSS gradient. Adjust with the live preview, then copy the code."}</p>
<div class="gr-preview" id="gr-preview"></div>
<div class="gr-panel">
<div class="gr-row">
<label for="gr-type">${ja ? "種類" : "Type"}</label>
<select id="gr-type" class="gr-select">
<option value="linear">${ja ? "線形（linear）" : "Linear"}</option>
<option value="radial">${ja ? "放射（radial）" : "Radial"}</option>
</select>
<button type="button" class="gr-btn gr-btn-sub" id="gr-random">${ja ? "ランダム" : "Random"}</button>
</div>
<div class="gr-row" id="gr-angle-row">
<label for="gr-angle">${ja ? "角度" : "Angle"}</label>
<input type="range" id="gr-angle" class="gr-range" min="0" max="360" value="90">
<span class="gr-val" id="gr-angle-val">90deg</span>
</div>
<div id="gr-stops"></div>
<div class="gr-row">
<button type="button" class="gr-btn gr-btn-sub" id="gr-toggle-third">${ja ? "3色目を追加" : "Add third color"}</button>
</div>
</div>
<div class="gr-panel">
<label for="gr-css" style="display:block;color:#6b7280;font-size:14px;margin-bottom:8px">CSS</label>
<textarea id="gr-css" class="gr-out" readonly></textarea>
<div class="gr-row">
<button type="button" class="gr-btn" id="gr-copy">${ja ? "CSSをコピー" : "Copy CSS"}</button>
<span class="gr-note" id="gr-msg"></span>
</div>
</div>
<div class="gr-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "カラーピッカーかHEXコードで色を選び、スライダーで各色の位置（0〜100%）を調整します。線形グラデーションでは角度（0degが上向き、90degが右向き）も変えられます。「3色目を追加」で中間色を足すと、よりなめらかな変化になります。" : "Choose colors with the picker or HEX field and set each stop position (0-100%) with the sliders. For linear gradients you can also change the angle (0deg points up, 90deg points right). Add a third color for smoother transitions."}</p>
<p>${ja ? "生成されたCSSは background プロパティにそのまま貼り付けられます。ボタンや見出しの背景、ヒーローセクションなどに便利です。" : "Paste the generated CSS into a background property — handy for buttons, headings and hero sections."}</p>
</div>
</div>
<script>
(function(){
var ja = ${ja ? "true" : "false"};
var stops = [
  { color: "#2563eb", pos: 0, on: true },
  { color: "#0284c7", pos: 100, on: true },
  { color: "#7dd3fc", pos: 50, on: false }
];
var stopsEl = document.getElementById("gr-stops");
var preview = document.getElementById("gr-preview");
var cssOut = document.getElementById("gr-css");
var typeEl = document.getElementById("gr-type");
var angleEl = document.getElementById("gr-angle");
var angleVal = document.getElementById("gr-angle-val");
var angleRow = document.getElementById("gr-angle-row");
var msg = document.getElementById("gr-msg");
var toggleBtn = document.getElementById("gr-toggle-third");
var labels = ja ? ["色1", "色2", "色3"] : ["Color 1", "Color 2", "Color 3"];
function buildStops(){
  stopsEl.innerHTML = "";
  stops.forEach(function(s, i){
    if (!s.on) return;
    var row = document.createElement("div");
    row.className = "gr-stop";
    var b = document.createElement("b");
    b.textContent = labels[i];
    var color = document.createElement("input");
    color.type = "color";
    color.className = "gr-color";
    color.value = s.color;
    color.setAttribute("aria-label", labels[i]);
    var hex = document.createElement("input");
    hex.type = "text";
    hex.className = "gr-hex";
    hex.value = s.color;
    hex.maxLength = 7;
    hex.setAttribute("aria-label", labels[i] + " HEX");
    var range = document.createElement("input");
    range.type = "range";
    range.className = "gr-range";
    range.min = "0"; range.max = "100"; range.value = String(s.pos);
    range.setAttribute("aria-label", labels[i] + (ja ? " 位置" : " position"));
    var val = document.createElement("span");
    val.className = "gr-val";
    val.textContent = s.pos + "%";
    color.addEventListener("input", function(){ s.color = color.value; hex.value = color.value; update(); });
    hex.addEventListener("input", function(){
      var v = hex.value.trim();
      if (/^#[0-9a-fA-F]{6}$/.test(v)) { s.color = v.toLowerCase(); color.value = s.color; update(); }
    });
    range.addEventListener("input", function(){ s.pos = Number(range.value); val.textContent = s.pos + "%"; update(); });
    row.appendChild(b); row.appendChild(color); row.appendChild(hex); row.appendChild(range); row.appendChild(val);
    stopsEl.appendChild(row);
  });
  toggleBtn.textContent = stops[2].on ? (ja ? "3色目を削除" : "Remove third color") : (ja ? "3色目を追加" : "Add third color");
}
function gradientCss(){
  var active = stops.filter(function(s){ return s.on; }).slice().sort(function(a, b){ return a.pos - b.pos; });
  var parts = active.map(function(s){ return s.color + " " + s.pos + "%"; }).join(", ");
  if (typeEl.value === "radial") return "radial-gradient(circle, " + parts + ")";
  return "linear-gradient(" + angleEl.value + "deg, " + parts + ")";
}
function update(){
  var g = gradientCss();
  preview.style.background = g;
  cssOut.value = "background: " + g + ";";
  angleVal.textContent = angleEl.value + "deg";
  angleRow.style.display = typeEl.value === "radial" ? "none" : "flex";
}
typeEl.addEventListener("change", update);
angleEl.addEventListener("input", update);
toggleBtn.addEventListener("click", function(){ stops[2].on = !stops[2].on; buildStops(); update(); });
document.getElementById("gr-random").addEventListener("click", function(){
  stops.forEach(function(s){
    var n = Math.floor(Math.random() * 16777216);
    s.color = "#" + ("000000" + n.toString(16)).slice(-6);
  });
  angleEl.value = String(Math.floor(Math.random() * 361));
  buildStops(); update();
});
document.getElementById("gr-copy").addEventListener("click", function(){
  function done(){ msg.textContent = ja ? "コピーしました" : "Copied"; }
  if (navigator.clipboard && navigator.clipboard.writeText) {
    navigator.clipboard.writeText(cssOut.value).then(done, function(){ cssOut.select(); document.execCommand("copy"); done(); });
  } else {
    cssOut.select(); document.execCommand("copy"); done();
  }
});
buildStops();
update();
})();
</script>
</div></section>`;
  }
};
