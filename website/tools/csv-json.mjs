export default {
  slug: "csv-json",
  section: "tools",
  title: { en: "CSV to JSON Converter — BLAYCE Tools", ja: "CSV⇔JSON変換 — BLAYCE ツール集" },
  desc: {
    en: "Convert CSV to JSON and JSON to CSV right in your browser. Supports header rows, comma/tab/semicolon delimiters and quoted fields.",
    ja: "CSVとJSONをブラウザ上で相互変換します。ヘッダー行、カンマ・タブ・セミコロン区切り、引用符付きフィールドに対応しています。"
  },
  card: {
    en: "Convert between CSV and JSON with headers and quoted fields.",
    ja: "ヘッダー行・引用符付きフィールド対応でCSVとJSONを相互変換します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.cj-wrap{max-width:860px;margin:0 auto}
.cj-back{color:#0284c7;text-decoration:none;font-size:14px}
.cj-panel{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:18px;margin:18px 0}
.cj-panel label{display:block;color:#6b7280;font-size:14px;margin-bottom:8px}
.cj-area{width:100%;box-sizing:border-box;min-height:180px;padding:12px 14px;border-radius:10px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px;line-height:1.6;font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;resize:vertical}
.cj-area:focus{outline:2px solid #2563eb;outline-offset:2px}
.cj-row{display:flex;gap:12px;flex-wrap:wrap;align-items:center;margin:14px 0}
.cj-row label{display:flex;align-items:center;gap:8px;color:#1f2937;font-size:15px;margin:0;min-height:44px}
.cj-row input[type=checkbox]{width:20px;height:20px}
.cj-select{min-height:44px;padding:8px 12px;border-radius:10px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px}
.cj-btn{min-height:44px;padding:10px 20px;border-radius:10px;border:1px solid #2563eb;background:#2563eb;color:#ffffff;font-size:15px;cursor:pointer}
.cj-btn:hover{background:#1d4ed8}
.cj-btn-sub{background:#ffffff;color:#2563eb}
.cj-btn-sub:hover{background:#eff6ff}
.cj-error{display:none;background:#fef2f2;border:1px solid #fecaca;color:#b91c1c;border-radius:10px;padding:12px 14px;font-size:14px;line-height:1.7;margin:14px 0;word-break:break-all}
.cj-note{color:#6b7280;font-size:14px;line-height:1.8}
.cj-how{margin-top:36px;line-height:1.9;color:#374151}
.cj-how h2{color:#1f2937}
</style>
<div class="cj-wrap">
<a class="cj-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "CSV⇔JSON変換" : "CSV to JSON Converter"}</h1>
<p class="lead">${ja ? "CSVとJSONをブラウザ上で相互変換します。ヘッダー行や引用符付きフィールドにも対応しています。" : "Convert between CSV and JSON in your browser, with header rows and quoted fields supported."}</p>
<div class="cj-panel">
<label for="cj-input">${ja ? "入力" : "Input"}</label>
<textarea id="cj-input" class="cj-area" spellcheck="false" placeholder="${ja ? "name,age,city&#10;Alice,30,Tokyo&#10;Bob,25,Osaka" : "name,age,city&#10;Alice,30,Tokyo&#10;Bob,25,Osaka"}"></textarea>
<div class="cj-row">
<label><input type="checkbox" id="cj-header" checked> ${ja ? "1行目をヘッダーにする" : "First row is a header"}</label>
<label>${ja ? "区切り文字" : "Delimiter"}
<select id="cj-delim" class="cj-select">
<option value=",">${ja ? "カンマ (,)" : "Comma (,)"}</option>
<option value="tab">${ja ? "タブ" : "Tab"}</option>
<option value=";">${ja ? "セミコロン (;)" : "Semicolon (;)"}</option>
</select></label>
</div>
<div class="cj-row">
<button type="button" class="cj-btn" id="cj-to-json">${ja ? "CSV → JSON" : "CSV → JSON"}</button>
<button type="button" class="cj-btn" id="cj-to-csv">${ja ? "JSON → CSV" : "JSON → CSV"}</button>
<button type="button" class="cj-btn cj-btn-sub" id="cj-swap">${ja ? "入出力を入れ替え" : "Swap input/output"}</button>
</div>
<div class="cj-error" id="cj-error"></div>
<label for="cj-output">${ja ? "出力" : "Output"}</label>
<textarea id="cj-output" class="cj-area" spellcheck="false" readonly></textarea>
<div class="cj-row">
<button type="button" class="cj-btn cj-btn-sub" id="cj-copy">${ja ? "出力をコピー" : "Copy output"}</button>
<span class="cj-note" id="cj-status"></span>
</div>
</div>
<div class="cj-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>上の欄にCSVまたはJSONを貼り付けて、変換ボタンを押すだけです。「1行目をヘッダーにする」にチェックを入れると、CSVの1行目がJSONのキーになります。チェックを外すと配列の配列として変換します。</p>
<ul>
<li>区切り文字はカンマ・タブ（TSV）・セミコロンから選べます。</li>
<li>引用符で囲まれたフィールド（カンマや改行を含む値、"" による引用符のエスケープ）に対応しています。</li>
<li>JSON→CSVでは、オブジェクトの配列ならキーをヘッダー行として出力します。値に区切り文字や引用符が含まれる場合は自動で引用符で囲みます。</li>
<li>入力したデータはブラウザの中だけで処理され、サーバーへ送信されることは一切ありません。</li>
</ul>` : `
<p>Paste CSV or JSON into the box above and press a convert button. With "First row is a header" checked, the first CSV row becomes the JSON keys; uncheck it to convert to an array of arrays.</p>
<ul>
<li>Delimiters: comma, tab (TSV) or semicolon.</li>
<li>Quoted fields are supported, including values containing delimiters, newlines, and "" escaped quotes.</li>
<li>For JSON → CSV, an array of objects uses its keys as the header row. Values containing the delimiter or quotes are quoted automatically.</li>
<li>Your data is processed only inside your browser and is never sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var input = document.getElementById("cj-input");
  var output = document.getElementById("cj-output");
  var headerBox = document.getElementById("cj-header");
  var delimSel = document.getElementById("cj-delim");
  var errorBox = document.getElementById("cj-error");
  var status = document.getElementById("cj-status");
  function delim() { return delimSel.value === "tab" ? "\\t" : delimSel.value; }
  function showError(msg) {
    errorBox.textContent = msg;
    errorBox.style.display = msg ? "block" : "none";
  }
  function parseCsv(text, d) {
    var rows = [], row = [], field = "", inQuotes = false, i, ch;
    text = text.replace(/\\r\\n/g, "\\n").replace(/\\r/g, "\\n");
    for (i = 0; i < text.length; i++) {
      ch = text[i];
      if (inQuotes) {
        if (ch === '"') {
          if (text[i + 1] === '"') { field += '"'; i++; }
          else { inQuotes = false; }
        } else { field += ch; }
      } else if (ch === '"' && field === "") {
        inQuotes = true;
      } else if (ch === d) {
        row.push(field); field = "";
      } else if (ch === "\\n") {
        row.push(field); field = "";
        rows.push(row); row = [];
      } else { field += ch; }
    }
    if (inQuotes) {
      throw new Error(JA ? "引用符が閉じられていません。" : "Unclosed quoted field.");
    }
    if (field !== "" || row.length) { row.push(field); rows.push(row); }
    return rows.filter(function (r) { return !(r.length === 1 && r[0] === ""); });
  }
  function csvToJson() {
    showError(""); status.textContent = "";
    var text = input.value.trim();
    if (!text) { showError(JA ? "入力が空です。" : "Input is empty."); return; }
    try {
      var rows = parseCsv(text, delim());
      if (!rows.length) { showError(JA ? "データ行がありません。" : "No data rows found."); return; }
      var result;
      if (headerBox.checked) {
        var keys = rows[0];
        result = rows.slice(1).map(function (r, idx) {
          if (r.length !== keys.length) {
            throw new Error((JA ? (idx + 2) + "行目の列数がヘッダーと合いません（" : "Row " + (idx + 2) + " has ") + r.length + (JA ? "列 / ヘッダー" + keys.length + "列）。" : " columns, header has " + keys.length + "."));
          }
          var obj = {};
          keys.forEach(function (k, j) { obj[k] = r[j]; });
          return obj;
        });
      } else {
        result = rows;
      }
      output.value = JSON.stringify(result, null, 2);
      status.textContent = JA ? rows.length + "行を変換しました。" : "Converted " + rows.length + " rows.";
    } catch (e) {
      showError((JA ? "CSVの解析に失敗しました: " : "Could not parse CSV: ") + e.message);
    }
  }
  function escapeField(v, d) {
    var s = v == null ? "" : String(v);
    if (s.indexOf(d) !== -1 || s.indexOf('"') !== -1 || s.indexOf("\\n") !== -1) {
      return '"' + s.replace(/"/g, '""') + '"';
    }
    return s;
  }
  function jsonToCsv() {
    showError(""); status.textContent = "";
    var text = input.value.trim();
    if (!text) { showError(JA ? "入力が空です。" : "Input is empty."); return; }
    var data;
    try { data = JSON.parse(text); }
    catch (e) { showError((JA ? "JSONの解析に失敗しました: " : "Could not parse JSON: ") + e.message); return; }
    if (!Array.isArray(data) || !data.length) {
      showError(JA ? "JSONは配列（オブジェクトの配列、または配列の配列）である必要があります。" : "JSON must be a non-empty array (of objects or of arrays).");
      return;
    }
    var d = delim(), lines = [];
    try {
      if (Array.isArray(data[0])) {
        data.forEach(function (r, idx) {
          if (!Array.isArray(r)) { throw new Error((JA ? (idx + 1) + "番目の要素が配列ではありません。" : "Element " + (idx + 1) + " is not an array.")); }
          lines.push(r.map(function (v) { return escapeField(v, d); }).join(d));
        });
      } else if (data[0] && typeof data[0] === "object") {
        var keys = [];
        data.forEach(function (obj) {
          if (!obj || typeof obj !== "object" || Array.isArray(obj)) {
            throw new Error(JA ? "配列の要素はすべてオブジェクトである必要があります。" : "Every element must be an object.");
          }
          Object.keys(obj).forEach(function (k) { if (keys.indexOf(k) === -1) { keys.push(k); } });
        });
        if (headerBox.checked) {
          lines.push(keys.map(function (k) { return escapeField(k, d); }).join(d));
        }
        data.forEach(function (obj) {
          lines.push(keys.map(function (k) {
            var v = obj[k];
            if (v !== null && typeof v === "object") { v = JSON.stringify(v); }
            return escapeField(v, d);
          }).join(d));
        });
      } else {
        showError(JA ? "JSONはオブジェクトの配列、または配列の配列である必要があります。" : "JSON must be an array of objects or an array of arrays.");
        return;
      }
    } catch (e) { showError(e.message); return; }
    output.value = lines.join("\\n");
    status.textContent = JA ? data.length + "件を変換しました。" : "Converted " + data.length + " items.";
  }
  document.getElementById("cj-to-json").addEventListener("click", csvToJson);
  document.getElementById("cj-to-csv").addEventListener("click", jsonToCsv);
  document.getElementById("cj-swap").addEventListener("click", function () {
    var t = input.value; input.value = output.value; output.value = t;
    showError(""); status.textContent = "";
  });
  document.getElementById("cj-copy").addEventListener("click", function () {
    if (!output.value) { return; }
    function done() { status.textContent = JA ? "コピーしました。" : "Copied."; }
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(output.value).then(done, function () {
        output.select(); document.execCommand("copy"); done();
      });
    } else {
      output.select(); document.execCommand("copy"); done();
    }
  });
})();
</script>
</div></section>`;
  }
};
