export default {
  slug: "exif-viewer",
  section: "tools",
  title: { en: "EXIF Viewer — BLAYCE Tools", ja: "EXIF表示 — BLAYCE ツール集" },
  desc: {
    en: "Free EXIF viewer for JPEG photos. See camera model, exposure, ISO, GPS and more. Parsed locally in your browser — no upload.",
    ja: "無料のEXIF表示ツール。JPEG写真のカメラ機種・露出・ISO・GPS情報などを表示。ブラウザ内解析のみでアップロードはありません。"
  },
  card: {
    en: "View JPEG EXIF data locally, with no upload.",
    ja: "JPEGのEXIFをアップロードなしで表示。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "EXIF表示" : "EXIF Viewer"}</h1>
<p class="lead">${ja ? "JPEG写真の撮影情報を表示します。解析はブラウザ内のみで、ファイルが送信されることはありません。" : "See the shooting data inside a JPEG photo. Parsing happens only in your browser; the file is never sent anywhere."}</p>
<style>
.ex-drop{margin-top:24px;padding:36px 20px;text-align:center;border:2px dashed #93c5fd;border-radius:16px;background:#ffffff;color:#6b7280;cursor:pointer;font-size:16px;line-height:1.8}
.ex-drop.ex-over{border-color:#0284c7;background:#e0f2fe;color:#1f2937}
.ex-drop b{color:#1f2937}
.ex-error{display:none;margin-top:14px;padding:12px 16px;border-radius:12px;background:rgba(225,29,72,.12);border:1px solid rgba(225,29,72,.5);color:#be123c;font-size:15px}
.ex-file{margin-top:16px;font-size:14px;color:#6b7280}
.ex-table{width:100%;border-collapse:collapse;margin-top:16px;font-size:16px}
.ex-table th,.ex-table td{padding:10px 12px;border-bottom:1px solid #e5e7eb;text-align:left;vertical-align:top}
.ex-table th{width:38%;color:#6b7280;font-weight:600;background:#f8fafc}
.ex-table td{color:#1f2937;word-break:break-all}
.ex-how{margin-top:40px;color:#4b5563;line-height:1.9}
.ex-how h2{color:#1f2937}
</style>
<div id="ex-drop" class="ex-drop" role="button" tabindex="0">
  <b>${ja ? "JPEG写真をここにドラッグ＆ドロップ" : "Drag and drop a JPEG photo here"}</b><br>
  ${ja ? "またはクリックしてファイルを選択（アップロードはされません）" : "or click to choose a file (nothing is uploaded)"}
</div>
<input id="ex-file" type="file" accept="image/jpeg,.jpg,.jpeg" hidden>
<div id="ex-error" class="ex-error"></div>
<div id="ex-fileinfo" class="ex-file"></div>
<div id="ex-result"></div>
<div class="ex-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>JPEGファイルを読み込むと、カメラメーカー・機種、撮影日時、絞り・シャッタースピード・ISO・焦点距離、GPS位置情報などが表で表示されます。</p>
<ul>
<li>解析はすべてブラウザ内で行われ、写真がサーバーに送信されることはありません。位置情報を含む写真でも安心して確認できます。</li>
<li>SNSやメッセージアプリを経由した写真は、EXIFが削除されていることが多く、その場合は「EXIFがありません」と表示されます。</li>
<li>対応形式はJPEGのみです。PNGやWebPには通常EXIFが含まれません。</li>
</ul>` : `
<p>Load a JPEG file to see the camera make and model, date taken, aperture, shutter speed, ISO, focal length, GPS coordinates, and more in a table.</p>
<ul>
<li>Parsing happens entirely in your browser; the photo is never sent to a server, so it is safe to check photos that contain location data.</li>
<li>Photos passed through social media or messaging apps usually have EXIF stripped, in which case you will see a "no EXIF" message.</li>
<li>JPEG only. PNG and WebP files normally do not carry EXIF data.</li>
</ul>`}
</div>
<script>
(function(){
var JA = ${ja};
var drop = document.getElementById("ex-drop");
var fileEl = document.getElementById("ex-file");
var errorEl = document.getElementById("ex-error");
var infoEl = document.getElementById("ex-fileinfo");
var resultEl = document.getElementById("ex-result");

var TAG_NAMES = {
  0x010F: ["Make", "メーカー"], 0x0110: ["Model", "機種"],
  0x0112: ["Orientation", "向き"], 0x011A: ["X Resolution", "X解像度"],
  0x011B: ["Y Resolution", "Y解像度"], 0x0128: ["Resolution Unit", "解像度単位"],
  0x0131: ["Software", "ソフトウェア"], 0x0132: ["Date/Time", "更新日時"],
  0x013B: ["Artist", "撮影者"], 0x829A: ["Exposure Time", "シャッタースピード"],
  0x829D: ["F-Number", "絞り値"], 0x8822: ["Exposure Program", "露出プログラム"],
  0x8827: ["ISO", "ISO感度"], 0x9000: ["EXIF Version", "EXIFバージョン"],
  0x9003: ["Date/Time Original", "撮影日時"], 0x9004: ["Date/Time Digitized", "デジタル化日時"],
  0x9201: ["Shutter Speed Value", "シャッタースピード値"],
  0x9202: ["Aperture Value", "絞り値（APEX）"],
  0x9204: ["Exposure Bias", "露出補正"], 0x9209: ["Flash", "フラッシュ"],
  0x920A: ["Focal Length", "焦点距離"], 0xA002: ["Pixel X Dimension", "画像幅"],
  0xA003: ["Pixel Y Dimension", "画像高さ"], 0xA217: ["Sensing Method", "撮像方式"],
  0xA405: ["Focal Length (35mm)", "焦点距離（35mm換算）"],
  0xA433: ["Lens Make", "レンズメーカー"], 0xA434: ["Lens Model", "レンズ機種"]
};
var TYPE_SIZES = { 1: 1, 2: 1, 3: 2, 4: 4, 5: 8, 7: 1, 9: 4, 10: 8 };

function esc(s){
  return String(s).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;");
}
function parseExif(buffer){
  var view = new DataView(buffer);
  if (view.byteLength < 4 || view.getUint16(0) !== 0xFFD8) return null;
  var offset = 2;
  while (offset + 4 <= view.byteLength){
    var marker = view.getUint16(offset);
    if ((marker & 0xFF00) !== 0xFF00) break;
    var size = view.getUint16(offset + 2);
    if (marker === 0xFFE1 && offset + 10 <= view.byteLength &&
        view.getUint32(offset + 4) === 0x45786966 && view.getUint16(offset + 8) === 0){
      return parseTiff(view, offset + 10);
    }
    if (marker === 0xFFDA) break;
    offset += 2 + size;
  }
  return {};
}
function parseTiff(view, base){
  var little = view.getUint16(base) === 0x4949;
  function u16(o){ return view.getUint16(base + o, little); }
  function u32(o){ return view.getUint32(base + o, little); }
  function i32(o){ return view.getInt32(base + o, little); }
  if (u16(2) !== 42) return {};
  var entries = [];
  var gps = {};
  function readValue(type, count, valueOffset){
    var total = (TYPE_SIZES[type] || 1) * count;
    var pos = total <= 4 ? valueOffset : u32(valueOffset);
    var abs = base + pos;
    var i, parts = [];
    if (type === 2){
      var s = "";
      for (i = 0; i < count - 1; i++){
        var ch = view.getUint8(abs + i);
        if (ch === 0) break;
        s += String.fromCharCode(ch);
      }
      return s.trim();
    }
    if (type === 7){
      for (i = 0; i < Math.min(count, 8); i++) parts.push(view.getUint8(abs + i));
      return parts.join(", ") + (count > 8 ? ", ..." : "");
    }
    for (i = 0; i < count; i++){
      if (type === 1) parts.push(view.getUint8(abs + i));
      else if (type === 3) parts.push(view.getUint16(abs + i * 2, little));
      else if (type === 4) parts.push(view.getUint32(abs + i * 4, little));
      else if (type === 9) parts.push(view.getInt32(abs + i * 4, little));
      else if (type === 5 || type === 10){
        var num = type === 5 ? view.getUint32(abs + i * 8, little) : view.getInt32(abs + i * 8, little);
        var den = type === 5 ? view.getUint32(abs + i * 8 + 4, little) : view.getInt32(abs + i * 8 + 4, little);
        parts.push(den === 0 ? 0 : num / den);
      }
    }
    return parts;
  }
  function formatValue(tag, value){
    if (typeof value === "string") return value;
    if (!Array.isArray(value)) return String(value);
    if (tag === 0x829A && value.length === 1){
      var v = value[0];
      return v >= 1 ? v.toFixed(1) + "s" : "1/" + Math.round(1 / v) + "s";
    }
    if (tag === 0x829D && value.length === 1) return "f/" + value[0].toFixed(1);
    if (tag === 0x920A && value.length === 1) return value[0].toFixed(1) + "mm";
    if (tag === 0xA405 && value.length === 1) return value[0] + "mm";
    return value.map(function(v){
      return typeof v === "number" && v % 1 !== 0 ? v.toFixed(4).replace(/0+$/, "").replace(/\\.$/, "") : String(v);
    }).join(", ");
  }
  function readIfd(ifdOffset, isGps){
    if (!ifdOffset || base + ifdOffset + 2 > view.byteLength) return;
    var count = u16(ifdOffset);
    for (var i = 0; i < count; i++){
      var entry = ifdOffset + 2 + i * 12;
      if (base + entry + 12 > view.byteLength) break;
      var tag = u16(entry);
      var type = u16(entry + 2);
      var num = u32(entry + 4);
      var value;
      try { value = readValue(type, num, entry + 8); } catch (e) { continue; }
      if (isGps){
        gps[tag] = value;
        continue;
      }
      if (tag === 0x8769){ readIfd(Array.isArray(value) ? value[0] : value, false); continue; }
      if (tag === 0x8825){ readIfd(Array.isArray(value) ? value[0] : value, true); continue; }
      if (tag === 0x927C || tag === 0x9286) continue;
      var names = TAG_NAMES[tag];
      var label = names ? (JA ? names[1] : names[0]) : ("Tag 0x" + tag.toString(16).toUpperCase());
      entries.push([label, formatValue(tag, value)]);
    }
  }
  readIfd(u32(4), false);
  if (gps[2] && gps[4]){
    function dms(arr, ref){
      var deg = arr[0] + arr[1] / 60 + arr[2] / 3600;
      if (ref === "S" || ref === "W") deg = -deg;
      return deg.toFixed(6);
    }
    var lat = dms(gps[2], gps[1]);
    var lng = dms(gps[4], gps[3]);
    entries.push([JA ? "GPS位置" : "GPS Position", lat + ", " + lng]);
    if (gps[6]) entries.push([JA ? "GPS高度" : "GPS Altitude", (Array.isArray(gps[6]) ? gps[6][0] : gps[6]) + "m"]);
  }
  return entries;
}
function showError(msg){
  errorEl.textContent = msg;
  errorEl.style.display = "block";
}
function loadFile(file){
  if (!file) return;
  errorEl.style.display = "none";
  resultEl.innerHTML = "";
  infoEl.textContent = file.name + " / " + Math.round(file.size / 1024) + " KB";
  file.arrayBuffer().then(function(buffer){
    var entries = null;
    try { entries = parseExif(buffer); } catch (e) { entries = null; }
    if (entries === null){
      showError(JA ? "JPEGファイルではありません。JPEG写真を選択してください。" : "That is not a JPEG file. Please choose a JPEG photo.");
      return;
    }
    if (!entries.length){
      showError(JA ? "この写真にはEXIF情報がありません（削除されている可能性があります）。" : "This photo has no EXIF data (it may have been stripped).");
      return;
    }
    var html = "<table class=\\"ex-table\\">";
    entries.forEach(function(pair){
      html += "<tr><th>" + esc(pair[0]) + "</th><td>" + esc(pair[1]) + "</td></tr>";
    });
    html += "</table>";
    resultEl.innerHTML = html;
  }, function(){
    showError(JA ? "ファイルを読み込めませんでした。" : "Could not read that file.");
  });
}
drop.addEventListener("click", function(){ fileEl.click(); });
drop.addEventListener("keydown", function(e){ if (e.key === "Enter" || e.key === " ") fileEl.click(); });
fileEl.addEventListener("change", function(){ loadFile(fileEl.files[0]); });
["dragenter", "dragover"].forEach(function(ev){
  drop.addEventListener(ev, function(e){ e.preventDefault(); drop.classList.add("ex-over"); });
});
["dragleave", "drop"].forEach(function(ev){
  drop.addEventListener(ev, function(e){ e.preventDefault(); drop.classList.remove("ex-over"); });
});
drop.addEventListener("drop", function(e){
  if (e.dataTransfer && e.dataTransfer.files.length) loadFile(e.dataTransfer.files[0]);
});
})();
</script>
</div></section>`;
  }
};
