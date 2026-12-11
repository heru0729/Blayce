export default {
  slug: "incline-friction",
  section: "lab",
  title: { en: "Inclined Plane & Friction — BLAYCE Lab", ja: "斜面と摩擦 — BLAYCE実験室" },
  desc: {
    en: "Change the slope angle and friction coefficient to see when a block slides, with force vectors decomposed along the incline.",
    ja: "斜面の角度と摩擦係数を変えて物体が滑る条件を調べ、重力を斜面方向と垂直方向に分解したベクトルで理解できるシミュレーションです。"
  },
  card: {
    en: "Will it slide? Angle, friction, and force vectors on a slope.",
    ja: "滑るか止まるか。角度と摩擦、力の分解を見よう。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← 実験室に戻る" : "← Back to Lab"}</a></p>
<h1>${ja ? "斜面と摩擦" : "Inclined Plane & Friction"}</h1>
<p class="lead">${ja
      ? "斜面の角度と摩擦係数を変えて、ブロックが滑り出す条件を探りましょう。重力（赤）を斜面に平行な成分（橙）と垂直な成分（青）に分解して表示します。"
      : "Change the slope angle and the friction coefficient to find when the block starts to slide. Gravity (red) is decomposed into components parallel (orange) and perpendicular (blue) to the slope."}</p>

<style>
.if-wrap{max-width:760px;margin:0 auto}
.if-canvas{display:block;width:100%;max-width:100%;height:auto;background:#0a0d16;border:1px solid #232a44;border-radius:12px;touch-action:none}
.if-controls{display:grid;grid-template-columns:1fr 1fr auto;gap:12px 20px;margin:16px 0;align-items:end}
.if-ctl label{display:flex;justify-content:space-between;font-size:14px;color:#96a0b5;margin-bottom:6px}
.if-ctl label b{color:#eef2ff;font-variant-numeric:tabular-nums}
.if-ctl input[type=range]{width:100%;height:32px;accent-color:#7c8cff;cursor:pointer}
.if-btn{min-height:44px;padding:0 22px;border-radius:10px;border:1px solid #7c8cff;background:#7c8cff;color:#06070c;font-size:15px;font-weight:700;cursor:pointer}
.if-read{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:10px;margin:14px 0}
.if-stat{background:#0d1122;border:1px solid #232a44;border-radius:10px;padding:10px 12px}
.if-stat span{display:block;font-size:12px;color:#96a0b5}
.if-stat b{font-size:20px;color:#56e1e9;font-variant-numeric:tabular-nums}
.if-legend{font-size:13px;color:#96a0b5;line-height:1.9}
.if-legend i{display:inline-block;width:22px;height:4px;border-radius:2px;vertical-align:middle;margin-right:6px}
@media(max-width:640px){.if-controls{grid-template-columns:1fr}}
</style>

<div class="if-wrap">
  <canvas class="if-canvas" id="if-cv" width="720" height="420"></canvas>
  <div class="if-controls">
    <div class="if-ctl"><label><span>${ja ? "斜面の角度 θ" : "Slope angle θ"}</span><b id="if-av">30°</b></label>
      <input type="range" id="if-a" min="0" max="60" step="1" value="30"></div>
    <div class="if-ctl"><label><span>${ja ? "摩擦係数 μ" : "Friction coefficient μ"}</span><b id="if-mv">0.30</b></label>
      <input type="range" id="if-m" min="0" max="1" step="0.05" value="0.3"></div>
    <button type="button" class="if-btn" id="if-reset">${ja ? "最初に戻す" : "Reset"}</button>
  </div>
  <div class="if-read">
    <div class="if-stat"><span>${ja ? "状態" : "State"}</span><b id="if-state">–</b></div>
    <div class="if-stat"><span>${ja ? "加速度 a" : "Acceleration a"}</span><b id="if-acc">–</b></div>
    <div class="if-stat"><span>${ja ? "斜面方向の力 mg sinθ" : "Along slope mg sinθ"}</span><b id="if-fpar">–</b></div>
    <div class="if-stat"><span>${ja ? "最大摩擦力 μ mg cosθ" : "Max friction μ mg cosθ"}</span><b id="if-ffric">–</b></div>
  </div>
  <p class="if-legend">
    <i style="background:#ff5a6e"></i>${ja ? "重力 mg" : "Gravity mg"}　
    <i style="background:#ffa53d"></i>${ja ? "斜面に平行な成分 mg sinθ" : "Parallel component mg sinθ"}　
    <i style="background:#56e1e9"></i>${ja ? "斜面に垂直な成分 mg cosθ" : "Perpendicular component mg cosθ"}　
    <i style="background:#9dff57"></i>${ja ? "摩擦力" : "Friction"}
  </p>
</div>

<h2>${ja ? "仕組み・見どころ" : "How it works"}</h2>
${ja ? `
<p>斜面上の物体にかかる重力 mg は、斜面に平行な成分 <b>mg sinθ</b>（滑り落とそうとする力）と、斜面に垂直な成分 <b>mg cosθ</b>（斜面を押す力）に分解できます。垂直成分は斜面からの垂直抗力とつり合うので、物体が斜面にめり込むことはありません。</p>
<p>摩擦力は最大で <b>μ × mg cosθ</b> まで働きます。滑り出す条件は mg sinθ &gt; μ mg cosθ、つまり <b>tanθ &gt; μ</b> です。質量 m は両辺から消えるので、重い物体も軽い物体も同じ角度で滑り出します。摩擦係数 μ = 0.30 なら、滑り出す角度は arctan(0.30) ≈ 17° です。スライダーで確かめてみましょう。</p>
<p>滑っているときの加速度は <b>a = g (sinθ − μ cosθ)</b> です（ここでは静止摩擦係数と動摩擦係数を同じ値として扱っています）。摩擦がなければ a = g sinθ となり、角度が大きいほど速く加速します。θ = 90° なら自由落下 a = g に一致します。</p>
<p>身近な例では、滑り台は摩擦を小さくして滑りやすくし、逆に靴底やタイヤは摩擦係数を大きくして滑らないように設計されています。雪道で車が滑るのは、μ が極端に小さくなって tanθ &gt; μ の条件を満たしてしまうためです。</p>`
: `
<p>Gravity mg on a slope decomposes into a component parallel to the surface, <b>mg sinθ</b> (pulling the block down), and a perpendicular component, <b>mg cosθ</b> (pressing it into the slope). The perpendicular part is balanced by the normal force, so the block never sinks into the surface.</p>
<p>Friction can provide at most <b>μ × mg cosθ</b>. The block slides when mg sinθ &gt; μ mg cosθ, that is, when <b>tanθ &gt; μ</b>. Mass cancels out, so heavy and light blocks start sliding at the same angle. With μ = 0.30 the critical angle is arctan(0.30) ≈ 17° — check it with the sliders.</p>
<p>While sliding, the acceleration is <b>a = g (sinθ − μ cosθ)</b> (here static and kinetic friction share the same coefficient). Without friction, a = g sinθ, reaching free fall a = g at θ = 90°.</p>
<p>Slides are polished to keep friction low, while shoe soles and tires are designed for a large μ. Cars skid on ice because μ becomes so small that tanθ &gt; μ holds even on gentle slopes.</p>`}
</div></section>
<script>
(function(){
  var JA = ${ja};
  var cv = document.getElementById("if-cv");
  var ctx = cv.getContext("2d");
  var W = cv.width, H = cv.height;
  var G = 9.8;

  var angleDeg = 30, mu = 0.3;
  var s = 0, v = 0;              // distance along slope (m, scaled), velocity
  var S_MAX = 7.2;               // slope length in scene units
  var last = performance.now();

  function fmt(x, d){ return Number.isFinite(x) ? x.toFixed(d) : "–"; }

  var aInput = document.getElementById("if-a");
  var mInput = document.getElementById("if-m");
  function syncLabels(){
    document.getElementById("if-av").textContent = fmt(angleDeg, 0) + "°";
    document.getElementById("if-mv").textContent = fmt(mu, 2);
  }
  aInput.addEventListener("input", function(){ angleDeg = parseFloat(aInput.value); syncLabels(); });
  mInput.addEventListener("input", function(){ mu = parseFloat(mInput.value); syncLabels(); });
  document.getElementById("if-reset").addEventListener("click", function(){ s = 0; v = 0; });

  function arrow(x, y, dx, dy, color){
    var len = Math.hypot(dx, dy);
    if (len < 5) return;
    var ux = dx / len, uy = dy / len;
    ctx.strokeStyle = color; ctx.fillStyle = color; ctx.lineWidth = 4;
    ctx.beginPath(); ctx.moveTo(x, y); ctx.lineTo(x + dx, y + dy); ctx.stroke();
    ctx.beginPath();
    ctx.moveTo(x + dx + ux * 11, y + dy + uy * 11);
    ctx.lineTo(x + dx - uy * 7, y + dy + ux * 7);
    ctx.lineTo(x + dx + uy * 7, y + dy - ux * 7);
    ctx.closePath(); ctx.fill();
  }

  function step(now){
    var dt = Math.min(0.033, (now - last) / 1000); last = now;
    var th = angleDeg * Math.PI / 180;
    var sin = Math.sin(th), cos = Math.cos(th);
    var slopeLenPx = Math.min(560, sin > 0.02 ? 290 / sin : 560);
    var slides = Math.tan(th) > mu && angleDeg > 0;
    var acc = slides ? G * (sin - mu * cos) : 0;
    if (slides){
      v += acc * dt;
      s += v * dt * 0.55;         // scene scale
      if (70 + s * 62 > slopeLenPx - 30){ s = 0; v = 0; }
    } else {
      v = 0;
    }

    // Geometry: slope from top-left down to bottom-right
    var baseY = 350, leftX = 90;
    var topX = leftX, topY = baseY - Math.tan(th) * slopeLenPx * cos;
    // unit vectors: down-slope and outward normal
    var ux = cos, uy = sin;        // down the slope (screen y grows downward)
    var nx = sin, ny = -cos;       // normal pointing away from slope surface
    var startD = 70;               // distance along slope from the top at s=0
    var pxPerUnit = 62;
    var dAlong = startD + s * pxPerUnit;
    var contactX = leftX + dAlong * cos;
    var contactY = baseY - (slopeLenPx - dAlong) * sin;
    var BS = 54;
    var cx = contactX + nx * BS / 2, cy = contactY + ny * BS / 2;

    ctx.clearRect(0, 0, W, H);
    ctx.fillStyle = "#0a0d16"; ctx.fillRect(0, 0, W, H);

    // ground
    ctx.strokeStyle = "#2b3355"; ctx.lineWidth = 3;
    ctx.beginPath(); ctx.moveTo(30, baseY); ctx.lineTo(W - 30, baseY); ctx.stroke();
    // slope body
    var footX = leftX + slopeLenPx * cos;
    ctx.fillStyle = "#141b36";
    ctx.beginPath();
    ctx.moveTo(leftX, baseY);
    ctx.lineTo(leftX, baseY - Math.tan(th) * slopeLenPx * cos);
    ctx.lineTo(footX, baseY);
    ctx.closePath(); ctx.fill();
    ctx.strokeStyle = "#7c8cff"; ctx.lineWidth = 3; ctx.stroke();

    // angle arc
    ctx.strokeStyle = "#96a0b5"; ctx.lineWidth = 2;
    ctx.beginPath(); ctx.arc(footX, baseY, 64, Math.PI - th, Math.PI, false); ctx.stroke();
    ctx.fillStyle = "#96a0b5"; ctx.font = "15px sans-serif"; ctx.textAlign = "center";
    ctx.fillText("θ=" + fmt(angleDeg, 0) + "°", footX - 84, baseY - 16);

    // block (rotated to slope)
    ctx.save();
    ctx.translate(cx, cy);
    ctx.rotate(th);
    ctx.fillStyle = slides ? "#ffa53d" : "#7c8cff";
    ctx.strokeStyle = "#eef2ff"; ctx.lineWidth = 2;
    ctx.beginPath(); ctx.rect(-BS / 2, -BS / 2, BS, BS); ctx.fill(); ctx.stroke();
    ctx.restore();

    // force vectors from block center; scale: mg -> 92px
    var S = 92;
    arrow(cx, cy, 0, S, "#ff5a6e");                              // gravity
    arrow(cx, cy, ux * S * sin, uy * S * sin, "#ffa53d");        // parallel
    arrow(cx, cy, -nx * S * cos, -ny * S * cos, "#56e1e9");      // perpendicular (into slope)
    var fric = slides ? mu * cos : Math.min(sin, mu * cos);
    arrow(cx, cy, -ux * S * fric, -uy * S * fric, "#9dff57");    // friction up-slope

    // readouts (per unit mass, N/kg)
    document.getElementById("if-state").textContent = slides
      ? (JA ? "滑っている" : "Sliding")
      : (JA ? "止まっている" : "At rest");
    document.getElementById("if-acc").textContent = fmt(acc, 2) + " m/s²";
    document.getElementById("if-fpar").textContent = fmt(G * sin, 2) + " N/kg";
    document.getElementById("if-ffric").textContent = fmt(mu * G * cos, 2) + " N/kg";

    requestAnimationFrame(step);
  }
  syncLabels();
  requestAnimationFrame(step);
})();
</script>
`;
  }
};
