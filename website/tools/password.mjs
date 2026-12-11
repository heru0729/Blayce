export default {
  slug: "password",
  section: "tools",
  title: { en: "Password Generator — BLAYCE Tools", ja: "パスワード生成 — BLAYCE ツール集" },
  desc: {
    en: "Generate strong random passwords with adjustable length and character types, using your browser's cryptographic random source. Nothing leaves your device.",
    ja: "長さや文字種を選んで強いランダムパスワードを生成します。ブラウザの暗号学的乱数を使い、生成結果が外部に送信されることはありません。"
  },
  card: {
    en: "Generate strong random passwords on your device.",
    ja: "強いランダムパスワードを端末上で生成します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.pw-wrap{max-width:760px;margin:0 auto}
.pw-back{color:#56e1e9;text-decoration:none;font-size:14px}
.pw-output{width:100%;box-sizing:border-box;padding:16px;border-radius:12px;border:1px solid rgba(150,160,181,.35);background:#0a0d16;color:#eef2ff;font-size:20px;font-family:ui-monospace,Menlo,Consolas,monospace;letter-spacing:1px;word-break:break-all;min-height:60px}
.pw-row{display:flex;align-items:center;gap:14px;flex-wrap:wrap;margin:20px 0}
.pw-row label{color:#dbe2f5;font-size:15px}
.pw-len{font-size:22px;color:#56e1e9;font-variant-numeric:tabular-nums;min-width:2ch;text-align:center}
.pw-slider{flex:1;min-width:180px;height:32px;accent-color:#7c8cff}
.pw-checks{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:10px;margin:16px 0}
.pw-check{display:flex;align-items:center;gap:10px;min-height:44px;padding:8px 14px;border:1px solid rgba(150,160,181,.25);border-radius:10px;background:rgba(17,22,38,.74);color:#dbe2f5;font-size:15px;cursor:pointer}
.pw-check input{width:20px;height:20px;accent-color:#7c8cff;flex:none}
.pw-actions{display:flex;gap:10px;flex-wrap:wrap;margin:18px 0}
.pw-btn{min-height:44px;padding:10px 24px;border-radius:10px;border:1px solid rgba(124,140,255,.6);background:rgba(124,140,255,.15);color:#eef2ff;font-size:15px;cursor:pointer}
.pw-btn:hover{background:rgba(124,140,255,.3)}
.pw-btn-main{background:#7c8cff;color:#06070c;font-weight:700;border-color:#7c8cff}
.pw-btn-main:hover{background:#93a2ff}
.pw-meter{height:12px;border-radius:6px;background:rgba(150,160,181,.2);overflow:hidden;margin:8px 0}
.pw-meter-fill{height:100%;width:0;border-radius:6px;transition:width .3s,background .3s}
.pw-strength{color:#96a0b5;font-size:14px}
.pw-strength b{color:#eef2ff}
.pw-warn{color:#fbbf24;font-size:14px;min-height:1.4em}
.pw-how{margin-top:36px;line-height:1.9;color:#dbe2f5}
.pw-how h2{color:#eef2ff}
</style>
<div class="pw-wrap">
<a class="pw-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "パスワード生成" : "Password Generator"}</h1>
<p class="lead">${ja ? "長さと文字種を選んで、強いランダムパスワードを生成します。" : "Pick a length and character types to generate a strong random password."}</p>
<div class="pw-output" id="pw-output" aria-live="polite"></div>
<div class="pw-meter"><div class="pw-meter-fill" id="pw-meter"></div></div>
<p class="pw-strength" id="pw-strength"></p>
<div class="pw-row">
<label for="pw-length">${ja ? "長さ" : "Length"}</label>
<input type="range" class="pw-slider" id="pw-length" min="4" max="64" step="1" value="16">
<span class="pw-len" id="pw-length-val">16</span>
</div>
<div class="pw-checks">
<label class="pw-check"><input type="checkbox" id="pw-upper" checked>${ja ? "大文字 (A-Z)" : "Uppercase (A-Z)"}</label>
<label class="pw-check"><input type="checkbox" id="pw-lower" checked>${ja ? "小文字 (a-z)" : "Lowercase (a-z)"}</label>
<label class="pw-check"><input type="checkbox" id="pw-digits" checked>${ja ? "数字 (0-9)" : "Digits (0-9)"}</label>
<label class="pw-check"><input type="checkbox" id="pw-symbols" checked>${ja ? "記号 (!@#$…)" : "Symbols (!@#$…)"}</label>
<label class="pw-check"><input type="checkbox" id="pw-no-ambig">${ja ? "紛らわしい文字を除く (0O1lI)" : "Exclude look-alikes (0O1lI)"}</label>
</div>
<p class="pw-warn" id="pw-warn"></p>
<div class="pw-actions">
<button type="button" class="pw-btn pw-btn-main" id="pw-generate">${ja ? "生成する" : "Generate"}</button>
<button type="button" class="pw-btn" id="pw-copy">${ja ? "コピー" : "Copy"}</button>
</div>
<div class="pw-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>長さと使う文字種を選んで「生成する」を押すと、ランダムなパスワードが作られます。選んだ文字種はそれぞれ最低1文字ずつ必ず含まれます。気に入らなければ何度でも生成し直して、「コピー」でクリップボードへどうぞ。</p>
<ul>
<li>乱数にはブラウザの暗号学的乱数生成器（crypto.getRandomValues）を使っています。</li>
<li>強度メーターは、文字種の組み合わせ数から推定したエントロピー（ビット数）をもとに表示しています。目安として80ビット以上あればかなり強固です。</li>
<li>パスワードはこの端末の中だけで生成され、サーバーへ送信されることは一切ありません。生成したパスワードはパスワードマネージャーなど安全な場所に保存してください。</li>
</ul>` : `
<p>Choose a length and character types, then press Generate. Each selected type is guaranteed to appear at least once. Generate as many times as you like, then copy the result to your clipboard.</p>
<ul>
<li>Randomness comes from your browser's cryptographic generator (crypto.getRandomValues).</li>
<li>The strength meter is based on estimated entropy in bits, derived from the character pool size. As a rule of thumb, 80 bits or more is very strong.</li>
<li>Passwords are generated only on this device and are never sent to any server. Store the result somewhere safe, such as a password manager.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var SETS = {
    upper: "ABCDEFGHIJKLMNOPQRSTUVWXYZ",
    lower: "abcdefghijklmnopqrstuvwxyz",
    digits: "0123456789",
    symbols: "!@#$%^&*()-_=+[]{};:,.<>?/"
  };
  var AMBIG = "0O1lI";
  var lengthInput = document.getElementById("pw-length");
  var lengthVal = document.getElementById("pw-length-val");
  var output = document.getElementById("pw-output");
  var meter = document.getElementById("pw-meter");
  var strength = document.getElementById("pw-strength");
  var warn = document.getElementById("pw-warn");
  var current = "";

  function randInt(max) {
    var limit = Math.floor(4294967296 / max) * max;
    var buf = new Uint32Array(1);
    var v = 0;
    do {
      crypto.getRandomValues(buf);
      v = buf[0];
    } while (v >= limit);
    return v % max;
  }
  function pick(str) { return str.charAt(randInt(str.length)); }

  function selectedSets() {
    var noAmbig = document.getElementById("pw-no-ambig").checked;
    var keys = ["upper", "lower", "digits", "symbols"];
    var sets = [];
    keys.forEach(function (k) {
      if (!document.getElementById("pw-" + k).checked) return;
      var s = SETS[k];
      if (noAmbig) {
        s = s.split("").filter(function (c) { return AMBIG.indexOf(c) === -1; }).join("");
      }
      if (s.length > 0) sets.push(s);
    });
    return sets;
  }

  function generate() {
    var sets = selectedSets();
    var len = parseInt(lengthInput.value, 10);
    if (!Number.isFinite(len)) len = 16;
    if (sets.length === 0) {
      current = "";
      output.textContent = "";
      warn.textContent = JA ? "文字種を少なくとも1つ選んでください。" : "Select at least one character type.";
      meter.style.width = "0";
      strength.textContent = "";
      return;
    }
    warn.textContent = "";
    var pool = sets.join("");
    var chars = [];
    sets.forEach(function (s) { if (chars.length < len) chars.push(pick(s)); });
    while (chars.length < len) chars.push(pick(pool));
    for (var i = chars.length - 1; i > 0; i--) {
      var j = randInt(i + 1);
      var tmp = chars[i]; chars[i] = chars[j]; chars[j] = tmp;
    }
    current = chars.join("");
    output.textContent = current;
    var bits = len * (Math.log(pool.length) / Math.LN2);
    var pct = Math.min(100, Math.round(bits / 128 * 100));
    var label, color;
    if (bits < 40) { label = JA ? "弱い" : "Weak"; color = "#fb7185"; }
    else if (bits < 60) { label = JA ? "ふつう" : "Fair"; color = "#fbbf24"; }
    else if (bits < 80) { label = JA ? "強い" : "Strong"; color = "#56e1e9"; }
    else { label = JA ? "とても強い" : "Very strong"; color = "#34d399"; }
    meter.style.width = pct + "%";
    meter.style.background = color;
    strength.innerHTML = "";
    var b = document.createElement("b");
    b.textContent = label;
    strength.appendChild(b);
    strength.appendChild(document.createTextNode(
      JA ? "（推定エントロピー 約" + Math.round(bits) + "ビット）"
         : " (estimated entropy: about " + Math.round(bits) + " bits)"));
  }

  lengthInput.addEventListener("input", function () {
    lengthVal.textContent = lengthInput.value;
    generate();
  });
  ["pw-upper", "pw-lower", "pw-digits", "pw-symbols", "pw-no-ambig"].forEach(function (id) {
    document.getElementById(id).addEventListener("change", generate);
  });
  document.getElementById("pw-generate").addEventListener("click", generate);
  document.getElementById("pw-copy").addEventListener("click", function () {
    if (!current) return;
    var btn = this;
    function done() {
      var old = btn.textContent;
      btn.textContent = JA ? "コピーしました" : "Copied";
      setTimeout(function () { btn.textContent = old; }, 1500);
    }
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(current).then(done, function () {});
    } else {
      var ta = document.createElement("textarea");
      ta.value = current;
      document.body.appendChild(ta);
      ta.select();
      document.execCommand("copy");
      document.body.removeChild(ta);
      done();
    }
  });
  generate();
})();
</script>
</div></section>`;
  }
};
