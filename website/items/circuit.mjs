export default {
  slug: "circuit",
  section: "lab",
  title: { en: "Electric Circuit — BLAYCE Lab", ja: "電気回路 — BLAYCE実験室" },
  desc: {
    en: "Build a series or parallel circuit, change the voltage and resistance, and watch the current flow with Ohm's law in your browser.",
    ja: "直列・並列回路を切り替えて電圧と抵抗値を変え、オームの法則で電流の流れをブラウザで観察できる物理シミュレーションです。"
  },
  card: {
    en: "Series vs. parallel: change voltage and resistance and watch electrons flow.",
    ja: "直列と並列を切り替えて、電圧・抵抗と電流の関係を目で見よう。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← 実験室に戻る" : "← Back to Lab"}</a></p>
<h1>${ja ? "電気回路" : "Electric Circuit"}</h1>
<p class="lead">${ja
      ? "電池と2つの抵抗をつないだ回路です。直列と並列を切り替え、電圧と抵抗値を変えると、導線の中を流れる電子の速さと電流の大きさがどう変わるか観察できます。"
      : "A battery connected to two resistors. Switch between series and parallel, change the voltage and resistance, and watch how fast the electrons move and how large the current becomes."}</p>

<style>
.ct-wrap{max-width:760px;margin:0 auto}
.ct-canvas{display:block;width:100%;max-width:100%;height:auto;background:#0a0d16;border:1px solid #232a44;border-radius:12px;touch-action:none}
.ct-controls{display:grid;grid-template-columns:1fr 1fr;gap:12px 20px;margin:16px 0}
.ct-ctl label{display:flex;justify-content:space-between;font-size:14px;color:#96a0b5;margin-bottom:6px}
.ct-ctl label b{color:#eef2ff;font-variant-numeric:tabular-nums}
.ct-ctl input[type=range]{width:100%;height:32px;accent-color:#7c8cff;cursor:pointer}
.ct-modes{display:flex;gap:10px;margin:4px 0 8px}
.ct-mode{flex:1;min-height:44px;border-radius:10px;border:1px solid #2b3355;background:#10142a;color:#96a0b5;font-size:15px;cursor:pointer}
.ct-mode.ct-on{background:#7c8cff;color:#06070c;font-weight:700;border-color:#7c8cff}
.ct-read{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:10px;margin:14px 0}
.ct-stat{background:#0d1122;border:1px solid #232a44;border-radius:10px;padding:10px 12px}
.ct-stat span{display:block;font-size:12px;color:#96a0b5}
.ct-stat b{font-size:20px;color:#56e1e9;font-variant-numeric:tabular-nums}
@media(max-width:560px){.ct-controls{grid-template-columns:1fr}}
</style>

<div class="ct-wrap">
  <div class="ct-modes">
    <button type="button" class="ct-mode ct-on" id="ct-series">${ja ? "直列つなぎ" : "Series"}</button>
    <button type="button" class="ct-mode" id="ct-parallel">${ja ? "並列つなぎ" : "Parallel"}</button>
  </div>
  <canvas class="ct-canvas" id="ct-cv" width="720" height="400"></canvas>
  <div class="ct-controls">
    <div class="ct-ctl"><label><span>${ja ? "電池の電圧 V" : "Battery voltage V"}</span><b id="ct-vv">6.0 V</b></label>
      <input type="range" id="ct-v" min="1" max="12" step="0.5" value="6"></div>
    <div class="ct-ctl"><label><span>${ja ? "抵抗 R1" : "Resistor R1"}</span><b id="ct-r1v">10 Ω</b></label>
      <input type="range" id="ct-r1" min="1" max="100" step="1" value="10"></div>
    <div class="ct-ctl"><label><span>${ja ? "抵抗 R2" : "Resistor R2"}</span><b id="ct-r2v">20 Ω</b></label>
      <input type="range" id="ct-r2" min="1" max="100" step="1" value="20"></div>
  </div>
  <div class="ct-read">
    <div class="ct-stat"><span>${ja ? "合成抵抗 R" : "Total resistance R"}</span><b id="ct-rt">–</b></div>
    <div class="ct-stat"><span>${ja ? "電流 I（全体）" : "Current I (total)"}</span><b id="ct-it">–</b></div>
    <div class="ct-stat"><span>${ja ? "消費電力 P" : "Power P"}</span><b id="ct-pt">–</b></div>
    <div class="ct-stat"><span id="ct-branch-label">${ja ? "各抵抗の電圧" : "Voltage per resistor"}</span><b id="ct-branch">–</b></div>
  </div>
</div>

<h2>${ja ? "仕組み・見どころ" : "How it works"}</h2>
${ja ? `
<p>電流の大きさはオームの法則 <b>I = V / R</b> で決まります。電圧を上げるか抵抗を小さくすると電流が増え、導線の中の電子（黄色い点）の流れも速くなります。消費電力は <b>P = V × I</b> で、抵抗が発熱してエネルギーを消費する割合を表します。</p>
<p><b>直列つなぎ</b>では、2つの抵抗を電流が順番に通ります。合成抵抗は R = R1 + R2 と単純に足し算になり、電圧は抵抗の大きさに比例して分かれます（大きい抵抗ほど多くの電圧を受け持ちます）。電流は回路のどこでも同じです。</p>
<p><b>並列つなぎ</b>では、電流の通り道が2本に分かれます。どちらの抵抗にも電池の電圧がそのままかかり、合成抵抗は 1/R = 1/R1 + 1/R2 となり、どちらの抵抗よりも小さくなります。そのため全体の電流は直列のときより大きくなります。家庭のコンセントが並列なのは、機器ごとに同じ電圧を供給し、1つ切れても他が止まらないようにするためです。</p>
<p>試してみよう：R1 = R2 = 10 Ω、V = 6 V のとき、直列の電流と並列の電流は何倍違うでしょう？　並列では合成抵抗が 5 Ω になるので、電流は直列（20 Ω）の4倍になります。</p>`
: `
<p>The current follows Ohm's law, <b>I = V / R</b>. Raise the voltage or lower the resistance and the current grows — the electrons (yellow dots) in the wire move faster. The power consumed is <b>P = V × I</b>, the rate at which the resistors turn electrical energy into heat.</p>
<p>In a <b>series</b> circuit the current passes through both resistors one after another. Resistances simply add, R = R1 + R2, and the voltage splits in proportion to each resistance. The current is the same everywhere in the loop.</p>
<p>In a <b>parallel</b> circuit the current has two paths. Each resistor sees the full battery voltage, and the total resistance follows 1/R = 1/R1 + 1/R2, which is smaller than either resistor alone — so the total current is larger than in series. Household wiring is parallel so every appliance gets the same voltage and one failure does not stop the rest.</p>
<p>Try it: with R1 = R2 = 10 Ω and V = 6 V, how many times larger is the parallel current? The parallel total is 5 Ω, so the current is four times the series value (20 Ω).</p>`}
</div></section>
<script>
(function(){
  var JA = ${ja};
  var cv = document.getElementById("ct-cv");
  var ctx = cv.getContext("2d");
  var W = cv.width, H = cv.height;
  var mode = "series";
  var phase = 0, last = performance.now();

  function val(id){ return parseFloat(document.getElementById(id).value); }
  function fmt(x, d){ return Number.isFinite(x) ? x.toFixed(d) : "–"; }

  function calc(){
    var V = val("ct-v"), R1 = val("ct-r1"), R2 = val("ct-r2");
    var R, I, branch;
    if (mode === "series"){
      R = R1 + R2; I = V / R;
      branch = fmt(I * R1, 1) + " V / " + fmt(I * R2, 1) + " V";
    } else {
      R = (R1 * R2) / (R1 + R2); I = V / R;
      branch = fmt(V / R1, 2) + " A / " + fmt(V / R2, 2) + " A";
    }
    return { V:V, R1:R1, R2:R2, R:R, I:I, P:V * I, branch:branch };
  }

  function refresh(){
    var c = calc();
    document.getElementById("ct-vv").textContent = fmt(c.V, 1) + " V";
    document.getElementById("ct-r1v").textContent = fmt(c.R1, 0) + " Ω";
    document.getElementById("ct-r2v").textContent = fmt(c.R2, 0) + " Ω";
    document.getElementById("ct-rt").textContent = fmt(c.R, 1) + " Ω";
    document.getElementById("ct-it").textContent = fmt(c.I, 2) + " A";
    document.getElementById("ct-pt").textContent = fmt(c.P, 1) + " W";
    document.getElementById("ct-branch").textContent = c.branch;
    document.getElementById("ct-branch-label").textContent = mode === "series"
      ? (JA ? "各抵抗の電圧 (R1 / R2)" : "Voltage per resistor (R1 / R2)")
      : (JA ? "各枝の電流 (R1 / R2)" : "Branch current (R1 / R2)");
  }

  function setMode(m){
    mode = m;
    document.getElementById("ct-series").classList.toggle("ct-on", m === "series");
    document.getElementById("ct-parallel").classList.toggle("ct-on", m === "parallel");
    refresh();
  }
  document.getElementById("ct-series").addEventListener("click", function(){ setMode("series"); });
  document.getElementById("ct-parallel").addEventListener("click", function(){ setMode("parallel"); });
  ["ct-v","ct-r1","ct-r2"].forEach(function(id){
    document.getElementById(id).addEventListener("input", refresh);
  });

  // Circuit geometry: rectangle loop
  var X0 = 110, X1 = 610, Y0 = 90, Y1 = 310, YM = 200;
  function resistor(x, y, label, ohms){
    ctx.fillStyle = "#141b36";
    ctx.strokeStyle = "#7c8cff"; ctx.lineWidth = 2;
    ctx.beginPath(); ctx.rect(x - 45, y - 16, 90, 32); ctx.fill(); ctx.stroke();
    ctx.fillStyle = "#eef2ff"; ctx.font = "bold 15px sans-serif";
    ctx.textAlign = "center"; ctx.textBaseline = "middle";
    ctx.fillText(label + " " + ohms + "Ω", x, y);
  }
  function wire(points){
    ctx.strokeStyle = "#3d4a7a"; ctx.lineWidth = 4; ctx.lineJoin = "round";
    ctx.beginPath();
    ctx.moveTo(points[0][0], points[0][1]);
    for (var i = 1; i < points.length; i++) ctx.lineTo(points[i][0], points[i][1]);
    ctx.stroke();
  }
  // paths as polylines with cumulative lengths, for electron dots
  function makePath(points){
    var segs = [], total = 0;
    for (var i = 1; i < points.length; i++){
      var dx = points[i][0] - points[i-1][0], dy = points[i][1] - points[i-1][1];
      var len = Math.hypot(dx, dy);
      segs.push({ x:points[i-1][0], y:points[i-1][1], dx:dx/len, dy:dy/len, len:len, start:total });
      total += len;
    }
    return { segs:segs, total:total };
  }
  function pointAt(path, d){
    d = ((d % path.total) + path.total) % path.total;
    for (var i = 0; i < path.segs.length; i++){
      var s = path.segs[i];
      if (d <= s.start + s.len){
        var t = d - s.start;
        return [s.x + s.dx * t, s.y + s.dy * t];
      }
    }
    var lastSeg = path.segs[path.segs.length - 1];
    return [lastSeg.x + lastSeg.dx * lastSeg.len, lastSeg.y + lastSeg.dy * lastSeg.len];
  }
  function dots(path, count, speed, offset){
    ctx.fillStyle = "#ffd84d";
    for (var i = 0; i < count; i++){
      var d = offset + (path.total / count) * i;
      var p = pointAt(path, d);
      ctx.beginPath(); ctx.arc(p[0], p[1], 4, 0, Math.PI * 2); ctx.fill();
    }
  }
  function battery(V){
    var cx = X0, cy = YM;
    ctx.fillStyle = "#0a0d16";
    ctx.fillRect(cx - 26, cy - 34, 52, 68);
    ctx.strokeStyle = "#eef2ff"; ctx.lineWidth = 3;
    ctx.beginPath(); ctx.moveTo(cx - 20, cy - 12); ctx.lineTo(cx + 20, cy - 12); ctx.stroke();
    ctx.lineWidth = 7;
    ctx.beginPath(); ctx.moveTo(cx - 11, cy + 12); ctx.lineTo(cx + 11, cy + 12); ctx.stroke();
    ctx.fillStyle = "#56e1e9"; ctx.font = "bold 16px sans-serif";
    ctx.textAlign = "center";
    ctx.fillText(fmt(V, 1) + " V", cx, cy + 58);
    ctx.fillStyle = "#96a0b5"; ctx.font = "13px sans-serif";
    ctx.fillText(JA ? "電池" : "Battery", cx, cy - 52);
  }

  function draw(now){
    var dt = Math.min(0.05, (now - last) / 1000); last = now;
    var c = calc();
    phase += dt * (30 + c.I * 90); // electron speed grows with current
    ctx.clearRect(0, 0, W, H);
    ctx.fillStyle = "#0a0d16"; ctx.fillRect(0, 0, W, H);

    if (mode === "series"){
      var loop = [[X0,Y1],[X0,Y0],[X1,Y0],[X1,Y1],[X0,Y1]];
      wire(loop);
      resistor(300, Y0, "R1", c.R1);
      resistor(480, Y0, "R2", c.R2);
      battery(c.V);
      dots(makePath(loop), 26, c.I, phase);
    } else {
      var top = [[X0,Y1],[X0,Y0],[X1,Y0],[X1,YM]];
      var mid = [[X0,YM],[X1,YM]];
      var bot = [[X1,YM],[X1,Y1],[X0,Y1]];
      wire([[X0,Y1],[X0,Y0],[X1,Y0],[X1,Y1],[X0,Y1]]);
      wire(mid);
      // junction nodes
      ctx.fillStyle = "#eef2ff";
      [[X0,YM],[X1,YM]].forEach(function(p){
        ctx.beginPath(); ctx.arc(p[0], p[1], 5, 0, Math.PI * 2); ctx.fill();
      });
      resistor(360, Y0, "R1", c.R1);
      resistor(360, YM, "R2", c.R2);
      battery(c.V);
      var i1 = c.V / c.R1, i2 = c.V / c.R2;
      dots(makePath(top.concat(bot)), 20, c.I, phase * (0.4 + i1 / Math.max(c.I, 0.001)));
      dots(makePath([[X0,YM],[X1,YM],[X1,Y1],[X0,Y1],[X0,YM]]), 14, c.I, phase * (0.4 + i2 / Math.max(c.I, 0.001)));
    }

    ctx.fillStyle = "#96a0b5"; ctx.font = "14px sans-serif"; ctx.textAlign = "center";
    ctx.fillText("I = " + fmt(c.I, 2) + " A", W / 2, H - 22);
    requestAnimationFrame(draw);
  }
  refresh();
  requestAnimationFrame(draw);
})();
</script>
`;
  }
};
