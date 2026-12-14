export default {
  slug: "barcode-generator",
  section: "tools",
  title: { en: "Barcode Generator (Code 39) — BLAYCE Tools", ja: "バーコード生成（Code39） — BLAYCE ツール集" },
  desc: {
    en: "Free Code 39 barcode generator. Type text, preview the barcode on canvas, and download it as a PNG. Optional Mod 43 check digit.",
    ja: "無料のCode39バーコード生成ツール。テキストを入力してバーコードをプレビューし、PNGで保存できます。Mod43チェックデジットにも対応。"
  },
  card: {
    en: "Generate Code 39 barcodes and save them as PNG.",
    ja: "Code39バーコードを生成してPNG保存。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "バーコード生成（Code39）" : "Barcode Generator (Code 39)"}</h1>
<p class="lead">${ja ? "英数字からCode39バーコードを生成してPNGで保存。ブラウザ内で完結します。" : "Turn letters and digits into a Code 39 barcode and save it as a PNG, entirely in your browser."}</p>
<style>
.bc-field{margin:24px 0 16px}
.bc-field label{display:block;margin:0 0 8px;font-size:14px;color:#6b7280}
.bc-input{width:100%;box-sizing:border-box;min-height:44px;padding:10px 12px;font-size:16px;font-family:ui-monospace,Menlo,Consolas,monospace;color:#1f2937;background:#ffffff;border:1px solid #bfdbfe;border-radius:12px}
.bc-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:16px;margin-bottom:16px}
.bc-range{width:100%;height:32px;accent-color:#2563eb}
.bc-check{display:flex;align-items:center;gap:10px;font-size:16px;color:#1f2937;min-height:44px;cursor:pointer}
.bc-check input{width:22px;height:22px;accent-color:#2563eb}
.bc-preview{padding:24px;text-align:center;border:1px solid #bfdbfe;border-radius:16px;background:#ffffff;overflow-x:auto}
.bc-preview canvas{max-width:100%;height:auto}
.bc-row{display:flex;flex-wrap:wrap;gap:10px;margin-top:16px}
.bc-btn{min-height:44px;padding:10px 20px;font-size:16px;border-radius:999px;border:1px solid #93c5fd;background:#dbeafe;color:#1f2937;cursor:pointer}
.bc-btn:hover{background:#bfdbfe}
.bc-btn-main{background:#2563eb;color:#f3f4f6;font-weight:700;border-color:#2563eb}
.bc-btn-main:hover{background:#2563eb}
.bc-error{display:none;margin-top:14px;padding:12px 16px;border-radius:12px;background:rgba(225,29,72,.12);border:1px solid rgba(225,29,72,.5);color:#be123c;font-size:15px}
.bc-status{margin-top:12px;font-size:14px;color:#6b7280;min-height:20px}
.bc-how{margin-top:40px;color:#4b5563;line-height:1.9}
.bc-how h2{color:#1f2937}
</style>
<div class="bc-field">
  <label for="bc-text">${ja ? "バーコードにするテキスト（A-Z、0-9、- . $ / + % とスペース）" : "Text to encode (A-Z, 0-9, - . $ / + % and space)"}</label>
  <input id="bc-text" class="bc-input" type="text" value="BLAYCE-2026" maxlength="40" spellcheck="false" autocomplete="off">
</div>
<div class="bc-grid">
  <div class="bc-field" style="margin:0">
    <label for="bc-width">${ja ? "バーの太さ" : "Bar width"}: <span id="bc-width-val">2</span>px</label>
    <input id="bc-width" class="bc-range" type="range" min="1" max="6" step="1" value="2">
  </div>
  <div class="bc-field" style="margin:0">
    <label for="bc-height">${ja ? "バーの高さ" : "Bar height"}: <span id="bc-height-val">90</span>px</label>
    <input id="bc-height" class="bc-range" type="range" min="40" max="200" step="5" value="90">
  </div>
  <label class="bc-check"><input id="bc-show-text" type="checkbox" checked> ${ja ? "テキストを表示" : "Show text"}</label>
  <label class="bc-check"><input id="bc-checksum" type="checkbox"> ${ja ? "チェックデジット（Mod 43）" : "Check digit (Mod 43)"}</label>
</div>
<div class="bc-preview"><canvas id="bc-canvas" width="600" height="140"></canvas></div>
<div id="bc-error" class="bc-error"></div>
<div class="bc-row">
  <button id="bc-download" class="bc-btn bc-btn-main" type="button">${ja ? "PNGで保存" : "Save as PNG"}</button>
</div>
<div id="bc-status" class="bc-status"></div>
<div class="bc-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>テキストを入力するとCode39バーコードがその場で描画されます。小文字は自動で大文字に変換されます。バーの太さ・高さ、テキスト表示、Mod 43チェックデジットの有無を調整して「PNGで保存」を押してください。</p>
<ul>
<li>使える文字は英大文字・数字と「- . $ / + %」およびスペースです。日本語やその他の記号はCode39では表現できません。</li>
<li>チェックデジットを有効にすると、読み取り誤りを検出するための1文字が末尾に追加されます。読み取り側の設定と合わせてください。</li>
<li>生成はすべてブラウザ内で行われ、入力内容が送信されることはありません。</li>
</ul>` : `
<p>Type your text and the Code 39 barcode is drawn instantly. Lowercase letters are converted to uppercase automatically. Adjust the bar width and height, toggle the human-readable text and the Mod 43 check digit, then save as PNG.</p>
<ul>
<li>Supported characters are uppercase letters, digits, "- . $ / + %" and space. Other symbols cannot be represented in Code 39.</li>
<li>The optional check digit appends one character used to detect scan errors. Match it with your scanner settings.</li>
<li>Everything is generated locally in your browser; nothing is sent anywhere.</li>
</ul>`}
</div>
<script>
(function(){
var JA = ${ja};
var PATTERNS = {
  "0":"000110100","1":"100100001","2":"001100001","3":"101100000","4":"000110001",
  "5":"100110000","6":"001110000","7":"000100101","8":"100100100","9":"001100100",
  "A":"100001001","B":"001001001","C":"101001000","D":"000011001","E":"100011000",
  "F":"001011000","G":"000001101","H":"100001100","I":"001001100","J":"000011100",
  "K":"100000011","L":"001000011","M":"101000010","N":"000010011","O":"100010010",
  "P":"001010010","Q":"000000111","R":"100000110","S":"001000110","T":"000010110",
  "U":"110000001","V":"011000001","W":"111000000","X":"010010001","Y":"110010000",
  "Z":"011010000","-":"010000101",".":"110000100"," ":"011000100","$":"010101000",
  "/":"010100010","+":"010001010","%":"000101010","*":"010010100"
};
var CHECK_ORDER = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-. $/+%";
var textEl = document.getElementById("bc-text");
var widthEl = document.getElementById("bc-width");
var heightEl = document.getElementById("bc-height");
var showTextEl = document.getElementById("bc-show-text");
var checksumEl = document.getElementById("bc-checksum");
var canvas = document.getElementById("bc-canvas");
var errorEl = document.getElementById("bc-error");
var statusEl = document.getElementById("bc-status");
var currentText = "";

function checkDigit(text){
  var sum = 0;
  for (var i = 0; i < text.length; i++) sum += CHECK_ORDER.indexOf(text.charAt(i));
  return CHECK_ORDER.charAt(sum % 43);
}
function encodeUnits(text){
  var units = 0;
  var full = "*" + text + "*";
  for (var i = 0; i < full.length; i++){
    var p = PATTERNS[full.charAt(i)];
    for (var j = 0; j < 9; j++) units += p.charAt(j) === "1" ? 3 : 1;
    units += 1;
  }
  return units - 1;
}
function draw(){
  document.getElementById("bc-width-val").textContent = widthEl.value;
  document.getElementById("bc-height-val").textContent = heightEl.value;
  var raw = textEl.value.toUpperCase();
  errorEl.style.display = "none";
  statusEl.textContent = "";
  currentText = "";
  var ctx = canvas.getContext("2d");
  if (!raw){
    canvas.width = 600; canvas.height = 140;
    ctx.fillStyle = "#ffffff"; ctx.fillRect(0, 0, canvas.width, canvas.height);
    return;
  }
  for (var i = 0; i < raw.length; i++){
    if (!PATTERNS[raw.charAt(i)] || raw.charAt(i) === "*"){
      errorEl.textContent = JA
        ? "使えない文字が含まれています: 「" + raw.charAt(i) + "」（A-Z、0-9、- . $ / + %、スペースのみ）"
        : "Unsupported character: \\"" + raw.charAt(i) + "\\" (only A-Z, 0-9, - . $ / + % and space)";
      errorEl.style.display = "block";
      return;
    }
  }
  var text = checksumEl.checked ? raw + checkDigit(raw) : raw;
  currentText = text;
  var narrow = parseInt(widthEl.value, 10);
  var barH = parseInt(heightEl.value, 10);
  var quiet = narrow * 10;
  var totalW = encodeUnits(text) * narrow + quiet * 2;
  var textH = showTextEl.checked ? 28 : 0;
  canvas.width = totalW;
  canvas.height = barH + textH + 16;
  ctx.fillStyle = "#ffffff";
  ctx.fillRect(0, 0, canvas.width, canvas.height);
  ctx.fillStyle = "#000000";
  var x = quiet;
  var full = "*" + text + "*";
  for (var c = 0; c < full.length; c++){
    var p = PATTERNS[full.charAt(c)];
    for (var j = 0; j < 9; j++){
      var w = (p.charAt(j) === "1" ? 3 : 1) * narrow;
      if (j % 2 === 0) ctx.fillRect(x, 8, w, barH);
      x += w;
    }
    x += narrow;
  }
  if (showTextEl.checked){
    ctx.font = "18px ui-monospace, Menlo, Consolas, monospace";
    ctx.textAlign = "center";
    ctx.fillText(text, canvas.width / 2, barH + 30);
  }
  statusEl.textContent = (JA ? "エンコード内容: " : "Encoded: ") + text;
}
[textEl, widthEl, heightEl, showTextEl, checksumEl].forEach(function(el){
  el.addEventListener("input", draw);
  el.addEventListener("change", draw);
});
document.getElementById("bc-download").addEventListener("click", function(){
  if (!currentText) return;
  canvas.toBlob(function(blob){
    var a = document.createElement("a");
    a.href = URL.createObjectURL(blob);
    a.download = "barcode-" + currentText.replace(/[^A-Za-z0-9._-]+/g, "-") + ".png";
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(function(){ URL.revokeObjectURL(a.href); }, 4000);
  }, "image/png");
});
draw();
})();
</script>
</div></section>`;
  }
};
