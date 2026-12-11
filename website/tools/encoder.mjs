export default {
  slug: "encoder",
  section: "tools",
  title: { en: "Base64 / URL Encoder — BLAYCE Tools", ja: "Base64・URL変換 — BLAYCE ツール集" },
  desc: {
    en: "Free online encoder and decoder for Base64 (UTF-8), URL percent-encoding, and HTML entities. Convert text both ways and copy the result.",
    ja: "無料のエンコード・デコードツール。Base64（UTF-8対応）、URLエンコード、HTMLエンティティ変換に対応し、結果をコピーできます。"
  },
  card: {
    en: "Encode and decode Base64, URLs, and HTML entities.",
    ja: "Base64・URL・HTMLエンティティを相互変換。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "Base64・URL変換" : "Base64 / URL Encoder"}</h1>
<p class="lead">${ja ? "Base64、URLエンコード、HTMLエンティティをブラウザ内で相互変換。" : "Convert between Base64, URL encoding, and HTML entities, right in your browser."}</p>
<style>
.enc-tabs{display:flex;flex-wrap:wrap;gap:10px;margin:24px 0 16px}
.enc-tab{min-height:44px;padding:10px 18px;font-size:16px;border-radius:999px;border:1px solid rgba(124,140,255,.5);background:rgba(124,140,255,.1);color:#eef2ff;cursor:pointer}
.enc-tab.enc-active{background:#7c8cff;color:#06070c;font-weight:700;border-color:#7c8cff}
.enc-panes{display:grid;grid-template-columns:1fr 1fr;gap:20px}
@media(max-width:760px){.enc-panes{grid-template-columns:1fr}}
.enc-pane label{display:block;margin:0 0 8px;font-size:14px;color:#96a0b5}
.enc-area{width:100%;box-sizing:border-box;min-height:180px;padding:12px;font-size:16px;line-height:1.6;font-family:ui-monospace,Menlo,Consolas,monospace;color:#eef2ff;background:#0a0d16;border:1px solid rgba(124,140,255,.35);border-radius:12px;resize:vertical;word-break:break-all}
.enc-row{display:flex;flex-wrap:wrap;gap:10px;margin-top:16px}
.enc-btn{min-height:44px;padding:10px 20px;font-size:16px;border-radius:999px;border:1px solid rgba(124,140,255,.5);background:rgba(124,140,255,.15);color:#eef2ff;cursor:pointer}
.enc-btn:hover{background:rgba(124,140,255,.3)}
.enc-btn-main{background:#7c8cff;color:#06070c;font-weight:700;border-color:#7c8cff}
.enc-btn-main:hover{background:#93a2ff}
.enc-error{display:none;margin-top:14px;padding:12px 16px;border-radius:12px;background:rgba(251,113,133,.12);border:1px solid rgba(251,113,133,.5);color:#fda4af;font-size:15px}
.enc-status{margin-top:12px;font-size:14px;color:#96a0b5;min-height:20px}
.enc-how{margin-top:40px;color:#c6cde0;line-height:1.9}
.enc-how h2{color:#eef2ff}
</style>
<div class="enc-tabs" role="tablist">
  <button class="enc-tab enc-active" type="button" data-mode="base64">Base64</button>
  <button class="enc-tab" type="button" data-mode="url">${ja ? "URLエンコード" : "URL encoding"}</button>
  <button class="enc-tab" type="button" data-mode="html">${ja ? "HTMLエンティティ" : "HTML entities"}</button>
</div>
<div class="enc-panes">
  <div class="enc-pane">
    <label for="enc-input">${ja ? "入力" : "Input"}</label>
    <textarea id="enc-input" class="enc-area" spellcheck="false" placeholder="${ja ? "変換したいテキストを入力" : "Type or paste text to convert"}"></textarea>
  </div>
  <div class="enc-pane">
    <label for="enc-output">${ja ? "出力" : "Output"}</label>
    <textarea id="enc-output" class="enc-area" spellcheck="false" readonly placeholder="${ja ? "変換結果がここに表示されます" : "The result will appear here"}"></textarea>
  </div>
</div>
<div class="enc-row">
  <button id="enc-encode" class="enc-btn enc-btn-main" type="button">${ja ? "エンコード ↓" : "Encode ↓"}</button>
  <button id="enc-decode" class="enc-btn" type="button">${ja ? "デコード ↑" : "Decode ↑"}</button>
  <button id="enc-swap" class="enc-btn" type="button">${ja ? "入出力を入れ替え" : "Swap input/output"}</button>
  <button id="enc-copy" class="enc-btn" type="button">${ja ? "結果をコピー" : "Copy result"}</button>
  <button id="enc-clear" class="enc-btn" type="button">${ja ? "クリア" : "Clear"}</button>
</div>
<div id="enc-error" class="enc-error"></div>
<div id="enc-status" class="enc-status"></div>
<div class="enc-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>上部のタブで変換方式（Base64 / URLエンコード / HTMLエンティティ）を選び、左側に入力して「エンコード」または「デコード」を押すと、右側に結果が表示されます。「結果をコピー」でクリップボードにコピーできます。</p>
<ul>
<li><b>Base64</b>: 日本語などのマルチバイト文字にも対応しています（UTF-8で変換）。APIのトークンやデータURIの確認に便利です。</li>
<li><b>URLエンコード</b>: 日本語URLやクエリパラメータのパーセントエンコード・デコードができます。</li>
<li><b>HTMLエンティティ</b>: &lt; &gt; &amp; などの特殊文字を実体参照に変換したり、戻したりできます。</li>
<li>変換はすべてブラウザ内で行われ、入力内容がサーバーに送信されることはありません。パスワードやトークンの確認にも安心して使えます。</li>
</ul>` : `
<p>Pick a format with the tabs at the top (Base64, URL encoding, or HTML entities), type into the left box, and press Encode or Decode. The result appears on the right, ready to copy.</p>
<ul>
<li><b>Base64</b>: handles multibyte text such as Japanese correctly via UTF-8. Useful for checking API tokens and data URIs.</li>
<li><b>URL encoding</b>: percent-encode or decode URLs and query parameters.</li>
<li><b>HTML entities</b>: escape special characters like &lt; &gt; &amp; into entity references, or unescape them back.</li>
<li>Everything runs locally in your browser. Nothing you paste is sent to a server, so it is safe for tokens and passwords.</li>
</ul>`}
</div>
<script>
(function(){
var JA = ${ja};
var mode = "base64";
var tabs = document.querySelectorAll(".enc-tab");
var input = document.getElementById("enc-input");
var output = document.getElementById("enc-output");
var errorEl = document.getElementById("enc-error");
var statusEl = document.getElementById("enc-status");

function setMode(m){
  mode = m;
  tabs.forEach(function(t){ t.classList.toggle("enc-active", t.getAttribute("data-mode") === m); });
  hideError();
  statusEl.textContent = "";
}
tabs.forEach(function(t){
  t.addEventListener("click", function(){ setMode(t.getAttribute("data-mode")); });
});
function showError(msg){
  errorEl.textContent = msg;
  errorEl.style.display = "block";
}
function hideError(){
  errorEl.textContent = "";
  errorEl.style.display = "none";
}
function b64encode(text){
  var bytes = new TextEncoder().encode(text);
  var bin = "";
  var chunk = 0x8000;
  for (var i = 0; i < bytes.length; i += chunk){
    bin += String.fromCharCode.apply(null, bytes.subarray(i, i + chunk));
  }
  return btoa(bin);
}
function b64decode(text){
  var clean = text.replace(/\\s+/g, "");
  var bin = atob(clean);
  var bytes = new Uint8Array(bin.length);
  for (var i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
  return new TextDecoder("utf-8", { fatal: true }).decode(bytes);
}
function htmlEncode(text){
  return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;").replace(/'/g, "&#39;");
}
function htmlDecode(text){
  var named = { amp: "&", lt: "<", gt: ">", quot: "\\"", apos: "'", nbsp: "\\u00a0" };
  return text.replace(/&(#x[0-9a-fA-F]+|#[0-9]+|[a-zA-Z][a-zA-Z0-9]*);/g, function(m, body){
    if (body.charAt(0) === "#"){
      var code = (body.charAt(1) === "x" || body.charAt(1) === "X")
        ? parseInt(body.slice(2), 16)
        : parseInt(body.slice(1), 10);
      if (Number.isFinite(code) && code >= 0 && code <= 0x10FFFF){
        return String.fromCodePoint(code);
      }
      return m;
    }
    if (Object.prototype.hasOwnProperty.call(named, body)) return named[body];
    return m;
  });
}
function convert(encode){
  hideError();
  statusEl.textContent = "";
  var text = input.value;
  if (text.length === 0){
    output.value = "";
    return;
  }
  try {
    var result;
    if (mode === "base64") result = encode ? b64encode(text) : b64decode(text);
    else if (mode === "url") result = encode ? encodeURIComponent(text) : decodeURIComponent(text);
    else result = encode ? htmlEncode(text) : htmlDecode(text);
    output.value = result;
    statusEl.textContent = JA
      ? ("変換しました（入力 " + text.length + " 文字 → 出力 " + result.length + " 文字）")
      : ("Converted (" + text.length + " chars in, " + result.length + " chars out)");
  } catch (e) {
    output.value = "";
    showError(JA
      ? "変換できませんでした。入力形式が正しいか確認してください。"
      : "Conversion failed. Please check that the input is in the expected format.");
  }
}
document.getElementById("enc-encode").addEventListener("click", function(){ convert(true); });
document.getElementById("enc-decode").addEventListener("click", function(){ convert(false); });
document.getElementById("enc-swap").addEventListener("click", function(){
  var tmp = input.value;
  input.value = output.value;
  output.value = tmp;
  hideError();
});
document.getElementById("enc-copy").addEventListener("click", function(){
  if (!output.value) return;
  function done(){ statusEl.textContent = JA ? "コピーしました" : "Copied to clipboard"; }
  if (navigator.clipboard && navigator.clipboard.writeText){
    navigator.clipboard.writeText(output.value).then(done, function(){
      output.select();
      document.execCommand("copy");
      done();
    });
  } else {
    output.select();
    document.execCommand("copy");
    done();
  }
});
document.getElementById("enc-clear").addEventListener("click", function(){
  input.value = "";
  output.value = "";
  hideError();
  statusEl.textContent = "";
  input.focus();
});
})();
</script>
</div></section>`;
  }
};
