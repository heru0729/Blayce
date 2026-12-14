export default {
  slug: "screen-ruler",
  section: "tools",
  title: { en: "Screen Ruler & Protractor — BLAYCE Tools", ja: "画面定規・分度器 — BLAYCE ツール集" },
  desc: {
    en: "Measure lengths and angles right on your screen with a pixel/cm ruler and a protractor. Calibrate with a bank card for better accuracy. Everything runs in your browser.",
    ja: "画面上で長さと角度を測れる定規・分度器です。カードで校正すると精度が上がります。処理はすべてブラウザ内で完結します。"
  },
  card: { en: "Measure lengths and angles on screen, with calibration.", ja: "画面上で長さ・角度を測定。校正機能付き。" },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.sr-wrap{max-width:860px;margin:0 auto}.sr-back{color:#0284c7;text-decoration:none;font-size:14px}
.sr-panel{background:#fff;border:1px solid #e5e7eb;border-radius:16px;padding:24px 20px;margin:18px 0;overflow-x:auto}
.sr-ruler{position:relative;height:84px;border:1px solid #93c5fd;background:#eff6ff;border-radius:8px;min-width:640px}
.sr-tick{position:absolute;bottom:0;width:1px;background:#2563eb}
.sr-tick span{position:absolute;bottom:34px;left:-8px;font-size:11px;color:#1e40af;font-variant-numeric:tabular-nums}
.sr-controls{display:flex;gap:16px;flex-wrap:wrap;align-items:flex-end;margin-top:18px}
.sr-field{display:flex;flex-direction:column;gap:6px}.sr-field label{color:#6b7280;font-size:13px}
.sr-range{min-height:44px;width:260px}
.sr-num{min-height:48px;width:120px;padding:10px 12px;border-radius:10px;border:1px solid #e5e7eb;font-size:16px;color:#1f2937}
.sr-note{color:#6b7280;font-size:14px;line-height:1.8}
.sr-canvas{display:block;margin:8px auto;max-width:100%}
.sr-how{margin-top:36px;line-height:1.9;color:#374151}.sr-how h2{color:#1f2937}
</style>
<div class="sr-wrap">
<a class="sr-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "画面定規・分度器" : "Screen Ruler & Protractor"}</h1>
<p class="lead">${ja ? "画面に物を当てて長さを測ったり、角度を確認したりできます。正確に測りたいときはカードで校正してください。" : "Hold objects against the screen to measure length, or check angles. Calibrate with a card for accuracy."}</p>
<div class="sr-panel">
<div class="sr-ruler" id="sr-ruler"></div>
<div class="sr-controls">
<div class="sr-field"><label for="sr-pxcm">${ja ? "校正（1cmあたりのピクセル数）" : "Calibration (pixels per cm)"}</label>
<input class="sr-range" type="range" id="sr-pxcm" min="20" max="90" step="0.5" value="37.8"></div>
<div class="sr-field"><label for="sr-pxcm-num">px/cm</label>
<input class="sr-num" type="number" id="sr-pxcm-num" min="20" max="90" step="0.5" value="37.8"></div>
</div>
<p class="sr-note">${ja ? "校正のしかた：クレジットカードなどの横幅は85.6mmです。カードを定規に当て、8.56cmの目盛りにカードの右端が合うようスライダーを調整してください。初期値は96dpi換算の目安です。" : "To calibrate: a bank card is 85.6 mm wide. Hold it against the ruler and adjust the slider until the card's right edge aligns with the 8.56 cm mark. The default is the 96 dpi estimate."}</p>
</div>
<div class="sr-panel">
<h2>${ja ? "分度器" : "Protractor"}</h2>
<canvas class="sr-canvas" id="sr-canvas" width="640" height="360"></canvas>
<div class="sr-controls">
<div class="sr-field"><label for="sr-angle">${ja ? "角度（度）" : "Angle (degrees)"}</label>
<input class="sr-range" type="range" id="sr-angle" min="0" max="180" step="1" value="45"></div>
<div class="sr-field"><label for="sr-angle-num">${ja ? "度" : "deg"}</label>
<input class="sr-num" type="number" id="sr-angle-num" min="0" max="180" step="1" value="45"></div>
</div></div>
<div class="sr-how"><h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `<p>上の定規はcm目盛り（小さい目盛りはmm）です。測りたい物を画面に当てて読み取ります。下の分度器はスライダーで角度を変えられます。</p>
<ul><li>ディスプレイの解像度や表示倍率で実際の長さは変わるため、校正しない場合は目安として使ってください。</li>
<li>画面を傷つけないよう、硬い物を強く押し当てないでください。</li></ul>`
: `<p>The ruler shows centimeters (small ticks are millimeters). Hold the object against the screen to read it. Use the slider to change the protractor angle.</p>
<ul><li>Actual length depends on your display resolution and scaling, so treat uncalibrated readings as estimates.</li>
<li>Do not press hard objects against the screen.</li></ul>`}
</div></div>
<script>
(function () {
  var ruler = document.getElementById("sr-ruler");
  var pxRange = document.getElementById("sr-pxcm"), pxNum = document.getElementById("sr-pxcm-num");
  var angleRange = document.getElementById("sr-angle"), angleNum = document.getElementById("sr-angle-num");
  var canvas = document.getElementById("sr-canvas");
  function drawRuler() {
    var pxPerCm = parseFloat(pxRange.value);
    pxNum.value = pxRange.value;
    ruler.innerHTML = "";
    var width = ruler.clientWidth || 640;
    var maxMm = Math.floor(width / (pxPerCm / 10));
    for (var mm = 0; mm <= maxMm; mm++) {
      var tick = document.createElement("div");
      tick.className = "sr-tick";
      tick.style.left = (mm * pxPerCm / 10) + "px";
      tick.style.height = mm % 10 === 0 ? "30px" : mm % 5 === 0 ? "20px" : "12px";
      if (mm % 10 === 0) {
        var label = document.createElement("span");
        label.textContent = mm / 10;
        tick.appendChild(label);
      }
      ruler.appendChild(tick);
    }
  }
  function drawProtractor() {
    var angle = parseFloat(angleRange.value);
    angleNum.value = angleRange.value;
    var ctx = canvas.getContext("2d");
    var cx = 320, cy = 320, r = 280;
    ctx.clearRect(0, 0, canvas.width, canvas.height);
    ctx.strokeStyle = "#93c5fd"; ctx.fillStyle = "#eff6ff";
    ctx.beginPath(); ctx.arc(cx, cy, r, Math.PI, 0); ctx.closePath(); ctx.fill(); ctx.stroke();
    ctx.font = "12px sans-serif"; ctx.textAlign = "center";
    for (var deg = 0; deg <= 180; deg += 5) {
      var rad = Math.PI - deg * Math.PI / 180;
      var len = deg % 30 === 0 ? 26 : deg % 10 === 0 ? 18 : 10;
      ctx.strokeStyle = "#2563eb";
      ctx.beginPath();
      ctx.moveTo(cx + Math.cos(rad) * (r - len), cy - Math.sin(rad) * (r - len));
      ctx.lineTo(cx + Math.cos(rad) * r, cy - Math.sin(rad) * r);
      ctx.stroke();
      if (deg % 30 === 0) {
        ctx.fillStyle = "#1e40af";
        ctx.fillText(String(deg), cx + Math.cos(rad) * (r - 42), cy - Math.sin(rad) * (r - 42) + 4);
      }
    }
    var aRad = Math.PI - angle * Math.PI / 180;
    ctx.strokeStyle = "#dc2626"; ctx.lineWidth = 3;
    ctx.beginPath(); ctx.moveTo(cx, cy);
    ctx.lineTo(cx + Math.cos(aRad) * r, cy - Math.sin(aRad) * r); ctx.stroke();
    ctx.beginPath(); ctx.moveTo(cx, cy); ctx.lineTo(cx + r, cy); ctx.stroke();
    ctx.lineWidth = 1; ctx.fillStyle = "#dc2626"; ctx.font = "bold 22px sans-serif";
    ctx.fillText(angle + "°", cx, cy - 24);
  }
  pxRange.addEventListener("input", drawRuler);
  pxNum.addEventListener("input", function () { pxRange.value = pxNum.value; drawRuler(); });
  angleRange.addEventListener("input", drawProtractor);
  angleNum.addEventListener("input", function () { angleRange.value = angleNum.value; drawProtractor(); });
  window.addEventListener("resize", drawRuler);
  drawRuler(); drawProtractor();
})();
</script>
</div></section>`;
  }
};
