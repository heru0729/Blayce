export default {
  slug: "projectile",
  section: "lab",
  title: { en: "Projectile Motion — BLAYCE Lab", ja: "放物運動 — BLAYCE実験室" },
  desc: {
    en: "Aim a projectile by angle and speed, predict its range, and try to hit the target.",
    ja: "角度と初速を調整して放物運動を予測し、的に当てる実験です。"
  },
  card: {
    en: "Aim, launch, and learn why 45 degrees flies farthest.",
    ja: "狙って発射。45°が一番遠くまで飛ぶ理由を確かめよう。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← 実験室に戻る" : "← Back to Lab"}</a></p>
<h1>${ja ? "放物運動" : "Projectile Motion"}</h1>
<p class="lead">${ja
      ? "角度と初速を決めて発射し、遠くの的に当ててみましょう。点線は空気抵抗のない理想的な予測軌道です。"
      : "Choose an angle and launch speed, then try to hit the distant target. The dotted line is the ideal trajectory without air resistance."}</p>

<style>
.pj-wrap{background:#0a0d16;border:1px solid #232a42;border-radius:16px;padding:14px;color:#eef2ff}
.pj-canvas{display:block;width:100%;max-width:820px;height:auto;margin:0 auto;background:#0a0d16;border-radius:12px;touch-action:manipulation}
.pj-readout{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:10px;margin-top:14px}
.pj-stat{background:#101527;border:1px solid #232a42;border-radius:12px;padding:11px 13px}
.pj-stat span{display:block;color:#96a0b5;font-size:.86rem;margin-bottom:4px}
.pj-stat strong{color:#56e1e9;font-size:1.14rem;font-variant-numeric:tabular-nums}
.pj-controls{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:12px;margin-top:12px}
.pj-control{background:#101527;border:1px solid #232a42;border-radius:12px;padding:10px 12px}
.pj-control label{display:flex;justify-content:space-between;gap:8px;color:#96a0b5;font-size:.92rem;margin-bottom:8px}
.pj-control output{color:#56e1e9;font-variant-numeric:tabular-nums;white-space:nowrap}
.pj-control input[type="range"]{width:100%;min-height:32px;accent-color:#7c8cff}
.pj-actions{display:flex;flex-wrap:wrap;gap:10px;margin-top:14px}
.pj-actions button{min-height:44px;padding:10px 20px;border-radius:999px;border:1px solid #39436b;background:#171e36;color:#eef2ff;font:inherit;cursor:pointer}
.pj-actions button.pj-launch{background:#7c8cff;border-color:#7c8cff;color:#fff;font-weight:700}
.pj-actions button:hover{border-color:#56e1e9}
.pj-result{min-height:1.6em;margin:12px 2px 0;color:#eef2ff;font-weight:700}
</style>

<div class="pj-wrap">
  <canvas id="pj-canvas" class="pj-canvas" width="820" height="480" aria-label="${ja ? "放物運動のシミュレーション" : "Projectile motion simulation"}"></canvas>
  <div class="pj-readout">
    <div class="pj-stat"><span>${ja ? "的までの距離" : "Target distance"}</span><strong id="pj-target">—</strong></div>
    <div class="pj-stat"><span>${ja ? "予測到達距離" : "Predicted range"}</span><strong id="pj-range">—</strong></div>
    <div class="pj-stat"><span>${ja ? "最高点" : "Maximum height"}</span><strong id="pj-height">—</strong></div>
    <div class="pj-stat"><span>${ja ? "滞空時間" : "Flight time"}</span><strong id="pj-time">—</strong></div>
  </div>
  <div class="pj-controls">
    <div class="pj-control"><label><span>${ja ? "発射角度" : "Launch angle"}</span><output id="pj-angle-out"></output></label>
      <input id="pj-angle" type="range" min="5" max="85" step="1" value="45"></div>
    <div class="pj-control"><label><span>${ja ? "初速" : "Launch speed"}</span><output id="pj-speed-out"></output></label>
      <input id="pj-speed" type="range" min="10" max="70" step="1" value="42"></div>
    <div class="pj-control"><label><span>${ja ? "重力" : "Gravity"}</span><output id="pj-gravity-out"></output></label>
      <input id="pj-gravity" type="range" min="1" max="25" step="0.1" value="9.8"></div>
  </div>
  <div class="pj-actions">
    <button id="pj-launch" class="pj-launch" type="button">${ja ? "発射" : "Launch"}</button>
    <button id="pj-new-target" type="button">${ja ? "的を変える" : "Move target"}</button>
  </div>
  <p id="pj-result" class="pj-result" aria-live="polite"></p>
</div>

<h2>${ja ? "仕組み・見どころ" : "How it works"}</h2>
${ja ? `
<p>放物運動は、水平方向と鉛直方向に分けて考えると見通しがよくなります。空気抵抗を無視すれば、水平方向の速度は変わらず、鉛直方向だけが重力で加速します。初速を v、角度を θ とすると、到達距離は R = v² sin(2θ) / g、最高点は H = (v sinθ)² / (2g)、滞空時間は T = 2v sinθ / g です。</p>
<p>到達距離の式にある sin(2θ) は θ = 45° で最大になるため、同じ初速では45°が最も遠くまで飛びます。また30°と60°のように、合計が90°になる角度同士では到達距離が同じになります。ただし最高点と滞空時間は違うので、軌跡の形を見比べると面白い発見があります。的に当てるには、角度だけでなく初速の2乗が効くことも重要です。初速を2倍にすると到達距離は4倍になります。</p>
<p>現実のボールには空気抵抗があり、速いほど強く減速するため、最適角度は45°より少し小さくなり、到達距離も短くなります。このページはまず理想化された物理を理解するための実験です。重力スライダーを月の1.6 m/s²にすると、同じ発射でもはるか遠くまで飛ぶことも試せます。</p>`
: `
<p>Projectile motion becomes clear when split into horizontal and vertical parts. Without air resistance, horizontal velocity stays constant while gravity accelerates only the vertical motion. For launch speed v and angle θ, range is R = v² sin(2θ) / g, maximum height is H = (v sinθ)² / (2g), and flight time is T = 2v sinθ / g.</p>
<p>The sin(2θ) term reaches its maximum at θ = 45°, so that angle gives the greatest range for a fixed speed. Angles that add to 90°, such as 30° and 60°, produce the same range, but their heights and flight times differ, so comparing the shapes is instructive. Speed matters even more: because range depends on v², doubling launch speed makes the projectile fly four times as far.</p>
<p>Real balls experience air resistance, which slows fast projectiles more strongly, reduces range, and shifts the best angle slightly below 45°. This page isolates the ideal physics first. Try lunar gravity, 1.6 m/s², to see how much farther the same launch travels.</p>`}
</div></section>

<script>
(function () {
  var JA = ${ja};
  var canvas = document.getElementById("pj-canvas");
  var ctx = canvas.getContext("2d");
  var angleInput = document.getElementById("pj-angle");
  var speedInput = document.getElementById("pj-speed");
  var gravityInput = document.getElementById("pj-gravity");
  var targetX = 120;
  var flying = false, landed = false;
  var x = 0, y = 0, vx = 0, vy = 0, flightElapsed = 0;
  var trail = [];
  var last = performance.now();

  function values() {
    return {
      angle: parseFloat(angleInput.value),
      speed: parseFloat(speedInput.value),
      gravity: parseFloat(gravityInput.value)
    };
  }
  function prediction() {
    var v = values();
    var rad = v.angle * Math.PI / 180;
    return {
      rad: rad,
      range: v.speed * v.speed * Math.sin(2 * rad) / v.gravity,
      height: Math.pow(v.speed * Math.sin(rad), 2) / (2 * v.gravity),
      time: 2 * v.speed * Math.sin(rad) / v.gravity
    };
  }
  function syncLabels() {
    var v = values(), p = prediction();
    document.getElementById("pj-angle-out").textContent = v.angle.toFixed(0) + "°";
    document.getElementById("pj-speed-out").textContent = v.speed.toFixed(0) + " m/s";
    document.getElementById("pj-gravity-out").textContent = v.gravity.toFixed(1) + " m/s²";
    document.getElementById("pj-target").textContent = targetX.toFixed(0) + " m";
    document.getElementById("pj-range").textContent = p.range.toFixed(1) + " m";
    document.getElementById("pj-height").textContent = p.height.toFixed(1) + " m";
    document.getElementById("pj-time").textContent = p.time.toFixed(2) + " s";
  }
  function layout() {
    var p = prediction();
    var worldWidth = Math.max(130, targetX + 35, p.range * 1.08);
    var worldHeight = Math.max(55, p.height * 1.22);
    var scale = Math.min(690 / worldWidth, 350 / worldHeight);
    return { originX: 62, groundY: 414, scale: scale, worldWidth: worldWidth };
  }
  function toScreen(wx, wy, lay) {
    return { x: lay.originX + wx * lay.scale, y: lay.groundY - wy * lay.scale };
  }
  function draw() {
    var v = values(), p = prediction(), lay = layout();
    ctx.clearRect(0, 0, canvas.width, canvas.height);
    var sky = ctx.createLinearGradient(0, 0, 0, canvas.height);
    sky.addColorStop(0, "#0a0d16");
    sky.addColorStop(1, "#111a30");
    ctx.fillStyle = sky;
    ctx.fillRect(0, 0, canvas.width, canvas.height);

    ctx.strokeStyle = "rgba(124,140,255,0.13)";
    ctx.lineWidth = 1;
    ctx.fillStyle = "rgba(150,160,181,0.85)";
    ctx.font = "12px system-ui, sans-serif";
    var stepMeters = lay.worldWidth > 260 ? 50 : 25;
    for (var gx = 0; gx <= lay.worldWidth; gx += stepMeters) {
      var sx = lay.originX + gx * lay.scale;
      if (sx > canvas.width - 8) break;
      ctx.beginPath(); ctx.moveTo(sx, 28); ctx.lineTo(sx, lay.groundY); ctx.stroke();
      ctx.fillText(gx + "m", sx - 12, lay.groundY + 22);
    }

    ctx.strokeStyle = "rgba(86,225,233,0.55)";
    ctx.lineWidth = 2;
    ctx.setLineDash([3, 8]);
    ctx.beginPath();
    for (var i = 0; i <= 80; i++) {
      var t = p.time * i / 80;
      var wx = v.speed * Math.cos(p.rad) * t;
      var wy = v.speed * Math.sin(p.rad) * t - 0.5 * v.gravity * t * t;
      var sp = toScreen(wx, Math.max(0, wy), lay);
      if (i === 0) ctx.moveTo(sp.x, sp.y); else ctx.lineTo(sp.x, sp.y);
    }
    ctx.stroke();
    ctx.setLineDash([]);

    if (trail.length > 1) {
      ctx.strokeStyle = "#56e1e9";
      ctx.lineWidth = 3;
      ctx.beginPath();
      trail.forEach(function (point, index) {
        var sp2 = toScreen(point.x, point.y, lay);
        if (index === 0) ctx.moveTo(sp2.x, sp2.y); else ctx.lineTo(sp2.x, sp2.y);
      });
      ctx.stroke();
    }

    ctx.fillStyle = "#1b2a1e";
    ctx.fillRect(0, lay.groundY, canvas.width, canvas.height - lay.groundY);
    ctx.strokeStyle = "#56e1e9";
    ctx.lineWidth = 2;
    ctx.beginPath(); ctx.moveTo(0, lay.groundY); ctx.lineTo(canvas.width, lay.groundY); ctx.stroke();

    var target = toScreen(targetX, 0, lay);
    var targetRadius = Math.max(13, 4 * lay.scale);
    ctx.strokeStyle = "#f5f7ff";
    ctx.lineWidth = 3;
    ctx.beginPath(); ctx.moveTo(target.x, lay.groundY); ctx.lineTo(target.x, lay.groundY - targetRadius * 1.7); ctx.stroke();
    ctx.fillStyle = "#ff5470";
    ctx.beginPath(); ctx.arc(target.x, lay.groundY - targetRadius * 1.7, targetRadius, 0, Math.PI * 2); ctx.fill();
    ctx.fillStyle = "#fff";
    ctx.beginPath(); ctx.arc(target.x, lay.groundY - targetRadius * 1.7, targetRadius * 0.58, 0, Math.PI * 2); ctx.fill();
    ctx.fillStyle = "#ff5470";
    ctx.beginPath(); ctx.arc(target.x, lay.groundY - targetRadius * 1.7, targetRadius * 0.25, 0, Math.PI * 2); ctx.fill();

    var cannon = toScreen(0, 0, lay);
    ctx.save();
    ctx.translate(cannon.x, cannon.y);
    ctx.rotate(-p.rad);
    ctx.fillStyle = "#7c8cff";
    ctx.fillRect(0, -8, 48, 16);
    ctx.restore();
    ctx.fillStyle = "#39436b";
    ctx.beginPath(); ctx.arc(cannon.x, cannon.y, 17, 0, Math.PI * 2); ctx.fill();

    var ball = toScreen(x, y, lay);
    ctx.fillStyle = "#ffd166";
    ctx.beginPath(); ctx.arc(ball.x, ball.y, 9, 0, Math.PI * 2); ctx.fill();
    ctx.fillStyle = "rgba(238,242,255,0.92)";
    ctx.font = "14px system-ui, sans-serif";
    ctx.fillText(JA ? "点線 = 予測軌道" : "Dotted line = predicted path", 18, 28);
  }
  function finish() {
    flying = false;
    landed = true;
    y = 0;
    var diff = x - targetX;
    var result = document.getElementById("pj-result");
    if (Math.abs(diff) <= 4) {
      result.textContent = JA
        ? "命中！ 着地点は " + x.toFixed(1) + " m、的との差は " + Math.abs(diff).toFixed(1) + " m でした。"
        : "Hit! It landed at " + x.toFixed(1) + " m, within " + Math.abs(diff).toFixed(1) + " m of the target.";
    } else if (diff < 0) {
      result.textContent = JA
        ? "手前に着地しました（" + x.toFixed(1) + " m）。あと " + Math.abs(diff).toFixed(1) + " m です。"
        : "Short: landed at " + x.toFixed(1) + " m, " + Math.abs(diff).toFixed(1) + " m before the target.";
    } else {
      result.textContent = JA
        ? "行き過ぎました（" + x.toFixed(1) + " m）。的を " + diff.toFixed(1) + " m 超えています。"
        : "Too far: landed at " + x.toFixed(1) + " m, " + diff.toFixed(1) + " m beyond the target.";
    }
  }
  function frame(now) {
    var elapsed = Math.min(0.05, (now - last) / 1000);
    last = now;
    if (flying) {
      var v = values(), p = prediction();
      var timeScale = Math.max(1, p.time / 3);
      var remaining = elapsed * timeScale;
      var dt = 1 / 480;
      while (remaining > 0 && flying) {
        var h = Math.min(dt, remaining);
        vy -= v.gravity * h;
        x += vx * h;
        y += vy * h;
        flightElapsed += h;
        remaining -= h;
        if (y <= 0 && flightElapsed > 0.05) finish();
      }
      trail.push({ x: x, y: Math.max(0, y) });
      if (trail.length > 500) trail.shift();
    }
    draw();
    requestAnimationFrame(frame);
  }
  function launch() {
    var v = values(), p = prediction();
    x = 0; y = 0;
    vx = v.speed * Math.cos(p.rad);
    vy = v.speed * Math.sin(p.rad);
    flightElapsed = 0;
    trail = [{ x: 0, y: 0 }];
    flying = true;
    landed = false;
    document.getElementById("pj-result").textContent = JA ? "発射！" : "Launched!";
  }
  function newTarget() {
    targetX = Math.round(45 + Math.random() * 145);
    flying = false; landed = false; x = 0; y = 0; trail = [];
    document.getElementById("pj-result").textContent = "";
    syncLabels();
  }
  [angleInput, speedInput, gravityInput].forEach(function (input) {
    input.addEventListener("input", syncLabels);
  });
  document.getElementById("pj-launch").addEventListener("click", launch);
  document.getElementById("pj-new-target").addEventListener("click", newTarget);
  newTarget();
  requestAnimationFrame(frame);
})();
</script>`;
  }
};
