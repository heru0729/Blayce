export default {
  slug: "double-pendulum",
  section: "lab",
  title: { en: "Double Pendulum — BLAYCE Lab", ja: "二重振り子 — BLAYCE実験室" },
  desc: {
    en: "Drag the bobs of a chaotic double pendulum and watch its glowing trail change completely with tiny differences.",
    ja: "カオスな二重振り子のおもりをドラッグして、わずかな違いで軌跡が大きく変わる様子を観察できます。"
  },
  card: {
    en: "Chaos you can touch: drag, release, and trace the unpredictable path.",
    ja: "触れるカオス。ドラッグして離すと、予測できない軌跡を描きます。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← 実験室に戻る" : "← Back to Lab"}</a></p>
<h1>${ja ? "二重振り子" : "Double Pendulum"}</h1>
<p class="lead">${ja
      ? "振り子の先にもう一つ振り子をつなぐだけで、動きは驚くほど複雑になります。おもりをドラッグして好きな位置から離してみましょう。"
      : "Attach one pendulum to the end of another and the motion becomes astonishingly complex. Drag either bob, then let go."}</p>

<style>
.dp-wrap{background:#0a0d16;border:1px solid #232a42;border-radius:16px;padding:14px;color:#eef2ff}
.dp-canvas{display:block;width:100%;max-width:760px;height:auto;margin:0 auto;background:#0a0d16;border-radius:12px;touch-action:none;cursor:grab}
.dp-canvas:active{cursor:grabbing}
.dp-controls{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:12px;margin-top:14px}
.dp-control{background:#101527;border:1px solid #232a42;border-radius:12px;padding:10px 12px}
.dp-control label{display:flex;justify-content:space-between;gap:8px;color:#96a0b5;font-size:.92rem;margin-bottom:8px}
.dp-control output{color:#56e1e9;font-variant-numeric:tabular-nums;white-space:nowrap}
.dp-control input[type="range"]{width:100%;min-height:32px;accent-color:#7c8cff}
.dp-actions{display:flex;flex-wrap:wrap;gap:10px;margin-top:14px}
.dp-actions button{min-height:44px;padding:10px 18px;border-radius:999px;border:1px solid #39436b;background:#171e36;color:#eef2ff;font:inherit;cursor:pointer}
.dp-actions button:hover{border-color:#56e1e9}
.dp-note{color:#96a0b5;margin:12px 2px 0}
</style>

<div class="dp-wrap">
  <canvas id="dp-canvas" class="dp-canvas" width="760" height="560" aria-label="${ja ? "二重振り子のシミュレーション" : "Double pendulum simulation"}"></canvas>
  <div class="dp-controls">
    <div class="dp-control"><label><span>${ja ? "上の長さ" : "Upper length"}</span><output id="dp-l1-out"></output></label>
      <input id="dp-l1" type="range" min="0.5" max="1.8" step="0.05" value="1"></div>
    <div class="dp-control"><label><span>${ja ? "下の長さ" : "Lower length"}</span><output id="dp-l2-out"></output></label>
      <input id="dp-l2" type="range" min="0.5" max="1.8" step="0.05" value="1"></div>
    <div class="dp-control"><label><span>${ja ? "上のおもり" : "Upper mass"}</span><output id="dp-m1-out"></output></label>
      <input id="dp-m1" type="range" min="0.5" max="5" step="0.1" value="1.4"></div>
    <div class="dp-control"><label><span>${ja ? "下のおもり" : "Lower mass"}</span><output id="dp-m2-out"></output></label>
      <input id="dp-m2" type="range" min="0.5" max="5" step="0.1" value="1"></div>
    <div class="dp-control"><label><span>${ja ? "重力" : "Gravity"}</span><output id="dp-g-out"></output></label>
      <input id="dp-g" type="range" min="1" max="25" step="0.1" value="9.8"></div>
  </div>
  <div class="dp-actions">
    <button id="dp-reset" type="button">${ja ? "リセット" : "Reset"}</button>
    <button id="dp-nudge" type="button">${ja ? "ほんの少しだけずらす" : "Nudge by a tiny angle"}</button>
    <button id="dp-clear" type="button">${ja ? "軌跡を消す" : "Clear trail"}</button>
  </div>
  <p class="dp-note">${ja
    ? "ヒント: どちらのおもりもドラッグできます。離した瞬間の速度は0から始まります。"
    : "Tip: both bobs can be dragged. Motion starts from rest when you release."}</p>
</div>

<h2>${ja ? "仕組み・見どころ" : "How it works"}</h2>
${ja ? `
<p>単振り子は、支点からの角度と角速度という2つの量で状態を表せます。二重振り子では上下それぞれに角度と角速度があるため、状態は4つの量になります。運動方程式は互いに強く結びついており、一般には簡単な数式で未来の位置を書き表せません。このページではラグランジュ力学から導かれる運動方程式を、4次ルンゲ＝クッタ法（RK4）で細かく積分しています。</p>
<p>見どころは「初期値鋭敏性」です。物理法則そのものは決定的で、まったく同じ初期状態からはまったく同じ動きが生まれます。しかし開始角度をほんの少し変えるだけで、しばらくすると軌跡は別物になります。「ほんの少しだけずらす」ボタンを押して、光る軌跡が以前とどう違うか比べてみてください。これがカオスと呼ばれる性質で、天気予報が長期では難しくなる理由とも関係しています。</p>
<p>長さや質量を変えると、エネルギーが上下のおもりの間でどう受け渡されるかも変わります。下のおもりを重くしたり、片方の棒を短くしたりすると、回転しやすい条件や、比較的おとなしく揺れる条件が見つかります。カオスといっても、エネルギーが勝手に増えるわけではありません。摩擦のない理想化された系として計算しているため、激しい動きが長く続きます。</p>`
: `
<p>A simple pendulum needs two numbers to describe its state: angle and angular velocity. A double pendulum has both for the upper and lower arms, so its state has four numbers. Their equations of motion are strongly coupled and, in general, the future cannot be written as a simple formula. This page integrates the equations derived from Lagrangian mechanics with a fourth-order Runge–Kutta method (RK4).</p>
<p>The key phenomenon is sensitive dependence on initial conditions. The physics is deterministic: exactly the same starting state always produces exactly the same motion. Yet a tiny change in starting angle eventually creates a completely different trail. Press the tiny-nudge button and compare the glowing path with the previous one. This is chaos, and it is related to why long-range weather forecasts are difficult.</p>
<p>Changing lengths and masses changes how energy is exchanged between the two bobs. A heavier lower bob or a shorter arm can make full rotations more likely, or reveal surprisingly calm patterns. Chaos does not mean energy appears from nowhere: this is an ideal frictionless system, so the vigorous motion continues for a long time.</p>`}
</div></section>

<script>
(function () {
  var JA = ${ja};
  var canvas = document.getElementById("dp-canvas");
  var ctx = canvas.getContext("2d");
  var ids = ["dp-l1", "dp-l2", "dp-m1", "dp-m2", "dp-g"];
  var inputs = {};
  ids.forEach(function (id) { inputs[id] = document.getElementById(id); });
  var state = [2.15, -0.35, 0, 0]; // theta1, theta2, omega1, omega2
  var trail = [];
  var dragging = 0;
  var last = performance.now();
  var accumulator = 0;

  function params() {
    return {
      l1: parseFloat(inputs["dp-l1"].value),
      l2: parseFloat(inputs["dp-l2"].value),
      m1: parseFloat(inputs["dp-m1"].value),
      m2: parseFloat(inputs["dp-m2"].value),
      g: parseFloat(inputs["dp-g"].value)
    };
  }
  function syncLabels() {
    var p = params();
    document.getElementById("dp-l1-out").textContent = p.l1.toFixed(2) + " m";
    document.getElementById("dp-l2-out").textContent = p.l2.toFixed(2) + " m";
    document.getElementById("dp-m1-out").textContent = p.m1.toFixed(1) + " kg";
    document.getElementById("dp-m2-out").textContent = p.m2.toFixed(1) + " kg";
    document.getElementById("dp-g-out").textContent = p.g.toFixed(1) + " m/s²";
  }
  ids.forEach(function (id) { inputs[id].addEventListener("input", syncLabels); });
  syncLabels();

  function derivatives(s, p) {
    var th1 = s[0], th2 = s[1], w1 = s[2], w2 = s[3];
    var d = th1 - th2;
    var den = 2 * p.m1 + p.m2 - p.m2 * Math.cos(2 * d);
    var a1 = (-p.g * (2 * p.m1 + p.m2) * Math.sin(th1)
      - p.m2 * p.g * Math.sin(th1 - 2 * th2)
      - 2 * Math.sin(d) * p.m2 * (w2 * w2 * p.l2 + w1 * w1 * p.l1 * Math.cos(d)))
      / (p.l1 * den);
    var a2 = (2 * Math.sin(d) * (w1 * w1 * p.l1 * (p.m1 + p.m2)
      + p.g * (p.m1 + p.m2) * Math.cos(th1)
      + w2 * w2 * p.l2 * p.m2 * Math.cos(d)))
      / (p.l2 * den);
    return [w1, w2, a1, a2];
  }
  function addScaled(s, k, scale) {
    return [s[0] + k[0] * scale, s[1] + k[1] * scale, s[2] + k[2] * scale, s[3] + k[3] * scale];
  }
  function step(dt) {
    var p = params();
    var k1 = derivatives(state, p);
    var k2 = derivatives(addScaled(state, k1, dt / 2), p);
    var k3 = derivatives(addScaled(state, k2, dt / 2), p);
    var k4 = derivatives(addScaled(state, k3, dt), p);
    for (var i = 0; i < 4; i++) {
      state[i] += dt * (k1[i] + 2 * k2[i] + 2 * k3[i] + k4[i]) / 6;
    }
  }
  function positions() {
    var p = params();
    var px = canvas.width / 2, py = 118;
    var scale = 104;
    var x1 = px + p.l1 * scale * Math.sin(state[0]);
    var y1 = py + p.l1 * scale * Math.cos(state[0]);
    var x2 = x1 + p.l2 * scale * Math.sin(state[1]);
    var y2 = y1 + p.l2 * scale * Math.cos(state[1]);
    return { px: px, py: py, x1: x1, y1: y1, x2: x2, y2: y2, scale: scale };
  }
  function draw() {
    var pos = positions();
    var p = params();
    ctx.clearRect(0, 0, canvas.width, canvas.height);
    ctx.strokeStyle = "rgba(124,140,255,0.10)";
    ctx.lineWidth = 1;
    for (var gx = 40; gx < canvas.width; gx += 40) {
      ctx.beginPath(); ctx.moveTo(gx, 0); ctx.lineTo(gx, canvas.height); ctx.stroke();
    }
    for (var gy = 40; gy < canvas.height; gy += 40) {
      ctx.beginPath(); ctx.moveTo(0, gy); ctx.lineTo(canvas.width, gy); ctx.stroke();
    }
    for (var i = 1; i < trail.length; i++) {
      var a = i / trail.length;
      ctx.strokeStyle = "rgba(86,225,233," + (a * 0.75).toFixed(3) + ")";
      ctx.lineWidth = 1 + a * 2;
      ctx.beginPath();
      ctx.moveTo(trail[i - 1].x, trail[i - 1].y);
      ctx.lineTo(trail[i].x, trail[i].y);
      ctx.stroke();
    }
    ctx.strokeStyle = "#c7ceea";
    ctx.lineWidth = 4;
    ctx.lineCap = "round";
    ctx.beginPath(); ctx.moveTo(pos.px, pos.py); ctx.lineTo(pos.x1, pos.y1); ctx.lineTo(pos.x2, pos.y2); ctx.stroke();
    ctx.fillStyle = "#eef2ff";
    ctx.beginPath(); ctx.arc(pos.px, pos.py, 6, 0, Math.PI * 2); ctx.fill();
    var r1 = 13 + Math.sqrt(p.m1) * 5;
    var r2 = 13 + Math.sqrt(p.m2) * 5;
    ctx.fillStyle = "#7c8cff";
    ctx.beginPath(); ctx.arc(pos.x1, pos.y1, r1, 0, Math.PI * 2); ctx.fill();
    ctx.fillStyle = "#56e1e9";
    ctx.beginPath(); ctx.arc(pos.x2, pos.y2, r2, 0, Math.PI * 2); ctx.fill();
    ctx.fillStyle = "rgba(238,242,255,0.9)";
    ctx.font = "14px system-ui, sans-serif";
    ctx.fillText(JA ? "おもりをドラッグできます" : "Drag either bob", 18, 28);
  }
  function frame(now) {
    var elapsed = Math.min(0.05, (now - last) / 1000);
    last = now;
    if (!dragging) {
      accumulator += elapsed;
      var dt = 1 / 240;
      while (accumulator >= dt) { step(dt); accumulator -= dt; }
      var pos = positions();
      trail.push({ x: pos.x2, y: pos.y2 });
      if (trail.length > 650) trail.shift();
    }
    draw();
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
    var q = pointerPos(event);
    var pos = positions();
    var d1 = Math.hypot(q.x - pos.x1, q.y - pos.y1);
    var d2 = Math.hypot(q.x - pos.x2, q.y - pos.y2);
    if (Math.min(d1, d2) < 52) {
      dragging = d2 <= d1 ? 2 : 1;
      canvas.setPointerCapture(event.pointerId);
      moveDrag(event);
    }
  });
  function moveDrag(event) {
    if (!dragging) return;
    var q = pointerPos(event);
    var pos = positions();
    if (dragging === 1) state[0] = Math.atan2(q.x - pos.px, q.y - pos.py);
    else state[1] = Math.atan2(q.x - pos.x1, q.y - pos.y1);
    state[2] = 0; state[3] = 0;
    trail = [];
  }
  canvas.addEventListener("pointermove", moveDrag);
  function endDrag() { dragging = 0; last = performance.now(); }
  canvas.addEventListener("pointerup", endDrag);
  canvas.addEventListener("pointercancel", endDrag);

  document.getElementById("dp-reset").addEventListener("click", function () {
    state = [2.15, -0.35, 0, 0]; trail = [];
  });
  document.getElementById("dp-nudge").addEventListener("click", function () {
    state = [2.15 + 0.001, -0.35, 0, 0]; trail = [];
  });
  document.getElementById("dp-clear").addEventListener("click", function () { trail = []; });
  requestAnimationFrame(frame);
})();
</script>`;
  }
};
