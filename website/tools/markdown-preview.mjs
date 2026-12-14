export default {
  slug: "markdown-preview",
  section: "tools",
  title: { en: "Markdown Preview — BLAYCE Tools", ja: "Markdownプレビュー — BLAYCE ツール集" },
  desc: {
    en: "Free Markdown preview tool. Type Markdown and see the rendered result live, with safe HTML escaping. Copy the generated HTML too.",
    ja: "無料のMarkdownプレビューツール。Markdownを入力するとリアルタイムで表示。生成されたHTMLのコピーにも対応します。"
  },
  card: {
    en: "Preview Markdown live and copy the HTML.",
    ja: "Markdownをリアルタイムプレビュー＆HTMLコピー。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "Markdownプレビュー" : "Markdown Preview"}</h1>
<p class="lead">${ja ? "Markdownを入力すると、その場でプレビュー表示されます。" : "Type Markdown and see the rendered preview update live."}</p>
<style>
.md-panes{display:grid;grid-template-columns:1fr 1fr;gap:20px;margin-top:24px;align-items:start}
@media(max-width:760px){.md-panes{grid-template-columns:1fr}}
.md-pane label{display:block;margin:0 0 8px;font-size:14px;color:#6b7280}
.md-area{width:100%;box-sizing:border-box;min-height:380px;padding:12px;font-size:16px;line-height:1.7;font-family:ui-monospace,Menlo,Consolas,monospace;color:#1f2937;background:#ffffff;border:1px solid #bfdbfe;border-radius:12px;resize:vertical}
.md-preview{min-height:380px;padding:16px 20px;border:1px solid #bfdbfe;border-radius:12px;background:#ffffff;color:#1f2937;line-height:1.8;overflow-wrap:anywhere}
.md-preview h1{font-size:28px;border-bottom:2px solid #e5e7eb;padding-bottom:8px}
.md-preview h2{font-size:23px;border-bottom:1px solid #e5e7eb;padding-bottom:6px}
.md-preview h3{font-size:19px}
.md-preview code{background:#eff6ff;padding:2px 6px;border-radius:6px;font-family:ui-monospace,Menlo,Consolas,monospace;font-size:.92em}
.md-preview pre{background:#0f172a;color:#e2e8f0;padding:14px;border-radius:12px;overflow-x:auto}
.md-preview pre code{background:transparent;padding:0;color:inherit}
.md-preview blockquote{margin:12px 0;padding:4px 16px;border-left:4px solid #93c5fd;color:#4b5563}
.md-preview table{border-collapse:collapse;margin:12px 0}
.md-preview th,.md-preview td{border:1px solid #d1d5db;padding:8px 12px}
.md-preview th{background:#f8fafc}
.md-preview a{color:#2563eb}
.md-preview img{max-width:100%}
.md-row{display:flex;flex-wrap:wrap;gap:10px;margin-top:16px}
.md-btn{min-height:44px;padding:10px 20px;font-size:16px;border-radius:999px;border:1px solid #93c5fd;background:#dbeafe;color:#1f2937;cursor:pointer}
.md-btn:hover{background:#bfdbfe}
.md-status{margin-top:12px;font-size:14px;color:#6b7280;min-height:20px}
.md-how{margin-top:40px;color:#4b5563;line-height:1.9}
.md-how h2{color:#1f2937}
</style>
<div class="md-panes">
  <div class="md-pane">
    <label for="md-input">Markdown</label>
    <textarea id="md-input" class="md-area" spellcheck="false">${ja
      ? "# 見出し\n\nこれは**太字**と*斜体*と`コード`の例です。\n\n- リスト項目1\n- リスト項目2\n\n> 引用文です\n\n[リンク](https://example.com)\n\n| 列1 | 列2 |\n| --- | --- |\n| A | B |"
      : "# Heading\n\nThis is **bold**, *italic*, and `code`.\n\n- List item 1\n- List item 2\n\n> A blockquote\n\n[Link](https://example.com)\n\n| Col 1 | Col 2 |\n| --- | --- |\n| A | B |"}</textarea>
  </div>
  <div class="md-pane">
    <label>${ja ? "プレビュー" : "Preview"}</label>
    <div id="md-preview" class="md-preview"></div>
  </div>
</div>
<div class="md-row">
  <button id="md-copy-html" class="md-btn" type="button">${ja ? "HTMLをコピー" : "Copy HTML"}</button>
  <button id="md-clear" class="md-btn" type="button">${ja ? "クリア" : "Clear"}</button>
</div>
<div id="md-status" class="md-status"></div>
<div class="md-how">
<h2>${ja ? "使い方と対応記法" : "How to use and supported syntax"}</h2>
${ja ? `
<p>左にMarkdownを入力すると右にプレビューが表示されます。「HTMLをコピー」で生成されたHTMLを取得できます。</p>
<ul>
<li>対応: 見出し（#〜######）、太字・斜体・打ち消し、インラインコード、コードブロック、リンク・画像、箇条書き・番号付きリスト、引用、水平線、表。</li>
<li>入力中のHTMLタグはエスケープされるため、スクリプトが実行されることはありません。リンクは http / https / mailto のみ有効です。</li>
<li>変換はブラウザ内で行われ、入力内容が送信されることはありません。</li>
</ul>` : `
<p>Type Markdown on the left and the preview updates on the right. Use "Copy HTML" to grab the generated markup.</p>
<ul>
<li>Supported: headings (# to ######), bold, italic, strikethrough, inline code, code blocks, links and images, bullet and numbered lists, blockquotes, horizontal rules, and tables.</li>
<li>Raw HTML in the input is escaped, so scripts never run. Links are limited to http, https, and mailto.</li>
<li>Conversion happens in your browser; nothing is sent anywhere.</li>
</ul>`}
</div>
<script>
(function(){
var JA = ${ja};
var input = document.getElementById("md-input");
var preview = document.getElementById("md-preview");
var statusEl = document.getElementById("md-status");

function esc(s){
  return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;").replace(/'/g, "&#39;");
}
function safeUrl(url){
  var u = url.trim();
  if (/^(https?:|mailto:)/i.test(u)) return u;
  if (/^[#/]/.test(u)) return u;
  return "#";
}
function inline(text){
  var codes = [];
  var s = esc(text);
  s = s.replace(/\\x60([^\\x60]+)\\x60/g, function(m, code){
    codes.push(code);
    return "\\u0001" + (codes.length - 1) + "\\u0002";
  });
  s = s.replace(/!\\[([^\\]]*)\\]\\(([^)\\s]+)\\)/g, function(m, alt, url){
    return "<img src=\\"" + safeUrl(url) + "\\" alt=\\"" + alt + "\\">";
  });
  s = s.replace(/\\[([^\\]]+)\\]\\(([^)\\s]+)\\)/g, function(m, label, url){
    return "<a href=\\"" + safeUrl(url) + "\\" target=\\"_blank\\" rel=\\"noopener\\">" + label + "</a>";
  });
  s = s.replace(/\\*\\*([^*]+)\\*\\*/g, "<strong>$1</strong>");
  s = s.replace(/__([^_]+)__/g, "<strong>$1</strong>");
  s = s.replace(/\\*([^*]+)\\*/g, "<em>$1</em>");
  s = s.replace(/_([^_]+)_/g, "<em>$1</em>");
  s = s.replace(/~~([^~]+)~~/g, "<del>$1</del>");
  s = s.replace(/\\u0001([0-9]+)\\u0002/g, function(m, i){
    return "<code>" + codes[Number(i)] + "</code>";
  });
  return s;
}
function isTableDivider(line){
  return /^\\s*\\|?[\\s:|-]+\\|?\\s*$/.test(line) && line.indexOf("-") >= 0 && line.indexOf("|") >= 0;
}
function splitRow(line){
  var s = line.trim();
  if (s.charAt(0) === "|") s = s.slice(1);
  if (s.charAt(s.length - 1) === "|") s = s.slice(0, -1);
  return s.split("|").map(function(c){ return c.trim(); });
}
function render(md){
  var lines = md.split("\\n");
  var html = [];
  var i = 0;
  while (i < lines.length){
    var line = lines[i];
    var trimmed = line.trim();
    if (!trimmed){ i++; continue; }
    if (/^\\s*\\x60\\x60\\x60/.test(line)){
      var buf = [];
      i++;
      while (i < lines.length && !/^\\s*\\x60\\x60\\x60/.test(lines[i])){
        buf.push(lines[i]);
        i++;
      }
      i++;
      html.push("<pre><code>" + esc(buf.join("\\n")) + "</code></pre>");
      continue;
    }
    var heading = trimmed.match(/^(#{1,6})\\s+(.*)$/);
    if (heading){
      var level = heading[1].length;
      html.push("<h" + level + ">" + inline(heading[2]) + "</h" + level + ">");
      i++;
      continue;
    }
    if (/^(-{3,}|\\*{3,}|_{3,})$/.test(trimmed)){
      html.push("<hr>");
      i++;
      continue;
    }
    if (trimmed.charAt(0) === ">" ){
      var quote = [];
      while (i < lines.length && lines[i].trim().charAt(0) === ">"){
        quote.push(lines[i].trim().replace(/^>\\s?/, ""));
        i++;
      }
      html.push("<blockquote>" + inline(quote.join(" ")) + "</blockquote>");
      continue;
    }
    if (trimmed.indexOf("|") >= 0 && i + 1 < lines.length && isTableDivider(lines[i + 1])){
      var head = splitRow(trimmed);
      i += 2;
      var rows = [];
      while (i < lines.length && lines[i].trim() && lines[i].indexOf("|") >= 0){
        rows.push(splitRow(lines[i]));
        i++;
      }
      var table = "<table><thead><tr>" + head.map(function(c){ return "<th>" + inline(c) + "</th>"; }).join("") + "</tr></thead><tbody>";
      rows.forEach(function(row){
        table += "<tr>" + row.map(function(c){ return "<td>" + inline(c) + "</td>"; }).join("") + "</tr>";
      });
      table += "</tbody></table>";
      html.push(table);
      continue;
    }
    if (/^[-*+]\\s+/.test(trimmed)){
      var items = [];
      while (i < lines.length && /^[-*+]\\s+/.test(lines[i].trim())){
        items.push(lines[i].trim().replace(/^[-*+]\\s+/, ""));
        i++;
      }
      html.push("<ul>" + items.map(function(item){ return "<li>" + inline(item) + "</li>"; }).join("") + "</ul>");
      continue;
    }
    if (/^[0-9]+[.)]\\s+/.test(trimmed)){
      var oitems = [];
      while (i < lines.length && /^[0-9]+[.)]\\s+/.test(lines[i].trim())){
        oitems.push(lines[i].trim().replace(/^[0-9]+[.)]\\s+/, ""));
        i++;
      }
      html.push("<ol>" + oitems.map(function(item){ return "<li>" + inline(item) + "</li>"; }).join("") + "</ol>");
      continue;
    }
    var para = [trimmed];
    i++;
    while (i < lines.length && lines[i].trim() &&
           !/^(#{1,6}\\s|>|[-*+]\\s|[0-9]+[.)]\\s)/.test(lines[i].trim()) &&
           !/^\\s*\\x60\\x60\\x60/.test(lines[i])){
      para.push(lines[i].trim());
      i++;
    }
    html.push("<p>" + inline(para.join(" ")) + "</p>");
  }
  return html.join("\\n");
}
function update(){
  preview.innerHTML = render(input.value);
  statusEl.textContent = "";
}
input.addEventListener("input", update);
update();
document.getElementById("md-copy-html").addEventListener("click", function(){
  var html = render(input.value);
  function done(){ statusEl.textContent = JA ? "HTMLをコピーしました。" : "HTML copied."; }
  if (navigator.clipboard && navigator.clipboard.writeText){
    navigator.clipboard.writeText(html).then(done, done);
  } else {
    done();
  }
});
document.getElementById("md-clear").addEventListener("click", function(){
  input.value = "";
  update();
  input.focus();
});
})();
</script>
</div></section>`;
  }
};
