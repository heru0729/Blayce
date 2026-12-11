export default {
  slug: "collision",
  section: "lab",
  title: { en: "Collisions & Momentum — BLAYCE Lab", ja: "衝突と運動量保存 — BLAYCE実験室" },
  desc: {
    en: "Bouncing balls with adjustable restitution: watch total momentum and kinetic energy update live as collisions conserve (or lose) energy.",
    ja: "反発係数を変えられるボール衝突シミュレーション。運動量と運動エネルギーの合計がリアルタイムにどう変わるか観察できます。"
  },
  card: {
    en: "Collide balls and check whether momentum and energy are conserved.",
    ja: "ボールをぶつけて、運動量とエネルギーの保存を確かめよう。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← 実験室に戻る" : "← Back to Lab"}</a></p>
<h1>${ja ? "衝突と運動量保存" : "Collisions &amp; Momentum"}</h1>
<p class="lead">${ja
      ? "箱の中でボールが跳ね回ります。反発係数を変えると、衝突で運動エネルギーがどれだけ失われるかが変わります。運動量とエネルギーの合計を下に表示しています。"
      : "Balls bounce inside a box. Change the restitution to control how much kinetic energy collisions lose, and watch the totals below."}</p>
<style>
.co-wrap{max-width:760px;margin:0 auto}
.co-canvas{display:block;width:100%;height:auto;background:#0a0d16;border:1px solid #232a3d;border-radius:12px;touch-action:none;cursor:pointer}
.co-controls{display:flex;flex-wrap:wrap;gap:10px 18px;align-items:center;margin:16px 0}
.co-btn{min-height:44px;padding:8px 18px;border-radius:10px;border:1px solid #39415e;background:#141a2c;color:#eef2ff;font-size:15px;cursor:pointer}
.co-btn:hover{border-color:#7c8cff}
.co-ctl{display:flex;align-items:center;gap:10px;color:#eef2ff;font-size:15px}
.co-ctl input[type=range]{width:160px;height:32px;accent-color:#56e1e9}
.co-val{color:#56e1e9;font-variant-numeric:tabular-nums}
.co-stats{display:flex;flex-wrap:wrap;gap:10px 26px;background:#10141f;border:1px solid #232a3d;border-radius:12px;padding:14px 18px;color:#eef2ff;font-size:15px;font-variant-numeric:tabular-nums}
.co-stats b{color:#56e1e9;font-weight:600}
.co-note{color:#96a0b5;font-size:14px}
</style>
<div class="co-wrap">
<canvas id="co-canvas" class="co-canvas" width="720" height="460"></canvas>
<div class="co-controls">
  <label class="co-ctl">${ja ? "反発係数 e" : "Restitution e"}
    <input id="co-rest" type="range" min="0" max="100" step="1" value="100">
    <span class="co-val" id="co-rest-val">1.00</span>
  </label>
  <button class="co-btn" id="co-add" type="button">${ja ? "ボールを追加" : "Add ball"}</button>
  <button class="co-btn" id="co-reset" type="button">${ja ? "リセット" : "Reset"}</button>
  <button class="co-btn" id="co-pause" type="button">${ja ? "一時停止" : "Pause"}</button>
</div>
<div class="co-stats">
  <span>${ja ? "運動量 px" : "Momentum px"}: <b id="co-px">0</b></span>
  <span>${ja ? "運動量 py" : "Momentum py"}: <b id="co-py">0</b></span>
  <span>${ja ? "運動エネルギー合計" : "Total kinetic energy"}: <b id="co-ke">0</b></span>
  <span>${ja ? "ボールの数" : "Balls"}: <b id="co-n">0</b></span>
</div>
<p class="co-note">${ja
      ? "画面をタップ（クリック）すると、その場所にボールが追加されます。ボールの数字は質量です。重いボールほど大きく描かれます。"
      : "Tap or click the canvas to add a ball there. The number on each ball is its mass; heavier balls are drawn larger."}</p>
</div>
<h2>${ja ? "仕組み・見どころ" : "How it works"}</h2>
${ja ? `
<p>運動量は「質量 × 速度」で定義され、向きを持つ量（ベクトル）です。ボール同士がぶつかると、互いに等しく逆向きの力積（インパルス）を及ぼし合うため、一方が失った運動量はもう一方がそのまま受け取ります。そのため、外からの力が働かない限り、運動量の合計は衝突の前後で変わりません。これが運動量保存則です。ただし壁との衝突では壁から力積を受けるので、箱全体では運動量は変化します。壁にぶつかるたびに px や py が跳ねるのを見てみてください。</p>
<p>運動エネルギーは ½mv² で、向きを持たない量です。反発係数 e = 1 の完全弾性衝突では運動エネルギーも保存されますが、e が 1 より小さいと衝突のたびにエネルギーの一部が熱や音に変わって失われます。e を 0.8 程度に下げると、合計エネルギーが階段状に減っていくのが分かります。e = 0 では、ぶつかったボール同士がくっついて同じ速度で進む完全非弾性衝突に近づきます。</p>
<p>質量の違うボール同士では、軽いボールが跳ね返され、重いボールはあまり速度を変えません。運動量が等しくやり取りされても、速度の変化は質量に反比例するためです（Δv = 力積 / m）。</p>` : `
<p>Momentum is mass times velocity, and it is a vector — direction matters. When two balls collide they exchange equal and opposite impulses, so whatever momentum one loses, the other gains. With no external forces, total momentum is conserved. The walls, however, do exert impulses, so watch px and py jump whenever a ball hits a wall.</p>
<p>Kinetic energy, ½mv², has no direction. In a perfectly elastic collision (restitution e = 1) it is conserved too, but for e below 1 each collision converts some energy into heat and sound. Lower e to about 0.8 and watch the total energy step downward. At e = 0 the collision is perfectly inelastic: balls stick together and move with a common velocity.</p>
<p>When masses differ, the light ball bounces away while the heavy one barely changes speed. The impulse is shared equally, but velocity change is inversely proportional to mass (Δv = impulse / m).</p>`}
</div></section>
<script>
(function () {
  var JA = ${ja};
  var canvas = document.getElementById("co-canvas");
  var ctx = canvas.getContext("2d");
  var W = canvas.width, H = canvas.height;
  var balls = [];
  var restitution = 1;
  var running = true;
  var colors = ["#56e1e9", "#7c8cff", "#ffd166", "#ff8fab", "#95d5b2", "#f4a261", "#cdb4db", "#90e0ef"];
  var colorIdx = 0;
  var restInput = document.getElementById("co-rest");
  var restVal = document.getElementById("co-rest-val");
  var pauseBtn = document.getElementById("co-pause");

  function addBall(x, y) {
    var m = 1 + Math.floor(Math.random() * 5);
    var angle = Math.random() * Math.PI * 2;
    var speed = 90 + Math.random() * 160;
    balls.push({
      x: x, y: y,
      vx: Math.cos(angle) * speed,
      vy: Math.sin(angle) * speed,
      m: m,
      r: 12 + m * 4,
      color: colors[colorIdx % colors.length]
    });
    colorIdx++;
  }
  function reset() {
    balls = []; colorIdx = 0;
    for (var i = 0; i < 8; i++) {
      addBall(80 + Math.random() * (W - 160), 70 + Math.random() * (H - 140));
    }
  }
  restInput.addEventListener("input", function () {
    restitution = Number(restInput.value) / 100;
    restVal.textContent = restitution.toFixed(2);
  });
  document.getElementById("co-add").addEventListener("click", function () {
    if (balls.length < 60) addBall(80 + Math.random() * (W - 160), 70 + Math.random() * (H - 140));
  });
  document.getElementById("co-reset").addEventListener("click", reset);
  pauseBtn.addEventListener("click", function () {
    running = !running;
    pauseBtn.textContent = running ? (JA ? "一時停止" : "Pause") : (JA ? "再生" : "Play");
  });
  canvas.addEventListener("pointerdown", function (e) {
    var r = canvas.getBoundingClientRect();
    var x = (e.clientX - r.left) * W / r.width;
    var y = (e.clientY - r.top) * H / r.height;
    if (balls.length < 60) addBall(x, y);
  });

  function step(dt) {
    var i, j, b;
    for (i = 0; i < balls.length; i++) {
      b = balls[i];
      b.x += b.vx * dt;
      b.y += b.vy * dt;
      if (b.x < b.r) { b.x = b.r; b.vx = Math.abs(b.vx) * restitution; }
      if (b.x > W - b.r) { b.x = W - b.r; b.vx = -Math.abs(b.vx) * restitution; }
      if (b.y < b.r) { b.y = b.r; b.vy = Math.abs(b.vy) * restitution; }
      if (b.y > H - b.r) { b.y = H - b.r; b.vy = -Math.abs(b.vy) * restitution; }
    }
    for (i = 0; i < balls.length; i++) {
      for (j = i + 1; j < balls.length; j++) {
        var a = balls[i], c = balls[j];
        var dx = c.x - a.x, dy = c.y - a.y;
        var dist = Math.hypot(dx, dy);
        var minDist = a.r + c.r;
        if (dist > 0 && dist < minDist) {
          var nx = dx / dist, ny = dy / dist;
          var overlap = minDist - dist;
          var totalInv = 1 / a.m + 1 / c.m;
          a.x -= nx * overlap * (1 / a.m) / totalInv;
          a.y -= ny * overlap * (1 / a.m) / totalInv;
          c.x += nx * overlap * (1 / c.m) / totalInv;
          c.y += ny * overlap * (1 / c.m) / totalInv;
          var rvx = c.vx - a.vx, rvy = c.vy - a.vy;
          var vn = rvx * nx + rvy * ny;
          if (vn < 0) {
            var impulse = -(1 + restitution) * vn / totalInv;
            a.vx -= impulse * nx / a.m;
            a.vy -= impulse * ny / a.m;
            c.vx += impulse * nx / c.m;
            c.vy += impulse * ny / c.m;
          }
        }
      }
    }
  }

  function updateStats() {
    var px = 0, py = 0, ke = 0;
    for (var i = 0; i < balls.length; i++) {
      var b = balls[i];
      px += b.m * b.vx;
      py += b.m * b.vy;
      ke += 0.5 * b.m * (b.vx * b.vx + b.vy * b.vy);
    }
    document.getElementById("co-px").textContent = Math.round(px);
    document.getElementById("co-py").textContent = Math.round(py);
    document.getElementById("co-ke").textContent = Math.round(ke / 1000) + " k";
    document.getElementById("co-n").textContent = balls.length;
  }

  var last = 0;
  function frame(t) {
    if (!last) last = t;
    var dt = Math.min(0.033, (t - last) / 1000);
    last = t;
    if (running) {
      var sub = 4;
      for (var s = 0; s < sub; s++) step(dt / sub);
    }
    ctx.fillStyle = "#0a0d16";
    ctx.fillRect(0, 0, W, H);
    ctx.strokeStyle = "#232a3d";
    ctx.lineWidth = 2;
    ctx.strokeRect(1, 1, W - 2, H - 2);
    for (var i = 0; i < balls.length; i++) {
      var b = balls[i];
      ctx.beginPath();
      ctx.arc(b.x, b.y, b.r, 0, Math.PI * 2);
      ctx.fillStyle = b.color;
      ctx.globalAlpha = 0.85;
      ctx.fill();
      ctx.globalAlpha = 1;
      ctx.fillStyle = "#06070c";
      ctx.font = "bold 14px sans-serif";
      ctx.textAlign = "center";
      ctx.textBaseline = "middle";
      ctx.fillText(String(b.m), b.x, b.y);
    }
    updateStats();
    requestAnimationFrame(frame);
  }
  reset();
  requestAnimationFrame(frame);
})();
</script>`;
  }
};
