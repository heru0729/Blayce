"use strict";
/* 国当て — シルエットクイズ＆落書き国当て
   国ポリゴン出典: Natural Earth (public domain) ne_50m_admin_0_countries
   海外領土・遠い離島は省略し、本土中心の形を使用。簡略化済み。 */
const COUNTRIES = __DATA__;

const GRID = 72;
function normalize(pts) {
  let minX = 1e9, maxX = -1e9, minY = 1e9, maxY = -1e9;
  for (const [x, y] of pts) {
    if (x < minX) minX = x; if (x > maxX) maxX = x;
    if (y < minY) minY = y; if (y > maxY) maxY = y;
  }
  const m = Math.max(maxX - minX, maxY - minY) || 1;
  const cx = (minX + maxX) / 2, cy = (minY + maxY) / 2;
  return pts.map(([x, y]) => [0.5 + (x - cx) / m * 0.92, 0.5 + (y - cy) / m * 0.92]);
}
function rotate(pts, deg) {
  const r = deg * Math.PI / 180, c = Math.cos(r), s = Math.sin(r);
  return pts.map(([x, y]) => {
    const dx = x - 0.5, dy = y - 0.5;
    return [0.5 + dx * c - dy * s, 0.5 + dx * s + dy * c];
  });
}
function rasterize(pts, grid) {
  const n = pts.length;
  for (let gy = 0; gy < GRID; gy++) {
    const y = (gy + 0.5) / GRID;
    const xs = [];
    for (let i = 0; i < n; i++) {
      const [x1, y1] = pts[i], [x2, y2] = pts[(i + 1) % n];
      if ((y1 <= y && y2 > y) || (y2 <= y && y1 > y)) {
        xs.push(x1 + (y - y1) / (y2 - y1) * (x2 - x1));
      }
    }
    xs.sort((a, b) => a - b);
    for (let k = 0; k + 1 < xs.length; k += 2) {
      const a = Math.max(0, Math.floor(xs[k] * GRID));
      const b = Math.min(GRID - 1, Math.ceil(xs[k + 1] * GRID) - 1);
      for (let gx = a; gx <= b; gx++) grid[gy * GRID + gx] = 1;
    }
  }
  return grid;
}
function rasterizeRings(rings) {
  // ringsは共通座標系で正規化済み。描画側のnormalize（0.92倍）に合わせる
  const grid = new Uint8Array(GRID * GRID);
  for (const ring of rings) {
    rasterize(ring.map(([x, y]) => [0.5 + (x - 0.5) * 0.92,
                                    0.5 + (y - 0.5) * 0.92]), grid);
  }
  return grid;
}
function iou(a, b) {
  let inter = 0, union = 0;
  for (let i = 0; i < a.length; i++) {
    if (a[i] & b[i]) inter++;
    if (a[i] | b[i]) union++;
  }
  return union ? inter / union : 0;
}
const COUNTRY_GRIDS = COUNTRIES.map(c => rasterizeRings(c.rings));
// 本土だけを描いた場合にも当たるよう、最大リング単体とも照合する
const COUNTRY_MAIN_GRIDS = COUNTRIES.map(c =>
  rasterize(normalize(c.rings[c.main || 0]), new Uint8Array(GRID * GRID)));
function guessCountry(drawnPts) {
  const base = normalize(drawnPts);
  const drawnGrids = [-12, -6, 0, 6, 12].map(deg =>
    rasterize(normalize(rotate(base, deg)), new Uint8Array(GRID * GRID)));
  const results = COUNTRIES.map((c, i) => {
    let best = 0;
    for (const g of drawnGrids) {
      const v = Math.max(iou(g, COUNTRY_GRIDS[i]),
                         iou(g, COUNTRY_MAIN_GRIDS[i]));
      if (v > best) best = v;
    }
    return { name: c.name, rings: c.rings, iou: best,
             pct: Math.min(99, Math.round(Math.pow(best, 0.7) * 100)) };
  });
  results.sort((a, b) => b.iou - a.iou);
  return results;
}

if (typeof module !== "undefined" && module.exports) {
  module.exports = { COUNTRIES, guessCountry, normalize };
}

if (typeof document !== "undefined") {
  const root = document.getElementById("ka-game-root");
  root.innerHTML = `
    <header class="ka-head">
      <h1>🌍 国当て</h1>
      <div class="ka-tabs" role="tablist">
        <button id="ka-tab-quiz" type="button" class="ka-tab ka-on">シルエットクイズ</button>
        <button id="ka-tab-draw" type="button" class="ka-tab">落書き国当て</button>
      </div>
    </header>

    <section id="ka-quiz">
      <p class="ka-score" id="ka-score"></p>
      <div class="ka-stage">
        <canvas id="ka-silhouette" width="640" height="640"
          aria-label="国のシルエット"></canvas>
      </div>
      <p class="ka-hint" id="ka-hint"></p>
      <div class="ka-choices" id="ka-choices"></div>
      <p class="ka-feedback" id="ka-feedback" aria-live="polite"></p>
      <div class="ka-actions">
        <button id="ka-hintbtn" type="button">ヒント</button>
        <button id="ka-next" type="button" class="ka-primary" hidden>次の国へ</button>
        <button id="ka-share-quiz" type="button">結果をシェア</button>
      </div>
    </section>

    <section id="ka-draw" hidden>
      <p class="ka-lead">国の形を一筆で描いてみて。何の国か当てにいくよ。</p>
      <div class="ka-stage">
        <canvas id="ka-canvas" aria-label="国の形を描くキャンバス"></canvas>
        <div class="ka-result" id="ka-result" hidden>
          <canvas id="ka-overlay" width="640" height="640"></canvas>
          <p class="ka-verdict" id="ka-verdict"></p>
          <p class="ka-cands" id="ka-cands"></p>
          <div class="ka-actions">
            <button id="ka-share-draw" type="button">結果をシェア</button>
            <button id="ka-save" type="button">画像を保存</button>
            <button id="ka-again" type="button">もう一回描く</button>
          </div>
        </div>
      </div>
      <div class="ka-actions ka-controls">
        <button id="ka-clear" type="button">消す</button>
        <button id="ka-guess" type="button" class="ka-primary" disabled>当てる！</button>
      </div>
    </section>
    <p class="ka-note">海外領土や離島は省略して、本土の形で判定しています（全${COUNTRIES.length}か国）。</p>`;

  const $ = id => document.getElementById(id);
  const shuffle = arr => {
    const a = arr.slice();
    for (let i = a.length - 1; i > 0; i--) {
      const j = Math.floor(Math.random() * (i + 1));
      [a[i], a[j]] = [a[j], a[i]];
    }
    return a;
  };
  function drawRings(c, rings, w, h, fill, stroke, lw) {
    for (const ring of rings) {
      const norm = ring.map(([x, y]) => [0.5 + (x - 0.5) * 0.92,
                                         0.5 + (y - 0.5) * 0.92]);
      c.beginPath();
      norm.forEach(([x, y], i) => i ? c.lineTo(x * w, y * h) : c.moveTo(x * w, y * h));
      c.closePath();
      if (fill) { c.fillStyle = fill; c.fill(); }
      if (stroke) { c.strokeStyle = stroke; c.lineWidth = lw; c.stroke(); }
    }
  }
  function share(text) {
    window.open("https://twitter.com/intent/tweet?text=" + encodeURIComponent(text),
                "_blank", "noopener");
  }

  /* ---------- モードA: シルエットクイズ ---------- */
  let quiz = null;
  const stats = { total: 0, correct: 0, streak: 0, best: 0 };
  function popClass(pop) {
    if (pop >= 100) return "人口1億人以上";
    if (pop >= 50) return "人口5000万〜1億人";
    if (pop >= 20) return "人口2000万〜5000万人";
    if (pop >= 10) return "人口1000万〜2000万人";
    if (pop >= 5) return "人口500万〜1000万人";
    return "人口500万人未満";
  }
  function updateScore() {
    $("ka-score").textContent =
      `${stats.total}問中 ${stats.correct}問正解　連続 ${stats.streak}問（最高 ${stats.best}問）`;
  }
  function newQuiz() {
    const answer = COUNTRIES[Math.floor(Math.random() * COUNTRIES.length)];
    const sameCont = shuffle(COUNTRIES.filter(
      c => c !== answer && c.cont === answer.cont));
    const others = shuffle(COUNTRIES.filter(
      c => c !== answer && c.cont !== answer.cont));
    const distractors = sameCont.concat(others).slice(0, 3);
    quiz = { answer, hintLevel: 0, answered: false };
    const sc = $("ka-silhouette"), sctx = sc.getContext("2d");
    sctx.clearRect(0, 0, 640, 640);
    sctx.fillStyle = "#f2f9ff"; sctx.fillRect(0, 0, 640, 640);
    drawRings(sctx, answer.rings, 640, 640, "#155e75", "#0e7490", 3);
    $("ka-hint").textContent = "この国はどこでしょう？";
    $("ka-feedback").textContent = "";
    $("ka-next").hidden = true;
    $("ka-hintbtn").disabled = false;
    const box = $("ka-choices");
    box.innerHTML = "";
    for (const choice of shuffle([answer].concat(distractors))) {
      const btn = document.createElement("button");
      btn.type = "button";
      btn.textContent = choice.name;
      btn.addEventListener("click", () => answerQuiz(btn, choice));
      box.appendChild(btn);
    }
    updateScore();
  }
  function answerQuiz(btn, choice) {
    if (!quiz || quiz.answered) return;
    quiz.answered = true;
    stats.total++;
    const ok = choice === quiz.answer;
    if (ok) {
      stats.correct++;
      stats.streak++;
      stats.best = Math.max(stats.best, stats.streak);
    } else {
      stats.streak = 0;
    }
    for (const b of $("ka-choices").children) {
      b.disabled = true;
      if (b.textContent === quiz.answer.name) b.classList.add("ka-right");
      else if (b === btn) b.classList.add("ka-wrong");
    }
    const a = quiz.answer;
    $("ka-feedback").textContent = ok
      ? `正解！ ${a.name}（${a.sub}・首都${a.cap}）`
      : `残念、正解は${a.name}（${a.sub}・首都${a.cap}）`;
    $("ka-hintbtn").disabled = true;
    $("ka-next").hidden = false;
    updateScore();
  }
  $("ka-hintbtn").addEventListener("click", () => {
    if (!quiz || quiz.answered) return;
    quiz.hintLevel++;
    const a = quiz.answer;
    const hints = [
      `ヒント1: ${a.cont}（${a.sub}）の国です`,
      `ヒント2: ${popClass(a.pop)}の国です`,
      `ヒント3: 首都は「${a.cap[0]}」から始まります`,
    ];
    $("ka-hint").textContent = hints[Math.min(quiz.hintLevel, 3) - 1];
    if (quiz.hintLevel >= 3) $("ka-hintbtn").disabled = true;
  });
  $("ka-next").addEventListener("click", newQuiz);
  $("ka-share-quiz").addEventListener("click", () => {
    share(`国当てシルエットクイズで${stats.total}問中${stats.correct}問正解、最高${stats.best}問連続！🌍\nhttps://blayce.f5.si/ja/game-lab/kuni-ate/\n#国当て #Blayce`);
  });

  /* ---------- モードB: 落書き国当て ---------- */
  const canvas = $("ka-canvas"), ctx = canvas.getContext("2d");
  const guessBtn = $("ka-guess");
  let strokes = [], current = null, lastResult = null, lastDrawn = null;
  function resize() {
    const r = canvas.getBoundingClientRect();
    if (!r.width) return;
    const dpr = Math.min(2, window.devicePixelRatio || 1);
    canvas.width = Math.round(r.width * dpr);
    canvas.height = Math.round(r.height * dpr);
    redraw();
  }
  function redraw() {
    const w = canvas.width, h = canvas.height;
    ctx.clearRect(0, 0, w, h);
    ctx.lineWidth = Math.max(3, w / 110);
    ctx.lineCap = "round"; ctx.lineJoin = "round";
    ctx.strokeStyle = "#2563eb";
    for (const s of strokes.concat(current ? [current] : [])) {
      if (s.length < 2) continue;
      ctx.beginPath();
      ctx.moveTo(s[0][0] * w, s[0][1] * h);
      for (const [x, y] of s) ctx.lineTo(x * w, y * h);
      ctx.stroke();
    }
  }
  function pos(e) {
    const r = canvas.getBoundingClientRect();
    return [(e.clientX - r.left) / r.width, (e.clientY - r.top) / r.height];
  }
  canvas.addEventListener("pointerdown", e => {
    canvas.setPointerCapture(e.pointerId);
    current = [pos(e)];
  });
  canvas.addEventListener("pointermove", e => {
    if (!current) return;
    const p = pos(e), last = current[current.length - 1];
    if (Math.hypot(p[0] - last[0], p[1] - last[1]) > 0.004) {
      current.push(p); redraw();
    }
  });
  function endStroke() {
    if (!current) return;
    if (current.length > 2) strokes.push(current);
    current = null; redraw();
    guessBtn.disabled = strokes.flat().length < 12;
  }
  canvas.addEventListener("pointerup", endStroke);
  canvas.addEventListener("pointercancel", endStroke);
  $("ka-clear").addEventListener("click", () => {
    strokes = []; current = null; redraw(); guessBtn.disabled = true;
  });
  guessBtn.addEventListener("click", () => {
    const drawn = strokes.slice().sort((a, b) => b.length - a.length)[0];
    lastDrawn = drawn;
    lastResult = guessCountry(drawn);
    const top = lastResult[0];
    const oc = $("ka-overlay"), octx = oc.getContext("2d");
    octx.clearRect(0, 0, 640, 640);
    octx.fillStyle = "#f2f9ff"; octx.fillRect(0, 0, 640, 640);
    drawRings(octx, top.rings, 640, 640, "rgba(245,158,11,.35)", "#d97706", 4);
    const norm = normalize(drawn);
    octx.beginPath();
    norm.forEach(([x, y], i) => i ? octx.lineTo(x * 640, y * 640)
                                  : octx.moveTo(x * 640, y * 640));
    octx.closePath();
    octx.fillStyle = "rgba(37,99,235,.18)"; octx.fill();
    octx.strokeStyle = "#2563eb"; octx.lineWidth = 6; octx.stroke();
    $("ka-verdict").textContent = `これは…${top.name}！ 似てる度 ${top.pct}%`;
    $("ka-cands").textContent =
      `次点: ${lastResult[1].name} ${lastResult[1].pct}% ／ ${lastResult[2].name} ${lastResult[2].pct}%　（青=あなたの線、橙=本物）`;
    $("ka-result").hidden = false;
  });
  $("ka-again").addEventListener("click", () => {
    $("ka-result").hidden = true;
    strokes = []; redraw(); guessBtn.disabled = true;
  });
  $("ka-share-draw").addEventListener("click", () => {
    if (!lastResult) return;
    const top = lastResult[0];
    share(`落書き国当てで「${top.name}」と判定された！似てる度${top.pct}%🌍\nhttps://blayce.f5.si/ja/game-lab/kuni-ate/\n#国当て #Blayce`);
  });
  $("ka-save").addEventListener("click", () => {
    if (!lastResult || !lastDrawn) return;
    const top = lastResult[0];
    const c = document.createElement("canvas");
    c.width = 1200; c.height = 630;
    const x = c.getContext("2d");
    x.fillStyle = "#eaf4ff"; x.fillRect(0, 0, 1200, 630);
    x.save(); x.translate(60, 15);
    drawRings(x, top.rings, 600, 600, "rgba(245,158,11,.35)", "#d97706", 5);
    const norm = normalize(lastDrawn);
    x.beginPath();
    norm.forEach(([px, py], i) => i ? x.lineTo(px * 600, py * 600)
                                    : x.moveTo(px * 600, py * 600));
    x.closePath();
    x.fillStyle = "rgba(37,99,235,.18)"; x.fill();
    x.strokeStyle = "#2563eb"; x.lineWidth = 8; x.stroke();
    x.restore();
    x.fillStyle = "#1f2430";
    x.font = "900 64px sans-serif";
    x.fillText("落書き国当て", 700, 200);
    x.font = "700 52px sans-serif";
    x.fillText(`判定: ${top.name}`, 700, 300);
    x.fillText(`似てる度 ${top.pct}%`, 700, 380);
    x.font = "400 30px sans-serif"; x.fillStyle = "#6a7194";
    x.fillText("blayce.f5.si/ja/game-lab/kuni-ate/", 700, 480);
    const a = document.createElement("a");
    a.href = c.toDataURL("image/png");
    a.download = "kuni-ate.png";
    a.click();
  });

  /* ---------- タブ切替 ---------- */
  function setMode(draw) {
    $("ka-quiz").hidden = draw;
    $("ka-draw").hidden = !draw;
    $("ka-tab-quiz").classList.toggle("ka-on", !draw);
    $("ka-tab-draw").classList.toggle("ka-on", draw);
    if (draw) resize();
  }
  $("ka-tab-quiz").addEventListener("click", () => setMode(false));
  $("ka-tab-draw").addEventListener("click", () => setMode(true));
  window.addEventListener("resize", resize);

  newQuiz();
}
