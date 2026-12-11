export default {
  slug: "pendulum",
  section: "lab",
  title: { en: "Simple Pendulum — BLAYCE Lab", ja: "単振り子 — BLAYCE実験室" },
  desc: {
    en: "Measure a pendulum period in the browser and compare it with the theory T = 2π√(L/g).",
    ja: "ブラウザで振り子の周期を実測し、理論値 T=2π√(L/g) と比較できます。"
  },
  card: {
    en: "Change length and gravity, then measure the period yourself.",
    ja: "長さと重力を変えて、周期を自分で測ってみましょう。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← 実験室に戻る" : "← Back to Lab"}</a></p>
<h1>${ja ? "単振り子" : "Simple Pendulum"}</h1>
<p class="lead">${ja
      ? "振り子の周期は何で決まるのでしょうか。長さ・重力・振れ角を変えて、実測値と理論値を比べてみましょう。"
      : "What determines a pendulum's period? Change the length, gravity, and release angle, then compare measurement with theory."}</p>

<style>
.pd-wrap{background:#0a0d16;border:1px solid #232a42;border-radius:16px;padding:14px;color:#eef2ff}
.pd-canvas{display:block;width:100%;max-width:760px;height:auto;margin:0 auto;background:#0a0d16;border-radius:12px;touch-action:none;cursor:grab}
.pd-canvas:active{cursor:grabbing}
.pd-readout{display:grid;grid-template-columns:repeat(auto-fit,minmax(145px,1fr));gap:10px;margin-top:14px}
.pd-stat{background:#101527;border:1px solid #232a42;border-radius:12px;padding:11px 13px}
.pd-stat span{display:block;color:#96a0b5;font-size:.86rem;margin-bottom:4px}
.pd-stat strong{color:#56e1e9;font-size:1.18rem;font-variant-numeric:tabular-nums}
.pd-controls{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:12px;margin-top:12px}
.pd-control{background:#101527;border:1px solid #232a42;border-radius:12px;padding:10px 12px}
.pd-control label{display:flex;justify-content:space-between;gap:8px;color:#96a0b5;font-size:.92rem;margin-bottom:8px}
.pd-control output{color:#56e1e9;font-variant-numeric:tabular-nums;white-space:nowrap}
.pd-control input[type="range"]{width:100%;min-height:32px;accent-color:#7c8cff}
.pd-actions{display:flex;flex-wrap:wrap;gap:10px;margin-top:14px}
.pd-actions button{min-height:44px;padding:10px 18px;border-radius:999px;border:1px solid #39436b;background:#171e36;color:#eef2ff;font:inherit;cursor:pointer}
.pd-actions button:hover{border-color:#56e1e9}
.pd-note{color:#96a0b5;margin:12px 2px 0}
</style>

<div class="pd-wrap">
  <canvas id="pd-canvas" class="pd-canvas" width="760" height="540" aria-label="${ja ? "単振り子のシミュレーション" : "Simple pendulum simulation"}"></canvas>
  <div class="pd-readout">
    <div class="pd-stat"><span>${ja ? "実測周期" : "Measured period"}</span><strong id="pd-measured">—</strong></div>
    <div class="pd-stat"><span>${ja ? "理論値 2π√(L/g)" : "Theory 2π√(L/g)"}</span><strong id="pd-theory">—</strong></div>
    <div class="pd-stat"><span>${ja ? "経過時間" : "Elapsed time"}</span><strong id="pd-elapsed">0.0 s</strong></div>
    <div class="pd-stat"><span>${ja ? "数えた周期" : "Periods counted"}</span><strong id="pd-count">0</strong></div>
  </div>
  <div class="pd-controls">
    <div class="pd-control"><label><span>${ja ? "糸の長さ L" : "Length L"}</span><output id="pd-length-out"></output></label>
      <input id="pd-length" type="range" min="0.2" max="3" step="0.05" value="1.2"></div>
    <div class="pd-control"><label><span>${ja ? "重力 g" : "Gravity g"}</span><output id="pd-gravity-out"></output></label>
      <input id="pd-gravity" type="range" min="1" max="25" step="0.1" value="9.8"></div>
    <div class="pd-control"><label><span>${ja ? "初期角度" : "Release angle"}</span><output id="pd-angle-out"></output></label>
      <input id="pd-angle" type="range" min="5" max="80" step="1" value="35"></div>
  </div>
  <div class="pd-actions">
    <button id="pd-restart" type="button">${ja ? "角度から再スタート" : "Restart from angle"}</button>
    <button id="pd-moon" type="button">${ja ? "月の重力にする" : "Use Moon gravity"}</button>
    <button id="pd-earth" type="button">${ja ? "地球の重力に戻す" : "Use Earth gravity"}</button>
  </div>
  <p class="pd-note">${ja
    ? "おもりはドラッグできます。実測周期は、同じ向きに真下を通過する間隔から計算します。"
    : "You can drag the bob. The measured period uses successive crossings through the bottom in the same direction."}</p>
</div>

<h2>${ja ? "仕組み・見どころ" : "How it works"}</h2>
${ja ? `
<p>振れ角が小さいとき、単振り子の周期は T = 2π√(L/g) で近似できます。ここで L は支点からおもりの中心までの長さ、g は重力加速度です。この式に質量は入っていません。重いおもりでも軽いおもりでも、同じ長さなら周期はほぼ同じです。長さを4倍にすると周期は2倍になり、重力が強い場所では周期は短くなります。</p>
<p>ただし、この公式は sinθ を θ で近似する「小角近似」を使っています。初期角度を70°や80°まで大きくすると、実測周期は理論値より少し長くなります。このシミュレーションは近似式ではなく、角加速度 = -(g/L) sinθ という運動方程式そのものをRK4で解いているため、そのずれも再現できます。小さい角度では理論値とよく合い、大きい角度では差が開くことを確認してみてください。</p>
<p>月の重力は地球の約6分の1です。同じ振り子を月に持っていくと、周期は約√6 ≒ 2.45倍になります。逆に、周期と長さが分かれば、その場所の重力加速度を測ることができます。振り子時計や重力測定に振り子が使われてきたのは、この単純で安定した関係があるからです。</p>`
: `
<p>For small swings, a pendulum's period is approximated by T = 2π√(L/g), where L is the length from pivot to the center of the bob and g is gravitational acceleration. Mass does not appear in the formula: heavy and light bobs with the same length have nearly the same period. Quadrupling the length doubles the period, while stronger gravity makes it shorter.</p>
<p>The formula uses the small-angle approximation, replacing sinθ with θ. At release angles of 70° or 80°, the measured period becomes slightly longer than the theory value. This simulation solves the actual equation, angular acceleration = -(g/L) sinθ, with RK4 instead of using the approximation, so you can see that difference emerge. Small angles agree closely; large angles drift away from the simple formula.</p>
<p>The Moon's gravity is about one sixth of Earth's. The same pendulum there would have a period about √6 ≈ 2.45 times longer. Conversely, if you know the length and measure the period, you can determine local gravity. That simple, stable relationship is why pendulums have been used in clocks and gravity measurements.</p>`}
</div></section>

<script>
(function () {
  var JA = ${ja};
  var canvas = document.getElementById("pd-canvas");
  var ctx = canvas.getContext("2d");
  var lengthInput = document.getElementById("pd-length");
  var gravityInput = document.getElementById("pd-gravity");
  var angleInput = document.getElementById("pd-angle");
  var theta = 0, omega = 0, simTime = 0;
  var previousTheta = 0, lastCrossing = null, measured = null, count = 0;
  var dragging = false, last = performance.now(), accumulator = 0;

  function values() {
    return {
      length: parseFloat(lengthInput.value),
      gravity: parseFloat(gravityInput.value),
      angle: parseFloat(angleInput.value)
    };
  }
  function syncLabels() {
    var v = values();
    document.getElementById("pd-length-out").textContent = v.length.toFixed(2) + " m";
    document.getElementById("pd-gravity-out").textContent = v.gravity.toFixed(1) + " m/s²";
    document.getElementById("pd-angle-out").textContent = v.angle.toFixed(0) + "°";
    document.getElementById("pd-theory").textContent =
      (2 * Math.PI * Math.sqrt(v.length / v.gravity)).toFixed(3) + " s";
  }
  function resetMeasurement() {
    simTime = 0; previousTheta = theta; lastCrossing = null; measured = null; count = 0;
  }
  function restart() {
    theta = values().angle * Math.PI / 180;
    omega = 0;
    resetMeasurement();
  }
  function derivative(th, om) {
    var v = values();
    return [om, -(v.gravity / v.length) * Math.sin(th)];
  }
  function step(dt) {
    var before = theta;
    var k1 = derivative(theta, omega);
    var k2 = derivative(theta + k1[0] * dt / 2, omega + k1[1] * dt / 2);
    var k3 = derivative(theta + k2[0] * dt / 2, omega + k2[1] * dt / 2);
    var k4 = derivative(theta + k3[0] * dt, omega + k3[1] * dt);
    theta += dt * (k1[0] + 2 * k2[0] + 2 * k3[0] + k4[0]) / 6;
    omega += dt * (k1[1] + 2 * k2[1] + 2 * k3[1] + k4[1]) / 6;
    simTime += dt;
    if (before < 0 && theta >= 0 && omega > 0) {
      var fraction = (0 - before) / (theta - before);
      var crossing = simTime - dt + fraction * dt;
      if (lastCrossing !== null) {
        measured = crossing - lastCrossing;
        count += 1;
      }
      lastCrossing = crossing;
    }
    previousTheta = theta;
  }
  function geometry() {
    var v = values();
    var px = canvas.width / 2, py = 72;
    var pixels = 105 + (v.length - 0.2) / 2.8 * 300;
    return {
      px: px, py: py, pixels: pixels,
      x: px + pixels * Math.sin(theta),
      y: py + pixels * Math.cos(theta)
    };
  }
  function draw() {
    var geo = geometry();
    ctx.clearRect(0, 0, canvas.width, canvas.height);
    ctx.strokeStyle = "rgba(124,140,255,0.10)";
    ctx.lineWidth = 1;
    for (var gx = 40; gx < canvas.width; gx += 40) {
      ctx.beginPath(); ctx.moveTo(gx, 0); ctx.lineTo(gx, canvas.height); ctx.stroke();
    }
    for (var gy = 40; gy < canvas.height; gy += 40) {
      ctx.beginPath(); ctx.moveTo(0, gy); ctx.lineTo(canvas.width, gy); ctx.stroke();
    }
    ctx.strokeStyle = "rgba(150,160,181,0.45)";
    ctx.setLineDash([6, 7]);
    ctx.beginPath(); ctx.moveTo(geo.px, geo.py); ctx.lineTo(geo.px, geo.py + geo.pixels + 38); ctx.stroke();
    ctx.setLineDash([]);
    ctx.strokeStyle = "#39436b";
    ctx.lineWidth = 8;
    ctx.beginPath(); ctx.moveTo(geo.px - 110, geo.py - 18); ctx.lineTo(geo.px + 110, geo.py - 18); ctx.stroke();
    ctx.strokeStyle = "#c7ceea";
    ctx.lineWidth = 3;
    ctx.beginPath(); ctx.moveTo(geo.px, geo.py); ctx.lineTo(geo.x, geo.y); ctx.stroke();
    ctx.fillStyle = "#eef2ff";
    ctx.beginPath(); ctx.arc(geo.px, geo.py, 6, 0, Math.PI * 2); ctx.fill();
    var gradient = ctx.createRadialGradient(geo.x - 9, geo.y - 10, 4, geo.x, geo.y, 30);
    gradient.addColorStop(0, "#a9f4f7");
    gradient.addColorStop(1, "#2563eb");
    ctx.fillStyle = gradient;
    ctx.beginPath(); ctx.arc(geo.x, geo.y, 27, 0, Math.PI * 2); ctx.fill();
    ctx.fillStyle = "rgba(238,242,255,0.92)";
    ctx.font = "15px system-ui, sans-serif";
    ctx.fillText(JA ? "角度 " : "Angle ", 20, 30);
    ctx.fillStyle = "#56e1e9";
    ctx.fillText((theta * 180 / Math.PI).toFixed(1) + "°", 82, 30);
  }
  function updateReadout() {
    document.getElementById("pd-measured").textContent =
      measured === null ? "—" : measured.toFixed(3) + " s";
    document.getElementById("pd-elapsed").textContent = simTime.toFixed(1) + " s";
    document.getElementById("pd-count").textContent = String(count);
  }
  function frame(now) {
    var elapsed = Math.min(0.05, (now - last) / 1000);
    last = now;
    if (!dragging) {
      accumulator += elapsed;
      var dt = 1 / 480;
      while (accumulator >= dt) { step(dt); accumulator -= dt; }
    }
    draw();
    updateReadout();
    requestAnimationFrame(frame);
  }
  function pointerPos(event) {
    var rect = canvas.getBoundingClientRect();
    return {
      x: (event.clientX - rect.left) * canvas.width / rect.width,
      y: (event.clientY - rect.top) * canvas.height / rect.height
    };
  }
  canvas.addEventListener("pointerdown", function (event) {
    var q = pointerPos(event), geo = geometry();
    if (Math.hypot(q.x - geo.x, q.y - geo.y) < 58) {
      dragging = true;
      canvas.setPointerCapture(event.pointerId);
      moveDrag(event);
    }
  });
  function moveDrag(event) {
    if (!dragging) return;
    var q = pointerPos(event), geo = geometry();
    theta = Math.max(-1.45, Math.min(1.45, Math.atan2(q.x - geo.px, q.y - geo.py)));
    omega = 0;
    angleInput.value = String(Math.round(Math.abs(theta) * 180 / Math.PI));
    syncLabels();
    resetMeasurement();
  }
  canvas.addEventListener("pointermove", moveDrag);
  function endDrag() { dragging = false; last = performance.now(); resetMeasurement(); }
  canvas.addEventListener("pointerup", endDrag);
  canvas.addEventListener("pointercancel", endDrag);

  [lengthInput, gravityInput].forEach(function (input) {
    input.addEventListener("input", function () { syncLabels(); resetMeasurement(); });
  });
  angleInput.addEventListener("input", function () { syncLabels(); restart(); });
  document.getElementById("pd-restart").addEventListener("click", restart);
  document.getElementById("pd-moon").addEventListener("click", function () {
    gravityInput.value = "1.6"; syncLabels(); restart();
  });
  document.getElementById("pd-earth").addEventListener("click", function () {
    gravityInput.value = "9.8"; syncLabels(); restart();
  });
  syncLabels();
  restart();
  requestAnimationFrame(frame);
})();
</script>`;
  }
};
