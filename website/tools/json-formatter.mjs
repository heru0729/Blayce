export default {
  slug: "json-formatter",
  section: "tools",
  title: { en: "JSON Formatter — BLAYCE Tools", ja: "JSON整形 — BLAYCE ツール集" },
  desc: {
    en: "Format, minify and validate JSON in your browser, with 2/4-space indent options and key sorting. Your data never leaves your device.",
    ja: "JSONの整形・圧縮・検証をブラウザで行えます。インデント2/4切替とキーソート付き。データが外部に送信されることはありません。"
  },
  card: {
    en: "Format, minify and validate JSON in your browser.",
    ja: "JSONの整形・圧縮・検証をブラウザで行えます。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.jf-wrap{max-width:900px;margin:0 auto}
.jf-back{color:#56e1e9;text-decoration:none;font-size:14px}
.jf-label{display:block;color:#96a0b5;font-size:13px;margin:18px 0 6px}
.jf-input,.jf-output{width:100%;box-sizing:border-box;min-height:200px;padding:14px;border-radius:12px;border:1px solid rgba(150,160,181,.35);background:#0a0d16;color:#eef2ff;font-size:16px;line-height:1.6;font-family:ui-monospace,Menlo,Consolas,monospace;resize:vertical}
.jf-input:focus,.jf-output:focus{outline:2px solid #7c8cff;outline-offset:2px}
.jf-output{background:rgba(17,22,38,.74)}
.jf-controls{display:flex;align-items:center;gap:10px;flex-wrap:wrap;margin:16px 0}
.jf-btn{min-height:44px;padding:10px 22px;border-radius:10px;border:1px solid rgba(124,140,255,.6);background:rgba(124,140,255,.15);color:#eef2ff;font-size:15px;cursor:pointer}
.jf-btn:hover{background:rgba(124,140,255,.3)}
.jf-btn-main{background:#7c8cff;color:#06070c;font-weight:700;border-color:#7c8cff}
.jf-btn-main:hover{background:#93a2ff}
.jf-select{min-height:44px;padding:8px 12px;border-radius:10px;border:1px solid rgba(150,160,181,.35);background:#0a0d16;color:#eef2ff;font-size:16px}
.jf-check{display:flex;align-items:center;gap:8px;min-height:44px;color:#dbe2f5;font-size:15px;cursor:pointer}
.jf-check input{width:20px;height:20px;accent-color:#7c8cff}
.jf-status{font-size:15px;min-height:1.5em;margin:10px 0}
.jf-ok{color:#34d399}
.jf-err{color:#fb7185;word-break:break-word}
.jf-how{margin-top:36px;line-height:1.9;color:#dbe2f5}
.jf-how h2{color:#eef2ff}
</style>
<div class="jf-wrap">
<a class="jf-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "JSON整形" : "JSON Formatter"}</h1>
<p class="lead">${ja ? "JSONを貼り付けて、整形・圧縮・検証ができます。" : "Paste JSON to format, minify and validate it."}</p>
<label class="jf-label" for="jf-input">${ja ? "入力" : "Input"}</label>
<textarea id="jf-input" class="jf-input" spellcheck="false" placeholder='{"name":"Blayce","tools":[1,2,3]}'></textarea>
<div class="jf-controls">
<button type="button" class="jf-btn jf-btn-main" id="jf-format">${ja ? "整形する" : "Format"}</button>
<button type="button" class="jf-btn" id="jf-minify">${ja ? "圧縮する" : "Minify"}</button>
<button type="button" class="jf-btn" id="jf-validate">${ja ? "検証する" : "Validate"}</button>
<label class="jf-check" for="jf-indent">${ja ? "インデント" : "Indent"}
<select class="jf-select" id="jf-indent">
<option value="2" selected>2</option>
<option value="4">4</option>
</select></label>
<label class="jf-check"><input type="checkbox" id="jf-sort">${ja ? "キーをソート" : "Sort keys"}</label>
</div>
<p class="jf-status" id="jf-status" aria-live="polite"></p>
<label class="jf-label" for="jf-output">${ja ? "結果" : "Result"}</label>
<textarea id="jf-output" class="jf-output" spellcheck="false" readonly></textarea>
<div class="jf-controls">
<button type="button" class="jf-btn" id="jf-copy">${ja ? "結果をコピー" : "Copy result"}</button>
<button type="button" class="jf-btn" id="jf-clear">${ja ? "クリア" : "Clear"}</button>
</div>
<div class="jf-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>入力欄にJSONを貼り付けて「整形する」を押すと、インデント付きで読みやすく表示されます。「圧縮する」は空白や改行を取り除いて1行にし、「検証する」は文法が正しいかどうかだけをチェックします。エラーがある場合は、ブラウザが検出したエラーメッセージを表示します。</p>
<ul>
<li>インデントは2スペースと4スペースから選べます。「キーをソート」を有効にすると、オブジェクトのキーがアルファベット順に並び替わります（差分確認に便利です）。</li>
<li>整形・圧縮の結果は「結果をコピー」でクリップボードへコピーできます。</li>
<li>入力したJSONはブラウザの中だけで処理され、サーバーへ送信されることは一切ありません。APIキーなどを含むJSONでも安心して貼り付けられます。</li>
</ul>` : `
<p>Paste JSON into the input box and press Format to pretty-print it with indentation. Minify strips whitespace down to a single line, and Validate only checks whether the syntax is correct. If something is wrong, the error message detected by your browser is shown.</p>
<ul>
<li>Choose 2-space or 4-space indentation. With Sort keys enabled, object keys are reordered alphabetically, which is handy for diffing.</li>
<li>Copy the formatted or minified result to your clipboard with the Copy result button.</li>
<li>Your JSON is processed only inside your browser and is never sent to any server, so it is safe to paste data that contains API keys.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var input = document.getElementById("jf-input");
  var output = document.getElementById("jf-output");
  var status = document.getElementById("jf-status");
  var indentSel = document.getElementById("jf-indent");
  var sortCheck = document.getElementById("jf-sort");

  function setStatus(ok, msg) {
    status.textContent = msg;
    status.className = "jf-status " + (ok ? "jf-ok" : "jf-err");
  }
  function sortDeep(value) {
    if (Array.isArray(value)) return value.map(sortDeep);
    if (value !== null && typeof value === "object") {
      var out = {};
      Object.keys(value).sort().forEach(function (k) { out[k] = sortDeep(value[k]); });
      return out;
    }
    return value;
  }
  function parse() {
    var text = input.value.trim();
    if (text === "") {
      setStatus(false, JA ? "JSONを入力してください。" : "Please enter some JSON first.");
      return { ok: false, value: null };
    }
    try {
      var value = JSON.parse(text);
      if (sortCheck.checked) value = sortDeep(value);
      return { ok: true, value: value };
    } catch (e) {
      setStatus(false, (JA ? "JSONエラー: " : "JSON error: ") + e.message);
      return { ok: false, value: null };
    }
  }
  function describe(value) {
    if (Array.isArray(value)) return JA ? "配列（" + value.length + "要素）" : "array (" + value.length + " items)";
    if (value !== null && typeof value === "object") {
      var n = Object.keys(value).length;
      return JA ? "オブジェクト（キー" + n + "個）" : "object (" + n + " keys)";
    }
    return typeof value;
  }

  document.getElementById("jf-format").addEventListener("click", function () {
    var r = parse();
    if (!r.ok) return;
    var indent = parseInt(indentSel.value, 10);
    if (!Number.isFinite(indent)) indent = 2;
    output.value = JSON.stringify(r.value, null, indent);
    setStatus(true, (JA ? "整形しました。有効なJSONです（" : "Formatted. Valid JSON (") + describe(r.value) + (JA ? "）。" : ")."));
  });
  document.getElementById("jf-minify").addEventListener("click", function () {
    var r = parse();
    if (!r.ok) return;
    var before = input.value.length;
    output.value = JSON.stringify(r.value);
    var after = output.value.length;
    setStatus(true, JA
      ? "圧縮しました（" + before + "文字 → " + after + "文字）。"
      : "Minified (" + before + " chars → " + after + " chars).");
  });
  document.getElementById("jf-validate").addEventListener("click", function () {
    var r = parse();
    if (!r.ok) return;
    setStatus(true, (JA ? "有効なJSONです（" : "Valid JSON (") + describe(r.value) + (JA ? "）。" : ")."));
  });
  document.getElementById("jf-copy").addEventListener("click", function () {
    if (!output.value) return;
    var btn = this;
    function done() {
      var old = btn.textContent;
      btn.textContent = JA ? "コピーしました" : "Copied";
      setTimeout(function () { btn.textContent = old; }, 1500);
    }
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(output.value).then(done, function () {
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
  document.getElementById("jf-clear").addEventListener("click", function () {
    input.value = "";
    output.value = "";
    setStatus(true, "");
    input.focus();
  });
})();
</script>
</div></section>`;
  }
};
