export default {
  slug: "password-strength",
  section: "tools",
  title: { en: "Password Strength Checker — BLAYCE Tools", ja: "パスワード強度チェック — BLAYCE ツール集" },
  desc: {
    en: "Check password strength locally in your browser: entropy estimate, crack-time estimate and a checklist of length, character classes and common patterns. Never sent anywhere.",
    ja: "パスワードの強度をブラウザ内だけでチェックします。エントロピー推定、解読時間の目安、長さ・文字種・よくあるパターンのチェックリストを表示します。送信は一切されません。"
  },
  card: {
    en: "Entropy, crack-time estimate and pattern checks — all local.",
    ja: "エントロピー・解読時間の目安・パターンチェックをローカルで表示します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.ps-wrap{max-width:860px;margin:0 auto}
.ps-back{color:#0284c7;text-decoration:none;font-size:14px}
.ps-panel{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:18px;margin:18px 0}
.ps-panel label{display:block;color:#6b7280;font-size:14px;margin-bottom:8px}
.ps-row{display:flex;gap:10px;flex-wrap:wrap}
.ps-input{flex:1;min-width:220px;box-sizing:border-box;min-height:44px;padding:10px 14px;border-radius:10px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px;font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace}
.ps-input:focus{outline:2px solid #2563eb;outline-offset:2px}
.ps-btn{min-height:44px;padding:10px 18px;border-radius:10px;border:1px solid #2563eb;background:#ffffff;color:#2563eb;font-size:15px;cursor:pointer}
.ps-btn:hover{background:#eff6ff}
.ps-meter{height:14px;background:#e5e7eb;border-radius:7px;overflow:hidden;margin:18px 0 8px}
.ps-meter-fill{height:100%;width:0;border-radius:7px;transition:width .25s ease,background .25s ease}
.ps-verdict{font-size:20px;font-weight:700;color:#1f2937}
.ps-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:12px;margin:18px 0}
.ps-stat{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:14px}
.ps-stat b{display:block;font-size:22px;color:#0284c7;font-variant-numeric:tabular-nums;word-break:break-all}
.ps-stat span{color:#6b7280;font-size:13px}
.ps-checks{list-style:none;margin:14px 0;padding:0;line-height:2;color:#374151;font-size:15px}
.ps-checks .ok{color:#15803d}
.ps-checks .ng{color:#b91c1c}
.ps-note{color:#6b7280;font-size:14px;line-height:1.8}
.ps-how{margin-top:36px;line-height:1.9;color:#374151}
.ps-how h2{color:#1f2937}
</style>
<div class="ps-wrap">
<a class="ps-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "パスワード強度チェック" : "Password Strength Checker"}</h1>
<p class="lead">${ja ? "入力したパスワードの強さをその場で判定します。処理はブラウザ内だけで行われ、入力内容が送信されることは一切ありません。" : "Rate a password instantly. Everything runs inside your browser — what you type is never sent anywhere."}</p>
<div class="ps-panel">
<label for="ps-input">${ja ? "パスワード" : "Password"}</label>
<div class="ps-row">
<input type="password" id="ps-input" class="ps-input" autocomplete="off" spellcheck="false" placeholder="${ja ? "ここに入力" : "Type here"}">
<button type="button" class="ps-btn" id="ps-toggle">${ja ? "表示" : "Show"}</button>
</div>
<div class="ps-meter"><div class="ps-meter-fill" id="ps-fill"></div></div>
<div class="ps-verdict" id="ps-verdict">—</div>
<div class="ps-grid">
<div class="ps-stat"><b id="ps-entropy">—</b><span>${ja ? "エントロピー推定（ビット）" : "Estimated entropy (bits)"}</span></div>
<div class="ps-stat"><b id="ps-crack">—</b><span>${ja ? "解読時間の目安" : "Estimated crack time"}</span></div>
<div class="ps-stat"><b id="ps-length">—</b><span>${ja ? "文字数" : "Length"}</span></div>
</div>
<ul class="ps-checks" id="ps-checks"></ul>
<p class="ps-note">${ja ? "解読時間は、漏えいしたハッシュを高速なオフライン攻撃（毎秒100億回試行）で総当たりした場合の目安です。実際の安全性はサービスの保存方式や二要素認証の有無でも大きく変わります。" : "Crack time assumes an offline attack on a leaked fast hash at 10 billion guesses per second. Real safety also depends on how the service stores passwords and whether you use two-factor authentication."}</p>
</div>
<div class="ps-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>パスワードを入力すると、強さの判定・エントロピー推定・解読時間の目安・チェックリストがリアルタイムで表示されます。「表示」ボタンで入力内容を確認できます。</p>
<ul>
<li>エントロピーは、使われている文字種の組み合わせ数と長さから推定した「当てにくさ」の指標です。目安として60ビット未満は弱く、80ビット以上あればかなり強い部類です。</li>
<li>「password」「123456」のようなよくある文字列、キーボードの並び（qwerty等）、同じ文字の繰り返し、日付らしい数字列は減点されます。</li>
<li>長くてランダムなパスワード、または複数の単語をつないだパスフレーズがおすすめです。サービスごとに使い回さないことも重要です。</li>
<li>入力したパスワードはブラウザの中だけで処理され、サーバーへ送信・保存されることは一切ありません。</li>
</ul>` : `
<p>Type a password and the rating, entropy estimate, crack-time estimate and checklist update in real time. Use the Show button to reveal what you typed.</p>
<ul>
<li>Entropy estimates how hard the password is to guess from its length and character classes. As a rule of thumb, under 60 bits is weak and 80+ bits is strong.</li>
<li>Common strings like "password" or "123456", keyboard walks (qwerty etc.), repeated characters and date-like digit runs lose points.</li>
<li>Prefer a long random password or a passphrase of several words, and never reuse passwords across services.</li>
<li>Your password is processed only inside your browser and is never sent or stored anywhere.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var input = document.getElementById("ps-input");
  var fill = document.getElementById("ps-fill");
  var verdict = document.getElementById("ps-verdict");
  var checksEl = document.getElementById("ps-checks");
  var toggle = document.getElementById("ps-toggle");
  var COMMON = ["password", "123456", "12345678", "123456789", "qwerty", "abc123", "111111", "123123", "admin", "letmein", "welcome", "monkey", "dragon", "football", "iloveyou", "sunshine", "princess", "baseball", "superman", "trustno1", "starwars", "pokemon", "naruto", "sakura", "tokyo", "japan", "passw0rd", "p@ssw0rd", "qwertyuiop", "asdfghjkl", "zxcvbnm", "1qaz2wsx", "qazwsx", "abcd1234", "password1", "123qwe", "7777777", "654321", "987654321", "000000", "121212", "112233"];
  var WALKS = ["qwerty", "asdf", "zxcv", "qwer", "wert", "erty", "sdfg", "dfgh", "xcvb", "1234", "2345", "3456", "4567", "5678", "6789", "0987", "9876", "8765", "7654", "4321", "abcd", "bcde", "cdef"];
  function set(id, text) { document.getElementById(id).textContent = text; }
  function crackText(seconds) {
    if (!isFinite(seconds)) { return JA ? "事実上不可能" : "Effectively never"; }
    if (seconds < 1) { return JA ? "1秒未満" : "Under a second"; }
    var units = JA
      ? [[60, "秒"], [60, "分"], [24, "時間"], [365.25, "日"], [100, "年"], [1000, "世紀"]]
      : [[60, "seconds"], [60, "minutes"], [24, "hours"], [365.25, "days"], [100, "years"], [1000, "centuries"]];
    var v = seconds, i;
    for (i = 0; i < units.length; i++) {
      if (v < units[i][0]) {
        var n = v >= 100 ? Math.round(v) : Math.round(v * 10) / 10;
        return JA ? "約" + n.toLocaleString("ja-JP") + units[i][1] : "About " + n.toLocaleString("en-US") + " " + units[i][1];
      }
      v = v / units[i][0];
    }
    if (v > 1e6) { return JA ? "事実上不可能" : "Effectively never"; }
    return JA ? "約" + Math.round(v).toLocaleString("ja-JP") + "千年紀" : "About " + Math.round(v).toLocaleString("en-US") + " millennia";
  }
  function analyze(pw) {
    var lower = /[a-z]/.test(pw), upper = /[A-Z]/.test(pw),
        digit = /[0-9]/.test(pw), symbol = /[^A-Za-z0-9]/.test(pw);
    var pool = (lower ? 26 : 0) + (upper ? 26 : 0) + (digit ? 10 : 0) + (symbol ? 33 : 0);
    var entropy = pool > 0 ? pw.length * (Math.log(pool) / Math.LN2) : 0;
    var low = pw.toLowerCase();
    var isCommon = COMMON.some(function (w) { return low.indexOf(w) !== -1; });
    var hasWalk = WALKS.some(function (w) { return low.indexOf(w) !== -1; });
    var hasRepeat = /(.)\\1\\1/.test(pw);
    var hasDate = /(19|20)\\d{2}/.test(pw) || /\\d{6,8}/.test(pw) && /(19|20)\\d{2}/.test(pw);
    var onlyOneClass = [lower, upper, digit, symbol].filter(Boolean).length <= 1;
    if (isCommon) { entropy = Math.min(entropy, 12); }
    if (hasWalk) { entropy -= 12; }
    if (hasRepeat) { entropy -= 6; }
    if (hasDate) { entropy -= 8; }
    if (entropy < 0) { entropy = 0; }
    return {
      lower: lower, upper: upper, digit: digit, symbol: symbol,
      entropy: entropy, isCommon: isCommon, hasWalk: hasWalk,
      hasRepeat: hasRepeat, hasDate: hasDate, onlyOneClass: onlyOneClass
    };
  }
  function update() {
    var pw = input.value;
    if (!pw) {
      fill.style.width = "0";
      verdict.textContent = "—";
      set("ps-entropy", "—"); set("ps-crack", "—"); set("ps-length", "—");
      checksEl.innerHTML = "";
      return;
    }
    var a = analyze(pw);
    var bits = Math.round(a.entropy);
    var seconds = Math.pow(2, a.entropy - 1) / 1e10;
    set("ps-entropy", bits + (JA ? " ビット" : " bits"));
    set("ps-crack", crackText(seconds));
    set("ps-length", String(pw.length));
    var level, label, color;
    if (a.entropy < 28) { level = 1; label = JA ? "とても弱い" : "Very weak"; color = "#dc2626"; }
    else if (a.entropy < 45) { level = 2; label = JA ? "弱い" : "Weak"; color = "#ea580c"; }
    else if (a.entropy < 60) { level = 3; label = JA ? "普通" : "Fair"; color = "#ca8a04"; }
    else if (a.entropy < 80) { level = 4; label = JA ? "強い" : "Strong"; color = "#65a30d"; }
    else { level = 5; label = JA ? "とても強い" : "Very strong"; color = "#15803d"; }
    fill.style.width = (level * 20) + "%";
    fill.style.background = color;
    verdict.textContent = label;
    verdict.style.color = color;
    var items = JA ? [
      [pw.length >= 12, "12文字以上ある", "12文字以上にすると強くなります"],
      [pw.length >= 8, "8文字以上ある", "8文字未満は危険です"],
      [a.lower && a.upper, "大文字と小文字の両方を含む", "大文字・小文字を混ぜましょう"],
      [a.digit, "数字を含む", "数字を混ぜましょう"],
      [a.symbol, "記号を含む", "記号（! ? # など）を混ぜましょう"],
      [!a.isCommon, "よくあるパスワードを含まない", "よくある文字列が含まれています"],
      [!a.hasWalk, "キーボードの並び・連番を含まない", "qwerty や 1234 のような並びが含まれています"],
      [!a.hasRepeat, "同じ文字の3回以上の繰り返しがない", "同じ文字の繰り返しがあります"],
      [!a.hasDate, "年号・日付らしい数字列がない", "年号・日付らしい数字列があります"]
    ] : [
      [pw.length >= 12, "At least 12 characters", "Use at least 12 characters"],
      [pw.length >= 8, "At least 8 characters", "Under 8 characters is risky"],
      [a.lower && a.upper, "Mixes upper and lower case", "Mix upper and lower case letters"],
      [a.digit, "Contains a digit", "Add a digit"],
      [a.symbol, "Contains a symbol", "Add a symbol (! ? # etc.)"],
      [!a.isCommon, "No common password strings", "Contains a very common string"],
      [!a.hasWalk, "No keyboard walks or sequences", "Contains a walk like qwerty or 1234"],
      [!a.hasRepeat, "No character repeated 3+ times", "A character repeats 3+ times"],
      [!a.hasDate, "No year/date-like digit runs", "Contains a year/date-like digit run"]
    ];
    checksEl.innerHTML = items.map(function (it) {
      return '<li class="' + (it[0] ? "ok" : "ng") + '">' + (it[0] ? "✓ " : "✗ ") + (it[0] ? it[1] : it[2]) + "</li>";
    }).join("");
  }
  input.addEventListener("input", update);
  toggle.addEventListener("click", function () {
    var show = input.type === "password";
    input.type = show ? "text" : "password";
    toggle.textContent = show ? (JA ? "隠す" : "Hide") : (JA ? "表示" : "Show");
  });
  update();
})();
</script>
</div></section>`;
  }
};
