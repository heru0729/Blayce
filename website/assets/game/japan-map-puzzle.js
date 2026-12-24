"use strict";
/* 日本地図パズル — 都道府県ピースを正しい位置に置くタイムアタック
   県ポリゴン出典: Natural Earth (public domain)。データは japan-map-data.js。 */

const JM_REGIONS = [
  { id: "hokkaido-tohoku", label: "北海道・東北", color: "#38bdf8" },
  { id: "kanto", label: "関東", color: "#f472b6" },
  { id: "chubu", label: "中部", color: "#fbbf24" },
  { id: "kinki", label: "近畿", color: "#34d399" },
  { id: "chugoku-shikoku", label: "中国・四国", color: "#a78bfa" },
  { id: "kyushu-okinawa", label: "九州・沖縄", color: "#fb7185" },
];
const JM_REGION_COLOR = Object.fromEntries(JM_REGIONS.map((r) => [r.id, r.color]));

/* ---- pure helpers (self-testable) ---- */
function jmSnapThresholdPx(pieceDiagPx) {
  // Deliberately tight: only snaps when dropped quite precisely on the spot.
  return Math.max(14, Math.min(28, pieceDiagPx * 0.25));
}
function jmShouldSnap(distPx, pieceDiagPx) {
  return distPx <= jmSnapThresholdPx(pieceDiagPx);
}
function jmRank(seconds, misses, hints, count) {
  const per = (seconds + misses * 2 + hints * 5) / Math.max(1, count);
  if (per <= 4) return "S";
  if (per <= 7) return "A";
  if (per <= 11) return "B";
  return "C";
}
function jmFormatTime(sec) {
  const m = Math.floor(sec / 60);
  const s = sec - m * 60;
  return `${m}:${s.toFixed(1).padStart(4, "0")}`;
}
function jmBBox(pts) {
  let minX = Infinity, minY = Infinity, maxX = -Infinity, maxY = -Infinity;
  for (const [x, y] of pts) {
    if (x < minX) minX = x;
    if (y < minY) minY = y;
    if (x > maxX) maxX = x;
    if (y > maxY) maxY = y;
  }
  return { minX, minY, maxX, maxY, w: maxX - minX, h: maxY - minY };
}
if (typeof module !== "undefined" && module.exports) {
  module.exports = { jmSnapThresholdPx, jmShouldSnap, jmRank, jmFormatTime, jmBBox, JM_REGIONS };
}

/* ---- game ---- */
if (typeof document !== "undefined") {
  const root = document.getElementById("jm-game-root");
  const prefs = PREF_MAP.map((p) => ({ ...p, bbox: jmBBox(p.pts) }));
  const byCode = new Map(prefs.map((p) => [p.code, p]));
  const pathOf = (p) =>
    "M" + p.pts.map(([x, y]) => `${x},${y}`).join("L") + "Z";
  const shuffle = (arr) => {
    const a = [...arr];
    for (let i = a.length - 1; i > 0; i--) {
      const j = Math.floor(Math.random() * (i + 1));
      [a[i], a[j]] = [a[j], a[i]];
    }
    return a;
  };

  let mode = null; // {id, label, codes:[...]}
  let showNames = true;
  let namesAtStart = true;
  let showGuide = false; // prefecture borders: off by default (silhouette only)
  let guideUsed = false;
  let placed = new Set();
  let misses = 0;
  let hints = 0;
  let startAt = 0;
  let timerId = null;
  let finished = false;
  let selectedCode = null;

  root.innerHTML = `
    <div class="jm-head">
      <h1>🧩 日本地図パズル</h1>
      <div class="jm-stats">
        <span id="jm-time">0:00.0</span>
        <span id="jm-progress">0 / 0</span>
        <span id="jm-miss">ミス 0</span>
      </div>
      <div class="jm-head-btns">
        <button id="jm-names" type="button">県名 ON</button>
        <button id="jm-guide" type="button">県境 OFF</button>
        <button id="jm-hint" type="button" disabled>ヒント +5秒</button>
        <button id="jm-quit" type="button" disabled>やめる</button>
      </div>
    </div>
    <div class="jm-stage">
      <div class="jm-mapwrap">
        <svg id="jm-map" role="img" aria-label="日本地図"></svg>
        <div class="jm-overlay" id="jm-overlay"></div>
      </div>
      <div class="jm-tray" id="jm-tray" aria-label="ピース置き場"></div>
    </div>
    <p class="jm-note">県境のない白地図に、ピースをドラッグして正しい場所へ。タップで選んで地図をタップでも置けます。離島は省略しています。</p>`;

  const $ = (id) => document.getElementById(id);
  const mapEl = $("jm-map");
  const trayEl = $("jm-tray");
  const overlayEl = $("jm-overlay");

  function bestKeyFor(modeId, names, guide) {
    return `jmp-best-${modeId}-${names ? "names" : "nonames"}-${guide ? "guide" : "noguide"}`;
  }
  function bestKey() {
    return bestKeyFor(mode.id, namesAtStart, guideUsed);
  }
  function loadBest(key) {
    try {
      const raw = localStorage.getItem(key);
      return raw ? JSON.parse(raw) : null;
    } catch {
      return null;
    }
  }

  function showStart() {
    stopTimer();
    mode = null;
    finished = false;
    placed = new Set();
    selectedCode = null;
    $("jm-hint").disabled = true;
    $("jm-quit").disabled = true;
    $("jm-time").textContent = "0:00.0";
    $("jm-progress").textContent = "0 / 0";
    $("jm-miss").textContent = "ミス 0";
    trayEl.innerHTML = "";
    drawMap(prefs.map((p) => p.code), null);
    const regionBtns = JM_REGIONS.map((r) => {
      const codes = prefs.filter((p) => p.region === r.id).map((p) => p.code);
      const best = loadBest(bestKeyFor(r.id, showNames, showGuide));
      return `<button type="button" class="jm-mode" data-mode="${r.id}">
        <span class="jm-dot" style="background:${r.color}"></span>${r.label}
        <small>${codes.length}県${best ? ` ・ ベスト ${jmFormatTime(best.time)}` : ""}</small>
      </button>`;
    }).join("");
    const bestAll = loadBest(bestKeyFor("all", showNames, showGuide));
    overlayEl.hidden = false;
    overlayEl.innerHTML = `
      <div class="jm-panel">
        <p class="jm-lead">県境のない白地図に、県ピースを正しい位置に置くタイムアタック。<br>地方別か、全47県か選んでね。</p>
        <div class="jm-modes">${regionBtns}
          <button type="button" class="jm-mode jm-mode-all" data-mode="all">
            🗾 全47県
            <small>47県${bestAll ? ` ・ ベスト ${jmFormatTime(bestAll.time)}` : ""}</small>
          </button>
        </div>
        <label class="jm-check"><input type="checkbox" id="jm-names-check" ${showNames ? "checked" : ""}> ピースに県名を表示する</label>
        <label class="jm-check"><input type="checkbox" id="jm-guide-check" ${showGuide ? "checked" : ""}> 県境ガイドを表示する（易しくなる）</label>
      </div>`;
    overlayEl.querySelectorAll(".jm-mode").forEach((btn) => {
      btn.addEventListener("click", () => startGame(btn.dataset.mode));
    });
    $("jm-names-check").addEventListener("change", (e) => {
      showNames = e.target.checked;
      syncNamesBtn();
      showStart();
    });
    $("jm-guide-check").addEventListener("change", (e) => {
      showGuide = e.target.checked;
      syncGuideBtn();
      showStart();
    });
  }

  function syncNamesBtn() {
    $("jm-names").textContent = showNames ? "県名 ON" : "県名 OFF";
    trayEl.querySelectorAll(".jm-piece-name").forEach((el) => {
      el.style.display = showNames ? "" : "none";
    });
  }
  $("jm-names").addEventListener("click", () => {
    showNames = !showNames;
    syncNamesBtn();
    if (!mode) showStart();
  });
  function syncGuideBtn() {
    $("jm-guide").textContent = showGuide ? "県境 ON" : "県境 OFF";
  }
  $("jm-guide").addEventListener("click", () => {
    showGuide = !showGuide;
    syncGuideBtn();
    if (!mode) {
      showStart();
    } else {
      if (showGuide) guideUsed = true;
      redrawMapKeepingPlaced();
    }
  });

  function startGame(modeId) {
    const codes =
      modeId === "all"
        ? prefs.map((p) => p.code)
        : prefs.filter((p) => p.region === modeId).map((p) => p.code);
    const label =
      modeId === "all"
        ? "全47県"
        : JM_REGIONS.find((r) => r.id === modeId).label;
    mode = { id: modeId, label, codes };
    namesAtStart = showNames;
    guideUsed = showGuide;
    placed = new Set();
    misses = 0;
    hints = 0;
    finished = false;
    selectedCode = null;
    overlayEl.hidden = true;
    $("jm-hint").disabled = false;
    $("jm-quit").disabled = false;
    drawMap(codes, modeId === "all" ? null : modeId);
    buildTray(codes);
    updateStats();
    startAt = performance.now();
    stopTimer();
    timerId = setInterval(updateStats, 100);
  }

  function stopTimer() {
    if (timerId) clearInterval(timerId);
    timerId = null;
  }
  function elapsed() {
    return (performance.now() - startAt) / 1000 + hints * 5;
  }
  function updateStats() {
    if (!mode) return;
    $("jm-time").textContent = jmFormatTime(finished ? finalTime : elapsed());
    $("jm-progress").textContent = `${placed.size} / ${mode.codes.length}`;
    $("jm-miss").textContent = `ミス ${misses}`;
  }
  let finalTime = 0;

  function drawMap(targetCodes, regionId) {
    const targets = new Set(targetCodes);
    const focus = regionId
      ? prefs.filter((p) => p.region === regionId)
      : prefs;
    let minX = Infinity, minY = Infinity, maxX = -Infinity, maxY = -Infinity;
    for (const p of focus) {
      minX = Math.min(minX, p.bbox.minX);
      minY = Math.min(minY, p.bbox.minY);
      maxX = Math.max(maxX, p.bbox.maxX);
      maxY = Math.max(maxY, p.bbox.maxY);
    }
    const pad = regionId ? 0.55 : 0.35;
    mapEl.setAttribute(
      "viewBox",
      `${minX - pad} ${minY - pad} ${maxX - minX + pad * 2} ${maxY - minY + pad * 2}`
    );
    // Default: silhouette only. Every prefecture is filled (and stroked) in
    // the same colour so no borders show; placed pieces get coloured in.
    // With the guide on, target borders are drawn dashed instead.
    mapEl.innerHTML = prefs
      .map((p) => {
        const isTarget = targets.has(p.code);
        if (showGuide) {
          return `<path class="jm-land${isTarget ? " jm-target" : ""}" data-code="${p.code}"
            d="${pathOf(p)}" fill="${isTarget ? "#fffdf5" : "#e9e2cf"}"
            stroke="${isTarget ? "#c9b98a" : "#d8cfb4"}" stroke-width="0.03"
            ${isTarget ? 'stroke-dasharray="0.09 0.06"' : ""}/>`;
        }
        return `<path class="jm-land${isTarget ? " jm-target" : ""}" data-code="${p.code}"
          d="${pathOf(p)}" fill="#f1e8cf" stroke="#f1e8cf" stroke-width="0.05"
          stroke-linejoin="round"/>`;
      })
      .join("");
  }

  function markPlacedOnMap(code) {
    const p = byCode.get(code);
    const land = mapEl.querySelector(`.jm-land[data-code="${code}"]`);
    if (land) {
      land.setAttribute("fill", JM_REGION_COLOR[p.region]);
      land.setAttribute("stroke", "#1f2430");
      land.setAttribute("stroke-width", "0.03");
      land.removeAttribute("stroke-dasharray");
      land.classList.add("jm-placed");
    }
  }

  function redrawMapKeepingPlaced() {
    if (!mode) return;
    drawMap(mode.codes, mode.id === "all" ? null : mode.id);
    for (const code of placed) markPlacedOnMap(code);
  }

  function buildTray(codes) {
    trayEl.innerHTML = shuffle(codes)
      .map((code) => {
        const p = byCode.get(code);
        const b = p.bbox;
        const pad = Math.max(b.w, b.h) * 0.08;
        return `<div class="jm-piece" data-code="${code}" role="button" tabindex="0"
            aria-label="${p.name}のピース">
          <svg viewBox="${b.minX - pad} ${b.minY - pad} ${b.w + pad * 2} ${b.h + pad * 2}">
            <path d="${pathOf(p)}" fill="${JM_REGION_COLOR[p.region]}"
              stroke="#1f2430" stroke-width="${Math.max(b.w, b.h) * 0.02}"/>
          </svg>
          <span class="jm-piece-name" style="display:${showNames ? "" : "none"}">${p.name}</span>
        </div>`;
      })
      .join("");
    trayEl.querySelectorAll(".jm-piece").forEach((el) => {
      el.addEventListener("pointerdown", onPieceDown);
    });
  }

  /* screen <-> map coordinate conversion (SVG meet) */
  function mapTransform() {
    const rect = mapEl.getBoundingClientRect();
    const vb = mapEl.viewBox.baseVal;
    const scale = Math.min(rect.width / vb.width, rect.height / vb.height);
    const ox = rect.left + (rect.width - vb.width * scale) / 2;
    const oy = rect.top + (rect.height - vb.height * scale) / 2;
    return { rect, vb, scale, ox, oy };
  }
  function screenToMap(x, y) {
    const { vb, scale, ox, oy } = mapTransform();
    return { x: vb.x + (x - ox) / scale, y: vb.y + (y - oy) / scale, scale };
  }

  let drag = null;
  function onPieceDown(e) {
    if (!mode || finished || drag) return;
    const code = Number(e.currentTarget.dataset.code);
    if (placed.has(code)) return;
    e.preventDefault();
    const p = byCode.get(code);
    const { scale } = mapTransform();
    const trueW = p.bbox.w * scale;
    const trueH = p.bbox.h * scale;
    const boost = Math.max(1, Math.min(2.5, 46 / Math.max(trueW, trueH)));
    const w = trueW * boost;
    const h = trueH * boost;
    const el = document.createElement("div");
    el.className = "jm-floating";
    el.style.width = `${w}px`;
    el.style.height = `${h}px`;
    el.innerHTML = `<svg viewBox="${p.bbox.minX} ${p.bbox.minY} ${p.bbox.w} ${p.bbox.h}">
        <path d="${pathOf(p)}" fill="${JM_REGION_COLOR[p.region]}" fill-opacity="0.92"
          stroke="#1f2430" stroke-width="${Math.max(p.bbox.w, p.bbox.h) * 0.015}"/>
      </svg>${showNames ? `<span class="jm-floating-name">${p.name}</span>` : ""}`;
    document.body.appendChild(el);
    drag = {
      code,
      el,
      w,
      h,
      pointerId: e.pointerId,
      startX: e.clientX,
      startY: e.clientY,
      moved: false,
      lift: e.pointerType === "touch" ? 68 : 0,
      trayEl: e.currentTarget,
    };
    moveDrag(e.clientX, e.clientY);
    window.addEventListener("pointermove", onDragMove);
    window.addEventListener("pointerup", onDragUp);
    window.addEventListener("pointercancel", onDragCancel);
  }
  function moveDrag(x, y) {
    if (!drag) return;
    const cx = x;
    const cy = y - drag.lift;
    drag.el.style.left = `${cx - drag.w / 2}px`;
    drag.el.style.top = `${cy - drag.h / 2}px`;
    drag.cx = cx;
    drag.cy = cy;
    // No "near" highlight: the player judges the position visually, and the
    // piece only sticks when dropped precisely on the spot.
  }
  function onDragMove(e) {
    if (!drag || e.pointerId !== drag.pointerId) return;
    if (Math.hypot(e.clientX - drag.startX, e.clientY - drag.startY) > 6) {
      drag.moved = true;
    }
    moveDrag(e.clientX, e.clientY);
  }
  function endDrag() {
    drag.el.remove();
    window.removeEventListener("pointermove", onDragMove);
    window.removeEventListener("pointerup", onDragUp);
    window.removeEventListener("pointercancel", onDragCancel);
    const d = drag;
    drag = null;
    return d;
  }
  function onDragCancel(e) {
    if (!drag || e.pointerId !== drag.pointerId) return;
    endDrag();
  }
  function onDragUp(e) {
    if (!drag || e.pointerId !== drag.pointerId) return;
    const d = endDrag();
    if (!d.moved) {
      // tap: toggle selection, then tap the map to place
      selectPiece(selectedCode === d.code ? null : d.code);
      return;
    }
    attemptPlace(d.code, d.cx, d.cy);
  }

  function selectPiece(code) {
    selectedCode = code;
    trayEl.querySelectorAll(".jm-piece").forEach((el) => {
      el.classList.toggle("jm-selected", Number(el.dataset.code) === code);
    });
  }
  mapEl.addEventListener("pointerdown", (e) => {
    if (!mode || finished || selectedCode == null) return;
    attemptPlace(selectedCode, e.clientX, e.clientY);
  });

  function attemptPlace(code, screenX, screenY) {
    const p = byCode.get(code);
    const m = screenToMap(screenX, screenY);
    const distPx = Math.hypot(m.x - p.c[0], m.y - p.c[1]) * m.scale;
    const diagPx = Math.hypot(p.bbox.w, p.bbox.h) * m.scale;
    if (jmShouldSnap(distPx, diagPx)) {
      placed.add(code);
      markPlacedOnMap(code);
      const piece = trayEl.querySelector(`.jm-piece[data-code="${code}"]`);
      if (piece) piece.remove();
      if (selectedCode === code) selectPiece(null);
      updateStats();
      if (placed.size === mode.codes.length) finish();
    } else {
      misses++;
      const piece = trayEl.querySelector(`.jm-piece[data-code="${code}"]`);
      if (piece) {
        piece.classList.remove("jm-shake");
        void piece.offsetWidth;
        piece.classList.add("jm-shake");
      }
      updateStats();
    }
  }

  $("jm-hint").addEventListener("click", () => {
    if (!mode || finished) return;
    const remaining = mode.codes.filter((c) => !placed.has(c));
    if (!remaining.length) return;
    hints++;
    const code =
      selectedCode != null && remaining.includes(selectedCode)
        ? selectedCode
        : remaining[Math.floor(Math.random() * remaining.length)];
    const land = mapEl.querySelector(`.jm-land[data-code="${code}"]`);
    if (land) {
      land.classList.add("jm-hintflash");
      setTimeout(() => land.classList.remove("jm-hintflash"), 1300);
    }
    updateStats();
  });
  $("jm-quit").addEventListener("click", showStart);

  function finish() {
    finished = true;
    finalTime = elapsed();
    stopTimer();
    $("jm-hint").disabled = true;
    updateStats();
    const rank = jmRank(finalTime, misses, hints, mode.codes.length);
    const key = bestKey();
    const prev = loadBest(key);
    const isRecord = !prev || finalTime < prev.time;
    if (isRecord) {
      try {
        localStorage.setItem(key, JSON.stringify({ time: finalTime, misses }));
      } catch {}
    }
    const shareText =
      `日本地図パズル（${mode.label}・${mode.codes.length}県${namesAtStart ? "" : "・県名なし"}${guideUsed ? "・県境ガイドあり" : ""}）を` +
      `${jmFormatTime(finalTime)}で完成！ミス${misses}回 ランク${rank}🧩`;
    const shareUrl =
      "https://twitter.com/intent/tweet?text=" +
      encodeURIComponent(
        `${shareText}\nhttps://blayce.f5.si/ja/game-lab/japan-map-puzzle/\n#日本地図パズル #Blayce`
      );
    overlayEl.hidden = false;
    overlayEl.innerHTML = `
      <div class="jm-panel jm-result">
        <p class="jm-rank">ランク ${rank}</p>
        <p class="jm-final">${jmFormatTime(finalTime)}</p>
        <p class="jm-result-sub">${mode.label}・${mode.codes.length}県${namesAtStart ? "" : "・県名なし"}${guideUsed ? "・県境ガイドあり" : ""}／ミス ${misses}回${hints ? `／ヒント ${hints}回` : ""}</p>
        <p class="jm-result-sub">${isRecord ? "🎉 ベストタイム更新！" : `ベスト ${jmFormatTime(prev.time)}`}</p>
        <div class="jm-actions">
          <a class="jm-btn jm-btn-primary" href="${shareUrl}" target="_blank" rel="noopener noreferrer">結果をシェア</a>
          <button type="button" class="jm-btn" id="jm-again">もう一回</button>
          <button type="button" class="jm-btn" id="jm-change">モード変更</button>
        </div>
      </div>`;
    $("jm-again").addEventListener("click", () => startGame(mode.id));
    $("jm-change").addEventListener("click", showStart);
  }

  showStart();
}
