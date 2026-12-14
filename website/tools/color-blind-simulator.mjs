export default {
  slug: "color-blind-simulator",
  section: "tools",
  title: { en: "Color Vision Simulator — BLAYCE Tools", ja: "色覚シミュレータ — BLAYCE ツール集" },
  desc: {
    en: "Preview how colors and images look with protanopia, deuteranopia, tritanopia or achromatopsia. Handy for checking charts, UI colors and designs. Everything runs in your browser.",
    ja: "色や画像が1型・2型・3型色覚や全色盲でどう見えるかをプレビューします。グラフやUIの配色チェックに。処理はすべてブラウザ内で完結します。"
  },
  card: { en: "Preview colors and images under different color vision types.", ja: "色覚タイプごとの見え方を色・画像で確認。" },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.cb-wrap{max-width:820px;margin:0 auto}.cb-back{color:#0284c7;text-decoration:none;font-size:14px}
.cb-panel{background:#fff;border:1px solid #e5e7eb;border-radius:16px;padding:24px 20px;margin:18px 0}
.cb-controls{display:flex;gap:14px;flex-wrap:wrap;align-items:flex-end}
.cb-field{display:flex;flex-direction:column;gap:6px}.cb-field label{color:#6b7280;font-size:13px}
.cb-select,.cb-color{min-height:48px;padding:8px 12px;border-radius:10px;border:1px solid #e5e7eb;background:#fff;color:#1f2937;font-size:16px}
.cb-swatches{display:flex;gap:12px;flex-wrap:wrap;margin:20px 0}
.cb-swatch{width:120px;text-align:center}.cb-chip{height:72px;border-radius:12px;border:1px solid #e5e7eb}
.cb-swatch span{display:block;margin-top:6px;font-size:13px;color:#4b5563;font-variant-numeric:tabular-nums}
.cb-palette{display:flex;flex-wrap:wrap;border-radius:12px;overflow:hidden;border:1px solid #e5e7eb;margin:14px 0}
.cb-palette div{flex:1 1 60px;height:56px}
.cb-file{font-size:16px;display:block;margin:8px 0}
.cb-canvas{max-width:100%;border:1px solid #e5e7eb;border-radius:12px;display:none;margin-top:12px}
.cb-note{color:#6b7280;font-size:14px;line-height:1.8}
.cb-how{margin-top:36px;line-height:1.9;color:#374151}.cb-how h2{color:#1f2937}
</style>
<div class="cb-wrap">
<a class="cb-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "色覚シミュレータ" : "Color Vision Simulator"}</h1>
<p class="lead">${ja ? "色覚タイプを選ぶと、色見本と画像の見え方がどう変わるか確認できます。配色のアクセシビリティチェックに。" : "Choose a color vision type to see how swatches and images change. Useful for checking color accessibility."}</p>
<div class="cb-panel">
<div class="cb-controls">
<div class="cb-field"><label for="cb-type">${ja ? "色覚タイプ" : "Vision type"}</label>
<select class="cb-select" id="cb-type">
<option value="normal">${ja ? "通常（3色型）" : "Normal (trichromacy)"}</option>
<option value="protan">${ja ? "1型色覚（赤が弱い）" : "Protanopia (red-blind)"}</option>
<option value="deutan" selected>${ja ? "2型色覚（緑が弱い）" : "Deuteranopia (green-blind)"}</option>
<option value="tritan">${ja ? "3型色覚（青が弱い）" : "Tritanopia (blue-blind)"}</option>
<option value="achroma">${ja ? "全色盲（モノクロ）" : "Achromatopsia (monochrome)"}</option>
</select></div>
<div class="cb-field"><label for="cb-color">${ja ? "確認する色" : "Color to check"}</label>
<input class="cb-color" type="color" id="cb-color" value="#e53935"></div>
</div>
<div class="cb-swatches">
<div class="cb-swatch"><div class="cb-chip" id="cb-orig"></div><span id="cb-orig-label"></span></div>
<div class="cb-swatch"><div class="cb-chip" id="cb-sim"></div><span id="cb-sim-label"></span></div>
</div>
<p class="cb-note">${ja ? "よく使う色のパレットでの見え方：" : "How a common palette looks:"}</p>
<div class="cb-palette" id="cb-palette"></div>
<label for="cb-file">${ja ? "画像で確認する" : "Check with an image"}</label>
<input class="cb-file" type="file" id="cb-file" accept="image/*">
<canvas class="cb-canvas" id="cb-canvas"></canvas>
</div>
<p class="cb-note">${ja ? "変換は一般的な近似行列によるシミュレーションです。実際の見え方には個人差があります。" : "Conversion uses common approximation matrices. Actual perception varies between individuals."}</p>
<div class="cb-how"><h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `<p>色覚タイプと色を選ぶと、元の色とシミュレーション後の色が並んで表示されます。画像ファイルを選ぶと、画像全体に同じ変換を適用して表示します。</p>
<ul><li>グラフや地図、ボタンの色が「色だけ」で区別されていないか確認するのに役立ちます。</li>
<li>赤と緑の組み合わせは1型・2型色覚で区別しにくくなります。形や文字でも区別できるデザインが安全です。</li>
<li>画像はブラウザ内で処理され、サーバーへ送信されることはありません。</li></ul>`
: `<p>Pick a vision type and a color to see the original and simulated colors side by side. Choosing an image applies the same conversion to the whole image.</p>
<ul><li>Useful for checking whether charts, maps or buttons rely on color alone.</li>
<li>Red/green combinations become hard to distinguish with protanopia and deuteranopia. Adding shapes or labels is safer.</li>
<li>Images are processed in your browser and never sent to a server.</li></ul>`}
</div></div>
<script>
(function () {
  var JA = ${ja};
  var MATRICES = {
    normal: [1,0,0, 0,1,0, 0,0,1],
    protan: [0.567,0.433,0, 0.558,0.442,0, 0,0.242,0.758],
    deutan: [0.625,0.375,0, 0.7,0.3,0, 0,0.3,0.7],
    tritan: [0.95,0.05,0, 0,0.433,0.567, 0,0.475,0.525],
    achroma: [0.299,0.587,0.114, 0.299,0.587,0.114, 0.299,0.587,0.114]
  };
  var PALETTE = ["#e53935","#fb8c00","#fdd835","#43a047","#00acc1","#1e88e5","#8e24aa","#6d4c41","#757575","#000000"];
  var typeSel = document.getElementById("cb-type");
  var colorInput = document.getElementById("cb-color");
  var origChip = document.getElementById("cb-orig"), simChip = document.getElementById("cb-sim");
  var origLabel = document.getElementById("cb-orig-label"), simLabel = document.getElementById("cb-sim-label");
  var paletteEl = document.getElementById("cb-palette");
  var fileInput = document.getElementById("cb-file");
  var canvas = document.getElementById("cb-canvas");
  var sourceImage = null;
  function hexToRgb(hex) { return [parseInt(hex.slice(1,3),16), parseInt(hex.slice(3,5),16), parseInt(hex.slice(5,7),16)]; }
  function rgbToHex(r,g,b) {
    function part(v) { var s = Math.max(0, Math.min(255, Math.round(v))).toString(16); return s.length === 1 ? "0" + s : s; }
    return "#" + part(r) + part(g) + part(b);
  }
  function simulate(rgb, type) {
    var m = MATRICES[type];
    return [m[0]*rgb[0]+m[1]*rgb[1]+m[2]*rgb[2], m[3]*rgb[0]+m[4]*rgb[1]+m[5]*rgb[2], m[6]*rgb[0]+m[7]*rgb[1]+m[8]*rgb[2]];
  }
  function renderImage() {
    if (!sourceImage) return;
    var scale = Math.min(1, 760 / sourceImage.naturalWidth);
    canvas.width = Math.round(sourceImage.naturalWidth * scale);
    canvas.height = Math.round(sourceImage.naturalHeight * scale);
    var ctx = canvas.getContext("2d");
    ctx.drawImage(sourceImage, 0, 0, canvas.width, canvas.height);
    var data = ctx.getImageData(0, 0, canvas.width, canvas.height);
    var px = data.data;
    for (var i = 0; i < px.length; i += 4) {
      var out = simulate([px[i], px[i+1], px[i+2]], typeSel.value);
      px[i] = out[0]; px[i+1] = out[1]; px[i+2] = out[2];
    }
    ctx.putImageData(data, 0, 0);
    canvas.style.display = "block";
  }
  function render() {
    var rgb = hexToRgb(colorInput.value);
    var sim = simulate(rgb, typeSel.value);
    var simHex = rgbToHex(sim[0], sim[1], sim[2]);
    origChip.style.background = colorInput.value;
    simChip.style.background = simHex;
    origLabel.textContent = (JA ? "元の色 " : "Original ") + colorInput.value;
    simLabel.textContent = (JA ? "見え方 " : "Simulated ") + simHex;
    paletteEl.innerHTML = "";
    PALETTE.forEach(function (hex) {
      var c = simulate(hexToRgb(hex), typeSel.value);
      var d = document.createElement("div");
      d.style.background = rgbToHex(c[0], c[1], c[2]); d.title = hex;
      paletteEl.appendChild(d);
    });
    renderImage();
  }
  typeSel.addEventListener("change", render);
  colorInput.addEventListener("input", render);
  fileInput.addEventListener("change", function () {
    var file = fileInput.files && fileInput.files[0];
    if (!file) return;
    var url = URL.createObjectURL(file);
    var img = new Image();
    img.onload = function () { sourceImage = img; renderImage(); URL.revokeObjectURL(url); };
    img.src = url;
  });
  render();
})();
</script>
</div></section>`;
  }
};
