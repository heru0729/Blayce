export default {
  slug: "wave-interference",
  section: "lab",
  title: { en: "Wave Interference — BLAYCE Lab", ja: "波の干渉 — BLAYCE実験室" },
  desc: {
    en: "Two wave sources on a virtual water surface: drag the sources and change the wavelength to see interference fringes form in real time.",
    ja: "水面の2つの波源から広がる波の干渉をリアルタイムに観察。波源をドラッグしたり波長を変えたりして干渉縞の変化を確かめられます。"
  },
  card: {
    en: "Drag two wave sources and watch interference fringes shift.",
    ja: "2つの波源を動かして、干渉縞がどう変わるか見てみよう。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← 実験室に戻る" : "← Back to Lab"}</a></p>
<h1>${ja ? "波の干渉" : "Wave Interference"}</h1>
<p class="lead">${ja
      ? "水面に2つの波源を置くと、波が重なり合って強め合う場所と弱め合う場所の模様（干渉縞）ができます。波源はドラッグで動かせます。"
      : "Place two wave sources on a water surface and their waves overlap, creating a pattern of reinforcement and cancellation. You can drag the sources."}</p>
<style>
.wi-wrap{max-width:760px;margin:0 auto}
.wi-canvas{display:block;width:100%;height:auto;background:#0a0d16;border:1px solid #232a3d;border-radius:12px;touch-action:none;cursor:grab}
.wi-controls{display:flex;flex-wrap:wrap;gap:14px 22px;align-items:center;margin:16px 0}
.wi-ctl{display:flex;align-items:center;gap:10px;color:#eef2ff;font-size:15px}
.wi-ctl input[type=range]{width:170px;height:32px;accent-color:#56e1e9}
.wi-val{color:#56e1e9;font-variant-numeric:tabular-nums;min-width:64px}
.wi-btn{min-height:44px;padding:8px 20px;border-radius:10px;border:1px solid #39415e;background:#141a2c;color:#eef2ff;font-size:15px;cursor:pointer}
.wi-btn:hover{border-color:#7c8cff}
.wi-note{color:#96a0b5;font-size:14px}
</style>
<div class="wi-wrap">
<canvas id="wi-canvas" class="wi-canvas" width="720" height="480"></canvas>
<div class="wi-controls">
  <label class="wi-ctl">${ja ? "波長 λ" : "Wavelength λ"}
    <input id="wi-lambda" type="range" min="14" max="90" step="1" value="38">
    <span class="wi-val" id="wi-lambda-val">38 px</span>
  </label>
  <label class="wi-ctl">${ja ? "波源の間隔 d" : "Source separation d"}
    <input id="wi-sep" type="range" min="40" max="420" step="2" value="180">
    <span class="wi-val" id="wi-sep-val">180 px</span>
  </label>
  <button class="wi-btn" id="wi-pause" type="button">${ja ? "一時停止" : "Pause"}</button>
</div>
<p class="wi-note">${ja
      ? "明るい場所が波の山同士・谷同士が重なる「強め合い」、暗い筋が山と谷が打ち消し合う「弱め合い」です。波長を短くしたり間隔を広げたりすると、縞の数が増えます。"
      : "Bright regions are where crests meet crests (constructive interference); dark bands are where crest meets trough (destructive). Shorter wavelength or wider separation means more fringes."}</p>
</div>
<h2>${ja ? "仕組み・見どころ" : "How it works"}</h2>
${ja ? `
<p>2つの波源から出た波は、それぞれ円形に広がります。ある点での水面の高さは、2つの波の高さの和です。2つの波源からの距離の差（経路差）が波長の整数倍の場所では山と山が重なって振幅が2倍になり、経路差が波長の半分だけずれた場所では山と谷が重なって静かになります。この条件を満たす点をつないだ曲線が、画面に見える干渉縞です。</p>
<p>波源の間隔 d を波長 λ で割った値が大きいほど、縞は細かく多くなります。これは光の二重スリット実験で、スリット間隔や光の波長を変えたときの縞の間隔の変化（縞間隔は λ/d に比例）と同じ法則です。水面波でも光でも、波である限り同じ数学が成り立ちます。</p>
<p>波源を上下にずらして非対称にしたり、片方を画面の端に寄せたりしてみてください。縞は双曲線の族になっていて、波源を結ぶ線分を軸に対称な形を保ちます。</p>` : `
<p>Each source sends out circular waves, and the surface height at any point is the sum of the two waves. Where the path difference from the two sources is a whole number of wavelengths, crest meets crest and the amplitude doubles. Where it differs by half a wavelength, crest meets trough and the surface stays still. Connecting those points gives the fringes you see.</p>
<p>The larger the ratio of separation d to wavelength λ, the finer and more numerous the fringes. This is the same law as in the double-slit experiment with light, where fringe spacing is proportional to λ/d. Water waves and light obey the same mathematics because both are waves.</p>
<p>Try dragging one source off-center. The fringes form a family of hyperbolas, always symmetric about the line joining the two sources.</p>`}
</div></section>
<script>
(function () {
  var JA = ${ja};
  var canvas = document.getElementById("wi-canvas");
  var ctx = canvas.getContext("2d");
  var W = canvas.width, H = canvas.height;
  var RW = 240, RH = 160;
  var off = document.createElement("canvas");
  off.width = RW; off.height = RH;
  var octx = off.getContext("2d");
  var img = octx.createImageData(RW, RH);
  var sources = [
    { x: W / 2 - 90, y: H / 2 },
    { x: W / 2 + 90, y: H / 2 }
  ];
  var lambda = 38;
  var running = true;
  var phase = 0;
  var last = 0;
  var dragIdx = -1;

  var lambdaInput = document.getElementById("wi-lambda");
  var sepInput = document.getElementById("wi-sep");
  var lambdaVal = document.getElementById("wi-lambda-val");
  var sepVal = document.getElementById("wi-sep-val");
  var pauseBtn = document.getElementById("wi-pause");

  lambdaInput.addEventListener("input", function () {
    lambda = Number(lambdaInput.value);
    lambdaVal.textContent = lambda + " px";
  });
  sepInput.addEventListener("input", function () {
    var d = Number(sepInput.value);
    var cx = (sources[0].x + sources[1].x) / 2;
    var cy = (sources[0].y + sources[1].y) / 2;
    sources[0].x = cx - d / 2; sources[0].y = cy;
    sources[1].x = cx + d / 2; sources[1].y = cy;
    sepVal.textContent = d + " px";
  });
  pauseBtn.addEventListener("click", function () {
    running = !running;
    pauseBtn.textContent = running ? (JA ? "一時停止" : "Pause") : (JA ? "再生" : "Play");
  });

  function toCanvas(e) {
    var r = canvas.getBoundingClientRect();
    return {
      x: (e.clientX - r.left) * W / r.width,
      y: (e.clientY - r.top) * H / r.height
    };
  }
  canvas.addEventListener("pointerdown", function (e) {
    var p = toCanvas(e);
    for (var i = 0; i < 2; i++) {
      var dx = p.x - sources[i].x, dy = p.y - sources[i].y;
      if (dx * dx + dy * dy < 32 * 32) {
        dragIdx = i;
        canvas.setPointerCapture(e.pointerId);
        break;
      }
    }
  });
  canvas.addEventListener("pointermove", function (e) {
    if (dragIdx < 0) return;
    var p = toCanvas(e);
    sources[dragIdx].x = Math.max(10, Math.min(W - 10, p.x));
    sources[dragIdx].y = Math.max(10, Math.min(H - 10, p.y));
    var d = Math.round(Math.hypot(sources[1].x - sources[0].x, sources[1].y - sources[0].y));
    sepInput.value = String(Math.max(40, Math.min(420, d)));
    sepVal.textContent = d + " px";
  });
  function endDrag() { dragIdx = -1; }
  canvas.addEventListener("pointerup", endDrag);
  canvas.addEventListener("pointercancel", endDrag);

  function render() {
    var data = img.data;
    var k = 2 * Math.PI / lambda;
    var sx = W / RW, sy = H / RH;
    for (var j = 0; j < RH; j++) {
      var y = (j + 0.5) * sy;
      for (var i = 0; i < RW; i++) {
        var x = (i + 0.5) * sx;
        var r1 = Math.hypot(x - sources[0].x, y - sources[0].y);
        var r2 = Math.hypot(x - sources[1].x, y - sources[1].y);
        var v = Math.sin(k * r1 - phase) + Math.sin(k * r2 - phase);
        var a = v / 2;
        var idx = (j * RW + i) * 4;
        if (a >= 0) {
          data[idx] = 10 + 40 * a;
          data[idx + 1] = 16 + 150 * a;
          data[idx + 2] = 30 + 210 * a;
        } else {
          var b = -a;
          data[idx] = 10 + 90 * b;
          data[idx + 1] = 16 + 40 * b;
          data[idx + 2] = 30 + 160 * b;
        }
        data[idx + 3] = 255;
      }
    }
    octx.putImageData(img, 0, 0);
    ctx.imageSmoothingEnabled = true;
    ctx.drawImage(off, 0, 0, W, H);
    for (var s = 0; s < 2; s++) {
      ctx.beginPath();
      ctx.arc(sources[s].x, sources[s].y, 9, 0, Math.PI * 2);
      ctx.fillStyle = "#eef2ff";
      ctx.fill();
      ctx.lineWidth = 3;
      ctx.strokeStyle = "#7c8cff";
      ctx.stroke();
    }
  }

  function frame(t) {
    if (!last) last = t;
    var dt = Math.min(0.05, (t - last) / 1000);
    last = t;
    if (running) phase += dt * 7;
    render();
    requestAnimationFrame(frame);
  }
  requestAnimationFrame(frame);
})();
</script>`;
  }
};
