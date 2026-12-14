export default {
  slug: "typing-test",
  section: "tools",
  title: { en: "Typing Speed Test — BLAYCE Tools", ja: "タイピング速度測定 — BLAYCE ツール集" },
  desc: {
    en: "Measure your typing speed and accuracy with a short sentence. Shows characters per minute, words per minute and accuracy. Everything runs in your browser.",
    ja: "短い文章を打ってタイピング速度と正確さを測定します。1分あたりの文字数と正答率を表示。処理はすべてブラウザ内で完結します。"
  },
  card: { en: "Type a sentence to measure speed and accuracy.", ja: "文章を打って速度と正確さを測定。" },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.tt-wrap{max-width:720px;margin:0 auto}.tt-back{color:#0284c7;text-decoration:none;font-size:14px}
.tt-panel{background:#fff;border:1px solid #e5e7eb;border-radius:16px;padding:24px 20px;margin:18px 0}
.tt-sentence{font-size:22px;line-height:1.9;color:#9ca3af;word-break:break-all;min-height:84px}
.tt-sentence .ok{color:#16a34a}.tt-sentence .ng{color:#dc2626;background:#fef2f2}
.tt-sentence .cur{border-bottom:3px solid #2563eb;color:#1f2937}
.tt-input{width:100%;min-height:52px;padding:12px 14px;border-radius:10px;border:1px solid #e5e7eb;font-size:18px;color:#1f2937;margin-top:16px;box-sizing:border-box}
.tt-input:focus{outline:2px solid #2563eb;outline-offset:2px}
.tt-btn{min-height:48px;padding:12px 28px;border-radius:10px;border:1px solid #7dd3fc;background:#e0f2fe;color:#1f2937;font-size:16px;cursor:pointer;margin-top:14px}
.tt-btn:hover{background:#bae6fd}
.tt-stats{display:flex;gap:24px;flex-wrap:wrap;margin-top:18px;color:#374151}
.tt-stats b{color:#0284c7;font-size:24px;font-variant-numeric:tabular-nums}
.tt-note{color:#6b7280;font-size:14px;line-height:1.8}
.tt-how{margin-top:36px;line-height:1.9;color:#374151}.tt-how h2{color:#1f2937}
</style>
<div class="tt-wrap">
<a class="tt-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "タイピング速度測定" : "Typing Speed Test"}</h1>
<p class="lead">${ja ? "表示された文章をそのまま入力してください。打ち終わると速度と正確さが出ます。" : "Type the sentence exactly as shown. Your speed and accuracy appear when you finish."}</p>
<div class="tt-panel">
<p class="tt-sentence" id="tt-sentence"></p>
<input class="tt-input" id="tt-input" type="text" autocomplete="off" autocapitalize="off" spellcheck="false" placeholder="${ja ? "ここに入力（最初の1文字で計測開始）" : "Type here (timer starts on first key)"}">
<button type="button" class="tt-btn" id="tt-next">${ja ? "次の文章" : "Next sentence"}</button>
<div class="tt-stats" id="tt-stats"></div>
</div>
<p class="tt-note">${ja ? "日本語はひらがな入力で測定します。IMEをオフにして直接入力してください。" : "Speed is shown as characters per minute (CPM) and words per minute (WPM, 5 characters = 1 word)."}</p>
<div class="tt-how"><h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `<p>文章を見ながら入力欄に打ち込みます。正しい文字は緑、間違いは赤で表示されます。最後まで打つと、かかった時間・1分あたりの文字数・正答率が表示されます。</p>
<ul><li>正確さを保ちながら速く打つのがコツです。正答率95%以上を目指しましょう。</li>
<li>「次の文章」で別の文章に切り替えられます。</li></ul>`
: `<p>Type the sentence into the box. Correct characters turn green and mistakes red. When you finish, elapsed time, CPM, WPM and accuracy are shown.</p>
<ul><li>Fast and accurate wins. Aim for accuracy above 95%.</li>
<li>Use "Next sentence" to try a different text.</li></ul>`}
</div></div>
<script>
(function () {
  var JA = ${ja};
  var SENTENCES = JA ? [
    "きょうはよい天気です。あしたも晴れるといいですね。",
    "ねこが庭でひなたぼっこをしています。とても気持ちよさそうです。",
    "電車の窓から海が見えました。波がきらきら光っています。",
    "新しい本を買いました。週末にゆっくり読むつもりです。",
    "朝ごはんはトーストと目玉焼きです。コーヒーも淹れました。"
  ] : [
    "The quick brown fox jumps over the lazy dog near the river.",
    "Typing every day makes your fingers faster and more accurate.",
    "A small tool that runs in the browser needs no installation.",
    "The train arrived at the station just before the rain started.",
    "Good design is simple, clear, and easy for everyone to use."
  ];
  var sentenceEl = document.getElementById("tt-sentence");
  var input = document.getElementById("tt-input");
  var nextBtn = document.getElementById("tt-next");
  var stats = document.getElementById("tt-stats");
  var current = "", startTime = null, finished = false;
  function pick() {
    var next = SENTENCES[Math.floor(Math.random() * SENTENCES.length)];
    if (next === current && SENTENCES.length > 1) return pick();
    return next;
  }
  function render() {
    var typed = input.value;
    sentenceEl.innerHTML = "";
    for (var i = 0; i < current.length; i++) {
      var span = document.createElement("span");
      span.textContent = current[i];
      if (i < typed.length) span.className = typed[i] === current[i] ? "ok" : "ng";
      else if (i === typed.length) span.className = "cur";
      sentenceEl.appendChild(span);
    }
  }
  function reset() {
    current = pick(); input.value = ""; startTime = null; finished = false;
    stats.innerHTML = ""; render(); input.focus();
  }
  function finish() {
    finished = true;
    var seconds = (Date.now() - startTime) / 1000;
    var typed = input.value, correct = 0;
    for (var i = 0; i < current.length; i++) if (typed[i] === current[i]) correct += 1;
    var cpm = Math.round(correct / seconds * 60);
    var wpm = Math.round(cpm / 5);
    var accuracy = Math.round(correct / current.length * 100);
    stats.innerHTML = "";
    var items = JA ? [["時間", seconds.toFixed(1) + "秒"], ["文字/分", cpm], ["正答率", accuracy + "%"]]
      : [["Time", seconds.toFixed(1) + "s"], ["CPM", cpm], ["WPM", wpm], ["Accuracy", accuracy + "%"]];
    items.forEach(function (item) {
      var d = document.createElement("div");
      d.appendChild(document.createTextNode(item[0] + " "));
      var b = document.createElement("b"); b.textContent = item[1]; d.appendChild(b);
      stats.appendChild(d);
    });
  }
  input.addEventListener("input", function () {
    if (finished) return;
    if (startTime === null && input.value.length > 0) startTime = Date.now();
    if (input.value.length > current.length) input.value = input.value.slice(0, current.length);
    render();
    if (input.value.length === current.length && startTime !== null) finish();
  });
  nextBtn.addEventListener("click", reset);
  reset();
})();
</script>
</div></section>`;
  }
};
