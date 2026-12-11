export default {
  slug: "buoyancy",
  section: "lab",
  title: { en: "Buoyancy — BLAYCE Lab", ja: "浮力 — BLAYCE実験室" },
  desc: {
    en: "Drop a block into a water tank, change its density, and see Archimedes' principle decide whether it floats or sinks.",
    ja: "水槽に物体を落として密度を変え、アルキメデスの原理で浮くか沈むか、浮力と重力の矢印で観察できるシミュレーションです。"
  },
  card: {
    en: "Drop a block in water: density decides float or sink.",
    ja: "水に物体を落とそう。密度で浮くか沈むかが決まる。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← 実験室に戻る" : "← Back to Lab"}</a></p>
<h1>${ja ? "浮力" : "Buoyancy"}</h1>
<p class="lead">${ja
      ? "水槽にブロックを落としてみましょう。ブロックの密度を変えると、水に浮かぶか底に沈むかが変わります。赤い矢印が重力、青い矢印が浮力です。"
      : "Drop a block into the tank. Change the block's density and see whether it floats or sinks. The red arrow is gravity, the blue arrow is buoyancy."}</p>

<style>
.by-wrap{max-width:760px;margin:0 auto}
.by-canvas{display:block;width:100%;max-width:100%;height:auto;background:#0a0d16;border:1px solid #232a44;border-radius:12px;touch-action:none;cursor:pointer}
.by-controls{display:grid;grid-template-columns:1fr auto;gap:12px 20px;margin:16px 0;align-items:end}
.by-ctl label{display:flex;justify-content:space-between;font-size:14px;color:#96a0b5;margin-bottom:6px}
.by-ctl label b{color:#eef2ff;font-variant-numeric:tabular-nums}
.by-ctl input[type=range]{width:100%;height:32px;accent-color:#56e1e9;cursor:pointer}
.by-btn{min-height:44px;padding:0 22px;border-radius:10px;border:1px solid #7c8cff;background:#7c8cff;color:#06070c;font-size:15px;font-weight:700;cursor:pointer}
.by-read{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:10px;margin:14px 0}
.by-stat{background:#0d1122;border:1px solid #232a44;border-radius:10px;padding:10px 12px}
.by-stat span{display:block;font-size:12px;color:#96a0b5}
.by-stat b{font-size:20px;color:#56e1e9;font-variant-numeric:tabular-nums}
.by-hint{font-size:13px;color:#96a0b5}
@media(max-width:560px){.by-controls{grid-template-columns:1fr}}
</style>

<div class="by-wrap">
  <canvas class="by-canvas" id="by-cv" width="720" height="440"></canvas>
  <div class="by-controls">
    <div class="by-ctl"><label><span>${ja ? "物体の密度（水 = 1.0）" : "Block density (water = 1.0)"}</span><b id="by-dv">0.60</b></label>
      <input type="range" id="by-d" min="0.1" max="2.5" step="0.05" value="0.6"></div>
    <button type="button" class="by-btn" id="by-drop">${ja ? "落とす" : "Drop it"}</button>
  </div>
  <div class="by-read">
    <div class="by-stat"><span>${ja ? "状態" : "State"}</span><b id="by-state">–</b></div>
    <div class="by-stat"><span>${ja ? "沈んでいる割合" : "Submerged"}</span><b id="by-sub">–</b></div>
    <div class="by-stat"><span>${ja ? "重力 mg" : "Gravity mg"}</span><b id="by-grav">–</b></div>
    <div class="by-stat"><span>${ja ? "浮力" : "Buoyant force"}</span><b id="by-buoy">–</b></div>
  </div>
  <p class="by-hint">${ja ? "水槽をタップ／クリックしても落とし直せます。ブロックをドラッグして沈めたり持ち上げたりもできます。" : "Tap or click the tank to drop again. You can also drag the block down or lift it up."}</p>
</div>

<h2>${ja ? "仕組み・見どころ" : "How it works"}</h2>
${ja ? `
<p>水の中の物体には、押しのけた水の重さと同じ大きさの浮力が上向きに働きます。これが<b>アルキメデスの原理</b>です。浮力の大きさは「水の密度 × 沈んでいる部分の体積 × 重力加速度」で決まり、物体自身の重さとは関係ありません。</p>
<p>物体の密度が水（1.0 g/cm³）より小さいと、全体が沈む前に浮力と重力がつり合って浮かびます。つり合うとき、沈んでいる割合はちょうど「物体の密度 ÷ 水の密度」になります。密度 0.6 のブロックなら 60% が水面下に沈んで浮かぶはずです。スライダーで確かめてみましょう。</p>
<p>密度が 1.0 を超えると、完全に沈んでも浮力が重力に届かず、底まで沈みます。船が鉄でできていても浮かぶのは、中が空洞で船全体の平均密度が水より小さいからです。氷山の約9割が水面下にあるのも、氷の密度が約 0.92 と水に近いためです。</p>
<p>矢印の長さに注目してください。浮かんで静止しているとき、赤い重力の矢印と青い浮力の矢印は同じ長さになっています。ドラッグで無理に沈めると浮力の矢印が伸び、手を離すと押し戻されるのが分かります。</p>`
: `
<p>An object in water feels an upward buoyant force equal to the weight of the water it displaces. This is <b>Archimedes' principle</b>: the force equals water density × submerged volume × gravity, independent of the object's own weight.</p>
<p>If the block's density is below water (1.0 g/cm³), buoyancy balances gravity before the block fully submerges, and it floats. At equilibrium the submerged fraction is exactly block density ÷ water density — a 0.6-density block floats with 60% underwater. Try it with the slider.</p>
<p>Above density 1.0, even full submersion cannot produce enough buoyancy, so the block sinks to the bottom. Steel ships float because their hollow hull makes the average density less than water; icebergs sit about 90% underwater because ice density is about 0.92, close to water.</p>
<p>Watch the arrows: when the block floats at rest, the red gravity arrow and blue buoyancy arrow have equal length. Drag the block deeper and the blue arrow grows — release it and the extra buoyancy pushes it back up.</p>`}
</div></section>
<script>
(function(){
  var JA = ${ja};
  var cv = document.getElementById("by-cv");
  var ctx = cv.getContext("2d");
  var W = cv.width, H = cv.height;

  // Tank geometry
  var TX = 150, TW = 420, TY = 70, TH = 320;      // tank walls
  var FLOOR = TY + TH;                              // tank bottom (inner)
  var WATER0 = 190;                                 // resting water surface y
  var BS = 84;                                      // block size (px)
  var G = 900;                                      // gravity px/s^2 (scaled)

  var density = 0.6;
  var bx = TX + TW / 2, by = 60, vy = 0;            // block center y, velocity
  var dragging = false, dragDy = 0, moved = false;
  var ripples = [];
  var last = performance.now();

  function fmt(x, d){ return Number.isFinite(x) ? x.toFixed(d) : "–"; }
  function clamp(x, a, b){ return Math.max(a, Math.min(b, x)); }

  function reset(){
    by = 56; vy = 0; ripples = [];
  }
  document.getElementById("by-drop").addEventListener("click", reset);
  var dInput = document.getElementById("by-d");
  dInput.addEventListener("input", function(){
    density = parseFloat(dInput.value);
    document.getElementById("by-dv").textContent = fmt(density, 2);
  });

  function pos(e){
    var r = cv.getBoundingClientRect();
    return { x:(e.clientX - r.left) * W / r.width, y:(e.clientY - r.top) * H / r.height };
  }
  cv.addEventListener("pointerdown", function(e){
    var p = pos(e); moved = false;
    if (Math.abs(p.x - bx) < BS / 2 + 14 && Math.abs(p.y - by) < BS / 2 + 14){
      dragging = true; dragDy = by - p.y; vy = 0;
      cv.setPointerCapture(e.pointerId);
    }
  });
  cv.addEventListener("pointermove", function(e){
    if (!dragging) return;
    var p = pos(e); moved = true;
    by = clamp(p.y + dragDy, BS / 2 + 4, FLOOR - BS / 2);
    vy = 0;
  });
  cv.addEventListener("pointerup", function(e){
    if (dragging){ dragging = false; return; }
    reset();
  });
  cv.addEventListener("pointercancel", function(){ dragging = false; });

  function arrow(x, y, len, color, label){
    if (len < 4) return;
    var dir = len > 0 ? 1 : -1;
    var y2 = y + len;
    ctx.strokeStyle = color; ctx.fillStyle = color; ctx.lineWidth = 4;
    ctx.beginPath(); ctx.moveTo(x, y); ctx.lineTo(x, y2); ctx.stroke();
    ctx.beginPath();
    ctx.moveTo(x, y2 + dir * 10);
    ctx.lineTo(x - 7, y2);
    ctx.lineTo(x + 7, y2);
    ctx.closePath(); ctx.fill();
    ctx.font = "bold 14px sans-serif"; ctx.textAlign = "left"; ctx.textBaseline = "middle";
    ctx.fillText(label, x + 12, y2);
  }

  function step(now){
    var dt = Math.min(0.033, (now - last) / 1000); last = now;

    // Water level rises a little with submerged volume
    var subFrac0 = clamp((by + BS / 2 - WATER0) / BS, 0, 1);
    var waterY = WATER0 - subFrac0 * BS * BS / TW * 0.9;
    var sub = clamp((by + BS / 2 - waterY) / BS, 0, 1);

    // Forces in units of "weight of block volume of water"
    var grav = density;          // proportional to mass
    var buoy = sub * 1.0;        // displaced water
    if (!dragging){
      var acc = G * (grav - buoy) / Math.max(density, 0.05);
      // water drag
      acc -= vy * (sub > 0 ? 2.2 : 0.05);
      vy += acc * dt;
      by += vy * dt;
      if (by > FLOOR - BS / 2){ by = FLOOR - BS / 2; vy = Math.min(vy, 0); if (Math.abs(vy) < 30) vy = 0; }
      if (by < BS / 2 + 4){ by = BS / 2 + 4; vy = Math.max(vy, 0); }
      if (sub > 0 && sub < 1 && Math.abs(vy) > 160 && ripples.length < 6){
        ripples.push({ x: bx + (Math.random() - 0.5) * BS, r: 4, a: 0.7 });
      }
    }

    // --- draw ---
    ctx.clearRect(0, 0, W, H);
    ctx.fillStyle = "#0a0d16"; ctx.fillRect(0, 0, W, H);

    // water
    var grad = ctx.createLinearGradient(0, waterY, 0, FLOOR);
    grad.addColorStop(0, "rgba(56,150,255,0.45)");
    grad.addColorStop(1, "rgba(20,70,180,0.55)");
    ctx.fillStyle = grad;
    ctx.fillRect(TX, waterY, TW, FLOOR - waterY);
    ctx.strokeStyle = "#56e1e9"; ctx.lineWidth = 2;
    ctx.beginPath(); ctx.moveTo(TX, waterY); ctx.lineTo(TX + TW, waterY); ctx.stroke();

    // ripples
    ripples = ripples.filter(function(r){ return r.a > 0.02; });
    ripples.forEach(function(r){
      r.r += 90 * dt; r.a *= Math.pow(0.25, dt);
      ctx.strokeStyle = "rgba(140,220,255," + r.a.toFixed(3) + ")";
      ctx.lineWidth = 2;
      ctx.beginPath(); ctx.ellipse(r.x, waterY, r.r, r.r * 0.22, 0, 0, Math.PI * 2); ctx.stroke();
    });

    // tank walls
    ctx.strokeStyle = "#7c8cff"; ctx.lineWidth = 4;
    ctx.beginPath();
    ctx.moveTo(TX, TY); ctx.lineTo(TX, FLOOR); ctx.lineTo(TX + TW, FLOOR); ctx.lineTo(TX + TW, TY);
    ctx.stroke();

    // block
    var hue = clamp(210 - density * 70, 20, 210);
    ctx.fillStyle = "hsl(" + hue + ",70%,55%)";
    ctx.strokeStyle = "#eef2ff"; ctx.lineWidth = 2;
    ctx.beginPath(); ctx.rect(bx - BS / 2, by - BS / 2, BS, BS); ctx.fill(); ctx.stroke();
    ctx.fillStyle = "#06070c"; ctx.font = "bold 16px sans-serif";
    ctx.textAlign = "center"; ctx.textBaseline = "middle";
    ctx.fillText(fmt(density, 2), bx, by);

    // force arrows (scale: density 1.0 -> 70px)
    arrow(bx - 26, by, grav * 70, "#ff5a6e", JA ? "重力" : "mg");
    arrow(bx + 26, by, -buoy * 70, "#56e1e9", JA ? "浮力" : "F");

    // readouts
    var state;
    if (dragging) state = JA ? "ドラッグ中" : "Dragging";
    else if (by >= FLOOR - BS / 2 - 1 && density >= 1) state = JA ? "沈んだ" : "Sunk";
    else if (sub > 0 && Math.abs(vy) < 25) state = JA ? "浮いている" : "Floating";
    else if (sub === 0) state = JA ? "落下中" : "Falling";
    else state = JA ? "ゆれている" : "Bobbing";
    document.getElementById("by-state").textContent = state;
    document.getElementById("by-sub").textContent = fmt(sub * 100, 0) + " %";
    document.getElementById("by-grav").textContent = fmt(grav, 2);
    document.getElementById("by-buoy").textContent = fmt(buoy, 2);

    requestAnimationFrame(step);
  }
  document.getElementById("by-dv").textContent = fmt(density, 2);
  requestAnimationFrame(step);
})();
</script>
`;
  }
};
