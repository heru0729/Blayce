export default {
  slug: "metronome",
  section: "tools",
  title: { en: "Metronome — BLAYCE Tools", ja: "メトロノーム — BLAYCE ツール集" },
  desc: {
    en: "Free online metronome with accurate WebAudio timing. Set BPM from 40 to 240, choose 2/4, 3/4, 4/4, or 6/8, and tap the tempo.",
    ja: "無料のオンラインメトロノーム。WebAudioによる正確なタイミング、BPM 40〜240、拍子選択（2/4・3/4・4/4・6/8）、タップテンポ対応。"
  },
  card: {
    en: "Accurate metronome with tap tempo and time signatures.",
    ja: "タップテンポ・拍子選択つきの正確なメトロノーム。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "メトロノーム" : "Metronome"}</h1>
<p class="lead">${ja ? "正確なタイミングで刻む、ブラウザで使えるメトロノーム。" : "A browser metronome with precise, steady timing."}</p>
<style>
.mt-stage{margin-top:24px;padding:32px 20px;text-align:center;background:#0a0d16;border:1px solid rgba(124,140,255,.25);border-radius:16px}
.mt-bpm{font-size:72px;font-weight:800;line-height:1;color:#eef2ff}
.mt-bpm small{font-size:18px;font-weight:400;color:#96a0b5}
.mt-tempo-name{margin-top:8px;font-size:15px;color:#56e1e9;min-height:22px}
.mt-dots{display:flex;justify-content:center;gap:14px;margin:26px 0 6px;min-height:26px}
.mt-dot{width:22px;height:22px;border-radius:50%;background:rgba(124,140,255,.18);border:1px solid rgba(124,140,255,.45);transition:background .05s,transform .05s}
.mt-dot.mt-accent{border-color:#fbbf24}
.mt-dot.mt-on{background:#56e1e9;transform:scale(1.25)}
.mt-dot.mt-accent.mt-on{background:#fbbf24}
.mt-controls{max-width:560px;margin:24px auto 0}
.mt-field{margin-bottom:18px;text-align:left}
.mt-field label{display:block;margin:0 0 8px;font-size:14px;color:#96a0b5}
.mt-range{width:100%;height:36px;accent-color:#7c8cff}
.mt-select{width:100%;box-sizing:border-box;min-height:44px;padding:10px 12px;font-size:16px;color:#eef2ff;background:#0a0d16;border:1px solid rgba(124,140,255,.35);border-radius:12px}
.mt-row{display:flex;flex-wrap:wrap;gap:10px;justify-content:center;margin-top:20px}
.mt-btn{min-height:48px;padding:12px 26px;font-size:17px;border-radius:999px;border:1px solid rgba(124,140,255,.5);background:rgba(124,140,255,.15);color:#eef2ff;cursor:pointer}
.mt-btn:hover{background:rgba(124,140,255,.3)}
.mt-btn-main{background:#7c8cff;color:#06070c;font-weight:700;border-color:#7c8cff;min-width:160px}
.mt-btn-main:hover{background:#93a2ff}
.mt-btn-main.mt-playing{background:#fb7185;border-color:#fb7185}
.mt-note{margin-top:14px;font-size:13px;color:#96a0b5}
.mt-how{margin-top:40px;color:#c6cde0;line-height:1.9}
.mt-how h2{color:#eef2ff}
</style>
<div class="mt-stage">
  <div class="mt-bpm"><span id="mt-bpm-val">100</span> <small>BPM</small></div>
  <div id="mt-tempo-name" class="mt-tempo-name"></div>
  <div id="mt-dots" class="mt-dots"></div>
  <div class="mt-controls">
    <div class="mt-field">
      <label for="mt-bpm">${ja ? "テンポ（BPM 40〜240）" : "Tempo (BPM 40–240)"}</label>
      <input id="mt-bpm" class="mt-range" type="range" min="40" max="240" value="100">
    </div>
    <div class="mt-field">
      <label for="mt-sig">${ja ? "拍子" : "Time signature"}</label>
      <select id="mt-sig" class="mt-select">
        <option value="2">2/4</option>
        <option value="3">3/4</option>
        <option value="4" selected>4/4</option>
        <option value="6">6/8</option>
      </select>
    </div>
  </div>
  <div class="mt-row">
    <button id="mt-toggle" class="mt-btn mt-btn-main" type="button">${ja ? "▶ 開始" : "▶ Start"}</button>
    <button id="mt-tap" class="mt-btn" type="button">${ja ? "タップテンポ" : "Tap tempo"}</button>
  </div>
  <div class="mt-note">${ja ? "音が出ます。音量にご注意ください（初期状態では無音です）。" : "Sound will play when started. Mind your volume (silent until you press Start)."}</div>
</div>
<div class="mt-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>スライダーでテンポ（BPM）を決め、拍子を選んで「開始」を押すと、拍ごとにクリック音が鳴ります。1拍目は高い音と黄色いドットで強調されるので、小節の頭が分かりやすくなっています。6/8拍子では1拍目と4拍目が強調されます。</p>
<ul>
<li><b>タップテンポ</b>: 曲に合わせて「タップテンポ」ボタンを数回叩くと、その間隔からBPMを自動で算出します。</li>
<li><b>正確さ</b>: WebAudioの先読みスケジューリングで音を予約しているため、長時間鳴らしてもテンポがずれにくい仕組みです。</li>
<li>楽器の練習、歌やダンスのリズム取り、ランニングのピッチ確認などにどうぞ。</li>
</ul>` : `
<p>Set the tempo with the slider, choose a time signature, and press Start. Each beat plays a click, with the first beat of the bar accented by a higher pitch and a yellow dot. In 6/8, beats 1 and 4 are accented.</p>
<ul>
<li><b>Tap tempo</b>: tap the Tap tempo button a few times along with a song and the BPM is calculated from your taps.</li>
<li><b>Accuracy</b>: clicks are scheduled ahead of time with WebAudio lookahead scheduling, so the tempo stays steady over long sessions.</li>
<li>Great for instrument practice, singing and dance rhythm, or checking your running cadence.</li>
</ul>`}
</div>
<script>
(function(){
var JA = ${ja};
var bpmInput = document.getElementById("mt-bpm");
var bpmVal = document.getElementById("mt-bpm-val");
var tempoName = document.getElementById("mt-tempo-name");
var sigSelect = document.getElementById("mt-sig");
var dotsEl = document.getElementById("mt-dots");
var toggleBtn = document.getElementById("mt-toggle");
var tapBtn = document.getElementById("mt-tap");
var bpm = 100;
var beatsPerBar = 4;
var playing = false;
var audioCtx = null;
var timerId = null;
var nextNoteTime = 0;
var currentBeat = 0;
var queue = [];
var rafId = null;
var taps = [];

function tempoLabel(b){
  if (b < 60) return JA ? "Largo（ゆっくりと）" : "Largo";
  if (b < 76) return JA ? "Adagio（ゆるやかに）" : "Adagio";
  if (b < 108) return JA ? "Andante（歩く速さで）" : "Andante";
  if (b < 132) return JA ? "Moderato（中くらいの速さで）" : "Moderato";
  if (b < 168) return JA ? "Allegro（速く）" : "Allegro";
  if (b < 200) return JA ? "Vivace（活発に）" : "Vivace";
  return JA ? "Presto（急速に）" : "Presto";
}
function isAccent(beat){
  if (beat === 0) return true;
  if (beatsPerBar === 6 && beat === 3) return true;
  return false;
}
function buildDots(){
  dotsEl.innerHTML = "";
  for (var i = 0; i < beatsPerBar; i++){
    var d = document.createElement("div");
    d.className = "mt-dot" + (isAccent(i) ? " mt-accent" : "");
    dotsEl.appendChild(d);
  }
}
function setBpm(b){
  bpm = Math.min(240, Math.max(40, Math.round(b)));
  bpmInput.value = bpm;
  bpmVal.textContent = bpm;
  tempoName.textContent = tempoLabel(bpm);
}
bpmInput.addEventListener("input", function(){ setBpm(parseInt(bpmInput.value, 10)); });
sigSelect.addEventListener("change", function(){
  beatsPerBar = parseInt(sigSelect.value, 10);
  currentBeat = 0;
  buildDots();
});
function click(time, accent){
  var osc = audioCtx.createOscillator();
  var gain = audioCtx.createGain();
  osc.frequency.value = accent ? 1568 : 1046;
  gain.gain.setValueAtTime(0.0001, time);
  gain.gain.exponentialRampToValueAtTime(accent ? 0.22 : 0.15, time + 0.002);
  gain.gain.exponentialRampToValueAtTime(0.0001, time + 0.06);
  osc.connect(gain);
  gain.connect(audioCtx.destination);
  osc.start(time);
  osc.stop(time + 0.08);
}
function scheduler(){
  while (nextNoteTime < audioCtx.currentTime + 0.12){
    click(nextNoteTime, isAccent(currentBeat));
    queue.push({ beat: currentBeat, time: nextNoteTime });
    nextNoteTime += 60 / bpm;
    currentBeat = (currentBeat + 1) % beatsPerBar;
  }
}
function drawLoop(){
  if (!playing) return;
  var now = audioCtx.currentTime;
  while (queue.length && queue[0].time <= now){
    var item = queue.shift();
    var dots = dotsEl.children;
    for (var i = 0; i < dots.length; i++){
      dots[i].classList.toggle("mt-on", i === item.beat);
    }
  }
  rafId = requestAnimationFrame(drawLoop);
}
function start(){
  if (!audioCtx){
    var AC = window.AudioContext || window.webkitAudioContext;
    audioCtx = new AC();
  }
  if (audioCtx.state === "suspended") audioCtx.resume();
  playing = true;
  currentBeat = 0;
  queue = [];
  nextNoteTime = audioCtx.currentTime + 0.06;
  scheduler();
  timerId = setInterval(scheduler, 25);
  rafId = requestAnimationFrame(drawLoop);
  toggleBtn.textContent = JA ? "■ 停止" : "■ Stop";
  toggleBtn.classList.add("mt-playing");
}
function stop(){
  playing = false;
  if (timerId) clearInterval(timerId);
  if (rafId) cancelAnimationFrame(rafId);
  queue = [];
  var dots = dotsEl.children;
  for (var i = 0; i < dots.length; i++) dots[i].classList.remove("mt-on");
  toggleBtn.textContent = JA ? "▶ 開始" : "▶ Start";
  toggleBtn.classList.remove("mt-playing");
}
toggleBtn.addEventListener("click", function(){
  if (playing) stop(); else start();
});
tapBtn.addEventListener("click", function(){
  var now = performance.now();
  if (taps.length && now - taps[taps.length - 1] > 2000) taps = [];
  taps.push(now);
  if (taps.length > 6) taps.shift();
  if (taps.length >= 2){
    var intervals = [];
    for (var i = 1; i < taps.length; i++) intervals.push(taps[i] - taps[i - 1]);
    var avg = intervals.reduce(function(a, b){ return a + b; }, 0) / intervals.length;
    if (Number.isFinite(avg) && avg > 0) setBpm(60000 / avg);
  }
});
setBpm(100);
buildDots();
})();
</script>
</div></section>`;
  }
};
