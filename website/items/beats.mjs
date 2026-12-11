export default {
  slug: "beats",
  section: "lab",
  title: { en: "Beats — BLAYCE Lab", ja: "音のうなり — BLAYCE実験室" },
  desc: {
    en: "Play two tones with WebAudio, change their frequencies, and hear and see the beats as the waveform swells and fades.",
    ja: "WebAudioで2つの音を鳴らし周波数を変えて、うなりが強弱を繰り返す様子を耳と波形で確かめられるシミュレーションです。"
  },
  card: {
    en: "Two close tones make a pulsing beat. Hear it and see the waveform.",
    ja: "近い2つの音が作る「うなり」を、耳と波形で確かめよう。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← 実験室に戻る" : "← Back to Lab"}</a></p>
<h1>${ja ? "音のうなり" : "Beats"}</h1>
<p class="lead">${ja
      ? "周波数の近い2つの音を同時にならすと、音の大きさが周期的に強くなったり弱くなったりします。これが「うなり」です。2つの周波数を変えて、うなりの速さがどう変わるか聞いてみましょう。"
      : "Play two tones with close frequencies together and the loudness swells and fades periodically — these are beats. Change the two frequencies and listen to how the beat rate changes."}</p>

<style>
.be-wrap{max-width:760px;margin:0 auto}
.be-canvas{display:block;width:100%;max-width:100%;height:auto;background:#0a0d16;border:1px solid #232a44;border-radius:12px;touch-action:none}
.be-controls{display:grid;grid-template-columns:1fr 1fr;gap:12px 20px;margin:16px 0}
.be-ctl label{display:flex;justify-content:space-between;font-size:14px;color:#96a0b5;margin-bottom:6px}
.be-ctl label b{color:#eef2ff;font-variant-numeric:tabular-nums}
.be-ctl input[type=range]{width:100%;height:32px;accent-color:#56e1e9;cursor:pointer}
.be-btnrow{display:flex;gap:10px;margin:8px 0 4px}
.be-btn{flex:1;min-height:48px;border-radius:10px;border:1px solid #7c8cff;background:#7c8cff;color:#06070c;font-size:16px;font-weight:700;cursor:pointer}
.be-btn.be-stop{background:#10142a;color:#ff5a6e;border-color:#ff5a6e}
.be-read{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:10px;margin:14px 0}
.be-stat{background:#0d1122;border:1px solid #232a44;border-radius:10px;padding:10px 12px}
.be-stat span{display:block;font-size:12px;color:#96a0b5}
.be-stat b{font-size:20px;color:#56e1e9;font-variant-numeric:tabular-nums}
.be-warn{font-size:13px;color:#ffa53d}
@media(max-width:560px){.be-controls{grid-template-columns:1fr}}
</style>

<div class="be-wrap">
  <canvas class="be-canvas" id="be-cv" width="720" height="300"></canvas>
  <div class="be-btnrow">
    <button type="button" class="be-btn" id="be-toggle">${ja ? "▶ 音を鳴らす" : "▶ Play sound"}</button>
  </div>
  <p class="be-warn">${ja ? "⚠ 音が出ます。音量に注意してください（小さめの音量で鳴ります）。" : "⚠ Sound will play. Mind your volume (it plays quietly)."}</p>
  <div class="be-controls">
    <div class="be-ctl"><label><span>${ja ? "音1の周波数 f1" : "Tone 1 frequency f1"}</span><b id="be-f1v">440 Hz</b></label>
      <input type="range" id="be-f1" min="200" max="600" step="1" value="440"></div>
    <div class="be-ctl"><label><span>${ja ? "音2の周波数 f2" : "Tone 2 frequency f2"}</span><b id="be-f2v">444 Hz</b></label>
      <input type="range" id="be-f2" min="200" max="600" step="1" value="444"></div>
  </div>
  <div class="be-read">
    <div class="be-stat"><span>${ja ? "うなりの回数 |f1 − f2|" : "Beat rate |f1 − f2|"}</span><b id="be-rate">–</b></div>
    <div class="be-stat"><span>${ja ? "うなりの周期" : "Beat period"}</span><b id="be-period">–</b></div>
    <div class="be-stat"><span>${ja ? "平均の周波数" : "Average frequency"}</span><b id="be-avg">–</b></div>
  </div>
</div>

<h2>${ja ? "仕組み・見どころ" : "How it works"}</h2>
${ja ? `
<p>2つの音波を重ねると、山と山が重なる瞬間は振幅が大きくなり（強め合い）、山と谷が重なる瞬間は打ち消し合って小さくなります（弱め合い）。周波数が少しだけ違うと、この強め合いと弱め合いが周期的に繰り返され、音の大きさがうねるように聞こえます。これが<b>うなり</b>です。</p>
<p>1秒あたりのうなりの回数は、2つの周波数の差 <b>|f1 − f2|</b> に等しくなります。440 Hz と 444 Hz なら毎秒4回、周期は 0.25 秒です。差を大きくするほどうなりは速くなり、差が 15 Hz を超えるあたりから、うなりではなく「ざらついた音」として聞こえ始めます。逆に差を 0 にするとうなりは消え、一定の大きさの音になります。</p>
<p>波形の図では、細かい振動（平均周波数およそ 442 Hz の音）が、ゆっくり変化する包絡線（うなりの周期）に包まれている様子が見えます。数学的には sin の和の公式で、合成波は「平均周波数の振動 × 差の半分の周波数で変化する振幅」と書き表せます。</p>
<p>うなりは楽器の調律に使われます。ピアノやギターの調律師は、基準音と弦の音を同時にならしてうなりを聞き、うなりが消えるまで弦を調整します。うなりの回数を数えれば、周波数のずれを 1 Hz 以下の精度で測ることもできます。</p>`
: `
<p>When two sound waves overlap, peaks meeting peaks make the amplitude large (constructive interference) and peaks meeting troughs cancel it out. If the frequencies differ slightly, these moments alternate periodically and the loudness seems to pulse — these are <b>beats</b>.</p>
<p>The number of beats per second equals the frequency difference, <b>|f1 − f2|</b>. Tones at 440 Hz and 444 Hz beat 4 times per second, a period of 0.25 s. A larger difference beats faster; beyond about 15 Hz it stops sounding like pulsing and becomes roughness. At zero difference the beats vanish and the loudness stays constant.</p>
<p>In the waveform, the fast oscillation (the average frequency, about 442 Hz) is wrapped in a slowly varying envelope (the beat period). Mathematically, the sum-of-sines identity writes the combined wave as an average-frequency oscillation whose amplitude varies at half the difference frequency.</p>
<p>Beats are a tuning tool: piano and guitar tuners sound a reference tone together with a string and adjust until the beats disappear. Counting beats can measure a frequency offset to better than 1 Hz.</p>`}
</div></section>
<script>
(function(){
  var JA = ${ja};
  var cv = document.getElementById("be-cv");
  var ctx = cv.getContext("2d");
  var W = cv.width, H = cv.height;

  var f1 = 440, f2 = 444;
  var audio = null, osc1 = null, osc2 = null, gain = null;
  var playing = false;
  var t0 = performance.now();

  function fmt(x, d){ return Number.isFinite(x) ? x.toFixed(d) : "–"; }

  function refresh(){
    document.getElementById("be-f1v").textContent = fmt(f1, 0) + " Hz";
    document.getElementById("be-f2v").textContent = fmt(f2, 0) + " Hz";
    var diff = Math.abs(f1 - f2);
    document.getElementById("be-rate").textContent = fmt(diff, 0) + (JA ? " 回/秒" : " /s");
    document.getElementById("be-period").textContent = diff > 0 ? fmt(1 / diff, 2) + (JA ? " 秒" : " s") : (JA ? "うなりなし" : "no beats");
    document.getElementById("be-avg").textContent = fmt((f1 + f2) / 2, 0) + " Hz";
    if (playing && osc1 && osc2){
      osc1.frequency.setTargetAtTime(f1, audio.currentTime, 0.02);
      osc2.frequency.setTargetAtTime(f2, audio.currentTime, 0.02);
    }
  }
  document.getElementById("be-f1").addEventListener("input", function(e){ f1 = parseFloat(e.target.value); refresh(); });
  document.getElementById("be-f2").addEventListener("input", function(e){ f2 = parseFloat(e.target.value); refresh(); });

  var btn = document.getElementById("be-toggle");
  function setBtn(){
    btn.textContent = playing
      ? (JA ? "■ 音を止める" : "■ Stop sound")
      : (JA ? "▶ 音を鳴らす" : "▶ Play sound");
    btn.classList.toggle("be-stop", playing);
  }
  btn.addEventListener("click", function(){
    if (!playing){
      var AC = window.AudioContext || window.webkitAudioContext;
      if (typeof AC !== "function") return;
      if (!audio){
        audio = new AC();
        gain = audio.createGain();
        gain.gain.value = 0.0;
        gain.connect(audio.destination);
      }
      if (audio.state === "suspended") audio.resume();
      osc1 = audio.createOscillator(); osc1.type = "sine"; osc1.frequency.value = f1;
      osc2 = audio.createOscillator(); osc2.type = "sine"; osc2.frequency.value = f2;
      var g1 = audio.createGain(); g1.gain.value = 0.5;
      var g2 = audio.createGain(); g2.gain.value = 0.5;
      osc1.connect(g1); g1.connect(gain);
      osc2.connect(g2); g2.connect(gain);
      gain.gain.cancelScheduledValues(audio.currentTime);
      gain.gain.setTargetAtTime(0.12, audio.currentTime, 0.05);
      osc1.start(); osc2.start();
      playing = true;
    } else {
      if (audio && gain){
        gain.gain.setTargetAtTime(0.0, audio.currentTime, 0.03);
      }
      var o1 = osc1, o2 = osc2;
      setTimeout(function(){
        if (o1) { try { o1.stop(); } catch (e) {} }
        if (o2) { try { o2.stop(); } catch (e) {} }
      }, 200);
      osc1 = null; osc2 = null;
      playing = false;
    }
    setBtn();
  });

  function draw(now){
    var t = (now - t0) / 1000;
    ctx.clearRect(0, 0, W, H);
    ctx.fillStyle = "#0a0d16"; ctx.fillRect(0, 0, W, H);
    var midY = H / 2, amp = H * 0.36;
    // axis
    ctx.strokeStyle = "#232a44"; ctx.lineWidth = 1;
    ctx.beginPath(); ctx.moveTo(0, midY); ctx.lineTo(W, midY); ctx.stroke();

    var span = 1.2; // seconds shown across the canvas
    // envelope (dashed)
    var diff = Math.abs(f1 - f2);
    ctx.strokeStyle = "rgba(124,140,255,0.55)"; ctx.lineWidth = 1.5;
    ctx.setLineDash([5, 5]);
    [1, -1].forEach(function(sign){
      ctx.beginPath();
      for (var x = 0; x <= W; x += 3){
        var tt = t - span + span * x / W;
        var env = Math.abs(Math.cos(Math.PI * diff * tt));
        var y = midY - sign * amp * env;
        if (x === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
      }
      ctx.stroke();
    });
    ctx.setLineDash([]);

    // summed waveform (slowed visually: use scaled frequencies for display)
    var scale = 0.06; // display time dilation so individual cycles are visible
    ctx.strokeStyle = playing ? "#56e1e9" : "#3d5a66";
    ctx.lineWidth = 2;
    ctx.beginPath();
    for (var x = 0; x <= W; x += 2){
      var tt = t - span + span * x / W;
      var s = 0.5 * Math.sin(2 * Math.PI * f1 * scale * tt * 8)
            + 0.5 * Math.sin(2 * Math.PI * f2 * scale * tt * 8);
      // keep envelope timing true to real beat rate:
      var env = Math.cos(Math.PI * diff * tt);
      var carrier = Math.sin(2 * Math.PI * ((f1 + f2) / 2) * scale * tt * 8);
      var y = midY - amp * env * carrier;
      if (x === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    }
    ctx.stroke();

    ctx.fillStyle = "#96a0b5"; ctx.font = "13px sans-serif"; ctx.textAlign = "left";
    ctx.fillText(JA ? "合成波形（破線 = うなりの包絡線）" : "Combined waveform (dashed = beat envelope)", 12, 22);
    if (!playing){
      ctx.fillStyle = "#96a0b5"; ctx.font = "15px sans-serif"; ctx.textAlign = "center";
      ctx.fillText(JA ? "音は止まっています" : "Sound is off", W / 2, H - 18);
    }
    requestAnimationFrame(draw);
  }
  refresh();
  setBtn();
  requestAnimationFrame(draw);
})();
</script>
`;
  }
};
