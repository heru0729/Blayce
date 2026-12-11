export default {
  slug: "reaction",
  section: "games",
  title: { en: "Reaction Time Test — BLAYCE Games", ja: "反応速度テスト — BLAYCEゲーム" },
  desc: {
    en: "Wait for green, then click as fast as you can. Measure your reaction time over five rounds.",
    ja: "緑になった瞬間にクリック。5回の平均で反応速度を測るテストです。"
  },
  card: {
    en: "How fast are your reflexes? Five rounds, one average.",
    ja: "あなたの反射神経は何ミリ秒？5回の平均で判定。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← ゲーム一覧に戻る" : "← Back to Games"}</a></p>
<h1>${ja ? "反応速度テスト" : "Reaction Time Test"}</h1>
<p class="lead">${ja
      ? "エリアをクリックすると待機状態になります。緑に変わった瞬間にできるだけ速くクリックしてください。5回の平均タイムでランクが決まります。"
      : "Click the area to start waiting. The moment it turns green, click as fast as you can. Your average over five rounds decides your rank."}</p>

<style>
.rx-wrap{max-width:560px;margin:0 auto;text-align:center}
.rx-box{display:flex;flex-direction:column;align-items:center;justify-content:center;gap:8px;min-height:300px;border-radius:16px;border:1px solid #232842;background:#141830;color:#eef2ff;cursor:pointer;user-select:none;-webkit-user-select:none;touch-action:manipulation;padding:24px}
.rx-box.rx-wait{background:#7a1622;border-color:#b02a3a}
.rx-box.rx-go{background:#177245;border-color:#2fae5f}
.rx-main{font-size:30px;font-weight:800;line-height:1.3}
.rx-sub{font-size:15px;color:#c8d2ea}
.rx-hud{display:flex;justify-content:space-between;gap:12px;margin:14px 0;color:#96a0b5;font-size:15px}
.rx-hud b{color:#eef2ff;font-size:20px}
.rx-list{display:flex;flex-wrap:wrap;gap:8px;justify-content:center;min-height:34px}
.rx-chip{background:#141830;border:1px solid #232842;border-radius:999px;padding:5px 14px;color:#eef2ff;font-size:15px}
.rx-btn{min-height:44px;padding:10px 28px;margin-top:14px;background:#7c8cff;color:#06070c;border:none;border-radius:10px;font-size:16px;font-weight:700;cursor:pointer}
.rx-btn:hover{background:#56e1e9}
.rx-msg{min-height:28px;margin-top:12px;color:#56e1e9;font-size:18px;font-weight:700}
</style>

<div class="rx-wrap">
  <div class="rx-hud">
    <span>${ja ? "ラウンド" : "Round"} <b id="rx-round">0 / 5</b></span>
    <span>${ja ? "平均" : "Average"} <b id="rx-avg">—</b></span>
    <span>${ja ? "ベスト平均" : "Best avg"} <b id="rx-best">—</b></span>
  </div>
  <div class="rx-box" id="rx-box" role="button" tabindex="0">
    <div class="rx-main" id="rx-main">${ja ? "クリックしてスタート" : "Click to start"}</div>
    <div class="rx-sub" id="rx-sub">${ja ? "緑になったら即クリック！" : "Click the instant it turns green!"}</div>
  </div>
  <div class="rx-list" id="rx-list" style="margin-top:14px"></div>
  <div class="rx-msg" id="rx-msg"></div>
  <button class="rx-btn" id="rx-reset" type="button">${ja ? "最初から" : "Reset"}</button>
</div>

<h2>${ja ? "遊び方" : "How to play"}</h2>
<ul>
  <li>${ja ? "エリアをクリックすると赤くなり、待機状態に入ります。1〜4秒のランダムなタイミングで緑に変わります。" : "Click the area and it turns red while you wait. It turns green after a random 1–4 seconds."}</li>
  <li>${ja ? "緑になる前にクリックするとフライングで、そのラウンドはやり直しになります。" : "Clicking before green is a false start, and that round restarts."}</li>
  <li>${ja ? "5回測り終えると平均タイムとランクが表示されます。ベスト平均はこのブラウザに保存されます。" : "After five rounds you get your average and a rank. Your best average is saved in this browser."}</li>
</ul>

<script>
(function () {
  var JA = ${ja};
  var box = document.getElementById("rx-box");
  var mainEl = document.getElementById("rx-main");
  var subEl = document.getElementById("rx-sub");
  var roundEl = document.getElementById("rx-round");
  var avgEl = document.getElementById("rx-avg");
  var bestEl = document.getElementById("rx-best");
  var listEl = document.getElementById("rx-list");
  var msgEl = document.getElementById("rx-msg");
  var ROUNDS = 5;
  var state = "idle"; // idle | waiting | go | done
  var results = [];
  var timerId = null;
  var goAt = 0;
  var best = 0;
  try {
    var saved = parseInt(localStorage.getItem("blayce-reaction-best") || "0", 10);
    if (Number.isFinite(saved) && saved > 0) best = saved;
  } catch (e) { best = 0; }
  if (best > 0) bestEl.textContent = best + " ms";

  function setBox(cls, main, sub) {
    box.className = "rx-box" + (cls ? " " + cls : "");
    mainEl.textContent = main;
    subEl.textContent = sub;
  }

  function average() {
    if (!results.length) return 0;
    var sum = 0;
    for (var i = 0; i < results.length; i++) sum += results[i];
    return Math.round(sum / results.length);
  }

  function rank(avg) {
    if (avg < 180) return JA ? "🏆 神速級！プロゲーマー並み" : "🏆 Lightning! Pro-gamer reflexes";
    if (avg < 230) return JA ? "⚡ かなり速い！上位クラス" : "⚡ Very fast! Top-tier reflexes";
    if (avg < 280) return JA ? "👍 平均より速い" : "👍 Faster than average";
    if (avg < 350) return JA ? "🙂 だいたい平均くらい" : "🙂 About average";
    return JA ? "🐢 のんびり屋さん。もう一回どうぞ" : "🐢 Easygoing pace. Try again!";
  }

  function renderList() {
    listEl.innerHTML = "";
    results.forEach(function (ms, i) {
      var chip = document.createElement("span");
      chip.className = "rx-chip";
      chip.textContent = (i + 1) + ": " + ms + " ms";
      listEl.appendChild(chip);
    });
    roundEl.textContent = results.length + " / " + ROUNDS;
    avgEl.textContent = results.length ? average() + " ms" : "—";
  }

  function startWait() {
    state = "waiting";
    setBox("rx-wait",
      JA ? "待って…" : "Wait for it…",
      JA ? "緑になったらクリック！" : "Click when it turns green!");
    var delay = 1000 + Math.random() * 3000;
    timerId = setTimeout(function () {
      state = "go";
      goAt = performance.now();
      setBox("rx-go", JA ? "今だ！" : "Click!", "");
    }, delay);
  }

  function finish() {
    state = "done";
    var avg = average();
    if (best === 0 || avg < best) {
      best = avg;
      bestEl.textContent = best + " ms";
      try { localStorage.setItem("blayce-reaction-best", String(best)); } catch (e) {}
    }
    setBox("",
      (JA ? "平均 " : "Average ") + avg + " ms",
      JA ? "クリックでもう一度挑戦" : "Click to play again");
    msgEl.textContent = rank(avg);
  }

  function onPress() {
    if (state === "idle") {
      msgEl.textContent = "";
      startWait();
    } else if (state === "waiting") {
      clearTimeout(timerId);
      state = "idle";
      setBox("",
        JA ? "フライング！" : "Too soon!",
        JA ? "クリックしてもう一度" : "Click to try again");
      msgEl.textContent = JA ? "緑になるまで待ってね" : "Wait for green before clicking";
    } else if (state === "go") {
      var ms = Math.round(performance.now() - goAt);
      results.push(ms);
      renderList();
      if (results.length >= ROUNDS) {
        finish();
      } else {
        state = "idle";
        setBox("",
          ms + " ms",
          JA ? "クリックで次のラウンド" : "Click for the next round");
      }
    } else if (state === "done") {
      reset();
      startWait();
    }
  }

  function reset() {
    if (timerId) clearTimeout(timerId);
    timerId = null;
    state = "idle";
    results = [];
    renderList();
    msgEl.textContent = "";
    setBox("",
      JA ? "クリックしてスタート" : "Click to start",
      JA ? "緑になったら即クリック！" : "Click the instant it turns green!");
  }

  box.addEventListener("pointerdown", function (e) {
    e.preventDefault();
    onPress();
  });
  box.addEventListener("keydown", function (e) {
    if (e.code === "Space" || e.key === " " || e.key === "Enter") {
      e.preventDefault();
      if (!e.repeat) onPress();
    }
  });
  document.getElementById("rx-reset").addEventListener("click", reset);
  renderList();
})();
</script>
</div></section>
`;
  }
};
