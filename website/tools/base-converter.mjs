export default {
  slug: "base-converter",
  section: "tools",
  title: { en: "Base Converter (Binary/Hex) — BLAYCE Tools", ja: "進数変換（2進数・16進数） — BLAYCE ツール集" },
  desc: {
    en: "Free base converter for binary, octal, decimal, and hexadecimal, plus any base from 2 to 36. Handles very large integers exactly.",
    ja: "無料の進数変換ツール。2進数・8進数・10進数・16進数と、2〜36進数の任意進数に対応。大きな整数も正確に変換できます。"
  },
  card: {
    en: "Convert between binary, octal, decimal, hex, and any base.",
    ja: "2・8・10・16進数と任意進数を相互変換。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "進数変換" : "Base Converter"}</h1>
<p class="lead">${ja ? "2進数・8進数・10進数・16進数と任意進数を相互変換。大きな整数も正確に扱えます。" : "Convert between binary, octal, decimal, hexadecimal, and any base from 2 to 36 — exact even for huge integers."}</p>
<style>
.bx-grid{display:grid;grid-template-columns:2fr 1fr;gap:16px;margin:24px 0 16px}
@media(max-width:760px){.bx-grid{grid-template-columns:1fr}}
.bx-field label{display:block;margin:0 0 8px;font-size:14px;color:#6b7280}
.bx-input{width:100%;box-sizing:border-box;min-height:44px;padding:10px 12px;font-size:16px;font-family:ui-monospace,Menlo,Consolas,monospace;color:#1f2937;background:#ffffff;border:1px solid #bfdbfe;border-radius:12px}
.bx-select{width:100%;box-sizing:border-box;min-height:44px;padding:10px 12px;font-size:16px;color:#1f2937;background:#ffffff;border:1px solid #bfdbfe;border-radius:12px}
.bx-table{width:100%;border-collapse:collapse;margin-top:8px;font-size:16px}
.bx-table th,.bx-table td{padding:12px;border-bottom:1px solid #e5e7eb;text-align:left;vertical-align:top}
.bx-table th{width:30%;color:#6b7280;font-weight:600;background:#f8fafc}
.bx-val{font-family:ui-monospace,Menlo,Consolas,monospace;color:#1f2937;word-break:break-all}
.bx-copy{margin-left:10px;min-height:36px;padding:4px 14px;font-size:14px;border-radius:999px;border:1px solid #93c5fd;background:#dbeafe;color:#1f2937;cursor:pointer;white-space:nowrap}
.bx-copy:hover{background:#bfdbfe}
.bx-custom{display:flex;gap:10px;align-items:center}
.bx-custom input{width:90px;box-sizing:border-box;min-height:44px;padding:10px;font-size:16px;color:#1f2937;background:#ffffff;border:1px solid #bfdbfe;border-radius:12px}
.bx-error{display:none;margin-top:14px;padding:12px 16px;border-radius:12px;background:rgba(225,29,72,.12);border:1px solid rgba(225,29,72,.5);color:#be123c;font-size:15px}
.bx-status{margin-top:12px;font-size:14px;color:#6b7280;min-height:20px}
.bx-how{margin-top:40px;color:#4b5563;line-height:1.9}
.bx-how h2{color:#1f2937}
</style>
<div class="bx-grid">
  <div class="bx-field">
    <label for="bx-input">${ja ? "変換する数値" : "Number to convert"}</label>
    <input id="bx-input" class="bx-input" type="text" value="255" spellcheck="false" autocomplete="off">
  </div>
  <div class="bx-field">
    <label for="bx-from">${ja ? "入力の進数" : "Input base"}</label>
    <select id="bx-from" class="bx-select">
      <option value="2">${ja ? "2進数" : "Binary (2)"}</option>
      <option value="8">${ja ? "8進数" : "Octal (8)"}</option>
      <option value="10" selected>${ja ? "10進数" : "Decimal (10)"}</option>
      <option value="16">${ja ? "16進数" : "Hexadecimal (16)"}</option>
    </select>
  </div>
</div>
<div id="bx-error" class="bx-error"></div>
<table class="bx-table">
  <tr><th>${ja ? "2進数" : "Binary (2)"}</th><td><span class="bx-val" id="bx-out-2">—</span><button class="bx-copy" type="button" data-copy="bx-out-2">${ja ? "コピー" : "Copy"}</button></td></tr>
  <tr><th>${ja ? "8進数" : "Octal (8)"}</th><td><span class="bx-val" id="bx-out-8">—</span><button class="bx-copy" type="button" data-copy="bx-out-8">${ja ? "コピー" : "Copy"}</button></td></tr>
  <tr><th>${ja ? "10進数" : "Decimal (10)"}</th><td><span class="bx-val" id="bx-out-10">—</span><button class="bx-copy" type="button" data-copy="bx-out-10">${ja ? "コピー" : "Copy"}</button></td></tr>
  <tr><th>${ja ? "16進数" : "Hexadecimal (16)"}</th><td><span class="bx-val" id="bx-out-16">—</span><button class="bx-copy" type="button" data-copy="bx-out-16">${ja ? "コピー" : "Copy"}</button></td></tr>
  <tr>
    <th><span class="bx-custom"><input id="bx-custom-base" type="number" min="2" max="36" value="36" aria-label="${ja ? "任意進数" : "Custom base"}">${ja ? "進数" : "base"}</span></th>
    <td><span class="bx-val" id="bx-out-custom">—</span><button class="bx-copy" type="button" data-copy="bx-out-custom">${ja ? "コピー" : "Copy"}</button></td>
  </tr>
</table>
<div id="bx-status" class="bx-status"></div>
<div class="bx-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>数値と入力の進数を選ぶと、2・8・10・16進数と任意進数（2〜36）の結果が即座に表示されます。各行のコピーボタンで結果をコピーできます。</p>
<ul>
<li>内部ではBigIntで計算するため、64ビットを超える大きな整数も誤差なく変換できます。</li>
<li>負の数にも対応しています。0x・0b・0oの接頭辞やアンダースコア区切りも入力できます。</li>
<li>小数には対応していません（整数のみ）。</li>
</ul>` : `
<p>Enter a number and pick its base; results in binary, octal, decimal, hexadecimal, and a custom base (2-36) update instantly. Each row has a copy button.</p>
<ul>
<li>Calculations use BigInt internally, so integers beyond 64 bits convert exactly.</li>
<li>Negative numbers work, and 0x / 0b / 0o prefixes and underscore separators are accepted.</li>
<li>Integers only; fractions are not supported.</li>
</ul>`}
</div>
<script>
(function(){
var JA = ${ja};
var DIGITS = "0123456789abcdefghijklmnopqrstuvwxyz";
var inputEl = document.getElementById("bx-input");
var fromEl = document.getElementById("bx-from");
var customEl = document.getElementById("bx-custom-base");
var errorEl = document.getElementById("bx-error");
var statusEl = document.getElementById("bx-status");

function parseBase(text, base){
  var s = text.trim().toLowerCase().replace(/_/g, "");
  var negative = false;
  if (s.charAt(0) === "-"){ negative = true; s = s.slice(1); }
  else if (s.charAt(0) === "+"){ s = s.slice(1); }
  if (s.indexOf("0x") === 0 && base === 16) s = s.slice(2);
  else if (s.indexOf("0b") === 0 && base === 2) s = s.slice(2);
  else if (s.indexOf("0o") === 0 && base === 8) s = s.slice(2);
  if (!s) return null;
  var value = 0n;
  var bigBase = BigInt(base);
  for (var i = 0; i < s.length; i++){
    var d = DIGITS.indexOf(s.charAt(i));
    if (d < 0 || d >= base) return null;
    value = value * bigBase + BigInt(d);
  }
  return negative ? -value : value;
}
function formatBase(value, base){
  if (value === 0n) return "0";
  var negative = value < 0n;
  var v = negative ? -value : value;
  var bigBase = BigInt(base);
  var out = "";
  while (v > 0n){
    out = DIGITS.charAt(Number(v % bigBase)) + out;
    v = v / bigBase;
  }
  return (negative ? "-" : "") + out;
}
function group(str, size){
  var sign = "";
  if (str.charAt(0) === "-"){ sign = "-"; str = str.slice(1); }
  var parts = [];
  while (str.length > size){
    parts.unshift(str.slice(-size));
    str = str.slice(0, -size);
  }
  parts.unshift(str);
  return sign + parts.join(" ");
}
function convert(){
  errorEl.style.display = "none";
  statusEl.textContent = "";
  var base = parseInt(fromEl.value, 10);
  var customBase = parseInt(customEl.value, 10);
  var value = parseBase(inputEl.value, base);
  var outs = { "bx-out-2": 2, "bx-out-8": 8, "bx-out-10": 10, "bx-out-16": 16 };
  if (value === null){
    Object.keys(outs).forEach(function(id){ document.getElementById(id).textContent = "—"; });
    document.getElementById("bx-out-custom").textContent = "—";
    if (inputEl.value.trim()){
      errorEl.textContent = JA
        ? base + "進数として読めない文字が含まれています。"
        : "The input contains characters that are not valid in base " + base + ".";
      errorEl.style.display = "block";
    }
    return;
  }
  document.getElementById("bx-out-2").textContent = group(formatBase(value, 2), 4);
  document.getElementById("bx-out-8").textContent = formatBase(value, 8);
  document.getElementById("bx-out-10").textContent = formatBase(value, 10);
  document.getElementById("bx-out-16").textContent = group(formatBase(value, 16).toUpperCase(), 4);
  if (customBase >= 2 && customBase <= 36){
    document.getElementById("bx-out-custom").textContent = formatBase(value, customBase).toUpperCase();
  } else {
    document.getElementById("bx-out-custom").textContent = "—";
    statusEl.textContent = JA ? "任意進数は2〜36で指定してください。" : "Custom base must be between 2 and 36.";
  }
}
[inputEl, fromEl, customEl].forEach(function(el){
  el.addEventListener("input", convert);
  el.addEventListener("change", convert);
});
document.querySelectorAll("[data-copy]").forEach(function(btn){
  btn.addEventListener("click", function(){
    var text = document.getElementById(btn.getAttribute("data-copy")).textContent.replace(/ /g, "");
    if (!text || text === "—") return;
    function done(){ statusEl.textContent = JA ? "コピーしました: " + text : "Copied: " + text; }
    if (navigator.clipboard && navigator.clipboard.writeText){
      navigator.clipboard.writeText(text).then(done, done);
    } else {
      done();
    }
  });
});
convert();
})();
</script>
</div></section>`;
  }
};
