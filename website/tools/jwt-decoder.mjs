export default {
  slug: "jwt-decoder",
  section: "tools",
  title: { en: "JWT Decoder — BLAYCE Tools", ja: "JWTデコーダー — BLAYCE ツール集" },
  desc: {
    en: "Free JWT decoder. Inspect the header and payload of a JSON Web Token, check expiry times, all locally in your browser.",
    ja: "無料のJWTデコーダー。JSON Web Tokenのヘッダーとペイロード、有効期限をブラウザ内で確認できます。"
  },
  card: {
    en: "Decode JWT header and payload, check expiry.",
    ja: "JWTのヘッダー・ペイロードと有効期限を確認。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "JWTデコーダー" : "JWT Decoder"}</h1>
<p class="lead">${ja ? "JSON Web Tokenを貼り付けると、ヘッダーとペイロードをデコードして表示します。" : "Paste a JSON Web Token to decode and inspect its header and payload."}</p>
<style>
.jw-field{margin:24px 0 16px}
.jw-field label{display:block;margin:0 0 8px;font-size:14px;color:#6b7280}
.jw-area{width:100%;box-sizing:border-box;min-height:110px;padding:12px;font-size:16px;line-height:1.6;font-family:ui-monospace,Menlo,Consolas,monospace;color:#1f2937;background:#ffffff;border:1px solid #bfdbfe;border-radius:12px;resize:vertical;word-break:break-all}
.jw-warn{margin-top:14px;padding:12px 16px;border-radius:12px;background:#fffbeb;border:1px solid #f59e0b;color:#92400e;font-size:15px;line-height:1.7}
.jw-error{display:none;margin-top:14px;padding:12px 16px;border-radius:12px;background:rgba(225,29,72,.12);border:1px solid rgba(225,29,72,.5);color:#be123c;font-size:15px}
.jw-grid{display:grid;grid-template-columns:1fr 1fr;gap:20px;margin-top:20px}
@media(max-width:760px){.jw-grid{grid-template-columns:1fr}}
.jw-panel{border:1px solid #bfdbfe;border-radius:16px;background:#ffffff;padding:16px}
.jw-panel h2{margin:0 0 12px;font-size:18px;color:#1f2937}
.jw-pre{margin:0;font-size:14px;line-height:1.7;font-family:ui-monospace,Menlo,Consolas,monospace;color:#1f2937;white-space:pre-wrap;word-break:break-all}
.jw-claims{margin-top:20px;font-size:16px;color:#1f2937;line-height:1.9}
.jw-badge{display:inline-block;padding:2px 12px;border-radius:999px;font-size:14px;font-weight:700;margin-left:8px}
.jw-ok{background:#dcfce7;color:#166534}
.jw-ng{background:#ffe4e6;color:#be123c}
.jw-how{margin-top:40px;color:#4b5563;line-height:1.9}
.jw-how h2{color:#1f2937}
</style>
<div class="jw-field">
  <label for="jw-input">${ja ? "JWT（header.payload.signature）" : "JWT (header.payload.signature)"}</label>
  <textarea id="jw-input" class="jw-area" spellcheck="false" placeholder="eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.eyJzdWIiOiIxMjM0NTY3ODkwIiwibmFtZSI6IkpvaG4gRG9lIiwiaWF0IjoxNTE2MjM5MDIyfQ.SflKxwRJSMeKKF2QT4fwpMeJf36POk6yJV_adQssw5c"></textarea>
</div>
<div class="jw-warn">${ja
  ? "注意: このツールは署名を検証しません。表示内容は「中身が見える」だけで、正規に発行されたトークンである保証にはなりません。デコードはブラウザ内で行われ、トークンが送信されることはありません。"
  : "Note: this tool does not verify the signature. Seeing the contents does not prove the token is genuine. Decoding happens in your browser; the token is never sent anywhere."}</div>
<div id="jw-error" class="jw-error"></div>
<div class="jw-grid">
  <div class="jw-panel"><h2>Header</h2><pre id="jw-header" class="jw-pre">—</pre></div>
  <div class="jw-panel"><h2>Payload</h2><pre id="jw-payload" class="jw-pre">—</pre></div>
</div>
<div id="jw-claims" class="jw-claims"></div>
<div class="jw-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>JWTを貼り付けると、ヘッダーとペイロードがJSONで表示されます。<code>exp</code>（有効期限）、<code>iat</code>（発行時刻）、<code>nbf</code>（有効開始）があれば、日時と期限切れかどうかも表示します。</p>
<ul>
<li>JWTは暗号化ではなくBase64URLエンコードです。誰でも中身を読めるため、秘密情報をペイロードに入れてはいけません。</li>
<li>署名検証には秘密鍵や公開鍵が必要です。本ツールでは行いません。</li>
</ul>` : `
<p>Paste a JWT and its header and payload appear as JSON. If <code>exp</code> (expiry), <code>iat</code> (issued at), or <code>nbf</code> (not before) claims exist, they are shown as dates with an expiry status.</p>
<ul>
<li>A JWT is Base64URL-encoded, not encrypted. Anyone can read the payload, so never put secrets in it.</li>
<li>Verifying the signature requires the secret or public key, which this tool does not do.</li>
</ul>`}
</div>
<script>
(function(){
var JA = ${ja};
var input = document.getElementById("jw-input");
var headerEl = document.getElementById("jw-header");
var payloadEl = document.getElementById("jw-payload");
var claimsEl = document.getElementById("jw-claims");
var errorEl = document.getElementById("jw-error");

function base64UrlDecode(segment){
  var b64 = segment.replace(/-/g, "+").replace(/_/g, "/");
  while (b64.length % 4 !== 0) b64 += "=";
  var bin = atob(b64);
  var bytes = new Uint8Array(bin.length);
  for (var i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
  return new TextDecoder("utf-8", { fatal: true }).decode(bytes);
}
function esc(s){
  return String(s).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
}
function fmtTime(sec){
  var d = new Date(sec * 1000);
  return d.toLocaleString(JA ? "ja-JP" : "en-US") + " (" + sec + ")";
}
function decode(){
  var token = input.value.trim();
  errorEl.style.display = "none";
  claimsEl.innerHTML = "";
  if (!token){
    headerEl.textContent = "—";
    payloadEl.textContent = "—";
    return;
  }
  var parts = token.split(".");
  if (parts.length !== 3){
    headerEl.textContent = "—";
    payloadEl.textContent = "—";
    errorEl.textContent = JA
      ? "JWTの形式ではありません（ドットで区切られた3つの部分が必要です）。"
      : "Not a JWT format (expected three dot-separated parts).";
    errorEl.style.display = "block";
    return;
  }
  try {
    var header = JSON.parse(base64UrlDecode(parts[0]));
    var payload = JSON.parse(base64UrlDecode(parts[1]));
    headerEl.textContent = JSON.stringify(header, null, 2);
    payloadEl.textContent = JSON.stringify(payload, null, 2);
    var now = Math.floor(Date.now() / 1000);
    var html = "";
    if (typeof payload.iat === "number"){
      html += (JA ? "発行時刻 (iat): " : "Issued at (iat): ") + esc(fmtTime(payload.iat)) + "<br>";
    }
    if (typeof payload.nbf === "number"){
      html += (JA ? "有効開始 (nbf): " : "Not before (nbf): ") + esc(fmtTime(payload.nbf)) + "<br>";
    }
    if (typeof payload.exp === "number"){
      var expired = payload.exp <= now;
      html += (JA ? "有効期限 (exp): " : "Expires (exp): ") + esc(fmtTime(payload.exp));
      html += "<span class=\\"jw-badge " + (expired ? "jw-ng" : "jw-ok") + "\\">" +
        (expired ? (JA ? "期限切れ" : "Expired") : (JA ? "有効" : "Valid")) + "</span><br>";
    }
    html += (JA ? "署名: " : "Signature: ") + esc(parts[2].slice(0, 24)) + (parts[2].length > 24 ? "…" : "") +
      (JA ? "（検証していません）" : " (not verified)");
    claimsEl.innerHTML = html;
  } catch (e) {
    headerEl.textContent = "—";
    payloadEl.textContent = "—";
    errorEl.textContent = JA
      ? "デコードできませんでした。Base64URLとJSONの形式を確認してください。"
      : "Could not decode. Check the Base64URL and JSON format.";
    errorEl.style.display = "block";
  }
}
input.addEventListener("input", decode);
decode();
})();
</script>
</div></section>`;
  }
};
