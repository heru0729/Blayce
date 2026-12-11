export default {
  slug: "typing",
  section: "games",
  title: { en: "Typing Game — BLAYCE Games", ja: "タイピングゲーム — BLAYCEゲーム" },
  desc: {
    en: "Type the shown words as fast and accurately as you can in 60 seconds.",
    ja: "表示された文章を60秒間でどれだけ速く正確に打てるか競うタイピングゲームです。"
  },
  card: {
    en: "Sixty seconds of speed typing. How many characters can you land?",
    ja: "60秒のスピードタイピング。何文字打てる？"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<p><a href="../">${ja ? "← ゲーム一覧に戻る" : "← Back to Games"}</a></p>
<h1>${ja ? "タイピングゲーム" : "Typing Game"}</h1>
<p class="lead">${ja
      ? "表示された文章をそのまま入力してください。60秒間で打てた文字数と正確さでスコアが決まります。"
      : "Type each phrase exactly as shown. Your score is based on characters typed and accuracy within 60 seconds."}</p>

<style>
.tp-wrap{max-width:640px;margin:0 auto}
.tp-hud{display:flex;justify-content:space-between;gap:12px;margin:12px 0;color:#96a0b5;font-size:15px;flex-wrap:wrap}
.tp-hud b{color:#eef2ff;font-size:20px}
.tp-target{background:#0a0d16;border:1px solid #232842;border-radius:12px;padding:20px;font-size:clamp(20px,5vw,28px);line-height:1.6;letter-spacing:.04em;min-height:88px;word-break:break-all}
.tp-target .tp-ok{color:#56e1e9}
.tp-target .tp-ng{color:#ff5d73;text-decoration:underline}
.tp-target .tp-rest{color:#96a0b5}
.tp-input{width:100%;box-sizing:border-box;margin-top:14px;padding:14px 16px;font-size:18px;background:#141830;border:1px solid #39406e;border-radius:10px;color:#eef2ff;outline:none}
.tp-input:focus{border-color:#56e1e9}
.tp-input:disabled{opacity:.5}
.tp-row{display:flex;gap:12px;align-items:center;margin-top:14px;flex-wrap:wrap}
.tp-btn{min-height:44px;padding:10px 28px;background:#7c8cff;color:#06070c;border:none;border-radius:10px;font-size:16px;font-weight:700;cursor:pointer}
.tp-btn:hover{background:#56e1e9}
.tp-msg{color:#56e1e9;font-size:16px;font-weight:700}
.tp-bar{height:8px;background:#141830;border-radius:999px;overflow:hidden;margin-top:14px}
.tp-bar-fill{height:100%;width:100%;background:#56e1e9;transition:width .2s linear}
</style>

<div class="tp-wrap">
  <div class="tp-hud">
    <span>${ja ? "残り" : "Time"} <b id="tp-time">60</b>${ja ? "秒" : "s"}</span>
    <span>${ja ? "文字数" : "Chars"} <b id="tp-chars">0</b></span>
    <span>${ja ? "正確率" : "Accuracy"} <b id="tp-acc">—</b></span>
    <span>${ja ? "速度" : "Speed"} <b id="tp-speed">—</b></span>
  </div>
  <div class="tp-target" id="tp-target">${ja ? "スタートボタンを押してください" : "Press Start to begin"}</div>
  <input class="tp-input" id="tp-input" type="text" autocomplete="off" autocapitalize="off" autocorrect="off" spellcheck="false"
    placeholder="${ja ? "ここに入力" : "Type here"}" disabled>
  <div class="tp-bar"><div class="tp-bar-fill" id="tp-bar"></div></div>
  <div class="tp-row">
    <button class="tp-btn" id="tp-start" type="button">${ja ? "スタート" : "Start"}</button>
    <span class="tp-msg" id="tp-msg"></span>
  </div>
</div>

<h2>${ja ? "遊び方" : "How to play"}</h2>
<ul>
  <li>${ja ? "スタートを押すと60秒のカウントダウンが始まります。表示された文章を入力欄にそのまま打ち込んでください。" : "Press Start and the 60-second countdown begins. Type each phrase exactly as shown."}</li>
  <li>${ja ? "正しく打てた文字は青、間違えた文字は赤で表示されます。文章を打ち終えると自動で次の文章に進みます。" : "Correct characters turn cyan and mistakes turn red. Finish a phrase to move to the next one automatically."}</li>
  <li>${ja ? "終了時に文字数・正確率・速度（1分あたりの文字数）が表示されます。" : "At the end you will see your character count, accuracy, and speed in characters per minute."}</li>
</ul>

<script>
(function () {
  var JA = ${ja};
  var PHRASES_JA = [
    "あしたははれるといいな",
    "ねこがまどのそとをみている",
    "でんしゃのまどからうみがみえた",
    "あさごはんはたまごやきとみそしる",
    "ほしぞらをみあげてねがいごと",
    "としょかんでほんをかりた",
    "あめのひはかさをわすれずに",
    "さくらのはながかぜにまう",
    "でんきをけしてねむるじかん",
    "ともだちとこうえんであそんだ",
    "きょうのてんきははれのちくもり",
    "うたをうたいながらあるくみち",
    "ふゆのあさはゆきがつもっていた",
    "かわのせせらぎがきこえる",
    "おいしいらーめんがたべたい",
    "じてんしゃでかぜをきってすすむ",
    "ゆうやけがまちをそめていく",
    "ほんをよみながらおちゃをのむ",
    "つきあかりがよみちをてらす",
    "あたらしいくつででかけよう"
  ];
  var PHRASES_EN = [
    "the quick brown fox jumps",
    "practice makes perfect every day",
    "typing fast is a useful skill",
    "the sun rises over the quiet hill",
    "she sells seashells by the shore",
    "a journey of a thousand miles",
    "time flies when you are having fun",
    "the cat sat on the warm windowsill",
    "music makes the world go round",
    "keep calm and carry on typing",
    "fresh bread smells wonderful today",
    "the river flows under the old bridge",
    "small steps lead to big changes",
    "stars shine bright in the night sky",
    "learning never exhausts the mind",
    "the early bird catches the worm",
    "good code is simple and clear",
    "rain falls softly on the roof",
    "dreams come true with hard work",
    "the library is quiet and warm"
  ];
  var phrases = JA ? PHRASES_JA : PHRASES_EN;
  var LIMIT = 60;
  var targetEl = document.getElementById("tp-target");
  var inputEl = document.getElementById("tp-input");
  var timeEl = document.getElementById("tp-time");
  var charsEl = document.getElementById("tp-chars");
  var accEl = document.getElementById("tp-acc");
  var speedEl = document.getElementById("tp-speed");
  var barEl = document.getElementById("tp-bar");
  var msgEl = document.getElementById("tp-msg");
  var startBtn = document.getElementById("tp-start");
  var current = "";
  var queue = [];
  var playing = false;
  var endAt = 0;
  var timerId = null;
  var totalTyped = 0;
  var totalCorrect = 0;
  var prevLen = 0;

  function shuffle(arr) {
    var a = arr.slice();
    for (var i = a.length - 1; i > 0; i--) {
      var j = Math.floor(Math.random() * (i + 1));
      var t = a[i]; a[i] = a[j]; a[j] = t;
    }
    return a;
  }

  function nextPhrase() {
    if (!queue.length) queue = shuffle(phrases);
    current = queue.pop();
    prevLen = 0;
    inputEl.value = "";
    render("");
  }

  function render(typed) {
    var html = "";
    for (var i = 0; i < current.length; i++) {
      var ch = current.charAt(i);
      if (ch === " ") ch = "&nbsp;";
      if (i < typed.length) {
        html += typed.charAt(i) === current.charAt(i)
          ? '<span class="tp-ok">' + ch + "</span>"
          : '<span class="tp-ng">' + ch + "</span>";
      } else {
        html += '<span class="tp-rest">' + ch + "</span>";
      }
    }
    targetEl.innerHTML = html;
  }

  function updateHud() {
    charsEl.textContent = String(totalCorrect);
    accEl.textContent = totalTyped > 0
      ? Math.round((totalCorrect / totalTyped) * 100) + "%"
      : "—";
    var elapsed = LIMIT - Math.max(0, (endAt - Date.now()) / 1000);
    if (playing && elapsed > 1) {
      speedEl.textContent = Math.round((totalCorrect / elapsed) * 60) + (JA ? "字/分" : "/min");
    }
  }

  function finish() {
    playing = false;
    if (timerId) clearInterval(timerId);
    timerId = null;
    inputEl.disabled = true;
    timeEl.textContent = "0";
    barEl.style.width = "0%";
    var acc = totalTyped > 0 ? Math.round((totalCorrect / totalTyped) * 100) : 0;
    var speed = totalCorrect;
    speedEl.textContent = speed + (JA ? "字/分" : "/min");
    accEl.textContent = acc + "%";
    var rank;
    if (JA) {
      rank = speed >= 220 ? "🏆 タイピングマスター！" :
             speed >= 150 ? "⚡ かなり速い！" :
             speed >= 90 ? "👍 いいペース！" : "🙂 練習あるのみ！";
    } else {
      rank = speed >= 300 ? "🏆 Typing master!" :
             speed >= 220 ? "⚡ Very fast!" :
             speed >= 140 ? "👍 Nice pace!" : "🙂 Keep practicing!";
    }
    msgEl.textContent = (JA
      ? "終了！ " + totalCorrect + "文字 / 正確率 " + acc + "% — "
      : "Done! " + totalCorrect + " chars / " + acc + "% accuracy — ") + rank;
    startBtn.textContent = JA ? "もう一度" : "Play again";
  }

  function tick() {
    var remain = Math.max(0, (endAt - Date.now()) / 1000);
    timeEl.textContent = String(Math.ceil(remain));
    barEl.style.width = (remain / LIMIT * 100) + "%";
    updateHud();
    if (remain <= 0) finish();
  }

  function start() {
    if (timerId) clearInterval(timerId);
    queue = shuffle(phrases);
    totalTyped = 0;
    totalCorrect = 0;
    playing = true;
    endAt = Date.now() + LIMIT * 1000;
    inputEl.disabled = false;
    msgEl.textContent = "";
    charsEl.textContent = "0";
    accEl.textContent = "—";
    speedEl.textContent = "—";
    startBtn.textContent = JA ? "リスタート" : "Restart";
    nextPhrase();
    inputEl.focus();
    timerId = setInterval(tick, 100);
    tick();
  }

  inputEl.addEventListener("input", function () {
    if (!playing) return;
    var typed = inputEl.value;
    if (typed.length > prevLen) {
      for (var i = prevLen; i < typed.length && i < current.length; i++) {
        totalTyped++;
        if (typed.charAt(i) === current.charAt(i)) totalCorrect++;
      }
    }
    prevLen = typed.length;
    render(typed);
    updateHud();
    if (typed === current) nextPhrase();
  });

  startBtn.addEventListener("click", start);
})();
</script>
</div></section>
`;
  }
};
