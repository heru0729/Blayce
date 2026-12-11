export default {
  slug: "lens",
  section: "lab",
  title: { en: "Lenses & Refraction — BLAYCE Lab", ja: "レンズと屈折 — BLAYCE実験室" },
  desc: {
    en: "Drag an object in front of a convex or concave lens and trace the rays to see where the image forms and how large it is.",
    ja: "凸レンズ・凹レンズの前で物体をドラッグし、光線の進み方から像の位置と大きさがどう決まるか確かめられます。"
  },
  card: {
    en: "Move the object, trace the rays, and find the image.",
    ja: "物体を動かして光線をたどり、像のでき方を見よう。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← 実験室に戻る" : "← Back to Lab"}</a></p>
<h1>${ja ? "レンズと屈折" : "Lenses &amp; Refraction"}</h1>
<p class="lead">${ja
      ? "矢印（物体）はドラッグで動かせます。レンズを通る3本の代表的な光線から、像がどこに・どんな大きさでできるかを表示します。"
      : "Drag the arrow (the object). Three principal rays through the lens show where the image forms and how large it is."}</p>
<style>
.le-wrap{max-width:780px;margin:0 auto}
.le-canvas{display:block;width:100%;height:auto;background:#0a0d16;border:1px solid #232a3d;border-radius:12px;touch-action:none;cursor:grab}
.le-controls{display:flex;flex-wrap:wrap;gap:10px 18px;align-items:center;margin:16px 0}
.le-btn{min-height:44px;padding:8px 18px;border-radius:10px;border:1px solid #39415e;background:#141a2c;color:#eef2ff;font-size:15px;cursor:pointer}
.le-btn:hover{border-color:#7c8cff}
.le-btn.le-on{border-color:#56e1e9;color:#56e1e9}
.le-ctl{display:flex;align-items:center;gap:10px;color:#eef2ff;font-size:15px}
.le-ctl input[type=range]{width:170px;height:32px;accent-color:#56e1e9}
.le-val{color:#56e1e9;font-variant-numeric:tabular-nums}
.le-stats{display:flex;flex-wrap:wrap;gap:10px 26px;background:#10141f;border:1px solid #232a3d;border-radius:12px;padding:14px 18px;color:#eef2ff;font-size:15px;font-variant-numeric:tabular-nums}
.le-stats b{color:#56e1e9;font-weight:600}
.le-note{color:#96a0b5;font-size:14px}
</style>
<div class="le-wrap">
<canvas id="le-canvas" class="le-canvas" width="760" height="460"></canvas>
<div class="le-controls">
  <button class="le-btn le-on" id="le-convex" type="button">${ja ? "凸レンズ" : "Convex"}</button>
  <button class="le-btn" id="le-concave" type="button">${ja ? "凹レンズ" : "Concave"}</button>
  <label class="le-ctl">${ja ? "焦点距離 f" : "Focal length f"}
    <input id="le-focal" type="range" min="6" max="30" step="1" value="15">
    <span class="le-val" id="le-focal-val">15 cm</span>
  </label>
</div>
<div class="le-stats">
  <span>${ja ? "物体までの距離" : "Object distance"}: <b id="le-do">–</b></span>
  <span>${ja ? "像までの距離" : "Image distance"}: <b id="le-di">–</b></span>
  <span>${ja ? "倍率" : "Magnification"}: <b id="le-mag">–</b></span>
  <span>${ja ? "像の種類" : "Image type"}: <b id="le-type">–</b></span>
</div>
<p class="le-note">${ja
      ? "黄色が物体、シアンが像です。破線は光線を逆向きに延長した線で、虚像の位置を示します。物体を焦点より内側に入れると、凸レンズでも虚像になります（虫眼鏡の原理）。"
      : "Yellow is the object, cyan is the image. Dashed lines extend rays backward to locate a virtual image. Move the object inside the focal point of a convex lens and the image becomes virtual — the magnifying-glass effect."}</p>
</div>
<h2>${ja ? "仕組み・見どころ" : "How it works"}</h2>
${ja ? `
<p>レンズは光の屈折を利用して、入ってきた光線の向きを変えます。薄いレンズでは、次の3本の光線の進み方が決まっています。(1) 光軸に平行に入った光は、反対側の焦点を通る。(2) レンズの中心を通る光は、そのまま直進する。(3) 手前の焦点を通って入った光は、光軸に平行に出ていく。この3本（うち2本でも十分）の交点が像の位置です。</p>
<p>像の位置はレンズの公式 1/f = 1/a + 1/b で決まります（f: 焦点距離、a: 物体までの距離、b: 像までの距離）。倍率は b/a で、像が上下逆さまになる実像では負の符号が付きます。物体が焦点距離の2倍の位置にあると等倍の実像ができ、それより遠いと縮小、近いと拡大されます。</p>
<p>物体が焦点より内側に入ると、レンズを出た光は広がってしまい、スクリーン上には像ができません。光線を逆向きに延長した先にできるのが虚像で、虫眼鏡で拡大して見えるのはこの虚像です。凹レンズでは常に、物体と同じ側に縮小された正立の虚像ができます。</p>` : `
<p>A lens bends light by refraction. For a thin lens, three rays have predictable paths: (1) a ray parallel to the axis passes through the far focal point; (2) a ray through the center goes straight; (3) a ray through the near focal point exits parallel to the axis. Where these rays meet is where the image forms.</p>
<p>The image position follows the lens equation 1/f = 1/a + 1/b, where f is the focal length, a the object distance, and b the image distance. Magnification is b/a, with a negative sign for the inverted real image. At twice the focal length the image is the same size; farther means smaller, closer means larger.</p>
<p>Inside the focal point, rays leaving the lens diverge and no image forms on a screen. Extending them backward gives a virtual image — what a magnifying glass shows you. A concave lens always forms a reduced, upright virtual image on the same side as the object.</p>`}
</div></section>
<script>
(function () {
  var JA = ${ja};
  var canvas = document.getElementById("le-canvas");
  var ctx = canvas.getContext("2d");
  var W = canvas.width, H = canvas.height;
  var CX = W * 0.52;
  var CY = H / 2;
  var SCALE = 7;
  var convex = true;
  var focal = 15;
  var obj = { dist: 32, height: 9 };
  var dragging = false;
  var focalInput = document.getElementById("le-focal");
  var focalVal = document.getElementById("le-focal-val");
  var convexBtn = document.getElementById("le-convex");
  var concaveBtn = document.getElementById("le-concave");

  function setLens(isConvex) {
    convex = isConvex;
    convexBtn.className = "le-btn" + (convex ? " le-on" : "");
    concaveBtn.className = "le-btn" + (convex ? "" : " le-on");
    draw();
  }
  convexBtn.addEventListener("click", function () { setLens(true); });
  concaveBtn.addEventListener("click", function () { setLens(false); });
  focalInput.addEventListener("input", function () {
    focal = Number(focalInput.value);
    focalVal.textContent = focal + " cm";
    draw();
  });

  function objPos() {
    return { x: CX - obj.dist * SCALE, y: CY - obj.height * SCALE };
  }
  function toCanvas(e) {
    var r = canvas.getBoundingClientRect();
    return {
      x: (e.clientX - r.left) * W / r.width,
      y: (e.clientY - r.top) * H / r.height
    };
  }
  canvas.addEventListener("pointerdown", function (e) {
    var p = toCanvas(e);
    var o = objPos();
    if (Math.abs(p.x - o.x) < 42 && p.y > o.y - 30 && p.y < CY + 30) {
      dragging = true;
      canvas.setPointerCapture(e.pointerId);
    }
  });
  canvas.addEventListener("pointermove", function (e) {
    if (!dragging) return;
    var p = toCanvas(e);
    obj.dist = Math.max(4, Math.min(52, (CX - p.x) / SCALE));
    obj.height = Math.max(2, Math.min(16, (CY - p.y) / SCALE));
    draw();
  });
  function endDrag() { dragging = false; }
  canvas.addEventListener("pointerup", endDrag);
  canvas.addEventListener("pointercancel", endDrag);

  function arrow(x, yTop, color, dashed) {
    ctx.save();
    if (dashed) ctx.setLineDash([6, 5]);
    ctx.strokeStyle = color;
    ctx.fillStyle = color;
    ctx.lineWidth = 3;
    ctx.beginPath();
    ctx.moveTo(x, CY);
    ctx.lineTo(x, yTop);
    ctx.stroke();
    var dir = yTop < CY ? 1 : -1;
    ctx.beginPath();
    ctx.moveTo(x, yTop);
    ctx.lineTo(x - 7, yTop + 12 * dir);
    ctx.lineTo(x + 7, yTop + 12 * dir);
    ctx.closePath();
    ctx.fill();
    ctx.restore();
  }
  function line(x1, y1, x2, y2, color, dashed) {
    ctx.save();
    if (dashed) ctx.setLineDash([6, 5]);
    ctx.strokeStyle = color;
    ctx.lineWidth = 1.8;
    ctx.beginPath();
    ctx.moveTo(x1, y1);
    ctx.lineTo(x2, y2);
    ctx.stroke();
    ctx.restore();
  }

  function draw() {
    var f = convex ? focal : -focal;
    var a = obj.dist;
    var inv = 1 / f - 1 / a;
    var b = Math.abs(inv) < 0.0001 ? Infinity : 1 / inv;
    var mag = Number.isFinite(b) ? -b / a : Infinity;
    var o = objPos();
    var imgX = CX + (Number.isFinite(b) ? b * SCALE : 0);
    var imgTopY = CY - obj.height * SCALE * (Number.isFinite(mag) ? mag : 0);

    ctx.fillStyle = "#0a0d16";
    ctx.fillRect(0, 0, W, H);
    line(20, CY, W - 20, CY, "#39415e", false);

    var fx1 = CX - focal * SCALE;
    var fx2 = CX + focal * SCALE;
    [fx1, fx2].forEach(function (fx) {
      ctx.beginPath();
      ctx.arc(fx, CY, 4, 0, Math.PI * 2);
      ctx.fillStyle = "#ffd166";
      ctx.fill();
    });
    ctx.fillStyle = "#96a0b5";
    ctx.font = "13px sans-serif";
    ctx.textAlign = "center";
    ctx.fillText("F", fx1, CY + 22);
    ctx.fillText("F", fx2, CY + 22);
    ctx.fillText("2F", CX - 2 * focal * SCALE, CY + 22);
    ctx.fillText("2F", CX + 2 * focal * SCALE, CY + 22);

    var lensH = 150;
    ctx.strokeStyle = "#7c8cff";
    ctx.lineWidth = 3;
    ctx.beginPath();
    if (convex) {
      ctx.moveTo(CX, CY - lensH);
      ctx.quadraticCurveTo(CX + 26, CY, CX, CY + lensH);
      ctx.quadraticCurveTo(CX - 26, CY, CX, CY - lensH);
    } else {
      ctx.moveTo(CX - 14, CY - lensH);
      ctx.quadraticCurveTo(CX + 14, CY, CX - 14, CY + lensH);
      ctx.lineTo(CX + 14, CY + lensH);
      ctx.quadraticCurveTo(CX - 14, CY, CX + 14, CY - lensH);
      ctx.closePath();
    }
    ctx.stroke();

    var rayColor = "rgba(255,209,102,0.85)";
    var extColor = "rgba(86,225,233,0.6)";
    var hasImage = Number.isFinite(b) && Math.abs(b) < 200;
    var targetX = hasImage ? imgX : W - 30;
    var targetY = hasImage ? imgTopY : CY;

    line(o.x, o.y, CX, o.y, rayColor, false);
    if (hasImage && b > 0) {
      line(CX, o.y, targetX, targetY, rayColor, false);
    } else {
      var slope1 = (o.y - CY) / (focal * SCALE) * (convex ? 1 : -1);
      var endY1 = o.y + slope1 * (W - 30 - CX) * -1;
      endY1 = o.y - (o.y - CY) / (f * SCALE) * (W - 30 - CX);
      line(CX, o.y, W - 30, endY1, rayColor, false);
      if (hasImage) line(CX, o.y, imgX, imgTopY, extColor, true);
    }

    if (hasImage && b > 0) {
      line(o.x, o.y, targetX, targetY, rayColor, false);
    } else {
      var slopeC = (CY - o.y) / (CX - o.x);
      line(o.x, o.y, W - 30, o.y + slopeC * (W - 30 - o.x), rayColor, false);
      if (hasImage) line(o.x, o.y, imgX, imgTopY, extColor, true);
    }

    var lensY3 = CY + (o.y - CY) * (a / (a - f));
    if (Math.abs(lensY3 - CY) < lensH + 60) {
      line(o.x, o.y, CX, lensY3, rayColor, false);
      if (hasImage && b > 0) {
        line(CX, lensY3, targetX, targetY, rayColor, false);
      } else {
        line(CX, lensY3, W - 30, lensY3, rayColor, false);
        if (hasImage) line(CX, lensY3, imgX, imgTopY, extColor, true);
      }
    }

    arrow(o.x, o.y, "#ffd166", false);
    if (hasImage) {
      arrow(imgX, imgTopY, "#56e1e9", b < 0);
    }

    document.getElementById("le-do").textContent = a.toFixed(1) + " cm";
    if (!Number.isFinite(b)) {
      document.getElementById("le-di").textContent = JA ? "無限遠" : "at infinity";
      document.getElementById("le-mag").textContent = "–";
      document.getElementById("le-type").textContent = JA ? "像なし（平行光）" : "none (parallel rays)";
    } else {
      document.getElementById("le-di").textContent = Math.abs(b).toFixed(1) + " cm" + (b < 0 ? (JA ? "（物体側）" : " (same side)") : "");
      document.getElementById("le-mag").textContent = Math.abs(mag).toFixed(2) + (JA ? " 倍" : "x");
      document.getElementById("le-type").textContent = b > 0
        ? (JA ? "実像・倒立" : "real, inverted")
        : (JA ? "虚像・正立" : "virtual, upright");
    }
  }
  draw();
})();
</script>`;
  }
};
