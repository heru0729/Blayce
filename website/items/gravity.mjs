export default {
  slug: "gravity",
  section: "lab",
  title: { en: "Gravity Simulator — BLAYCE Lab", ja: "重力シミュレーション — BLAYCE実験室" },
  desc: {
    en: "Launch planets with a drag and watch orbits form under mutual gravity. Includes binary, three-body and solar-system presets.",
    ja: "ドラッグで惑星を打ち出して、互いの重力で形作られる軌道を観察。二体・三体・太陽系風のプリセット付き。"
  },
  card: {
    en: "Fling planets into space and watch gravity choreograph their orbits.",
    ja: "惑星を打ち出して、重力が描く軌道を眺めよう。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← 実験室に戻る" : "← Back to Lab"}</a></p>
<h1>${ja ? "重力シミュレーション" : "Gravity Simulator"}</h1>
<p class="lead">${ja
      ? "画面をドラッグして離すと、その方向と速さで惑星が打ち出されます。惑星同士は互いに引き合い、軌道を描きます。"
      : "Drag on the canvas and release to launch a planet with that velocity. Every planet pulls on every other, and orbits emerge."}</p>
<style>
.gr-wrap{max-width:780px;margin:0 auto}
.gr-canvas{display:block;width:100%;height:auto;background:#0a0d16;border:1px solid #232a3d;border-radius:12px;touch-action:none;cursor:crosshair}
.gr-controls{display:flex;flex-wrap:wrap;gap:10px 18px;align-items:center;margin:16px 0}
.gr-btn{min-height:44px;padding:8px 18px;border-radius:10px;border:1px solid #39415e;background:#141a2c;color:#eef2ff;font-size:15px;cursor:pointer}
.gr-btn:hover{border-color:#7c8cff}
.gr-ctl{display:flex;align-items:center;gap:10px;color:#eef2ff;font-size:15px}
.gr-ctl input[type=range]{width:150px;height:32px;accent-color:#56e1e9}
.gr-val{color:#56e1e9;font-variant-numeric:tabular-nums}
.gr-note{color:#96a0b5;font-size:14px}
</style>
<div class="gr-wrap">
<canvas id="gr-canvas" class="gr-canvas" width="760" height="540"></canvas>
<div class="gr-controls">
  <button class="gr-btn" id="gr-binary" type="button">${ja ? "二体" : "Binary"}</button>
  <button class="gr-btn" id="gr-three" type="button">${ja ? "三体（8の字）" : "Three-body (figure-8)"}</button>
  <button class="gr-btn" id="gr-solar" type="button">${ja ? "太陽系風" : "Solar system"}</button>
  <button class="gr-btn" id="gr-clear" type="button">${ja ? "全消去" : "Clear"}</button>
  <button class="gr-btn" id="gr-pause" type="button">${ja ? "一時停止" : "Pause"}</button>
  <label class="gr-ctl">${ja ? "新しい惑星の質量" : "New planet mass"}
    <input id="gr-mass" type="range" min="1" max="60" step="1" value="8">
    <span class="gr-val" id="gr-mass-val">8</span>
  </label>
</div>
<p class="gr-note" id="gr-count"></p>
</div>
<h2>${ja ? "仕組み・見どころ" : "How it works"}</h2>
${ja ? `
<p>このシミュレーションでは、すべての惑星がニュートンの万有引力の法則 F = G·m1·m2 / r² に従って互いに引き合います。各惑星について他のすべての惑星からの力を合計し、加速度を求めて少しずつ位置を更新しています（数値積分）。惑星が増えるほど計算量は二乗で増える、いわゆるN体問題です。</p>
<p>二体問題には解析的な解があり、軌道は楕円・放物線・双曲線のいずれかになります。一方、三体以上では一般に解がなく、初期条件をわずかに変えただけで未来が大きく変わる「カオス」な振る舞いをします。プリセットの「8の字」は、3つの天体が同じ8の字軌道を追いかけ合う、1993年に発見された珍しい周期解です。</p>
<p>太陽系風プリセットでは、中心の重い星の周りを惑星がほぼ円軌道で回ります。円軌道の速さは v = √(GM/r) で決まるので、外側の惑星ほどゆっくり回ります。そこへ新しい惑星を打ち込んで、系がどう乱れるか試してみてください。</p>` : `
<p>Every planet attracts every other with Newton's law of gravitation, F = G·m1·m2 / r². For each body we sum the forces from all others, derive the acceleration, and advance positions in small steps — numerical integration of the N-body problem, whose cost grows with the square of the number of bodies.</p>
<p>The two-body problem has an exact solution: orbits are ellipses, parabolas, or hyperbolas. With three or more bodies there is generally no closed-form solution, and tiny changes in initial conditions lead to wildly different futures — chaos. The figure-8 preset is a rare periodic solution found in 1993, where three equal bodies chase each other along the same figure-eight path.</p>
<p>In the solar-system preset, planets circle a heavy central star. Circular-orbit speed follows v = √(GM/r), so outer planets move more slowly. Try launching an extra planet into the system and watch it stir things up.</p>`}
</div></section>
<script>
(function () {
  var JA = ${ja};
  var canvas = document.getElementById("gr-canvas");
  var ctx = canvas.getContext("2d");
  var W = canvas.width, H = canvas.height;
  var G = 900;
  var SOFT = 36;
  var bodies = [];
  var running = true;
  var drag = null;
  var colors = ["#56e1e9", "#7c8cff", "#ffd166", "#ff8fab", "#95d5b2", "#f4a261", "#cdb4db", "#90e0ef"];
  var colorIdx = 0;
  var massInput = document.getElementById("gr-mass");
  var massVal = document.getElementById("gr-mass-val");
  var countEl = document.getElementById("gr-count");
  var pauseBtn = document.getElementById("gr-pause");

  function addBody(x, y, vx, vy, m) {
    bodies.push({
      x: x, y: y, vx: vx, vy: vy, m: m,
      r: Math.max(3, Math.cbrt(m) * 2.6),
      color: colors[colorIdx % colors.length],
      trail: []
    });
    colorIdx++;
  }
  function updateCount() {
    countEl.textContent = JA
      ? "惑星の数: " + bodies.length + "（ドラッグで追加。速く引くほど速く打ち出されます）"
      : "Planets: " + bodies.length + " (drag to add; longer drag = faster launch)";
  }
  function presetBinary() {
    bodies = []; colorIdx = 0;
    var d = 130, m = 40;
    var v = Math.sqrt(G * m / (4 * d)) * 1.0;
    addBody(W / 2 - d, H / 2, 0, -v * 2, m);
    addBody(W / 2 + d, H / 2, 0, v * 2, m);
    updateCount();
  }
  function presetThree() {
    bodies = []; colorIdx = 0;
    var scale = 150;
    var m = 30;
    var p = [
      { x: 0.97000436, y: -0.24308753 },
      { x: -0.97000436, y: 0.24308753 },
      { x: 0, y: 0 }
    ];
    var v3 = { x: 0.93240737, y: 0.86473146 };
    var vs = [
      { x: -v3.x / 2, y: -v3.y / 2 },
      { x: -v3.x / 2, y: -v3.y / 2 },
      { x: v3.x, y: v3.y }
    ];
    var vScale = Math.sqrt(G * m / scale) * 0.92;
    for (var i = 0; i < 3; i++) {
      addBody(W / 2 + p[i].x * scale, H / 2 + p[i].y * scale,
        vs[i].x * vScale, vs[i].y * vScale, m);
    }
    updateCount();
  }
  function presetSolar() {
    bodies = []; colorIdx = 0;
    var M = 900;
    addBody(W / 2, H / 2, 0, 0, M);
    bodies[0].color = "#ffd166";
    bodies[0].r = 16;
    var radii = [80, 125, 175, 230];
    var masses = [2, 4, 3, 6];
    for (var i = 0; i < radii.length; i++) {
      var r = radii[i];
      var v = Math.sqrt(G * M / r);
      var a = i * 1.7;
      addBody(W / 2 + Math.cos(a) * r, H / 2 + Math.sin(a) * r,
        -Math.sin(a) * v, Math.cos(a) * v, masses[i]);
    }
    updateCount();
  }

  document.getElementById("gr-binary").addEventListener("click", presetBinary);
  document.getElementById("gr-three").addEventListener("click", presetThree);
  document.getElementById("gr-solar").addEventListener("click", presetSolar);
  document.getElementById("gr-clear").addEventListener("click", function () {
    bodies = []; updateCount();
  });
  pauseBtn.addEventListener("click", function () {
    running = !running;
    pauseBtn.textContent = running ? (JA ? "一時停止" : "Pause") : (JA ? "再生" : "Play");
  });
  massInput.addEventListener("input", function () {
    massVal.textContent = massInput.value;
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
    drag = { x0: p.x, y0: p.y, x1: p.x, y1: p.y };
    canvas.setPointerCapture(e.pointerId);
  });
  canvas.addEventListener("pointermove", function (e) {
    if (!drag) return;
    var p = toCanvas(e);
    drag.x1 = p.x; drag.y1 = p.y;
  });
  canvas.addEventListener("pointerup", function () {
    if (!drag) return;
    var vx = (drag.x1 - drag.x0) * 0.9;
    var vy = (drag.y1 - drag.y0) * 0.9;
    addBody(drag.x0, drag.y0, vx, vy, Number(massInput.value));
    drag = null;
    updateCount();
  });
  canvas.addEventListener("pointercancel", function () { drag = null; });

  function step(dt) {
    var n = bodies.length;
    var ax = new Array(n), ay = new Array(n);
    for (var i = 0; i < n; i++) { ax[i] = 0; ay[i] = 0; }
    for (var a = 0; a < n; a++) {
      for (var b = a + 1; b < n; b++) {
        var dx = bodies[b].x - bodies[a].x;
        var dy = bodies[b].y - bodies[a].y;
        var d2 = dx * dx + dy * dy + SOFT;
        var inv = 1 / (d2 * Math.sqrt(d2));
        var s = G * inv;
        ax[a] += s * bodies[b].m * dx;
        ay[a] += s * bodies[b].m * dy;
        ax[b] -= s * bodies[a].m * dx;
        ay[b] -= s * bodies[a].m * dy;
      }
    }
    for (var k = 0; k < n; k++) {
      bodies[k].vx += ax[k] * dt;
      bodies[k].vy += ay[k] * dt;
      bodies[k].x += bodies[k].vx * dt;
      bodies[k].y += bodies[k].vy * dt;
    }
  }

  var last = 0;
  function frame(t) {
    if (!last) last = t;
    var dt = Math.min(0.033, (t - last) / 1000);
    last = t;
    if (running) {
      var sub = 6;
      for (var s = 0; s < sub; s++) step(dt / sub);
      for (var i = 0; i < bodies.length; i++) {
        var b = bodies[i];
        b.trail.push({ x: b.x, y: b.y });
        if (b.trail.length > 220) b.trail.shift();
      }
      bodies = bodies.filter(function (b) {
        return b.x > -600 && b.x < W + 600 && b.y > -600 && b.y < H + 600;
      });
    }
    ctx.fillStyle = "#0a0d16";
    ctx.fillRect(0, 0, W, H);
    for (var j = 0; j < bodies.length; j++) {
      var bd = bodies[j];
      if (bd.trail.length > 1) {
        ctx.beginPath();
        ctx.moveTo(bd.trail[0].x, bd.trail[0].y);
        for (var q = 1; q < bd.trail.length; q++) ctx.lineTo(bd.trail[q].x, bd.trail[q].y);
        ctx.strokeStyle = bd.color;
        ctx.globalAlpha = 0.35;
        ctx.lineWidth = 1.5;
        ctx.stroke();
        ctx.globalAlpha = 1;
      }
      ctx.beginPath();
      ctx.arc(bd.x, bd.y, bd.r, 0, Math.PI * 2);
      ctx.fillStyle = bd.color;
      ctx.fill();
    }
    if (drag) {
      ctx.beginPath();
      ctx.arc(drag.x0, drag.y0, Math.max(3, Math.cbrt(Number(massInput.value)) * 2.6), 0, Math.PI * 2);
      ctx.fillStyle = "#eef2ff";
      ctx.fill();
      ctx.beginPath();
      ctx.moveTo(drag.x0, drag.y0);
      ctx.lineTo(drag.x1, drag.y1);
      ctx.strokeStyle = "#56e1e9";
      ctx.lineWidth = 2;
      ctx.stroke();
    }
    requestAnimationFrame(frame);
  }
  presetSolar();
  requestAnimationFrame(frame);
})();
</script>`;
  }
};
