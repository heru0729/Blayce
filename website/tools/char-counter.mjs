export default {
  slug: "char-counter",
  section: "tools",
  title: { en: "Character Counter — BLAYCE Tools", ja: "文字数カウンター — BLAYCE ツール集" },
  desc: {
    en: "Count characters, lines, words and UTF-8 bytes in real time, with a Japanese manuscript-paper conversion. Everything runs in your browser.",
    ja: "文字数・行数・単語数・UTF-8バイト数をリアルタイムで数え、400字詰め原稿用紙換算も表示します。処理はすべてブラウザ内で完結します。"
  },
  card: {
    en: "Count characters, lines, words and bytes as you type.",
    ja: "入力しながら文字数・行数・単語数・バイト数を数えます。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.cc-wrap{max-width:860px;margin:0 auto}
.cc-back{color:#56e1e9;text-decoration:none;font-size:14px}
.cc-input{width:100%;box-sizing:border-box;min-height:220px;padding:14px;border-radius:12px;border:1px solid rgba(150,160,181,.35);background:#0a0d16;color:#eef2ff;font-size:16px;line-height:1.7;resize:vertical}
.cc-input:focus{outline:2px solid #7c8cff;outline-offset:2px}
.cc-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:12px;margin:18px 0}
.cc-stat{background:rgba(17,22,38,.74);border:1px solid rgba(150,160,181,.25);border-radius:12px;padding:14px}
.cc-stat b{display:block;font-size:26px;color:#56e1e9;font-variant-numeric:tabular-nums;word-break:break-all}
.cc-stat span{color:#96a0b5;font-size:13px}
.cc-actions{display:flex;gap:10px;flex-wrap:wrap;margin:10px 0 4px}
.cc-btn{min-height:44px;padding:10px 20px;border-radius:10px;border:1px solid rgba(124,140,255,.6);background:rgba(124,140,255,.15);color:#eef2ff;font-size:15px;cursor:pointer}
.cc-btn:hover{background:rgba(124,140,255,.3)}
.cc-note{color:#96a0b5;font-size:14px;line-height:1.8}
.cc-how{margin-top:36px;line-height:1.9;color:#dbe2f5}
.cc-how h2{color:#eef2ff}
</style>
<div class="cc-wrap">
<a class="cc-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "文字数カウンター" : "Character Counter"}</h1>
<p class="lead">${ja ? "入力しながら、文字数・行数・単語数・バイト数をリアルタイムで数えます。" : "Count characters, lines, words and bytes in real time as you type."}</p>
<textarea id="cc-input" class="cc-input" placeholder="${ja ? "ここにテキストを入力または貼り付け…" : "Type or paste your text here…"}"></textarea>
<div class="cc-actions">
<button type="button" class="cc-btn" id="cc-clear">${ja ? "クリア" : "Clear"}</button>
<button type="button" class="cc-btn" id="cc-copy">${ja ? "テキストをコピー" : "Copy text"}</button>
</div>
<div class="cc-grid">
<div class="cc-stat"><b id="cc-chars">0</b><span>${ja ? "文字数（空白含む）" : "Characters (with spaces)"}</span></div>
<div class="cc-stat"><b id="cc-nospace">0</b><span>${ja ? "文字数（空白除く）" : "Characters (no spaces)"}</span></div>
<div class="cc-stat"><b id="cc-lines">0</b><span>${ja ? "行数" : "Lines"}</span></div>
<div class="cc-stat"><b id="cc-words">0</b><span>${ja ? "単語数（目安）" : "Words (approx.)"}</span></div>
<div class="cc-stat"><b id="cc-bytes">0</b><span>${ja ? "バイト数（UTF-8）" : "Bytes (UTF-8)"}</span></div>
<div class="cc-stat"><b id="cc-sheets">0</b><span>${ja ? "400字詰め原稿用紙" : "400-char manuscript sheets"}</span></div>
</div>
<p class="cc-note" id="cc-sheet-note"></p>
<div class="cc-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>上の欄にテキストを入力するか貼り付けると、文字数（空白・改行を含むものと除くもの）、行数、単語数、UTF-8でのバイト数がその場で更新されます。レポートの字数制限チェックや、SNS投稿の下書き確認にどうぞ。</p>
<ul>
<li>単語数は目安です。英単語は単語単位、日本語はひらがな・カタカナ・漢字を1文字＝1語として数えています。</li>
<li>原稿用紙換算は「空白を除く文字数 ÷ 400」で計算し、端数は切り上げた枚数も表示します。</li>
<li>入力したテキストはブラウザの中だけで処理され、サーバーへ送信されることは一切ありません。</li>
</ul>` : `
<p>Type or paste text into the box above and the counts update instantly: characters with and without whitespace, lines, words, and size in UTF-8 bytes. Handy for checking essay length limits or drafting social media posts.</p>
<ul>
<li>The word count is approximate: English words count as one word each, while Japanese kana and kanji count as one per character.</li>
<li>Manuscript sheets are calculated as non-whitespace characters divided by 400, with the rounded-up sheet count shown as well.</li>
<li>Your text is processed only inside your browser and is never sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var input = document.getElementById("cc-input");
  var encoder = new TextEncoder();
  function fmt(n) { return n.toLocaleString(JA ? "ja-JP" : "en-US"); }
  function update() {
    var text = input.value;
    var chars = Array.from(text).length;
    var noSpace = Array.from(text.replace(/\\s/g, "")).length;
    var lines = text === "" ? 0 : text.split("\\n").length;
    var enWords = text.match(/[A-Za-z0-9]+(?:['\\u2019-][A-Za-z0-9]+)*/g);
    var jpChars = text.match(/[\\u3040-\\u30ff\\u3400-\\u9fff\\uf900-\\ufaff]/g);
    var words = (enWords ? enWords.length : 0) + (jpChars ? jpChars.length : 0);
    var bytes = encoder.encode(text).length;
    var sheets = noSpace / 400;
    document.getElementById("cc-chars").textContent = fmt(chars);
    document.getElementById("cc-nospace").textContent = fmt(noSpace);
    document.getElementById("cc-lines").textContent = fmt(lines);
    document.getElementById("cc-words").textContent = fmt(words);
    document.getElementById("cc-bytes").textContent = fmt(bytes);
    document.getElementById("cc-sheets").textContent = sheets.toFixed(2);
    var note = document.getElementById("cc-sheet-note");
    if (noSpace === 0) {
      note.textContent = "";
    } else if (JA) {
      note.textContent = "原稿用紙に書くと約 " + sheets.toFixed(2) + " 枚分（切り上げで " + Math.ceil(sheets) + " 枚）です。";
    } else {
      note.textContent = "That is about " + sheets.toFixed(2) + " manuscript sheets (" + Math.ceil(sheets) + " sheets rounded up).";
    }
  }
  input.addEventListener("input", update);
  document.getElementById("cc-clear").addEventListener("click", function () {
    input.value = "";
    update();
    input.focus();
  });
  document.getElementById("cc-copy").addEventListener("click", function () {
    var btn = this;
    function done() {
      var old = btn.textContent;
      btn.textContent = JA ? "コピーしました" : "Copied";
      setTimeout(function () { btn.textContent = old; }, 1500);
    }
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(input.value).then(done, function () {
        input.select();
        document.execCommand("copy");
        done();
      });
    } else {
      input.select();
      document.execCommand("copy");
      done();
    }
  });
  update();
})();
</script>
</div></section>`;
  }
};
