export default {
  slug: "clicker",
  section: "games",
  title: { en: "Clicker Challenge — BLAYCE Games", ja: "連打クリッカー — BLAYCEゲーム" },
  desc: {
    en: "How many times can you click in 10 seconds? Test your clicking speed and chase a new best.",
    ja: "10秒で何回クリックできる？連打速度を測ってベスト記録に挑戦するゲームです。"
  },
  card: {
    en: "10 seconds, one button. How fast are your fingers?",
    ja: "10秒間、ボタンひとつ。あなたの指はどれだけ速い？"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← ゲーム一覧に戻る" : "← Back to Games"}</a></p>
<h1>${ja ? "連打クリッカー" : "Clicker Challenge"}</h1>
<p class="lead">${ja ? "10秒間で何回クリックできるか挑戦する、シンプルな連打ゲームです。" : "A simple speed game: how many clicks can you rack up in 10 seconds?"}</p>

<style>
.ck-wrap{max-width:480px;margin:0 auto;text-align:center}
.ck-stats{display:flex;justify-content:space-around;gap:10px;margin:16px 0;flex-wrap:wrap}
.ck-stat{color:#96a0b5;font-size:14px}
.ck-stat b{display:block;color:#eef2ff;font-size:30px;font-variant-numeric:tabular-nums;line-height:1.2}
.ck-btn{display:block;width:min(300px,80vw);aspect-ratio:1;margin:10px auto;border:0;border-radius:50%;background:radial-gradient(circle at 35% 30%,#9aa8ff,#7c8cff 55%,#5563d8);color:#06070c;font-size:30px;font-weight:800;cursor:pointer;touch-action:none;user-select:none;-webkit-user-select:none;-webkit-tap-highlight-color:transparent;box-shadow:0 14px 40px rgba(124,140,255,.35);transition:transform .05s}
.ck-btn:active{transform:scale(.94)}
.ck-btn.ck-done{background:radial-gradient(circle at 35% 30%,#8ff0f5,#56e1e9 55%,#2aa7b0);cursor:default}
.ck-bar{height:12px;background:#141a2c;border:1px solid #232a3d;border-radius:6px;overflow:hidden;margin:16px 0}
.ck-bar-fill{height:100%;width:100%;background:linear-gradient(90deg,#7c8cff,#56e1e9);transition:width .1s linear}
.ck-msg{min-height:34px;font-size:21px;font-weight:700;color:#56e1e9;margin:10px 0}
.ck-reset{min-height:44px;padding:10px 22px;border:1px solid #2b3550;border-radius:10px;background:#141a2c;color:#eef2ff;font-weight:700;font-size:15px;cursor:pointer}
.ck-reset:active{transform:scale(.97)}
</style>

<div class="ck-wrap">
  <div class="ck-stats">
    <span class="ck-stat">${ja ? "クリック数" : "Clicks"}<b id="ck-count">0</b></span>
    <span class="ck-stat">${ja ? "残り時間" : "Time left"}<b id="ck-time">10.0</b></span>
    <span class="ck-stat">${ja ? "秒間クリック" : "Clicks/sec"}<b id="ck-cps">0.0</b></span>
    <span class="ck-stat">${ja ? "ベスト" : "Best"}<b id="ck-best">0</b></span>
  </div>
  <div class="ck-bar"><div class="ck-bar-fill" id="ck-fill"></div></div>
  <button class="ck-btn" id="ck-btn" type="button">${ja ? "押してスタート！" : "Tap to start!"}</button>
  <p class="ck-msg" id="ck-msg" aria-live="polite"></p>
  <button class="ck-reset" id="ck-reset" type="button">${ja ? "リセット" : "Reset"}</button>
</div>

<h2>${ja ? "遊び方" : "How to play"}</h2>
<p>${ja
  ? "大きなボタンを押すと10秒のカウントダウンが始まります。時間内にできるだけ多く連打してください。終わるとクリック数・秒間クリック数とランクが表示され、ベスト記録はこのブラウザに保存されます。マウスでもタッチでもOK。指を交互に使うと速くなりますよ。"
  : "Press the big button to start a 10-second countdown, then click as many times as you can before time runs out. You will get your total, your clicks per second and a rank, and your best score is saved in this browser. Mouse or touch both work — alternating fingers helps."}</p>

<script>
(function(){
  var JA = ${ja};
  var DURATION = 10000;
  var btn = document.getElementById('ck-btn');
  var countEl = document.getElementById('ck-count');
  var timeEl = document.getElementById('ck-time');
  var cpsEl = document.getElementById('ck-cps');
  var bestEl = document.getElementById('ck-best');
  var fillEl = document.getElementById('ck-fill');
  var msgEl = document.getElementById('ck-msg');
  var count = 0, startAt = 0, timerId = 0, state = 'ready';
  var best = 0;
  try {
    var saved = Number(localStorage.getItem('blayce-clicker-best'));
    if(Number.isFinite(saved) && saved > 0) best = saved;
  } catch(e) {}
  bestEl.textContent = best;

  function rank(c){
    if(c >= 90) return JA ? '神の指' : 'Godlike fingers';
    if(c >= 70) return JA ? '達人' : 'Master';
    if(c >= 55) return JA ? '上級者' : 'Expert';
    if(c >= 40) return JA ? '中級者' : 'Skilled';
    if(c >= 25) return JA ? '初級者' : 'Beginner';
    return JA ? 'のんびり屋' : 'Easygoing';
  }

  function finish(){
    state = 'done';
    cancelAnimationFrame(timerId);
    timeEl.textContent = '0.0';
    fillEl.style.width = '0%';
    cpsEl.textContent = (count/10).toFixed(1);
    btn.classList.add('ck-done');
    btn.textContent = JA ? '終了！' : 'Done!';
    var isBest = count > best;
    if(isBest){
      best = count;
      bestEl.textContent = best;
      try { localStorage.setItem('blayce-clicker-best', String(best)); } catch(e) {}
    }
    msgEl.textContent = (JA
      ? count + '回！ ランク: ' + rank(count)
      : count + ' clicks! Rank: ' + rank(count))
      + (isBest ? (JA ? '（ベスト更新！）' : ' (New best!)') : '');
  }

  function tick(){
    if(state !== 'running') return;
    var left = DURATION - (Date.now() - startAt);
    if(left <= 0){ finish(); return; }
    timeEl.textContent = (left/1000).toFixed(1);
    fillEl.style.width = (left/DURATION*100) + '%';
    var elapsed = (Date.now() - startAt)/1000;
    cpsEl.textContent = elapsed > 0 ? (count/elapsed).toFixed(1) : '0.0';
    timerId = requestAnimationFrame(tick);
  }

  btn.addEventListener('pointerdown', function(e){
    e.preventDefault();
    if(state === 'done') return;
    if(state === 'ready'){
      state = 'running';
      startAt = Date.now();
      btn.textContent = JA ? '連打！' : 'Click!';
      msgEl.textContent = '';
      tick();
    }
    count++;
    countEl.textContent = count;
  });

  document.getElementById('ck-reset').addEventListener('click', function(){
    state = 'ready';
    count = 0;
    cancelAnimationFrame(timerId);
    countEl.textContent = '0';
    timeEl.textContent = '10.0';
    cpsEl.textContent = '0.0';
    fillEl.style.width = '100%';
    msgEl.textContent = '';
    btn.classList.remove('ck-done');
    btn.textContent = JA ? '押してスタート！' : 'Tap to start!';
  });
})();
</script>
</div></section>`;
  }
};
