export default {
  slug: "qr-reader",
  section: "tools",
  title: { en: "QR Code Reader — BLAYCE Tools", ja: "QRコード読み取り — BLAYCE ツール集" },
  desc: {
    en: "Read a QR code from an image file or your camera, right in the browser. The image is never uploaded. Uses the BarcodeDetector API, so a supported browser (such as Chrome) is required.",
    ja: "画像ファイルやカメラからQRコードをブラウザ内で読み取ります。画像がアップロードされることはありません。BarcodeDetector APIを使うため、Chromeなど対応ブラウザが必要です。"
  },
  card: { en: "Read QR codes from an image or camera, without uploading.", ja: "画像・カメラからQRコードを読み取り。アップロードなし。" },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.qr-wrap{max-width:720px;margin:0 auto}.qr-back{color:#0284c7;text-decoration:none;font-size:14px}
.qr-panel{background:#fff;border:1px solid #e5e7eb;border-radius:16px;padding:24px 20px;margin:18px 0}
.qr-btn{min-height:48px;padding:12px 24px;border-radius:10px;border:1px solid #7dd3fc;background:#e0f2fe;color:#1f2937;font-size:16px;cursor:pointer;margin:0 8px 10px 0}
.qr-btn:hover{background:#bae6fd}.qr-btn:disabled{opacity:.4;cursor:default}
.qr-file{font-size:16px;margin:6px 0 14px;display:block}
.qr-video{width:100%;max-width:480px;border-radius:12px;border:1px solid #e5e7eb;display:none;margin:10px 0}
.qr-result{margin-top:16px;padding:16px;border:1px solid #bbf7d0;background:#f0fdf4;border-radius:12px;display:none;word-break:break-all}
.qr-result b{color:#166534}.qr-result a{color:#2563eb}
.qr-msg{color:#6b7280;font-size:14px;line-height:1.8}
.qr-warn{color:#92400e;background:#fffbeb;border:1px solid #fde68a;border-radius:12px;padding:14px 16px;line-height:1.8;display:none}
.qr-how{margin-top:36px;line-height:1.9;color:#374151}.qr-how h2{color:#1f2937}
</style>
<div class="qr-wrap">
<a class="qr-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "QRコード読み取り" : "QR Code Reader"}</h1>
<p class="lead">${ja ? "画像を選ぶかカメラを起動すると、QRコードの内容をその場で表示します。画像は端末の外に出ません。" : "Pick an image or start the camera and the QR code contents appear instantly. Images never leave your device."}</p>
<div class="qr-panel">
<p class="qr-warn" id="qr-unsupported">${ja ? "このブラウザはBarcodeDetector APIに対応していないため、読み取りができません。ChromeやEdgeなど対応ブラウザでお試しください。" : "This browser does not support the BarcodeDetector API, so reading is unavailable. Please try a supported browser such as Chrome or Edge."}</p>
<label for="qr-file">${ja ? "QRコードの画像ファイル" : "QR code image file"}</label>
<input class="qr-file" type="file" id="qr-file" accept="image/*">
<button type="button" class="qr-btn" id="qr-camera">${ja ? "カメラで読み取る" : "Read with camera"}</button>
<button type="button" class="qr-btn" id="qr-stop" disabled>${ja ? "カメラ停止" : "Stop camera"}</button>
<video class="qr-video" id="qr-video" playsinline muted></video>
<p class="qr-msg" id="qr-msg"></p>
<div class="qr-result" id="qr-result"></div>
</div>
<div class="qr-how"><h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `<p>QRコードが写った画像ファイル（スクリーンショットや写真）を選ぶと、内容を読み取って表示します。URLの場合はリンクとして開けます。「カメラで読み取る」を押すとカメラ映像からリアルタイムに読み取ります。</p>
<ul><li>読み取りはブラウザ標準のBarcodeDetector APIで行われ、画像や映像がサーバーへ送信されることはありません。</li>
<li>対応ブラウザは主にChrome・Edgeなどです。SafariやFirefoxでは使えない場合があります。</li>
<li>読み取ったURLを開く前に、リンク先が正しいものか確認してください。</li></ul>`
: `<p>Choose an image file containing a QR code (a screenshot or photo) and its contents are shown. URLs become clickable links. "Read with camera" scans from your camera in real time.</p>
<ul><li>Reading uses the browser's built-in BarcodeDetector API; images and video are never sent to a server.</li>
<li>Supported browsers are mainly Chrome and Edge. Safari and Firefox may not work.</li>
<li>Check that a decoded URL really points where you expect before opening it.</li></ul>`}
</div></div>
<script>
(function () {
  var JA = ${ja};
  var fileInput = document.getElementById("qr-file");
  var camBtn = document.getElementById("qr-camera");
  var stopBtn = document.getElementById("qr-stop");
  var video = document.getElementById("qr-video");
  var msg = document.getElementById("qr-msg");
  var result = document.getElementById("qr-result");
  var unsupported = document.getElementById("qr-unsupported");
  var stream = null, scanning = false;
  if (!("BarcodeDetector" in window)) {
    unsupported.style.display = "block";
    fileInput.disabled = true; camBtn.disabled = true;
    return;
  }
  var detector = new BarcodeDetector({ formats: ["qr_code"] });
  function showResult(text) {
    result.style.display = "block"; result.innerHTML = "";
    var label = document.createElement("b");
    label.textContent = JA ? "読み取り結果: " : "Result: ";
    result.appendChild(label);
    if (/^https?:\\/\\//i.test(text)) {
      var a = document.createElement("a");
      a.href = text; a.target = "_blank"; a.rel = "noopener noreferrer"; a.textContent = text;
      result.appendChild(a);
    } else result.appendChild(document.createTextNode(text));
    var copyBtn = document.createElement("button");
    copyBtn.type = "button"; copyBtn.className = "qr-btn"; copyBtn.style.marginTop = "10px";
    copyBtn.textContent = JA ? "コピー" : "Copy";
    copyBtn.addEventListener("click", function () {
      if (navigator.clipboard) navigator.clipboard.writeText(text);
      copyBtn.textContent = JA ? "コピーしました" : "Copied";
    });
    result.appendChild(document.createElement("br")); result.appendChild(copyBtn);
  }
  fileInput.addEventListener("change", function () {
    var file = fileInput.files && fileInput.files[0];
    if (!file) return;
    msg.textContent = JA ? "読み取り中…" : "Reading…";
    createImageBitmap(file).then(function (bitmap) { return detector.detect(bitmap); })
    .then(function (codes) {
      if (codes.length > 0) { msg.textContent = ""; showResult(codes[0].rawValue); }
      else msg.textContent = JA ? "QRコードが見つかりませんでした。別の画像でお試しください。" : "No QR code found. Please try another image.";
    }).catch(function () { msg.textContent = JA ? "画像を読み込めませんでした。" : "Could not load the image."; });
  });
  function stopCamera() {
    scanning = false;
    if (stream) { stream.getTracks().forEach(function (t) { t.stop(); }); stream = null; }
    video.style.display = "none"; camBtn.disabled = false; stopBtn.disabled = true;
  }
  function scanLoop() {
    if (!scanning) return;
    detector.detect(video).then(function (codes) {
      if (codes.length > 0) { showResult(codes[0].rawValue); msg.textContent = JA ? "読み取りました。" : "Code read."; stopCamera(); return; }
      requestAnimationFrame(scanLoop);
    }).catch(function () { if (scanning) requestAnimationFrame(scanLoop); });
  }
  camBtn.addEventListener("click", function () {
    if (!navigator.mediaDevices || !navigator.mediaDevices.getUserMedia) {
      msg.textContent = JA ? "このブラウザではカメラを使えません。" : "Camera is unavailable in this browser."; return;
    }
    navigator.mediaDevices.getUserMedia({ video: { facingMode: "environment" } }).then(function (s) {
      stream = s; video.srcObject = s; video.style.display = "block";
      camBtn.disabled = true; stopBtn.disabled = false;
      msg.textContent = JA ? "QRコードをカメラに向けてください。" : "Point the camera at a QR code.";
      return video.play();
    }).then(function () { scanning = true; scanLoop(); })
    .catch(function () { msg.textContent = JA ? "カメラを起動できませんでした。権限を確認してください。" : "Could not start the camera. Please check permissions."; stopCamera(); });
  });
  stopBtn.addEventListener("click", stopCamera);
})();
</script>
</div></section>`;
  }
};
