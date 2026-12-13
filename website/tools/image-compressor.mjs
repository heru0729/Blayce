export default {
  slug: "image-compressor",
  section: "tools",
  title: { en: "Image Compressor — BLAYCE Tools", ja: "画像圧縮 — BLAYCE ツール集" },
  desc: {
    en: "Compress JPEG and WebP images right in your browser with a quality slider and max width. See before/after sizes and download. Nothing is uploaded.",
    ja: "ブラウザ内でJPEG・WebP画像を圧縮できます。画質スライダーと最大幅を指定し、圧縮前後のサイズを比べてダウンロード。画像はアップロードされません。"
  },
  card: {
    en: "Shrink JPEG/WebP in your browser. No upload, ever.",
    ja: "JPEG・WebPをブラウザ内で圧縮。アップロードなし。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.ic-wrap{max-width:860px;margin:0 auto;color:#1f2937}
.ic-back{color:#0284c7;text-decoration:none;font-size:14px}
.ic-drop{border:2px dashed #93c5fd;border-radius:14px;background:#eff6ff;padding:36px 18px;text-align:center;color:#374151;cursor:pointer;margin:18px 0}
.ic-drop.over{border-color:#2563eb;background:#dbeafe}
.ic-drop b{display:block;font-size:17px;color:#1f2937;margin-bottom:6px}
.ic-panel{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:18px;margin:14px 0}
.ic-row{display:flex;gap:12px;flex-wrap:wrap;align-items:center;margin:10px 0}
.ic-row label{color:#6b7280;font-size:14px;min-width:130px}
.ic-range{flex:1;min-width:160px;height:44px;accent-color:#2563eb}
.ic-val{font-variant-numeric:tabular-nums;color:#6b7280;font-size:14px;min-width:56px;text-align:right}
.ic-num{width:130px;box-sizing:border-box;min-height:44px;padding:8px 10px;border-radius:8px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px}
.ic-select{min-height:44px;padding:8px 12px;border-radius:8px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px}
.ic-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:12px;margin:14px 0}
.ic-stat{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:14px}
.ic-stat b{display:block;font-size:22px;color:#0284c7;font-variant-numeric:tabular-nums;word-break:break-all}
.ic-stat span{color:#6b7280;font-size:13px}
.ic-preview{max-width:100%;border:1px solid #e5e7eb;border-radius:12px;margin:10px 0;display:none}
.ic-btn{display:inline-block;min-height:44px;line-height:44px;padding:0 22px;border-radius:10px;border:1px solid #2563eb;background:#2563eb;color:#ffffff;font-size:15px;text-decoration:none;cursor:pointer}
.ic-btn:hover{background:#1d4ed8}
.ic-btn.disabled{background:#e5e7eb;border-color:#e5e7eb;color:#6b7280;pointer-events:none}
.ic-note{color:#6b7280;font-size:14px;line-height:1.8}
.ic-how{margin-top:36px;line-height:1.9;color:#374151}
.ic-how h2{color:#1f2937}
</style>
<div class="ic-wrap">
<a class="ic-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "画像圧縮" : "Image Compressor"}</h1>
<p class="lead">${ja ? "画像をドラッグ＆ドロップするだけで、画質と最大幅を指定して圧縮できます。処理はすべてブラウザ内で完結し、画像がサーバーに送信されることはありません。" : "Drop an image to compress it with your chosen quality and max width. Everything runs locally in your browser — nothing is uploaded."}</p>
<div class="ic-drop" id="ic-drop" role="button" tabindex="0">
<b>${ja ? "画像をここにドロップ" : "Drop an image here"}</b>
<span>${ja ? "またはクリックしてファイルを選択（JPEG / PNG / WebP）" : "or click to choose a file (JPEG / PNG / WebP)"}</span>
</div>
<input type="file" id="ic-file" accept="image/*" hidden>
<div class="ic-panel">
<div class="ic-row">
<label for="ic-quality">${ja ? "画質" : "Quality"}</label>
<input type="range" id="ic-quality" class="ic-range" min="10" max="100" value="80">
<span class="ic-val" id="ic-quality-val">80%</span>
</div>
<div class="ic-row">
<label for="ic-maxw">${ja ? "最大幅（px、0で元のまま）" : "Max width (px, 0 = original)"}</label>
<input type="number" id="ic-maxw" class="ic-num" min="0" max="10000" step="10" value="0">
</div>
<div class="ic-row">
<label for="ic-format">${ja ? "出力形式" : "Output format"}</label>
<select id="ic-format" class="ic-select">
<option value="image/jpeg">JPEG</option>
<option value="image/webp">WebP</option>
</select>
</div>
</div>
<div class="ic-grid">
<div class="ic-stat"><b id="ic-before">—</b><span>${ja ? "圧縮前" : "Before"}</span></div>
<div class="ic-stat"><b id="ic-after">—</b><span>${ja ? "圧縮後" : "After"}</span></div>
<div class="ic-stat"><b id="ic-saved">—</b><span>${ja ? "削減率" : "Saved"}</span></div>
<div class="ic-stat"><b id="ic-size">—</b><span>${ja ? "出力サイズ（px）" : "Output size (px)"}</span></div>
</div>
<img class="ic-preview" id="ic-preview" alt="${ja ? "圧縮後のプレビュー" : "Compressed preview"}">
<div class="ic-row">
<a class="ic-btn disabled" id="ic-download" href="./" download>${ja ? "圧縮画像をダウンロード" : "Download compressed image"}</a>
</div>
<p class="ic-note" id="ic-note">${ja ? "PNGは透過が失われるため、透過が必要な画像には向いていません。写真はJPEG、Webサイト用ならWebPがおすすめです。" : "PNG transparency is lost in JPEG/WebP output. Use JPEG for photos, WebP for websites."}</p>
<div class="ic-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "画像を選ぶと自動で圧縮され、圧縮前後のファイルサイズと削減率が表示されます。画質スライダーを下げるとファイルは小さくなりますが、ブロックノイズが出やすくなります。写真なら70〜85%が目安です。最大幅を指定すると、大きい画像をその幅まで縮小してから圧縮します（縦横比は維持）。" : "Choose an image and it is compressed automatically, showing before/after sizes and the saving. Lower quality means smaller files but more artifacts; 70-85% suits most photos. Set a max width to downscale large images first (aspect ratio is kept)."}</p>
<p>${ja ? "設定を変えるたびに再圧縮されるので、プレビューとサイズを見ながらちょうどいいバランスを探せます。" : "Changing any setting re-compresses instantly, so you can balance preview quality against file size."}</p>
</div>
</div>
<script>
(function(){
var ja = ${ja ? "true" : "false"};
var drop = document.getElementById("ic-drop");
var fileEl = document.getElementById("ic-file");
var qualityEl = document.getElementById("ic-quality");
var qualityVal = document.getElementById("ic-quality-val");
var maxwEl = document.getElementById("ic-maxw");
var formatEl = document.getElementById("ic-format");
var beforeEl = document.getElementById("ic-before");
var afterEl = document.getElementById("ic-after");
var savedEl = document.getElementById("ic-saved");
var sizeEl = document.getElementById("ic-size");
var preview = document.getElementById("ic-preview");
var download = document.getElementById("ic-download");
var note = document.getElementById("ic-note");
var currentFile = null;
var currentImg = null;
var outUrl = null;
function fmtBytes(n){
  if (n < 1024) return n + " B";
  if (n < 1024 * 1024) return (n / 1024).toFixed(1) + " KB";
  return (n / 1024 / 1024).toFixed(2) + " MB";
}
function compress(){
  if (!currentImg || !currentFile) return;
  var maxw = Number(maxwEl.value) || 0;
  var scale = 1;
  if (maxw > 0 && currentImg.naturalWidth > maxw) scale = maxw / currentImg.naturalWidth;
  var w = Math.max(1, Math.round(currentImg.naturalWidth * scale));
  var h = Math.max(1, Math.round(currentImg.naturalHeight * scale));
  var canvas = document.createElement("canvas");
  canvas.width = w; canvas.height = h;
  var ctx = canvas.getContext("2d");
  if (formatEl.value === "image/jpeg") {
    ctx.fillStyle = "#ffffff";
    ctx.fillRect(0, 0, w, h);
  }
  ctx.drawImage(currentImg, 0, 0, w, h);
  var quality = Number(qualityEl.value) / 100;
  canvas.toBlob(function(blob){
    if (!blob) {
      note.textContent = ja ? "この形式への変換に失敗しました。JPEGをお試しください。" : "Conversion failed. Please try JPEG.";
      return;
    }
    if (outUrl) URL.revokeObjectURL(outUrl);
    outUrl = URL.createObjectURL(blob);
    preview.src = outUrl;
    preview.style.display = "block";
    beforeEl.textContent = fmtBytes(currentFile.size);
    afterEl.textContent = fmtBytes(blob.size);
    var saved = currentFile.size > 0 ? (1 - blob.size / currentFile.size) * 100 : 0;
    savedEl.textContent = saved.toFixed(1) + "%";
    sizeEl.textContent = w + " × " + h;
    var ext = formatEl.value === "image/webp" ? ".webp" : ".jpg";
    var base = currentFile.name.replace(/\\.[^.]+$/, "");
    download.href = outUrl;
    download.download = base + "-compressed" + ext;
    download.classList.remove("disabled");
  }, formatEl.value, quality);
}
function loadFile(file){
  if (!file) return;
  if (file.type.indexOf("image/") !== 0) {
    note.textContent = ja ? "画像ファイルを選択してください。" : "Please choose an image file.";
    return;
  }
  currentFile = file;
  var url = URL.createObjectURL(file);
  var img = new Image();
  img.onload = function(){
    currentImg = img;
    compress();
  };
  img.onerror = function(){
    note.textContent = ja ? "画像を読み込めませんでした。" : "Could not load that image.";
  };
  img.src = url;
}
drop.addEventListener("click", function(){ fileEl.click(); });
drop.addEventListener("keydown", function(e){
  if (e.key === "Enter" || e.key === " ") { e.preventDefault(); fileEl.click(); }
});
fileEl.addEventListener("change", function(){ loadFile(fileEl.files[0]); });
["dragenter", "dragover"].forEach(function(ev){
  drop.addEventListener(ev, function(e){ e.preventDefault(); drop.classList.add("over"); });
});
["dragleave", "drop"].forEach(function(ev){
  drop.addEventListener(ev, function(e){ e.preventDefault(); drop.classList.remove("over"); });
});
drop.addEventListener("drop", function(e){
  var files = e.dataTransfer && e.dataTransfer.files;
  if (files && files.length) loadFile(files[0]);
});
qualityEl.addEventListener("input", function(){
  qualityVal.textContent = qualityEl.value + "%";
  compress();
});
maxwEl.addEventListener("input", compress);
formatEl.addEventListener("change", compress);
})();
</script>
</div></section>`;
  }
};
