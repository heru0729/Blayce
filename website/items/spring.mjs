export default {
  slug: "spring",
  section: "lab",
  title: { en: "Spring Oscillation — BLAYCE Lab", ja: "ばね振動 — BLAYCE実験室" },
  desc: {
    en: "Explore spring oscillation with adjustable stiffness, mass, and damping, plus a live displacement graph.",
    ja: "ばね定数・質量・減衰を変えながら、変位グラフと一緒にばね振動を観察できます。"
  },
  card: {
    en: "Pull the mass, release it, and watch damping reshape the wave.",
    ja: "おもりを引いて離し、減衰で波形が変わる様子を見よう。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← 実験室に戻る" : "← Back to Lab"}</a></p>
<h1>${ja ? "ばね振動" : "Spring Oscillation"}</h1>
<p class="lead">${ja
      ? "おもりをドラッグして離すと、ばねは単振動を始めます。ばね定数・質量・減衰を変えて、周期と波形の変化を調べましょう。"
      : "Drag the mass and release it to start oscillating. Change stiffness, mass, and damping to explore the period and waveform."}</p>

<style>
.sp-wrap{background:#0a0d16;border:1px solid #232a42;border-radius:16px;padding:14px;color:#eef2ff}
.sp-canvas{display:block;width:100%;max-width:820px;height:auto;margin:0 auto;background:#0a0d16;border-radius:12px;touch-action:none;cursor:grab}
.sp-canvas:active{cursor:grabbing}
.sp-graph{display:block;width:100%;max-width:820px;height:auto;margin:10px auto 0;background:#0a0d16;border:1px solid #232a42;border-radius:12px}
.sp-readout{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:10px;margin-top:14px}
.sp-stat{background:#101527;border:1px solid #232a42;border-radius:12px;padding:11px 13px}
.sp-stat span{display:block;color:#96a0b5;font-size:.86rem;margin-bottom:4px}
.sp-stat strong{color:#56e1e9;font-size:1.14rem;font-variant-numeric:tabular-nums}
.sp-controls{display:grid;grid-template-columns:repeat(auto-fit,minmax(165px,1fr));gap:12px;margin-top:12px}
.sp-control{background:#101527;border:1px solid #232a42;border-radius:12px;padding:10px 12px}
.sp-control label{display:flex;justify-content:space-between;gap:8px;color:#96a0b5;font-size:.92rem;margin-bottom:8px}
.sp-control output{color:#56e1e9;font-variant-numeric:tabular-nums;white-space:nowrap}
.sp-control input[type="range"]{width:100%;min-height:32px;accent-color:#7c8cff}
.sp-actions{display:flex;flex-wrap:wrap;gap:10px;margin-top:14px}
.sp-actions button{min-height:44px;padding:10px 18px;border-radius:999px;border:1px solid #39436b;background:#171e36;color:#eef2ff;font:inherit;cursor:pointer}
.sp-actions button:hover{border-color:#56e1e9}
.sp-note{color:#96a0b5;margin:12px 2px 0}
</style>

<div class="sp-wrap">
  <canvas id="sp-canvas" class="sp-canvas" width="820" height="400" aria-label="${ja ? "ばね振動のシミュレーション" : "Spring oscillation simulation"}"></canvas>
  <canvas id="sp-graph" class="sp-graph" width="820" height="230" aria-label="${ja ? "変位と時間のグラフ" : "Displacement versus time graph"}"></canvas>
  <div class="sp-readout">
    <div class="sp-stat"><span>${ja ? "周期（理論値）" : "Period (theory)"}</span><strong id="sp-period">—</strong></div>
    <div class="sp-stat"><span>${ja ? "周期（実測）" : "Period (measured)"}</span><strong id="sp-measured">—</strong></div>
    <div class="sp-stat"><span>${ja ? "振動数" : "Frequency"}</span><strong id="sp-frequency">—</strong></div>
    <div class="sp-stat"><span>${ja ? "現在の変位" : "Displacement"}</span><strong id="sp-displacement">—</strong></div>
  </div>
  <div class="sp-controls">
    <div class="sp-control"><label><span>${ja ? "ばね定数 k" : "Stiffness k"}</span><output id="sp-k-out"></output></label>
      <input id="sp-k" type="range" min="10" max="200" step="1" value="60"></div>
    <div class="sp-control"><label><span>${ja ? "質量 m" : "Mass m"}</span><output id="sp-m-out"></output></label>
      <input id="sp-m" type="range" min="0.5" max="5" step="0.1" value="2"></div>
    <div class="sp-control"><label><span>${ja ? "減衰 c" : "Damping c"}</span><output id="sp-c-out"></output></label>
      <input id="sp-c" type="range" min="0" max="8" step="0.1" value="0.4"></div>
    <div class="sp-control"><label><span>${ja ? "初期変位" : "Initial displacement"}</span><output id="sp-amp-out"></output></label>
      <input id="sp-amp" type="range" min="0.2" max="1.2" step="0.05" value="0.8"></div>
  </div>
  <div class="sp-actions">
    <button id="sp-restart" type="button">${ja ? "初期変位から再スタート" : "Restart from displacement"}</button>
    <button id="sp-stop" type="button">${ja ? "平衡位置で止める" : "Stop at equilibrium"}</button>
  </div>
  <p class="sp-note">${ja
    ? "おもりは上下にドラッグできます。グラフは直近12秒の変位です。"
    : "Drag the mass vertically. The graph shows displacement over the last 12 seconds."}</p>
</div>

<h2>${ja ? "仕組み・見どころ" : "How it works"}</h2>
${ja ? `
<p>ばねの復元力はフックの法則 F = -kx で表されます。x は平衡位置からの変位、k はばね定数です。減衰がない理想的な場合、運動は正弦波になり、周期は T = 2π√(m/k) です。質量を重くすると周期は長くなり、ばねを硬くすると短くなります。振幅を変えても周期がほとんど変わらないのが、単振動の大きな特徴です。</p>
<p>実際の振動では、空気抵抗や内部摩擦によってエネルギーが少しずつ失われ、振幅が小さくなります。このページでは速度に比例する減衰力 -cv を加えています。減衰が小さい間は、振幅が指数関数的に減りながらほぼ同じ周期で揺れます。減衰を大きくしていくと、やがて振動せずにゆっくり平衡位置へ戻る「過減衰」になります。その境目が臨界減衰で、自動車のサスペンションやドアクローザーの設計でも重要です。</p>
<p>グラフで変位の山と山の間隔を見ると、周期を目で測れます。k を4倍にすると周期は半分になり、m を4倍にすると周期は2倍になるはずです。スライダーを動かして、式の平方根の関係を確かめてみてください。運動方程式 m x'' + c x' + kx = 0 をRK4で解いているため、減衰が強い場合も自然な動きになります。</p>`
: `
<p>A spring's restoring force follows Hooke's law, F = -kx, where x is displacement from equilibrium and k is stiffness. Without damping, the motion is sinusoidal with period T = 2π√(m/k). A heavier mass oscillates more slowly; a stiffer spring oscillates faster. A defining feature of simple harmonic motion is that changing amplitude barely changes the period.</p>
<p>Real oscillations lose energy to air resistance and internal friction, so amplitude gradually shrinks. This page adds a damping force -cv proportional to velocity. With light damping, amplitude decays exponentially while the period stays nearly constant. Increase damping enough and the mass stops oscillating, creeping back to equilibrium instead: overdamping. The boundary, critical damping, matters in car suspensions and door closers.</p>
<p>The graph lets you measure period from peak to peak. Quadrupling k should halve the period; quadrupling m should double it. Try the sliders to verify the square-root relationship. The equation m x'' + c x' + kx = 0 is solved with RK4, so strongly damped motion also behaves naturally.</p>`}
</div></section>

<script>
(function () {
  var JA = ${ja};
  var canvas = document.getElementById("sp-canvas");
  var ctx = canvas.getContext("2d");
  var graph = document.getElementById("sp-graph");
  var gtx = graph.getContext("2d");
  var kInput = document.getElementById("sp-k");
  var mInput = document.getElementById("sp-m");
  var cInput = document.getElementById("sp-c");
  var ampInput = document.getElementById("sp-amp");
  var x = 0.8, v = 0, simTime = 0;
  var history = [];
  var previousV = 0, lastPeak = null, measured = null;
  var dragging = false, last = performance.now(), accumulator = 0;

  function values() {
    return {
      k: parseFloat(kInput.value),
      m: parseFloat(mInput.value),
      c: parseFloat(cInput.value),
      amp: parseFloat(ampInput.value)
    };
  }
  function theory() {
    var p = values();
    var omega0 = Math.sqrt(p.k / p.m);
    var ratio = p.c / (2 * Math.sqrt(p.k * p.m));
    if (ratio >= 1) return { period: null, frequency: null, ratio: ratio };
    var omegaD = omega0 * Math.sqrt(1 - ratio * ratio);
    return { period: 2 * Math.PI / omegaD, frequency: omegaD / (2 * Math.PI), ratio: ratio };
  }
  function syncLabels() {
    var p = values(), th = theory();
    document.getElementById("sp-k-out").textContent = p.k.toFixed(0) + " N/m";
    document.getElementById("sp-m-out").textContent = p.m.toFixed(1) + " kg";
    document.getElementById("sp-c-out").textContent = p.c.toFixed(1) + " N·s/m";
    document.getElementById("sp-amp-out").textContent = p.amp.toFixed(2) + " m";
    document.getElementById("sp-period").textContent =
      th.period === null ? (JA ? "過減衰" : "Overdamped") : th.period.toFixed(3) + " s";
    document.getElementById("sp-frequency").textContent =
      th.frequency === null ? "—" : th.frequency.toFixed(3) + " Hz";
  }
  function resetMeasurement() {
    history = []; previousV = v; lastPeak = null; measured = null; simTime = 0;
  }
  function restart() {
    x = values().amp; v = 0; resetMeasurement();
  }
  function acceleration(xx, vv) {
    var p = values();
    return -(p.k / p.m) * xx - (p.c / p.m) * vv;
  }
  function step(dt) {
    var k1x = v, k1v = acceleration(x, v);
    var k2x = v + k1v * dt / 2, k2v = acceleration(x + k1x * dt / 2, v + k1v * dt / 2);
    var k3x = v + k2v * dt / 2, k3v = acceleration(x + k2x * dt / 2, v + k2v * dt / 2);
    var k4x = v + k3v * dt, k4v = acceleration(x + k3x * dt, v + k3v * dt);
    previousV = v;
    x += dt * (k1x + 2 * k2x + 2 * k3x + k4x) / 6;
    v += dt * (k1v + 2 * k2v + 2 * k3v + k4v) / 6;
    simTime += dt;
    if (previousV > 0 && v <= 0 && x > 0.02) {
      if (lastPeak !== null) measured = simTime - lastPeak;
      lastPeak = simTime;
    }
  }
  function geometry() {
    var supportY = 42, equilibriumY = 218, scale = 92;
    return {
      cx: canvas.width / 2,
      supportY: supportY,
      equilibriumY: equilibriumY,
      scale: scale,
      massY: equilibriumY + x * scale
    };
  }
  function drawSpring(geo) {
    var top = geo.supportY + 12;
    var bottom = geo.massY - 34;
    var coils = 11;
    ctx.strokeStyle = "#c7ceea";
    ctx.lineWidth = 4;
    ctx.lineJoin = "round";
    ctx.beginPath();
    ctx.moveTo(geo.cx, top);
    for (var i = 1; i < coils; i++) {
      var yy = top + (bottom - top) * i / coils;
      var xx = geo.cx + (i % 2 === 0 ? -34 : 34);
      ctx.lineTo(xx, yy);
    }
    ctx.lineTo(geo.cx, bottom);
    ctx.stroke();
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
    ctx.fillStyle = "#39436b";
    ctx.fillRect(geo.cx - 150, geo.supportY - 14, 300, 14);
    ctx.strokeStyle = "rgba(86,225,233,0.55)";
    ctx.setLineDash([7, 7]);
    ctx.beginPath();
    ctx.moveTo(70, geo.equilibriumY);
    ctx.lineTo(canvas.width - 70, geo.equilibriumY);
    ctx.stroke();
    ctx.setLineDash([]);
    ctx.fillStyle = "rgba(150,160,181,0.95)";
    ctx.font = "13px system-ui, sans-serif";
    ctx.fillText(JA ? "平衡位置" : "Equilibrium", canvas.width - 170, geo.equilibriumY - 10);
    drawSpring(geo);
    var gradient = ctx.createLinearGradient(geo.cx - 62, geo.massY - 34, geo.cx + 62, geo.massY + 34);
    gradient.addColorStop(0, "#7c8cff");
    gradient.addColorStop(1, "#2563eb");
    ctx.fillStyle = gradient;
    ctx.beginPath();
    if (typeof ctx.roundRect === "function") ctx.roundRect(geo.cx - 62, geo.massY - 34, 124, 68, 14);
    else ctx.rect(geo.cx - 62, geo.massY - 34, 124, 68);
    ctx.fill();
    ctx.fillStyle = "#fff";
    ctx.font = "bold 17px system-ui, sans-serif";
    ctx.textAlign = "center";
    ctx.fillText(values().m.toFixed(1) + " kg", geo.cx, geo.massY + 6);
    ctx.textAlign = "left";
    ctx.strokeStyle = "#ffd166";
    ctx.lineWidth = 3;
    ctx.beginPath();
    ctx.moveTo(geo.cx + 105, geo.equilibriumY);
    ctx.lineTo(geo.cx + 105, geo.massY);
    ctx.stroke();
    ctx.fillStyle = "#ffd166";
    ctx.font = "14px system-ui, sans-serif";
    ctx.fillText("x = " + x.toFixed(2) + " m", geo.cx + 118, (geo.equilibriumY + geo.massY) / 2 + 5);
  }
  function drawGraph() {
    gtx.clearRect(0, 0, graph.width, graph.height);
    var left = 58, right = graph.width - 24, top = 22, bottom = graph.height - 34;
    var mid = (top + bottom) / 2;
    var maxAmp = Math.max(0.4, values().amp);
    history.forEach(function (point) { maxAmp = Math.max(maxAmp, Math.abs(point.x)); });
    gtx.strokeStyle = "rgba(124,140,255,0.16)";
    gtx.lineWidth = 1;
    for (var i = 0; i <= 4; i++) {
      var yy = top + (bottom - top) * i / 4;
      gtx.beginPath(); gtx.moveTo(left, yy); gtx.lineTo(right, yy); gtx.stroke();
    }
    gtx.strokeStyle = "rgba(150,160,181,0.65)";
    gtx.beginPath(); gtx.moveTo(left, mid); gtx.lineTo(right, mid); gtx.stroke();
    gtx.fillStyle = "rgba(150,160,181,0.95)";
    gtx.font = "12px system-ui, sans-serif";
    gtx.fillText(JA ? "変位 x" : "Displacement x", left, 15);
    gtx.fillText(JA ? "時間 →（直近12秒）" : "Time → (last 12 s)", right - 150, graph.height - 10);
    gtx.fillText("+" + maxAmp.toFixed(1), 8, top + 4);
    gtx.fillText("-" + maxAmp.toFixed(1), 8, bottom + 4);
    if (history.length > 1) {
      gtx.strokeStyle = "#56e1e9";
      gtx.lineWidth = 2.5;
      gtx.beginPath();
      history.forEach(function (point, index) {
        var age = simTime - point.t;
        var px = right - age / 12 * (right - left);
        var py = mid - point.x / maxAmp * (bottom - top) / 2;
        if (index === 0) gtx.moveTo(px, py); else gtx.lineTo(px, py);
      });
      gtx.stroke();
    }
  }
  function updateReadout() {
    document.getElementById("sp-measured").textContent =
      measured === null ? "—" : measured.toFixed(3) + " s";
    document.getElementById("sp-displacement").textContent = x.toFixed(3) + " m";
  }
  function frame(now) {
    var elapsed = Math.min(0.05, (now - last) / 1000);
    last = now;
    if (!dragging) {
      accumulator += elapsed;
      var dt = 1 / 480;
      while (accumulator >= dt) { step(dt); accumulator -= dt; }
      history.push({ t: simTime, x: x });
      while (history.length && simTime - history[0].t > 12) history.shift();
    }
    draw();
    drawGraph();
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
    if (Math.abs(q.x - geo.cx) < 90 && Math.abs(q.y - geo.massY) < 62) {
      dragging = true;
      canvas.setPointerCapture(event.pointerId);
      moveDrag(event);
    }
  });
  function moveDrag(event) {
    if (!dragging) return;
    var q = pointerPos(event), geo = geometry();
    x = Math.max(-1.35, Math.min(1.35, (q.y - geo.equilibriumY) / geo.scale));
    v = 0;
    resetMeasurement();
  }
  canvas.addEventListener("pointermove", moveDrag);
  function endDrag() { dragging = false; last = performance.now(); resetMeasurement(); }
  canvas.addEventListener("pointerup", endDrag);
  canvas.addEventListener("pointercancel", endDrag);

  [kInput, mInput, cInput].forEach(function (input) {
    input.addEventListener("input", function () { syncLabels(); resetMeasurement(); });
  });
  ampInput.addEventListener("input", syncLabels);
  document.getElementById("sp-restart").addEventListener("click", restart);
  document.getElementById("sp-stop").addEventListener("click", function () {
    x = 0; v = 0; resetMeasurement();
  });
  syncLabels();
  restart();
  requestAnimationFrame(frame);
})();
</script>`;
  }
};
