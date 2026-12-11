export default {
  slug: "image-resizer",
  section: "tools",
  title: { en: "Image Resizer — BLAYCE Tools", ja: "画像リサイズ・圧縮 — BLAYCE ツール集" },
  desc: {
    en: "Free online image resizer and compressor. Resize PNG, JPEG, and WebP images in your browser with no upload — your files never leave your device.",
    ja: "無料の画像リサイズ・圧縮ツール。PNG・JPEG・WebPをブラウザ内で変換。アップロードなしで、ファイルが端末の外に出ることはありません。"
  },
  card: {
    en: "Resize and compress images locally, with no upload.",
    ja: "アップロードなしで画像をリサイズ・圧縮。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "画像リサイズ・圧縮" : "Image Resizer"}</h1>
<p class="lead">${ja ? "画像をブラウザ内でリサイズ・圧縮。サーバーへの送信は一切ありません。" : "Resize and compress images in your browser. Nothing is uploaded to a server."}</p>
<style>
.ir-drop{margin-top:24px;padding:36px 20px;text-align:center;border:2px dashed rgba(124,140,255,.45);border-radius:16px;background:#0a0d16;color:#96a0b5;cursor:pointer;font-size:16px;line-height:1.8}
.ir-drop.ir-over{border-color:#56e1e9;background:rgba(86,225,233,.08);color:#eef2ff}
.ir-drop b{color:#eef2ff}
.ir-work{display:none;margin-top:24px}
.ir-grid{display:grid;grid-template-columns:1fr 1fr;gap:24px;align-items:start}
@media(max-width:760px){.ir-grid{grid-template-columns:1fr}}
.ir-preview{max-width:100%;height:auto;border-radius:12px;border:1px solid rgba(124,140,255,.25);background:#0a0d16}
.ir-info{margin-top:10px;font-size:14px;color:#96a0b5;line-height:1.8}
.ir-info b{color:#eef2ff}
.ir-field{margin-bottom:16px}
.ir-field label{display:block;margin:0 0 8px;font-size:14px;color:#96a0b5}
.ir-input{width:100%;box-sizing:border-box;min-height:44px;padding:10px 12px;font-size:16px;color:#eef2ff;background:#0a0d16;border:1px solid rgba(124,140,255,.35);border-radius:12px}
.ir-size-row{display:grid;grid-template-columns:1fr auto 1fr;gap:10px;align-items:end}
.ir-size-row span{padding-bottom:12px;color:#96a0b5}
.ir-check{display:flex;align-items:center;gap:10px;font-size:16px;color:#eef2ff;min-height:44px;cursor:pointer}
.ir-check input{width:22px;height:22px;accent-color:#7c8cff}
.ir-range{width:100%;height:32px;accent-color:#7c8cff}
.ir-row{display:flex;flex-wrap:wrap;gap:10px;margin-top:8px}
.ir-btn{min-height:44px;padding:10px 20px;font-size:16px;border-radius:999px;border:1px solid rgba(124,140,255,.5);background:rgba(124,140,255,.15);color:#eef2ff;cursor:pointer;text-decoration:none;display:inline-flex;align-items:center}
.ir-btn:hover{background:rgba(124,140,255,.3)}
.ir-btn-main{background:#7c8cff;color:#06070c;font-weight:700;border-color:#7c8cff}
.ir-btn-main:hover{background:#93a2ff}
.ir-btn.ir-disabled{opacity:.45;pointer-events:none}
.ir-error{display:none;margin-top:14px;padding:12px 16px;border-radius:12px;background:rgba(251,113,133,.12);border:1px solid rgba(251,113,133,.5);color:#fda4af;font-size:15px}
.ir-how{margin-top:40px;color:#c6cde0;line-height:1.9}
.ir-how h2{color:#eef2ff}
</style>
<div id="ir-drop" class="ir-drop" role="button" tabindex="0">
  <b>${ja ? "画像をここにドラッグ＆ドロップ" : "Drag and drop an image here"}</b><br>
  ${ja ? "またはクリックしてファイルを選択（PNG / JPEG / WebP / GIF など）" : "or click to choose a file (PNG, JPEG, WebP, GIF, and more)"}
</div>
<input id="ir-file" type="file" accept="image/*" hidden>
<div id="ir-error" class="ir-error"></div>
<div id="ir-work" class="ir-work">
  <div class="ir-grid">
    <div>
      <img id="ir-preview" class="ir-preview" alt="">
      <div id="ir-info" class="ir-info"></div>
    </div>
    <div>
      <div class="ir-size-row">
        <div class="ir-field">
          <label for="ir-width">${ja ? "幅 (px)" : "Width (px)"}</label>
          <input id="ir-width" class="ir-input" type="number" min="1" max="10000" inputmode="numeric">
        </div>
        <span>×</span>
        <div class="ir-field">
          <label for="ir-height">${ja ? "高さ (px)" : "Height (px)"}</label>
          <input id="ir-height" class="ir-input" type="number" min="1" max="10000" inputmode="numeric">
        </div>
      </div>
      <label class="ir-check"><input id="ir-keep" type="checkbox" checked>${ja ? "縦横比を維持する" : "Keep aspect ratio"}</label>
      <div class="ir-field">
        <label for="ir-format">${ja ? "出力形式" : "Output format"}</label>
        <select id="ir-format" class="ir-input">
          <option value="image/png">PNG</option>
          <option value="image/jpeg" selected>JPEG</option>
          <option value="image/webp">WebP</option>
        </select>
      </div>
      <div class="ir-field" id="ir-quality-field">
        <label for="ir-quality">${ja ? "品質" : "Quality"}: <span id="ir-quality-val">85</span>%</label>
        <input id="ir-quality" class="ir-range" type="range" min="10" max="100" value="85">
      </div>
      <div class="ir-row">
        <button id="ir-convert" class="ir-btn ir-btn-main" type="button">${ja ? "変換する" : "Convert"}</button>
        <a id="ir-download" class="ir-btn ir-disabled" download>${ja ? "ダウンロード" : "Download"}</a>
        <button id="ir-reset" class="ir-btn" type="button">${ja ? "別の画像を選ぶ" : "Choose another image"}</button>
      </div>
      <div id="ir-result" class="ir-info"></div>
    </div>
  </div>
</div>
<div class="ir-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>画像をドラッグ＆ドロップするか、クリックしてファイルを選んでください。幅と高さを指定し（「縦横比を維持する」をオンにしておくと片方を変えるだけで自動調整されます）、出力形式と品質を選んで「変換する」を押すと、変換後のファイルサイズが表示され、ダウンロードできるようになります。</p>
<ul>
<li><b>プライバシー</b>: 処理はすべてあなたのブラウザ内（canvas）で完結します。画像がサーバーに送信されることは一切ありません。</li>
<li><b>形式の目安</b>: 写真はJPEGかWebPが軽くなります。透過を保ちたい場合はPNGかWebPを選んでください（JPEGは透過部分が白くなります）。</li>
<li><b>圧縮のコツ</b>: ファイルサイズを小さくしたいときは、まず幅を必要な大きさまで縮め、次に品質を70〜85%あたりに調整するのがおすすめです。</li>
</ul>` : `
<p>Drag and drop an image, or click to choose a file. Set the width and height (with "Keep aspect ratio" on, changing one side adjusts the other automatically), pick a format and quality, then press Convert to see the new file size and download the result.</p>
<ul>
<li><b>Privacy</b>: all processing happens locally in your browser using canvas. Your image is never sent to a server.</li>
<li><b>Choosing a format</b>: JPEG and WebP are smallest for photos. Pick PNG or WebP to keep transparency (JPEG fills transparent areas with white).</li>
<li><b>Compression tips</b>: first shrink the width to the size you actually need, then tune quality around 70–85% for a good size/quality balance.</li>
</ul>`}
</div>
<script>
(function(){
var JA = ${ja};
var drop = document.getElementById("ir-drop");
var fileInput = document.getElementById("ir-file");
var work = document.getElementById("ir-work");
var preview = document.getElementById("ir-preview");
var info = document.getElementById("ir-info");
var result = document.getElementById("ir-result");
var errorEl = document.getElementById("ir-error");
var widthInput = document.getElementById("ir-width");
var heightInput = document.getElementById("ir-height");
var keepInput = document.getElementById("ir-keep");
var formatSelect = document.getElementById("ir-format");
var qualityInput = document.getElementById("ir-quality");
var qualityVal = document.getElementById("ir-quality-val");
var qualityField = document.getElementById("ir-quality-field");
var convertBtn = document.getElementById("ir-convert");
var downloadBtn = document.getElementById("ir-download");
var resetBtn = document.getElementById("ir-reset");
var img = null;
var origW = 0, origH = 0, origSize = 0, origName = "image";
var previewUrl = null, resultUrl = null;

function fmtSize(bytes){
  if (bytes < 1024) return bytes + " B";
  if (bytes < 1024 * 1024) return (bytes / 1024).toFixed(1) + " KB";
  return (bytes / (1024 * 1024)).toFixed(2) + " MB";
}
function showError(msg){
  errorEl.textContent = msg;
  errorEl.style.display = "block";
}
function hideError(){
  errorEl.textContent = "";
  errorEl.style.display = "none";
}
function clearResult(){
  if (resultUrl){ URL.revokeObjectURL(resultUrl); resultUrl = null; }
  downloadBtn.removeAttribute("href");
  downloadBtn.classList.add("ir-disabled");
  result.innerHTML = "";
}
function loadFile(file){
  hideError();
  if (!file) return;
  if (file.type.indexOf("image/") !== 0){
    showError(JA ? "画像ファイルを選んでください。" : "Please choose an image file.");
    return;
  }
  origSize = file.size;
  origName = file.name.replace(/\\.[^.]+$/, "") || "image";
  if (previewUrl) URL.revokeObjectURL(previewUrl);
  previewUrl = URL.createObjectURL(file);
  var image = new Image();
  image.onload = function(){
    img = image;
    origW = image.naturalWidth;
    origH = image.naturalHeight;
    preview.src = previewUrl;
    widthInput.value = origW;
    heightInput.value = origH;
    info.innerHTML = "";
    var b = document.createElement("b");
    b.textContent = file.name;
    info.appendChild(b);
    info.appendChild(document.createElement("br"));
    info.appendChild(document.createTextNode(
      (JA ? "変換前: " : "Original: ") + origW + " × " + origH + " px / " + fmtSize(origSize)));
    work.style.display = "block";
    clearResult();
  };
  image.onerror = function(){
    showError(JA ? "画像を読み込めませんでした。別のファイルをお試しください。" : "Could not load that image. Please try another file.");
  };
  image.src = previewUrl;
}
drop.addEventListener("click", function(){ fileInput.click(); });
drop.addEventListener("keydown", function(e){
  if (e.key === "Enter" || e.key === " "){ e.preventDefault(); fileInput.click(); }
});
fileInput.addEventListener("change", function(){
  if (fileInput.files && fileInput.files[0]) loadFile(fileInput.files[0]);
});
["dragenter", "dragover"].forEach(function(ev){
  drop.addEventListener(ev, function(e){ e.preventDefault(); drop.classList.add("ir-over"); });
});
["dragleave", "drop"].forEach(function(ev){
  drop.addEventListener(ev, function(e){ e.preventDefault(); drop.classList.remove("ir-over"); });
});
drop.addEventListener("drop", function(e){
  var files = e.dataTransfer && e.dataTransfer.files;
  if (files && files[0]) loadFile(files[0]);
});
function syncSize(changed){
  if (!keepInput.checked || !origW || !origH) return;
  var w = parseInt(widthInput.value, 10);
  var h = parseInt(heightInput.value, 10);
  if (changed === "w" && Number.isFinite(w) && w > 0){
    heightInput.value = Math.max(1, Math.round(w * origH / origW));
  } else if (changed === "h" && Number.isFinite(h) && h > 0){
    widthInput.value = Math.max(1, Math.round(h * origW / origH));
  }
}
widthInput.addEventListener("input", function(){ syncSize("w"); });
heightInput.addEventListener("input", function(){ syncSize("h"); });
function syncQuality(){
  qualityVal.textContent = qualityInput.value;
  qualityField.style.display = formatSelect.value === "image/png" ? "none" : "block";
}
qualityInput.addEventListener("input", syncQuality);
formatSelect.addEventListener("change", syncQuality);
syncQuality();
convertBtn.addEventListener("click", function(){
  hideError();
  if (!img) return;
  var w = parseInt(widthInput.value, 10);
  var h = parseInt(heightInput.value, 10);
  if (!Number.isFinite(w) || !Number.isFinite(h) || w < 1 || h < 1 || w > 10000 || h > 10000){
    showError(JA ? "幅と高さは1〜10000の数値で指定してください。" : "Width and height must be numbers between 1 and 10000.");
    return;
  }
  var canvas = document.createElement("canvas");
  canvas.width = w;
  canvas.height = h;
  var ctx = canvas.getContext("2d");
  if (formatSelect.value === "image/jpeg"){
    ctx.fillStyle = "#ffffff";
    ctx.fillRect(0, 0, w, h);
  }
  ctx.drawImage(img, 0, 0, w, h);
  var quality = parseInt(qualityInput.value, 10) / 100;
  canvas.toBlob(function(blob){
    if (!blob){
      showError(JA ? "変換に失敗しました。形式を変えてお試しください。" : "Conversion failed. Please try a different format.");
      return;
    }
    clearResult();
    resultUrl = URL.createObjectURL(blob);
    var ext = formatSelect.value === "image/png" ? "png" : formatSelect.value === "image/webp" ? "webp" : "jpg";
    downloadBtn.href = resultUrl;
    downloadBtn.setAttribute("download", origName + "-" + w + "x" + h + "." + ext);
    downloadBtn.classList.remove("ir-disabled");
    var pct = origSize > 0 ? Math.round(blob.size / origSize * 100) : 100;
    result.innerHTML = "";
    var b = document.createElement("b");
    b.textContent = (JA ? "変換後: " : "Result: ") + w + " × " + h + " px / " + fmtSize(blob.size);
    result.appendChild(b);
    result.appendChild(document.createTextNode(
      JA ? ("（変換前の " + pct + "%）") : (" (" + pct + "% of original)")));
  }, formatSelect.value, quality);
});
resetBtn.addEventListener("click", function(){
  img = null;
  work.style.display = "none";
  fileInput.value = "";
  clearResult();
  hideError();
  fileInput.click();
});
})();
</script>
</div></section>`;
  }
};
