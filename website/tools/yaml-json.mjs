export default {
  slug: "yaml-json",
  section: "tools",
  title: { en: "YAML / JSON Converter — BLAYCE Tools", ja: "YAML・JSON変換 — BLAYCE ツール集" },
  desc: {
    en: "Free YAML to JSON and JSON to YAML converter. Supports nested maps, lists, and common scalars, entirely in your browser.",
    ja: "無料のYAML⇔JSON変換ツール。ネストしたマップ・リスト・一般的なスカラーに対応し、ブラウザ内で変換します。"
  },
  card: {
    en: "Convert between YAML and JSON in your browser.",
    ja: "YAMLとJSONを相互変換。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "YAML・JSON変換" : "YAML / JSON Converter"}</h1>
<p class="lead">${ja ? "YAMLとJSONをブラウザ内で相互変換。設定ファイルの確認に便利です。" : "Convert between YAML and JSON in your browser. Handy for checking config files."}</p>
<style>
.yj-panes{display:grid;grid-template-columns:1fr 1fr;gap:20px;margin-top:24px}
@media(max-width:760px){.yj-panes{grid-template-columns:1fr}}
.yj-pane label{display:block;margin:0 0 8px;font-size:14px;color:#6b7280}
.yj-area{width:100%;box-sizing:border-box;min-height:280px;padding:12px;font-size:16px;line-height:1.6;font-family:ui-monospace,Menlo,Consolas,monospace;color:#1f2937;background:#ffffff;border:1px solid #bfdbfe;border-radius:12px;resize:vertical}
.yj-row{display:flex;flex-wrap:wrap;gap:10px;margin-top:16px}
.yj-btn{min-height:44px;padding:10px 20px;font-size:16px;border-radius:999px;border:1px solid #93c5fd;background:#dbeafe;color:#1f2937;cursor:pointer}
.yj-btn:hover{background:#bfdbfe}
.yj-btn-main{background:#2563eb;color:#f3f4f6;font-weight:700;border-color:#2563eb}
.yj-btn-main:hover{background:#2563eb}
.yj-error{display:none;margin-top:14px;padding:12px 16px;border-radius:12px;background:rgba(225,29,72,.12);border:1px solid rgba(225,29,72,.5);color:#be123c;font-size:15px}
.yj-status{margin-top:12px;font-size:14px;color:#6b7280;min-height:20px}
.yj-how{margin-top:40px;color:#4b5563;line-height:1.9}
.yj-how h2{color:#1f2937}
</style>
<div class="yj-panes">
  <div class="yj-pane">
    <label for="yj-yaml">YAML</label>
    <textarea id="yj-yaml" class="yj-area" spellcheck="false">name: nexus
version: 1.0.0
features:
  - gui
  - api
server:
  host: 127.0.0.1
  port: 8080
  debug: false</textarea>
  </div>
  <div class="yj-pane">
    <label for="yj-json">JSON</label>
    <textarea id="yj-json" class="yj-area" spellcheck="false" placeholder="${ja ? "変換結果がここに表示されます" : "The result will appear here"}"></textarea>
  </div>
</div>
<div class="yj-row">
  <button id="yj-to-json" class="yj-btn yj-btn-main" type="button">YAML → JSON</button>
  <button id="yj-to-yaml" class="yj-btn" type="button">JSON → YAML</button>
  <button id="yj-copy-json" class="yj-btn" type="button">${ja ? "JSONをコピー" : "Copy JSON"}</button>
  <button id="yj-copy-yaml" class="yj-btn" type="button">${ja ? "YAMLをコピー" : "Copy YAML"}</button>
</div>
<div id="yj-error" class="yj-error"></div>
<div id="yj-status" class="yj-status"></div>
<div class="yj-how">
<h2>${ja ? "使い方と対応範囲" : "How to use and supported subset"}</h2>
${ja ? `
<p>左にYAMLを書いて「YAML → JSON」、右にJSONを書いて「JSON → YAML」を押すと変換されます。</p>
<ul>
<li>対応: インデントによるネストしたマップ、リスト（<code>- 項目</code>、<code>- key: value</code>形式）、文字列・数値・真偽値・null、引用符付き文字列、インラインの <code>[ ]</code> / <code>{ }</code>、コメント（<code>#</code>）。</li>
<li>非対応: アンカー/エイリアス（<code>&amp;</code> / <code>*</code>）、タグ、複数ドキュメント、ブロック文字列（<code>|</code> / <code>&gt;</code>）。これらを含むYAMLはエラーになるか、文字列として扱われます。</li>
<li>変換はブラウザ内で行われ、入力内容が送信されることはありません。</li>
</ul>` : `
<p>Write YAML on the left and press "YAML → JSON", or write JSON on the right and press "JSON → YAML".</p>
<ul>
<li>Supported: nested maps by indentation, lists (<code>- item</code> and <code>- key: value</code>), strings, numbers, booleans, null, quoted strings, inline <code>[ ]</code> / <code>{ }</code>, and comments (<code>#</code>).</li>
<li>Not supported: anchors/aliases (<code>&amp;</code> / <code>*</code>), tags, multi-document files, and block scalars (<code>|</code> / <code>&gt;</code>). YAML using them will error or be treated as plain strings.</li>
<li>Conversion happens in your browser; nothing is sent anywhere.</li>
</ul>`}
</div>
<script>
(function(){
var JA = ${ja};
var yamlEl = document.getElementById("yj-yaml");
var jsonEl = document.getElementById("yj-json");
var errorEl = document.getElementById("yj-error");
var statusEl = document.getElementById("yj-status");

function stripComment(line){
  var inS = false, inD = false;
  for (var i = 0; i < line.length; i++){
    var ch = line.charAt(i);
    if (ch === "'" && !inD) inS = !inS;
    else if (ch === '"' && !inS) inD = !inD;
    else if (ch === "#" && !inS && !inD && (i === 0 || line.charAt(i - 1) === " ")){
      return line.slice(0, i).replace(/\\s+$/, "");
    }
  }
  return line;
}
function parseScalar(text){
  var s = text.trim();
  if (s === "" || s === "~" || s === "null" || s === "Null" || s === "NULL") return null;
  if (s === "true" || s === "True" || s === "TRUE") return true;
  if (s === "false" || s === "False" || s === "FALSE") return false;
  if (s.length >= 2 && s.charAt(0) === '"' && s.charAt(s.length - 1) === '"'){
    try { return JSON.parse(s); } catch (e) { return s.slice(1, -1); }
  }
  if (s.length >= 2 && s.charAt(0) === "'" && s.charAt(s.length - 1) === "'"){
    return s.slice(1, -1).replace(/''/g, "'");
  }
  if (s.charAt(0) === "[" && s.charAt(s.length - 1) === "]"){
    var inner = s.slice(1, -1).trim();
    if (!inner) return [];
    return splitTop(inner).map(parseScalar);
  }
  if (s.charAt(0) === "{" && s.charAt(s.length - 1) === "}"){
    var body = s.slice(1, -1).trim();
    var obj = {};
    if (!body) return obj;
    splitTop(body).forEach(function(pair){
      var idx = pair.indexOf(":");
      if (idx < 0) throw new Error("bad inline map: " + pair);
      obj[parseKey(pair.slice(0, idx))] = parseScalar(pair.slice(idx + 1));
    });
    return obj;
  }
  if (/^-?(0|[1-9][0-9]*)$/.test(s)) return parseInt(s, 10);
  if (/^-?(0|[1-9][0-9]*)(\\.[0-9]+)?([eE][-+]?[0-9]+)?$/.test(s) && /[.eE]/.test(s)) return parseFloat(s);
  return s;
}
function splitTop(text){
  var parts = [];
  var depth = 0, inS = false, inD = false, start = 0;
  for (var i = 0; i < text.length; i++){
    var ch = text.charAt(i);
    if (ch === "'" && !inD) inS = !inS;
    else if (ch === '"' && !inS) inD = !inD;
    else if (!inS && !inD){
      if (ch === "[" || ch === "{") depth++;
      else if (ch === "]" || ch === "}") depth--;
      else if (ch === "," && depth === 0){
        parts.push(text.slice(start, i).trim());
        start = i + 1;
      }
    }
  }
  parts.push(text.slice(start).trim());
  return parts;
}
function parseKey(text){
  var s = text.trim();
  if (s.length >= 2 && ((s.charAt(0) === '"' && s.charAt(s.length - 1) === '"') ||
      (s.charAt(0) === "'" && s.charAt(s.length - 1) === "'"))){
    return String(parseScalar(s));
  }
  return s;
}
function findColon(text){
  var inS = false, inD = false, depth = 0;
  for (var i = 0; i < text.length; i++){
    var ch = text.charAt(i);
    if (ch === "'" && !inD) inS = !inS;
    else if (ch === '"' && !inS) inD = !inD;
    else if (!inS && !inD){
      if (ch === "[" || ch === "{") depth++;
      else if (ch === "]" || ch === "}") depth--;
      else if (ch === ":" && depth === 0 && (i === text.length - 1 || text.charAt(i + 1) === " ")){
        return i;
      }
    }
  }
  return -1;
}
function parseYaml(text){
  var rawLines = text.split("\\n");
  var lines = [];
  rawLines.forEach(function(raw, idx){
    var noComment = stripComment(raw.replace(/\\t/g, "  "));
    if (!noComment.trim()) return;
    if (noComment.trim() === "---" || noComment.trim() === "...") return;
    var indent = noComment.length - noComment.replace(/^ +/, "").length;
    lines.push({ indent: indent, text: noComment.trim(), line: idx + 1 });
  });
  if (!lines.length) return null;
  var pos = 0;
  function parseBlock(indent){
    if (pos >= lines.length) return null;
    if (lines[pos].text.indexOf("- ") === 0 || lines[pos].text === "-"){
      var arr = [];
      while (pos < lines.length && lines[pos].indent === indent &&
             (lines[pos].text.indexOf("- ") === 0 || lines[pos].text === "-")){
        var rest = lines[pos].text === "-" ? "" : lines[pos].text.slice(2);
        var itemIndent = indent + 2;
        if (!rest){
          pos++;
          arr.push(pos < lines.length && lines[pos].indent > indent ? parseBlock(lines[pos].indent) : null);
        } else if (findColon(rest) >= 0 && rest.charAt(0) !== "[" && rest.charAt(0) !== "{"){
          lines[pos] = { indent: itemIndent, text: rest, line: lines[pos].line };
          arr.push(parseBlock(itemIndent));
        } else {
          arr.push(parseScalar(rest));
          pos++;
        }
      }
      return arr;
    }
    if (findColon(lines[pos].text) >= 0){
      var obj = {};
      while (pos < lines.length && lines[pos].indent === indent && findColon(lines[pos].text) >= 0){
        var colon = findColon(lines[pos].text);
        var key = parseKey(lines[pos].text.slice(0, colon));
        var restVal = lines[pos].text.slice(colon + 1).trim();
        pos++;
        if (restVal){
          obj[key] = parseScalar(restVal);
        } else if (pos < lines.length && lines[pos].indent > indent){
          obj[key] = parseBlock(lines[pos].indent);
        } else if (pos < lines.length && lines[pos].indent === indent &&
                   (lines[pos].text.indexOf("- ") === 0 || lines[pos].text === "-")){
          obj[key] = parseBlock(indent);
        } else {
          obj[key] = null;
        }
      }
      return obj;
    }
    var scalar = parseScalar(lines[pos].text);
    pos++;
    return scalar;
  }
  var result = parseBlock(lines[0].indent);
  if (pos < lines.length){
    throw new Error((JA ? "行 " : "Line ") + lines[pos].line + ": " + lines[pos].text);
  }
  return result;
}
function needsQuote(s){
  if (s === "") return true;
  if (/^\\s|\\s$/.test(s)) return true;
  if (/[:#\\[\\]{},&*!|>'"%@\x60]/.test(s)) return true;
  if (/^-/.test(s)) return true;
  if (/^(true|false|null|~)$/i.test(s)) return true;
  if (/^-?[0-9]/.test(s) && String(parseScalar(s)) === s) return true;
  return false;
}
function scalarToYaml(value){
  if (value === null || value === void 0) return "null";
  if (typeof value === "boolean" || typeof value === "number") return String(value);
  var s = String(value);
  return needsQuote(s) ? JSON.stringify(s) : s;
}
function toYaml(value, indent){
  var pad = "";
  for (var i = 0; i < indent; i++) pad += " ";
  if (Array.isArray(value)){
    if (!value.length) return pad + "[]";
    return value.map(function(item){
      if (item !== null && typeof item === "object"){
        var nested = toYaml(item, indent + 2);
        return pad + "- " + nested.slice(indent + 2);
      }
      return pad + "- " + scalarToYaml(item);
    }).join("\\n");
  }
  if (value !== null && typeof value === "object"){
    var keys = Object.keys(value);
    if (!keys.length) return pad + "{}";
    return keys.map(function(key){
      var v = value[key];
      var k = needsQuote(key) ? JSON.stringify(key) : key;
      if (v !== null && typeof v === "object"){
        if (Array.isArray(v) && v.length === 0) return pad + k + ": []";
        if (!Array.isArray(v) && Object.keys(v).length === 0) return pad + k + ": {}";
        return pad + k + ":\\n" + toYaml(v, indent + 2);
      }
      return pad + k + ": " + scalarToYaml(v);
    }).join("\\n");
  }
  return pad + scalarToYaml(value);
}
function showError(msg){
  errorEl.textContent = msg;
  errorEl.style.display = "block";
}
document.getElementById("yj-to-json").addEventListener("click", function(){
  errorEl.style.display = "none";
  try {
    var data = parseYaml(yamlEl.value);
    jsonEl.value = JSON.stringify(data, null, 2);
    statusEl.textContent = JA ? "JSONに変換しました。" : "Converted to JSON.";
  } catch (e) {
    showError((JA ? "YAMLを解析できませんでした: " : "Could not parse YAML: ") + e.message);
  }
});
document.getElementById("yj-to-yaml").addEventListener("click", function(){
  errorEl.style.display = "none";
  try {
    var data = JSON.parse(jsonEl.value);
    yamlEl.value = toYaml(data, 0) + "\\n";
    statusEl.textContent = JA ? "YAMLに変換しました。" : "Converted to YAML.";
  } catch (e) {
    showError((JA ? "JSONを解析できませんでした: " : "Could not parse JSON: ") + e.message);
  }
});
function copyText(el){
  if (!el.value) return;
  function done(){ statusEl.textContent = JA ? "コピーしました。" : "Copied."; }
  if (navigator.clipboard && navigator.clipboard.writeText){
    navigator.clipboard.writeText(el.value).then(done, function(){ el.select(); document.execCommand("copy"); done(); });
  } else {
    el.select();
    document.execCommand("copy");
    done();
  }
}
document.getElementById("yj-copy-json").addEventListener("click", function(){ copyText(jsonEl); });
document.getElementById("yj-copy-yaml").addEventListener("click", function(){ copyText(yamlEl); });
})();
</script>
</div></section>`;
  }
};
