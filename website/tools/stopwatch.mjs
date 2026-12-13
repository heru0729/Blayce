export default {
  slug: "stopwatch",
  section: "tools",
  title: { en: "Stopwatch — BLAYCE Tools", ja: "ストップウォッチ — BLAYCE ツール集" },
  desc: {
    en: "A simple online stopwatch with centisecond precision and lap times. Start and pause with the space key. Everything runs in your browser.",
    ja: "1/100秒まで表示できるシンプルなオンラインストップウォッチ。ラップタイムの記録とスペースキーでの開始・一時停止に対応。処理はすべてブラウザ内で完結します。"
  },
  card: {
    en: "Time anything with laps, down to the centisecond.",
    ja: "ラップ記録付き、1/100秒まで測れるストップウォッチ。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.sw-wrap{max-width:720px;margin:0 auto}
.sw-back{color:#56e1e9;text-decoration:none;font-size:14px}
.sw-panel{background:rgba(17,22,38,.74);border:1px solid rgba(150,160,181,.25);border-radius:16px;padding:28px 20px;text-align:center;margin:18px 0}
.sw-time{font-size:clamp(44px,11vw,76px);font-weight:700;color:#eef2ff;font-variant-numeric:tabular-nums;letter-spacing:.02em;line-height:1.1}
.sw-time .sw-cs{color:#56e1e9}
.sw-actions{display:flex;gap:10px;flex-wrap:wrap;justify-content:center;margin-top:20px}
.sw-btn{min-height:48px;padding:12px 28px;border-radius:10px;border:1px solid rgba(124,140,255,.6);background:rgba(124,140,255,.15);color:#eef2ff;font-size:16px;cursor:pointer}
.sw-btn:hover{background:rgba(124,140,255,.3)}
.sw-btn:disabled{opacity:.4;cursor:default}
.sw-btn-main{border-color:rgba(86,225,233,.7);background:rgba(86,225,233,.15)}
.sw-btn-main:hover{background:rgba(86,225,233,.3)}
.sw-laps{list-style:none;margin:18px 0;padding:0}
.sw-laps li{display:flex;justify-content:space-between;gap:12px;padding:10px 16px;border:1px solid rgba(150,160,181,.25);border-radius:10px;background:rgba(17,22,38,.74);margin-bottom:8px;color:#dbe2f5;font-variant-numeric:tabular-nums}
.sw-laps li span:first-child{color:#96a0b5}
.sw-empty{color:#96a0b5;font-size:14px;text-align:center}
.sw-note{color:#96a0b5;font-size:14px;line-height:1.8}
.sw-how{margin-top:36px;line-height:1.9;color:#dbe2f5}
.sw-how h2{color:#eef2ff}
</style>
<div class="sw-wrap">
<a class="sw-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "ストップウォッチ" : "Stopwatch"}</h1>
<p class="lead">${ja ? "1/100秒まで表示できるストップウォッチです。ラップタイムの記録にも対応しています。" : "A stopwatch with centisecond precision and lap recording."}</p>
<div class="sw-panel">
<div class="sw-time" id="sw-time">00:00<span class="sw-cs">.00</span></div>
<div class="sw-actions">
<button type="button" class="sw-btn sw-btn-main" id="sw-toggle">${ja ? "スタート" : "Start"}</button>
<button type="button" class="sw-btn" id="sw-lap" disabled>${ja ? "ラップ" : "Lap"}</button>
<button type="button" class="sw-btn" id="sw-reset">${ja ? "リセット" : "Reset"}</button>
</div>
</div>
<ul class="sw-laps" id="sw-laps"></ul>
<p class="sw-empty" id="sw-empty">${ja ? "ラップはまだ記録されていません。" : "No laps recorded yet."}</p>
<p class="sw-note">${ja ? "キーボードのスペースキーでもスタート／一時停止できます（入力欄にフォーカスがある場合は除く）。" : "You can also start and pause with the space key (unless focus is in an input field)."}</p>
<div class="sw-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>「スタート」を押すと計測が始まり、もう一度押すと一時停止します。計測中に「ラップ」を押すと、その時点のタイムと前回ラップからの差がリストに追加されます。「リセット」で0に戻り、ラップもすべて消えます。</p>
<ul>
<li>表示は「分:秒.1/100秒」です。1時間を超えると「時:分:秒.1/100秒」に切り替わります。</li>
<li>スペースキーでスタート／一時停止ができます。ページをスクロールさせたくないときは、先にボタンを一度クリックしてください。</li>
<li>計測はすべてブラウザの中で行われ、データがサーバーへ送信されることはありません。</li>
</ul>` : `
<p>Press Start to begin timing and press it again to pause. While running, Lap adds the current time and the split since the previous lap to the list. Reset returns everything to zero and clears the laps.</p>
<ul>
<li>The display shows minutes, seconds and centiseconds, switching to hours after the first hour.</li>
<li>The space key starts and pauses the timer. Click a button first if you do not want the page to scroll.</li>
<li>All timing happens inside your browser; nothing is sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var display = document.getElementById("sw-time");
  var toggleBtn = document.getElementById("sw-toggle");
  var lapBtn = document.getElementById("sw-lap");
  var resetBtn = document.getElementById("sw-reset");
  var lapsList = document.getElementById("sw-laps");
  var emptyNote = document.getElementById("sw-empty");
  var running = false;
  var startStamp = 0;
  var accumulated = 0;
  var rafId = null;
  var lapCount = 0;
  var lastLapTotal = 0;
  function pad(n) { return (n < 10 ? "0" : "") + n; }
  function format(ms) {
    var totalCs = Math.floor(ms / 10);
    var cs = totalCs % 100;
    var totalSec = Math.floor(totalCs / 100);
    var sec = totalSec % 60;
    var totalMin = Math.floor(totalSec / 60);
    var min = totalMin % 60;
    var hour = Math.floor(totalMin / 60);
    var main = hour > 0 ? hour + ":" + pad(min) + ":" + pad(sec) : pad(min) + ":" + pad(sec);
    return { main: main, cs: pad(cs) };
  }
  function elapsed() {
    return accumulated + (running ? performance.now() - startStamp : 0);
  }
  function render() {
    var f = format(elapsed());
    display.innerHTML = f.main + '<span class="sw-cs">.' + f.cs + "</span>";
  }
  function tick() {
    render();
    if (running) rafId = requestAnimationFrame(tick);
  }
  function setRunning(next) {
    if (next && !running) {
      running = true;
      startStamp = performance.now();
      toggleBtn.textContent = JA ? "一時停止" : "Pause";
      lapBtn.disabled = false;
      tick();
    } else if (!next && running) {
      accumulated = elapsed();
      running = false;
      if (rafId) cancelAnimationFrame(rafId);
      toggleBtn.textContent = JA ? "再開" : "Resume";
      lapBtn.disabled = true;
      render();
    }
  }
  toggleBtn.addEventListener("click", function () { setRunning(!running); });
  lapBtn.addEventListener("click", function () {
    if (!running) return;
    var total = elapsed();
    var split = total - lastLapTotal;
    lastLapTotal = total;
    lapCount += 1;
    var tf = format(total);
    var sf = format(split);
    var li = document.createElement("li");
    var left = document.createElement("span");
    left.textContent = (JA ? "ラップ " : "Lap ") + lapCount;
    var mid = document.createElement("span");
    mid.textContent = "+" + sf.main + "." + sf.cs;
    var right = document.createElement("span");
    right.textContent = tf.main + "." + tf.cs;
    li.appendChild(left);
    li.appendChild(mid);
    li.appendChild(right);
    lapsList.insertBefore(li, lapsList.firstChild);
    emptyNote.style.display = "none";
  });
  resetBtn.addEventListener("click", function () {
    running = false;
    if (rafId) cancelAnimationFrame(rafId);
    accumulated = 0;
    lapCount = 0;
    lastLapTotal = 0;
    lapsList.innerHTML = "";
    emptyNote.style.display = "";
    toggleBtn.textContent = JA ? "スタート" : "Start";
    lapBtn.disabled = true;
    render();
  });
  document.addEventListener("keydown", function (e) {
    if (e.code !== "Space" && e.key !== " ") return;
    var tag = (e.target && e.target.tagName) || "";
    if (tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT") return;
    e.preventDefault();
    setRunning(!running);
  });
  render();
})();
</script>
</div></section>`;
  }
};
