export default {
  slug: "reaction-test",
  section: "tools",
  title: { en: "Reaction Time Test — BLAYCE Tools", ja: "反応速度測定 — BLAYCE ツール集" },
  desc: {
    en: "Measure your reaction time: wait for the box to turn green, then click as fast as you can. Shows your time, best and average. Everything runs in your browser.",
    ja: "箱が緑に変わったらすぐクリックして反応速度を測定します。今回の記録・ベスト・平均を表示。処理はすべてブラウザ内で完結します。"
  },
  card: { en: "Click when it turns green to measure reaction time.", ja: "緑になったらクリック。反応速度を測定。" },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.rt-wrap{max-width:720px;margin:0 auto}.rt-back{color:#0284c7;text-decoration:none;font-size:14px}
.rt-panel{background:#fff;border:1px solid #e5e7eb;border-radius:16px;padding:24px 20px;margin:18px 0}
.rt-box{height:280px;border-radius:16px;display:flex;align-items:center;justify-content:center;text-align:center;font-size:24px;font-weight:700;color:#fff;cursor:pointer;user-select:none;-webkit-user-select:none;padding:20px;box-sizing:border-box}
.rt-box.idle{background:#2563eb}.rt-box.wait{background:#dc2626}.rt-box.go{background:#16a34a}.rt-box.done{background:#0284c7}
.rt-stats{display:flex;gap:24px;flex-wrap:wrap;margin-top:18px;color:#374151}
.rt-stats b{color:#0284c7;font-size:24px;font-variant-numeric:tabular-nums}
.rt-note{color:#6b7280;font-size:14px;line-height:1.8}
.rt-how{margin-top:36px;line-height:1.9;color:#374151}.rt-how h2{color:#1f2937}
</style>
<div class="rt-wrap">
<a class="rt-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "反応速度測定" : "Reaction Time Test"}</h1>
<p class="lead">${ja ? "箱をクリックして開始。緑に変わった瞬間にクリックしてください。" : "Click the box to start. Click again the moment it turns green."}</p>
<div class="rt-panel">
<div class="rt-box idle" id="rt-box" role="button" tabindex="0"></div>
<div class="rt-stats" id="rt-stats"></div>
</div>
<p class="rt-note">${ja ? "一般的な反応速度は200〜300ms程度です。ディスプレイやマウスの遅延も含まれるため、目安としてください。" : "Typical reaction time is around 200-300 ms. Display and mouse latency are included, so treat results as a guide."}</p>
<div class="rt-how"><h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `<p>青い箱をクリックすると赤くなります。緑に変わるまで待って、変わった瞬間にクリックしてください。早く押しすぎるとやり直しになります。</p>
<ul><li>何回か測って平均を見るのがおすすめです。</li>
<li>集中力や疲れで数値は変わります。ゲーム前のウォームアップにもどうぞ。</li></ul>`
: `<p>Click the blue box and it turns red. Wait for green, then click as fast as you can. Clicking too early restarts the round.</p>
<ul><li>Measure several times and look at the average.</li>
<li>Focus and fatigue affect your score. Good as a warm-up before games.</li></ul>`}
</div></div>
<script>
(function () {
  var JA = ${ja};
  var box = document.getElementById("rt-box");
  var stats = document.getElementById("rt-stats");
  var state = "idle", timer = null, goTime = 0, results = [];
  var TEXT = {
    idle: JA ? "クリックして開始" : "Click to start",
    wait: JA ? "緑になるまで待って…" : "Wait for green…",
    go: JA ? "今だ！クリック！" : "Click!",
    early: JA ? "早すぎます。クリックで再挑戦" : "Too soon. Click to retry"
  };
  function setBox(cls, text) { box.className = "rt-box " + cls; box.textContent = text; }
  function renderStats() {
    stats.innerHTML = "";
    if (results.length === 0) return;
    var best = Math.min.apply(null, results);
    var avg = Math.round(results.reduce(function (a, b) { return a + b; }, 0) / results.length);
    var items = JA ? [["今回", results[results.length-1] + "ms"], ["ベスト", best + "ms"], ["平均", avg + "ms"], ["回数", results.length]]
      : [["Last", results[results.length-1] + " ms"], ["Best", best + " ms"], ["Average", avg + " ms"], ["Tries", results.length]];
    items.forEach(function (item) {
      var d = document.createElement("div");
      d.appendChild(document.createTextNode(item[0] + " "));
      var b = document.createElement("b"); b.textContent = item[1]; d.appendChild(b);
      stats.appendChild(d);
    });
  }
  function press() {
    if (state === "idle" || state === "done" || state === "early") {
      state = "wait"; setBox("wait", TEXT.wait);
      timer = setTimeout(function () { state = "go"; goTime = performance.now(); setBox("go", TEXT.go); }, 1200 + Math.random() * 2800);
    } else if (state === "wait") {
      clearTimeout(timer); state = "early"; setBox("idle", TEXT.early);
    } else if (state === "go") {
      var ms = Math.round(performance.now() - goTime);
      results.push(ms); state = "done";
      setBox("done", ms + " ms — " + (JA ? "クリックで再挑戦" : "click to retry"));
      renderStats();
    }
  }
  box.addEventListener("mousedown", press);
  box.addEventListener("keydown", function (e) {
    if (e.key === " " || e.key === "Enter") { e.preventDefault(); press(); }
  });
  setBox("idle", TEXT.idle);
})();
</script>
</div></section>`;
  }
};
