export default {
  slug: "flappy",
  section: "games",
  title: { en: "Flappy — BLAYCE Games", ja: "フラッピー風 — BLAYCEゲーム" },
  desc: {
    en: "Tap to flap and dodge the pipes in this simple browser arcade game.",
    ja: "タップで羽ばたいてパイプをよける、シンプルなブラウザアーケードゲームです。"
  },
  card: {
    en: "Tap, flap, and thread the gaps between the pipes.",
    ja: "タップで羽ばたき、パイプの隙間をくぐり抜けよう。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← ゲーム一覧に戻る" : "← Back to Games"}</a></p>
<h1>${ja ? "フラッピー風" : "Flappy"}</h1>
<p class="lead">${ja
      ? "タップ（またはスペースキー）で鳥を羽ばたかせ、パイプの隙間をくぐり抜けるゲームです。どこまで進めるか挑戦してみましょう。"
      : "Tap (or press Space) to flap the bird and slip through the gaps between the pipes. How far can you get?"}</p>

<style>
.fl-wrap{max-width:440px;margin:0 auto;text-align:center}
.fl-hud{display:flex;justify-content:space-between;gap:12px;margin:12px 0;color:#96a0b5;font-size:15px}
.fl-hud b{color:#eef2ff;font-size:20px}
.fl-canvas{display:block;width:100%;max-width:400px;height:auto;margin:0 auto;background:#0a0d16;border:1px solid #232842;border-radius:12px;touch-action:none;cursor:pointer}
.fl-btn{min-height:44px;padding:10px 28px;margin-top:14px;background:#7c8cff;color:#06070c;border:none;border-radius:10px;font-size:16px;font-weight:700;cursor:pointer}
.fl-btn:hover{background:#56e1e9}
.fl-msg{min-height:24px;margin-top:10px;color:#56e1e9;font-size:15px}
</style>

<div class="fl-wrap">
  <div class="fl-hud">
    <span>${ja ? "スコア" : "Score"} <b id="fl-score">0</b></span>
    <span>${ja ? "ベスト" : "Best"} <b id="fl-best">0</b></span>
  </div>
  <canvas id="fl-cv" class="fl-canvas" width="400" height="520"></canvas>
  <div class="fl-msg" id="fl-msg">${ja ? "タップ / クリック / スペースでスタート" : "Tap, click, or press Space to start"}</div>
  <button class="fl-btn" id="fl-restart" type="button">${ja ? "リスタート" : "Restart"}</button>
</div>

<h2>${ja ? "遊び方" : "How to play"}</h2>
<ul>
  <li>${ja ? "画面をタップ・クリック、またはスペースキーを押すと鳥が羽ばたいて上昇します。" : "Tap, click, or press Space and the bird flaps upward."}</li>
  <li>${ja ? "何もしないと重力で落下します。パイプや地面、天井にぶつかるとゲームオーバーです。" : "Gravity pulls the bird down. Hitting a pipe, the ground, or the ceiling ends the game."}</li>
  <li>${ja ? "パイプを1組くぐるごとに1点。ベストスコアはこのブラウザに保存されます。" : "Each pipe pair you pass scores 1 point. Your best score is saved in this browser."}</li>
</ul>

<script>
(function () {
  var JA = ${ja};
  var cv = document.getElementById("fl-cv");
  var ctx = cv.getContext("2d");
  var scoreEl = document.getElementById("fl-score");
  var bestEl = document.getElementById("fl-best");
  var msgEl = document.getElementById("fl-msg");
  var W = 400, H = 520;
  var GRAV = 0.45, FLAP = -8.2, SPEED = 2.6;
  var PIPE_W = 68, GAP = 138, PIPE_DIST = 215;
  var bird, pipes, score, state, frame, wingT;
  var best = 0;
  try {
    var saved = parseInt(localStorage.getItem("blayce-flappy-best") || "0", 10);
    if (Number.isFinite(saved) && saved > 0) best = saved;
  } catch (e) { best = 0; }
  bestEl.textContent = String(best);

  function reset() {
    bird = { x: 92, y: H / 2, vy: 0, r: 15 };
    pipes = [];
    score = 0;
    frame = 0;
    wingT = 0;
    state = "ready";
    scoreEl.textContent = "0";
    msgEl.textContent = JA ? "タップ / クリック / スペースでスタート" : "Tap, click, or press Space to start";
    draw();
  }

  function spawnPipe(x) {
    var margin = 70;
    var gapY = margin + Math.random() * (H - margin * 2 - GAP);
    pipes.push({ x: x, gapY: gapY, passed: false });
  }

  function flap() {
    if (state === "ready") {
      state = "playing";
      msgEl.textContent = "";
      spawnPipe(W + 60);
    }
    if (state === "playing") {
      bird.vy = FLAP;
      wingT = 8;
    } else if (state === "over") {
      reset();
    }
  }

  function gameOver() {
    state = "over";
    if (score > best) {
      best = score;
      bestEl.textContent = String(best);
      try { localStorage.setItem("blayce-flappy-best", String(best)); } catch (e) {}
    }
    msgEl.textContent = JA
      ? "ゲームオーバー！ スコア " + score + " — タップでリトライ"
      : "Game over! Score " + score + " — tap to retry";
    draw();
  }

  function update() {
    if (state !== "playing") return;
    frame++;
    bird.vy += GRAV;
    bird.y += bird.vy;
    if (wingT > 0) wingT--;
    var last = pipes[pipes.length - 1];
    if (last && last.x < W - PIPE_DIST + 60) spawnPipe(last.x + PIPE_DIST);
    for (var i = 0; i < pipes.length; i++) {
      var p = pipes[i];
      p.x -= SPEED;
      if (!p.passed && p.x + PIPE_W < bird.x - bird.r) {
        p.passed = true;
        score++;
        scoreEl.textContent = String(score);
      }
      var inX = bird.x + bird.r > p.x && bird.x - bird.r < p.x + PIPE_W;
      var inGap = bird.y - bird.r > p.gapY && bird.y + bird.r < p.gapY + GAP;
      if (inX && !inGap) { gameOver(); return; }
    }
    pipes = pipes.filter(function (p) { return p.x + PIPE_W > -10; });
    if (bird.y + bird.r >= H || bird.y - bird.r <= 0) {
      bird.y = Math.max(bird.r, Math.min(H - bird.r, bird.y));
      gameOver();
      return;
    }
    draw();
  }

  function drawBird() {
    var tilt = Math.max(-0.45, Math.min(1.1, bird.vy * 0.06));
    ctx.save();
    ctx.translate(bird.x, bird.y);
    ctx.rotate(tilt);
    // body
    ctx.beginPath();
    ctx.arc(0, 0, bird.r, 0, Math.PI * 2);
    ctx.fillStyle = "#ffd94d";
    ctx.fill();
    ctx.lineWidth = 2;
    ctx.strokeStyle = "#b8860b";
    ctx.stroke();
    // belly
    ctx.beginPath();
    ctx.ellipse(3, 6, 9, 6, 0, 0, Math.PI * 2);
    ctx.fillStyle = "#fff3c4";
    ctx.fill();
    // wing (flaps up briefly after a tap)
    var wingY = wingT > 0 ? -6 : 2;
    ctx.beginPath();
    ctx.ellipse(-5, wingY, 9, 5.5, -0.5, 0, Math.PI * 2);
    ctx.fillStyle = "#f5a623";
    ctx.fill();
    ctx.strokeStyle = "#b8860b";
    ctx.stroke();
    // tail
    ctx.beginPath();
    ctx.moveTo(-13, -2);
    ctx.lineTo(-21, -7);
    ctx.lineTo(-19, 3);
    ctx.closePath();
    ctx.fillStyle = "#f5a623";
    ctx.fill();
    // beak
    ctx.beginPath();
    ctx.moveTo(12, -2);
    ctx.lineTo(21, 1);
    ctx.lineTo(12, 5);
    ctx.closePath();
    ctx.fillStyle = "#ff7b3d";
    ctx.fill();
    // eye
    ctx.beginPath();
    ctx.arc(6, -5, 4.6, 0, Math.PI * 2);
    ctx.fillStyle = "#ffffff";
    ctx.fill();
    ctx.beginPath();
    ctx.arc(7.5, -5, 2.3, 0, Math.PI * 2);
    ctx.fillStyle = "#1a1a2e";
    ctx.fill();
    ctx.restore();
  }

  function draw() {
    ctx.clearRect(0, 0, W, H);
    var grad = ctx.createLinearGradient(0, 0, 0, H);
    grad.addColorStop(0, "#0d1230");
    grad.addColorStop(1, "#0a0d16");
    ctx.fillStyle = grad;
    ctx.fillRect(0, 0, W, H);
    // stars
    ctx.fillStyle = "rgba(238,242,255,0.5)";
    for (var s = 0; s < 40; s++) {
      var sx = (s * 97 + 31) % W;
      var sy = (s * 61 + 17) % H;
      ctx.fillRect(sx, sy, 2, 2);
    }
    // pipes
    for (var i = 0; i < pipes.length; i++) {
      var p = pipes[i];
      ctx.fillStyle = "#2fae5f";
      ctx.strokeStyle = "#1c6b3a";
      ctx.lineWidth = 2;
      ctx.fillRect(p.x, 0, PIPE_W, p.gapY);
      ctx.strokeRect(p.x, -2, PIPE_W, p.gapY + 2);
      ctx.fillRect(p.x, p.gapY + GAP, PIPE_W, H - p.gapY - GAP);
      ctx.strokeRect(p.x, p.gapY + GAP, PIPE_W, H - p.gapY - GAP + 2);
      ctx.fillStyle = "#37c96e";
      ctx.fillRect(p.x - 3, p.gapY - 26, PIPE_W + 6, 26);
      ctx.strokeRect(p.x - 3, p.gapY - 26, PIPE_W + 6, 26);
      ctx.fillRect(p.x - 3, p.gapY + GAP, PIPE_W + 6, 26);
      ctx.strokeRect(p.x - 3, p.gapY + GAP, PIPE_W + 6, 26);
    }
    drawBird();
    if (state === "ready") {
      ctx.fillStyle = "#eef2ff";
      ctx.font = "bold 26px sans-serif";
      ctx.textAlign = "center";
      ctx.fillText(JA ? "タップでスタート" : "Tap to start", W / 2, H / 2 - 70);
    }
    if (state === "over") {
      ctx.fillStyle = "rgba(6,7,12,0.55)";
      ctx.fillRect(0, 0, W, H);
      ctx.fillStyle = "#eef2ff";
      ctx.font = "bold 32px sans-serif";
      ctx.textAlign = "center";
      ctx.fillText(JA ? "ゲームオーバー" : "Game Over", W / 2, H / 2 - 30);
      ctx.font = "20px sans-serif";
      ctx.fillText((JA ? "スコア " : "Score ") + score, W / 2, H / 2 + 8);
      ctx.font = "16px sans-serif";
      ctx.fillStyle = "#96a0b5";
      ctx.fillText(JA ? "タップでリトライ" : "Tap to retry", W / 2, H / 2 + 44);
    }
  }

  function loop() {
    update();
    requestAnimationFrame(loop);
  }

  cv.addEventListener("pointerdown", function (e) {
    e.preventDefault();
    flap();
  });
  document.addEventListener("keydown", function (e) {
    if (e.code === "Space" || e.key === " ") {
      var t = e.target;
      var tag = t && t.tagName ? t.tagName.toLowerCase() : "";
      if (tag === "input" || tag === "textarea" || tag === "select") return;
      e.preventDefault();
      if (!e.repeat) flap();
    }
  });
  document.getElementById("fl-restart").addEventListener("click", function () {
    reset();
  });

  reset();
  requestAnimationFrame(loop);
})();
</script>
</div></section>
`;
  }
};
