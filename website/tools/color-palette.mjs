export default {
  slug: "color-palette",
  section: "tools",
  title: { en: "Color Palette Generator — BLAYCE Tools", ja: "カラーパレット生成 — BLAYCE ツール集" },
  desc: {
    en: "Pick a base color and generate complementary, analogous, triadic and monochromatic palettes. Click any swatch to copy its HEX code.",
    ja: "ベースカラーを選ぶと、補色・類似色・トライアド・モノクロマティックの配色パレットを生成します。色をクリックするとHEXコードをコピーできます。"
  },
  card: {
    en: "Complementary, analogous, triadic and mono palettes from one color.",
    ja: "1色から補色・類似色・トライアド・単色の配色を作ります。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.cp-wrap{max-width:860px;margin:0 auto;color:#1f2937}
.cp-back{color:#0284c7;text-decoration:none;font-size:14px}
.cp-panel{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:18px;margin:14px 0}
.cp-row{display:flex;gap:12px;flex-wrap:wrap;align-items:center}
.cp-row label{color:#6b7280;font-size:14px}
.cp-color{width:64px;height:48px;padding:2px;border:1px solid #e5e7eb;border-radius:8px;background:#ffffff;cursor:pointer}
.cp-hex{width:120px;box-sizing:border-box;min-height:44px;padding:8px 10px;border-radius:8px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px;font-family:monospace;text-transform:uppercase}
.cp-btn{min-height:44px;padding:10px 18px;border-radius:10px;border:1px solid #2563eb;background:#ffffff;color:#2563eb;font-size:15px;cursor:pointer}
.cp-btn:hover{background:#eff6ff}
.cp-msg{color:#0284c7;font-size:14px}
.cp-group{margin:22px 0}
.cp-group h2{font-size:18px;margin:0 0 4px;color:#1f2937}
.cp-group p{color:#6b7280;font-size:14px;margin:0 0 10px}
.cp-swatches{display:grid;grid-template-columns:repeat(auto-fit,minmax(120px,1fr));gap:10px}
.cp-swatch{border:1px solid #e5e7eb;border-radius:12px;overflow:hidden;background:#ffffff;cursor:pointer;padding:0;text-align:left;font:inherit;min-height:44px}
.cp-chip{height:72px}
.cp-meta{padding:8px 10px}
.cp-meta b{display:block;font-family:monospace;font-size:14px;color:#1f2937;text-transform:uppercase}
.cp-meta span{color:#6b7280;font-size:12px;font-family:monospace}
.cp-how{margin-top:36px;line-height:1.9;color:#374151}
.cp-how h2{color:#1f2937}
</style>
<div class="cp-wrap">
<a class="cp-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "カラーパレット生成" : "Color Palette Generator"}</h1>
<p class="lead">${ja ? "ベースカラーを1色選ぶだけで、配色の定番パターン4種を自動生成します。気に入った色はクリックでHEXコードをコピーできます。" : "Pick one base color and get four classic palette patterns. Click any swatch to copy its HEX code."}</p>
<div class="cp-panel">
<div class="cp-row">
<label for="cp-base">${ja ? "ベースカラー" : "Base color"}</label>
<input type="color" id="cp-base" class="cp-color" value="#2563eb">
<input type="text" id="cp-hex" class="cp-hex" value="#2563eb" maxlength="7" aria-label="HEX">
<button type="button" class="cp-btn" id="cp-random">${ja ? "ランダム" : "Random"}</button>
<span class="cp-msg" id="cp-msg"></span>
</div>
</div>
<div id="cp-groups"></div>
<div class="cp-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "補色は色相環で反対側の色で、強いコントラストが欲しいときに。類似色は隣り合う色相で、まとまりのある穏やかな配色に。トライアドは120度ずつ離れた3色で、バランスの取れたカラフルな配色に。モノクロマティックは同じ色相の明度違いで、失敗しにくい統一感のある配色になります。" : "Complementary colors sit opposite on the color wheel for strong contrast. Analogous colors are neighbors for a calm, cohesive look. Triadic colors are 120 degrees apart for balanced, colorful schemes. Monochromatic palettes vary lightness within one hue for a safe, unified feel."}</p>
<p>${ja ? "各色の下にはHEXとRGBを表示しています。クリックするとHEXコードがコピーされるので、そのままCSSやデザインソフトに貼り付けられます。" : "Each swatch shows HEX and RGB values. Click to copy the HEX code and paste it into your CSS or design tool."}</p>
</div>
</div>
<script>
(function(){
var ja = ${ja ? "true" : "false"};
var baseEl = document.getElementById("cp-base");
var hexEl = document.getElementById("cp-hex");
var groupsEl = document.getElementById("cp-groups");
var msg = document.getElementById("cp-msg");
function hexToHsl(hex){
  var r = parseInt(hex.slice(1, 3), 16) / 255;
  var g = parseInt(hex.slice(3, 5), 16) / 255;
  var b = parseInt(hex.slice(5, 7), 16) / 255;
  var max = Math.max(r, g, b), min = Math.min(r, g, b);
  var h = 0, s = 0, l = (max + min) / 2;
  if (max !== min) {
    var d = max - min;
    s = l > 0.5 ? d / (2 - max - min) : d / (max + min);
    if (max === r) h = (g - b) / d + (g < b ? 6 : 0);
    else if (max === g) h = (b - r) / d + 2;
    else h = (r - g) / d + 4;
    h *= 60;
  }
  return { h: h, s: s * 100, l: l * 100 };
}
function hslToHex(h, s, l){
  h = ((h % 360) + 360) % 360;
  s = Math.max(0, Math.min(100, s)) / 100;
  l = Math.max(0, Math.min(100, l)) / 100;
  var c = (1 - Math.abs(2 * l - 1)) * s;
  var x = c * (1 - Math.abs(((h / 60) % 2) - 1));
  var m = l - c / 2;
  var r = 0, g = 0, b = 0;
  if (h < 60) { r = c; g = x; }
  else if (h < 120) { r = x; g = c; }
  else if (h < 180) { g = c; b = x; }
  else if (h < 240) { g = x; b = c; }
  else if (h < 300) { r = x; b = c; }
  else { r = c; b = x; }
  function part(v){
    var n = Math.round((v + m) * 255);
    return ("0" + n.toString(16)).slice(-2);
  }
  return "#" + part(r) + part(g) + part(b);
}
function rgbText(hex){
  return "rgb(" + parseInt(hex.slice(1, 3), 16) + ", " + parseInt(hex.slice(3, 5), 16) + ", " + parseInt(hex.slice(5, 7), 16) + ")";
}
function palettes(base){
  var c = hexToHsl(base);
  function v(dh, ds, dl){ return hslToHex(c.h + dh, c.s + ds, c.l + dl); }
  return [
    { name: ja ? "補色" : "Complementary",
      note: ja ? "反対側の色相で強いコントラスト" : "Opposite hue for strong contrast",
      colors: [v(0, 0, -18), base, v(0, 0, 18), v(180, 0, -10), v(180, 0, 0), v(180, 0, 16)] },
    { name: ja ? "類似色" : "Analogous",
      note: ja ? "隣り合う色相で穏やかにまとまる" : "Neighboring hues for a calm, cohesive look",
      colors: [v(-60, 0, 0), v(-30, 0, 0), base, v(30, 0, 0), v(60, 0, 0)] },
    { name: ja ? "トライアド" : "Triadic",
      note: ja ? "120度ずつの3色でバランスよくカラフル" : "Three hues 120 degrees apart",
      colors: [v(0, 0, -14), base, v(120, 0, -6), v(120, 0, 10), v(240, 0, -6), v(240, 0, 10)] },
    { name: ja ? "モノクロマティック" : "Monochromatic",
      note: ja ? "同じ色相の明度違いで統一感" : "One hue at different lightness levels",
      colors: [18, 32, 46, 60, 74, 88].map(function(l){ return hslToHex(c.h, c.s, l); }) }
  ];
}
function copyHex(hex){
  function done(){ msg.textContent = (ja ? "コピーしました: " : "Copied: ") + hex.toUpperCase(); }
  if (navigator.clipboard && navigator.clipboard.writeText) {
    navigator.clipboard.writeText(hex).then(done, done);
  } else { done(); }
}
function render(){
  var base = baseEl.value.toLowerCase();
  hexEl.value = base;
  groupsEl.innerHTML = "";
  palettes(base).forEach(function(p){
    var group = document.createElement("div");
    group.className = "cp-group";
    var h2 = document.createElement("h2");
    h2.textContent = p.name;
    var note = document.createElement("p");
    note.textContent = p.note;
    var grid = document.createElement("div");
    grid.className = "cp-swatches";
    p.colors.forEach(function(hex){
      var btn = document.createElement("button");
      btn.type = "button";
      btn.className = "cp-swatch";
      btn.title = ja ? "クリックでコピー" : "Click to copy";
      var chip = document.createElement("div");
      chip.className = "cp-chip";
      chip.style.background = hex;
      var meta = document.createElement("div");
      meta.className = "cp-meta";
      var b = document.createElement("b");
      b.textContent = hex;
      var span = document.createElement("span");
      span.textContent = rgbText(hex);
      meta.appendChild(b); meta.appendChild(span);
      btn.appendChild(chip); btn.appendChild(meta);
      btn.addEventListener("click", function(){ copyHex(hex); });
      grid.appendChild(btn);
    });
    group.appendChild(h2); group.appendChild(note); group.appendChild(grid);
    groupsEl.appendChild(group);
  });
}
baseEl.addEventListener("input", render);
hexEl.addEventListener("input", function(){
  var v = hexEl.value.trim();
  if (/^#[0-9a-fA-F]{6}$/.test(v)) { baseEl.value = v.toLowerCase(); render(); }
});
document.getElementById("cp-random").addEventListener("click", function(){
  var n = Math.floor(Math.random() * 16777216);
  baseEl.value = "#" + ("000000" + n.toString(16)).slice(-6);
  render();
});
render();
})();
</script>
</div></section>`;
  }
};
