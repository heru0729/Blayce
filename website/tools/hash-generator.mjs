export default {
  slug: "hash-generator",
  section: "tools",
  title: { en: "Hash Generator — BLAYCE Tools", ja: "ハッシュ生成 — BLAYCE ツール集" },
  desc: {
    en: "Generate SHA-1, SHA-256, SHA-384 and SHA-512 hashes of any text in your browser using the Web Crypto API. Processing is fully local.",
    ja: "テキストのSHA-1 / SHA-256 / SHA-384 / SHA-512ハッシュをブラウザ上で生成します。Web Crypto APIを使い、処理はすべてローカルで完結します。"
  },
  card: {
    en: "SHA-1 / SHA-256 / SHA-384 / SHA-512 hashes of your text, computed locally.",
    ja: "テキストのSHA-1〜SHA-512ハッシュをローカルで計算します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.hs-wrap{max-width:860px;margin:0 auto}
.hs-back{color:#56e1e9;text-decoration:none;font-size:14px}
.hs-input{width:100%;box-sizing:border-box;min-height:140px;padding:14px;border-radius:12px;border:1px solid rgba(150,160,181,.35);background:#0a0d16;color:#eef2ff;font-size:16px;line-height:1.7;resize:vertical}
.hs-input:focus{outline:2px solid #7c8cff;outline-offset:2px}
.hs-row{background:rgba(17,22,38,.74);border:1px solid rgba(150,160,181,.25);border-radius:12px;padding:14px 16px;margin:12px 0}
.hs-row-head{display:flex;align-items:center;justify-content:space-between;gap:10px}
.hs-name{color:#56e1e9;font-weight:700;font-size:15px}
.hs-value{margin-top:8px;color:#eef2ff;font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;font-size:14px;word-break:break-all;line-height:1.7;min-height:24px}
.hs-btn{min-height:44px;padding:8px 18px;border-radius:10px;border:1px solid rgba(124,140,255,.6);background:rgba(124,140,255,.15);color:#eef2ff;font-size:14px;cursor:pointer;flex-shrink:0}
.hs-btn:hover{background:rgba(124,140,255,.3)}
.hs-error{display:none;margin:14px 0;padding:12px 14px;border-radius:12px;border:1px solid rgba(255,110,110,.55);background:rgba(255,110,110,.12);color:#ffb4b4;font-size:14px;line-height:1.6}
.hs-note{color:#96a0b5;font-size:14px;line-height:1.8}
.hs-how{margin-top:36px;line-height:1.9;color:#dbe2f5}
.hs-how h2{color:#eef2ff}
</style>
<div class="hs-wrap">
<a class="hs-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "ハッシュ生成" : "Hash Generator"}</h1>
<p class="lead">${ja ? "テキストを入れると、SHA-1 / SHA-256 / SHA-384 / SHA-512 のハッシュ値をその場で計算します。" : "Type any text to instantly compute its SHA-1, SHA-256, SHA-384 and SHA-512 hashes."}</p>
<textarea id="hs-input" class="hs-input" placeholder="${ja ? "ハッシュ化したいテキストを入力…" : "Type the text to hash…"}"></textarea>
<div class="hs-error" id="hs-error"></div>
<div class="hs-row">
<div class="hs-row-head"><span class="hs-name">SHA-1</span><button type="button" class="hs-btn" data-copy="hs-sha1">${ja ? "コピー" : "Copy"}</button></div>
<div class="hs-value" id="hs-sha1"></div>
</div>
<div class="hs-row">
<div class="hs-row-head"><span class="hs-name">SHA-256</span><button type="button" class="hs-btn" data-copy="hs-sha256">${ja ? "コピー" : "Copy"}</button></div>
<div class="hs-value" id="hs-sha256"></div>
</div>
<div class="hs-row">
<div class="hs-row-head"><span class="hs-name">SHA-384</span><button type="button" class="hs-btn" data-copy="hs-sha384">${ja ? "コピー" : "Copy"}</button></div>
<div class="hs-value" id="hs-sha384"></div>
</div>
<div class="hs-row">
<div class="hs-row-head"><span class="hs-name">SHA-512</span><button type="button" class="hs-btn" data-copy="hs-sha512">${ja ? "コピー" : "Copy"}</button></div>
<div class="hs-value" id="hs-sha512"></div>
</div>
<p class="hs-note">${ja ? "計算はブラウザ内のWeb Crypto APIで行われ、入力したテキストがサーバーへ送信されることは一切ありません。" : "Hashes are computed locally with the Web Crypto API; your text is never sent to any server."}</p>
<div class="hs-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>上の欄にテキストを入力すると、4種類のSHAハッシュ値（16進数表記）がリアルタイムで更新されます。各行のコピーボタンでそのまま貼り付けられます。テキストはUTF-8としてエンコードしてから計算します。</p>
<ul>
<li>ダウンロードしたファイルや文字列の同一性チェック、開発時のテストデータ作成などに使えます。</li>
<li>SHA-1は衝突が見つかっているため、セキュリティ用途ではSHA-256以上を使ってください。</li>
<li>パスワードの保存にはSHA系ハッシュをそのまま使わず、bcryptやArgon2などの専用方式を使ってください。</li>
</ul>` : `
<p>Type text into the box above and all four SHA hashes (in hex) update in real time. Use each row's copy button to grab a value. Text is encoded as UTF-8 before hashing.</p>
<ul>
<li>Useful for checking that strings match, or for creating test data during development.</li>
<li>SHA-1 has known collisions, so prefer SHA-256 or stronger for security purposes.</li>
<li>Do not store passwords with plain SHA hashes; use a dedicated scheme such as bcrypt or Argon2.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var input = document.getElementById("hs-input");
  var errorEl = document.getElementById("hs-error");
  var algos = [
    ["SHA-1", "hs-sha1"],
    ["SHA-256", "hs-sha256"],
    ["SHA-384", "hs-sha384"],
    ["SHA-512", "hs-sha512"]
  ];
  var supported = !!(window.crypto && crypto.subtle && crypto.subtle.digest);
  if (!supported) {
    errorEl.textContent = JA
      ? "このブラウザ環境ではWeb Crypto APIが使えないため、ハッシュを計算できません（HTTPS接続が必要です）。"
      : "The Web Crypto API is not available in this browser context, so hashes cannot be computed (an HTTPS connection is required).";
    errorEl.style.display = "block";
  }
  function toHex(buffer) {
    var bytes = new Uint8Array(buffer);
    var out = "";
    for (var i = 0; i < bytes.length; i++) {
      var h = bytes[i].toString(16);
      out += (h.length === 1 ? "0" : "") + h;
    }
    return out;
  }
  var seq = 0;
  function update() {
    if (!supported) return;
    var mySeq = ++seq;
    var data = new TextEncoder().encode(input.value);
    algos.forEach(function (pair) {
      crypto.subtle.digest(pair[0], data).then(function (buf) {
        if (mySeq !== seq) return;
        document.getElementById(pair[1]).textContent = toHex(buf);
      }, function () {
        if (mySeq !== seq) return;
        document.getElementById(pair[1]).textContent = JA ? "（計算エラー）" : "(error)";
      });
    });
  }
  input.addEventListener("input", update);
  var buttons = document.querySelectorAll("[data-copy]");
  buttons.forEach(function (btn) {
    btn.addEventListener("click", function () {
      var value = document.getElementById(btn.getAttribute("data-copy")).textContent;
      function done() {
        var old = btn.textContent;
        btn.textContent = JA ? "コピーしました" : "Copied";
        setTimeout(function () { btn.textContent = old; }, 1500);
      }
      if (navigator.clipboard && navigator.clipboard.writeText) {
        navigator.clipboard.writeText(value).then(done, function () {});
      }
    });
  });
  update();
})();
</script>
</div></section>`;
  }
};
