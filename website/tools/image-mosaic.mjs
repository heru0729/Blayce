export default {
  slug: "image-mosaic",
  section: "tools",
  title: { en: "Image Mosaic & Blur — BLAYCE Tools", ja: "画像モザイク・ぼかし — BLAYCE ツール集" },
  desc: {
    en: "Free online mosaic and blur tool. Select an area of your image, apply pixelation or blur, and save as PNG. No upload — everything stays in your browser.",
    ja: "無料の画像モザイク・ぼかしツール。範囲を選んでモザイクやぼかしをかけ、PNGで保存。アップロードなしでブラウザ内だけで処理します。"
  },
  card: {
    en: "Pixelate or blur part of an image, with no upload.",
    ja: "画像の一部にモザイク・ぼかし。アップロードなし。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "画像モザイク・ぼかし" : "Image Mosaic & Blur"}</h1>
<p class="lead">${ja ? "画像の範囲を選んでモザイクやぼかしを適用。サーバーへの送信は一切ありません。" : "Select an area of your image and apply mosaic or blur. Nothing is uploaded to a server."}</p>
<style>
.im-drop{margin-top:24px;padding:36px 20px;text-align:center;border:2px dashed #93c5fd;border-radius:16px;background:#ffffff;color:#6b7280;cursor:pointer;font-size:16px;line-height:1.8}
.im-drop.im-over{border-color:#0284c7;background:#e0f2fe;color:#1f2937}
.im-drop b{color:#1f2937}
.im-work{display:none;margin-top:24px}
.im-board{border:1px solid #bfdbfe;border-radius:16px;background:#ffffff;padding:12px;text-align:center}
.im-board canvas{max-width:100%;height:auto;cursor:crosshair;touch-action:none}
.im-info{margin-top:10px;font-size:14px;color:#6b7280}
.im-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:16px;margin-top:20px}
.im-field label{display:block;margin:0 0 8px;font-size:14px;color:#6b7280}
.im-select{width:100%;box-sizing:border-box;min-height:44px;padding:10px 12px;font-size:16px;color:#1f2937;background:#ffffff;border:1px solid #bfdbfe;border-radius:12px}
.im-range{width:100%;height:32px;accent-color:#2563eb}
.im-row{display:flex;flex-wrap:wrap;gap:10px;margin-top:16px}
.im-btn{min-height:44px;padding:10px 20px;font-size:16px;border-radius:999px;border:1px solid #93c5fd;background:#dbeafe;color:#1f2937;cursor:pointer}
.im-btn:hover{background:#bfdbfe}
.im-btn-main{background:#2563eb;color:#f3f4f6;font-weight:700;border-color:#2563eb}
.im-btn-main:hover{background:#2563eb}
.im-error{display:none;margin-top:14px;padding:12px 16px;border-radius:12px;background:rgba(225,29,72,.12);border:1px solid rgba(225,29,72,.5);color:#be123c;font-size:15px}
.im-status{margin-top:12px;font-size:14px;color:#6b7280;min-height:20px}
.im-how{margin-top:40px;color:#4b5563;line-height:1.9}
.im-how h2{color:#1f2937}
</style>
<div id="im-drop" class="im-drop" role="button" tabindex="0">
  <b>${ja ? "画像をここにドラッグ＆ドロップ" : "Drag and drop an image here"}</b><br>
  ${ja ? "またはクリックしてファイルを選択（PNG / JPEG / WebP など）" : "or click to choose a file (PNG, JPEG, WebP, and more)"}
</div>
<input id="im-file" type="file" accept="image/*" hidden>
<div id="im-error" class="im-error"></div>
<div id="im-work" class="im-work">
  <div class="im-board"><canvas id="im-canvas"></canvas></div>
  <div id="im-info" class="im-info"></div>
  <div class="im-grid">
    <div class="im-field">
      <label for="im-mode">${ja ? "加工方法" : "Effect"}</label>
      <select id="im-mode" class="im-select">
        <option value="mosaic">${ja ? "モザイク" : "Mosaic (pixelate)"}</option>
        <option value="blur">${ja ? "ぼかし" : "Blur"}</option>
      </select>
    </div>
    <div class="im-field">
      <label for="im-size">${ja ? "粗さ・強さ" : "Strength"}: <span id="im-size-val">16</span>px</label>
      <input id="im-size" class="im-range" type="range" min="4" max="64" step="2" value="16">
    </div>
  </div>
  <div class="im-row">
    <button id="im-apply" class="im-btn im-btn-main" type="button">${ja ? "選択範囲に適用" : "Apply to selection"}</button>
    <button id="im-apply-all" class="im-btn" type="button">${ja ? "全体に適用" : "Apply to whole image"}</button>
    <button id="im-undo" class="im-btn" type="button">${ja ? "元に戻す" : "Reset image"}</button>
    <button id="im-download" class="im-btn" type="button">${ja ? "PNGで保存" : "Save as PNG"}</button>
  </div>
  <div id="im-status" class="im-status"></div>
</div>
<div class="im-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>画像を読み込んだら、隠したい部分をドラッグして範囲選択し、加工方法と粗さを選んで「選択範囲に適用」を押してください。顔やナンバープレート、個人情報の隠蔽に使えます。</p>
<ul>
<li>範囲選択せずに「全体に適用」すると画像全体が加工されます。</li>
<li>適用は何度でも重ねられます。「元に戻す」で読み込み直後の状態に戻ります。</li>
<li>処理はすべてブラウザ内で行われ、画像がサーバーに送信されることはありません。</li>
</ul>` : `
<p>Load an image, drag over the area you want to hide, choose the effect and strength, and press "Apply to selection". Handy for faces, license plates, and personal details.</p>
<ul>
<li>"Apply to whole image" processes the entire picture without a selection.</li>
<li>You can apply the effect repeatedly. "Reset image" restores the original.</li>
<li>All processing happens in your browser; the image is never sent to a server.</li>
</ul>`}
</div>
<script>
(function(){
var JA = ${ja};
var drop = document.getElementById("im-drop");
var fileEl = document.getElementById("im-file");
var work = document.getElementById("im-work");
var canvas = document.getElementById("im-canvas");
var ctx = canvas.getContext("2d");
var infoEl = document.getElementById("im-info");
var errorEl = document.getElementById("im-error");
var statusEl = document.getElementById("im-status");
var modeEl = document.getElementById("im-mode");
var sizeEl = document.getElementById("im-size");
var original = null;
var workCanvas = document.createElement("canvas");
var sel = null;
var dragStart = null;
var origName = "image";

function showError(msg){
  errorEl.textContent = msg;
  errorEl.style.display = "block";
}
function hideError(){ errorEl.style.display = "none"; }
function render(){
  if (!original) return;
  canvas.width = workCanvas.width;
  canvas.height = workCanvas.height;
  ctx.drawImage(workCanvas, 0, 0);
  if (sel && sel.w > 2 && sel.h > 2){
    ctx.strokeStyle = "#e11d48";
    ctx.lineWidth = Math.max(2, canvas.width / 400);
    ctx.setLineDash([8, 6]);
    ctx.strokeRect(sel.x, sel.y, sel.w, sel.h);
    ctx.setLineDash([]);
  }
}
function loadFile(file){
  if (!file) return;
  hideError();
  if (file.type && file.type.indexOf("image/") !== 0){
    showError(JA ? "画像ファイルを選択してください。" : "Please choose an image file.");
    return;
  }
  origName = file.name.replace(/\\.[^.]+$/, "") || "image";
  var url = URL.createObjectURL(file);
  var img = new Image();
  img.onload = function(){
    original = img;
    workCanvas.width = img.naturalWidth;
    workCanvas.height = img.naturalHeight;
    workCanvas.getContext("2d").drawImage(img, 0, 0);
    sel = null;
    work.style.display = "block";
    infoEl.textContent = file.name + " / " + img.naturalWidth + " x " + img.naturalHeight + "px";
    statusEl.textContent = JA ? "ドラッグして範囲を選択してください。" : "Drag to select an area.";
    render();
    URL.revokeObjectURL(url);
  };
  img.onerror = function(){
    showError(JA ? "画像を読み込めませんでした。" : "Could not load that image.");
    URL.revokeObjectURL(url);
  };
  img.src = url;
}
drop.addEventListener("click", function(){ fileEl.click(); });
drop.addEventListener("keydown", function(e){ if (e.key === "Enter" || e.key === " ") fileEl.click(); });
fileEl.addEventListener("change", function(){ loadFile(fileEl.files[0]); });
["dragenter", "dragover"].forEach(function(ev){
  drop.addEventListener(ev, function(e){ e.preventDefault(); drop.classList.add("im-over"); });
});
["dragleave", "drop"].forEach(function(ev){
  drop.addEventListener(ev, function(e){ e.preventDefault(); drop.classList.remove("im-over"); });
});
drop.addEventListener("drop", function(e){
  if (e.dataTransfer && e.dataTransfer.files.length) loadFile(e.dataTransfer.files[0]);
});
function canvasPos(e){
  var rect = canvas.getBoundingClientRect();
  var scaleX = canvas.width / rect.width;
  var scaleY = canvas.height / rect.height;
  return {
    x: Math.max(0, Math.min(canvas.width, (e.clientX - rect.left) * scaleX)),
    y: Math.max(0, Math.min(canvas.height, (e.clientY - rect.top) * scaleY))
  };
}
canvas.addEventListener("pointerdown", function(e){
  if (!original) return;
  canvas.setPointerCapture(e.pointerId);
  dragStart = canvasPos(e);
  sel = { x: dragStart.x, y: dragStart.y, w: 0, h: 0 };
});
canvas.addEventListener("pointermove", function(e){
  if (!dragStart) return;
  var pos = canvasPos(e);
  sel = {
    x: Math.min(dragStart.x, pos.x),
    y: Math.min(dragStart.y, pos.y),
    w: Math.abs(pos.x - dragStart.x),
    h: Math.abs(pos.y - dragStart.y)
  };
  render();
});
canvas.addEventListener("pointerup", function(){
  dragStart = null;
  if (sel && (sel.w < 4 || sel.h < 4)) sel = null;
  render();
});
function applyEffect(region){
  if (!original) return;
  var size = parseInt(sizeEl.value, 10);
  var wctx = workCanvas.getContext("2d");
  var x = Math.floor(region.x), y = Math.floor(region.y);
  var w = Math.ceil(region.w), h = Math.ceil(region.h);
  if (w < 1 || h < 1) return;
  var tmp = document.createElement("canvas");
  if (modeEl.value === "mosaic"){
    var sw = Math.max(1, Math.round(w / size));
    var sh = Math.max(1, Math.round(h / size));
    tmp.width = sw; tmp.height = sh;
    var tctx = tmp.getContext("2d");
    tctx.drawImage(workCanvas, x, y, w, h, 0, 0, sw, sh);
    wctx.imageSmoothingEnabled = false;
    wctx.drawImage(tmp, 0, 0, sw, sh, x, y, w, h);
    wctx.imageSmoothingEnabled = true;
  } else {
    tmp.width = w; tmp.height = h;
    var bctx = tmp.getContext("2d");
    bctx.drawImage(workCanvas, x, y, w, h, 0, 0, w, h);
    wctx.save();
    wctx.beginPath();
    wctx.rect(x, y, w, h);
    wctx.clip();
    if (typeof wctx.filter === "string"){
      wctx.filter = "blur(" + Math.max(2, Math.round(size / 2)) + "px)";
      wctx.drawImage(tmp, x, y);
      wctx.filter = "none";
    } else {
      var bw = Math.max(1, Math.round(w / (size / 2)));
      var bh = Math.max(1, Math.round(h / (size / 2)));
      var small = document.createElement("canvas");
      small.width = bw; small.height = bh;
      small.getContext("2d").drawImage(tmp, 0, 0, bw, bh);
      wctx.imageSmoothingEnabled = true;
      wctx.drawImage(small, 0, 0, bw, bh, x, y, w, h);
    }
    wctx.restore();
  }
  sel = null;
  render();
  statusEl.textContent = JA ? "適用しました。" : "Applied.";
}
sizeEl.addEventListener("input", function(){
  document.getElementById("im-size-val").textContent = sizeEl.value;
});
document.getElementById("im-apply").addEventListener("click", function(){
  if (!sel){
    statusEl.textContent = JA ? "先にドラッグして範囲を選択してください。" : "Drag on the image to select an area first.";
    return;
  }
  applyEffect(sel);
});
document.getElementById("im-apply-all").addEventListener("click", function(){
  applyEffect({ x: 0, y: 0, w: workCanvas.width, h: workCanvas.height });
});
document.getElementById("im-undo").addEventListener("click", function(){
  if (!original) return;
  workCanvas.getContext("2d").drawImage(original, 0, 0);
  sel = null;
  render();
  statusEl.textContent = JA ? "元に戻しました。" : "Reset to the original image.";
});
document.getElementById("im-download").addEventListener("click", function(){
  if (!original) return;
  workCanvas.toBlob(function(blob){
    var a = document.createElement("a");
    a.href = URL.createObjectURL(blob);
    a.download = origName + "-mosaic.png";
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(function(){ URL.revokeObjectURL(a.href); }, 4000);
  }, "image/png");
});
})();
</script>
</div></section>`;
  }
};
