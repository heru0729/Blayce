export default {
  slug: "regex-tester",
  section: "tools",
  title: { en: "Regex Tester — BLAYCE Tools", ja: "正規表現テスター — BLAYCE ツール集" },
  desc: {
    en: "Test regular expressions in your browser with live highlighting, match count and capture groups. Supports g/i/m/s flags. Nothing is sent to a server.",
    ja: "正規表現をブラウザ上でテストできます。マッチ箇所のハイライト、件数、キャプチャグループを表示し、g/i/m/sフラグに対応。サーバーへの送信はありません。"
  },
  card: {
    en: "Test regex patterns with live match highlighting and capture groups.",
    ja: "正規表現のマッチをハイライト表示し、グループも確認できます。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.rx-wrap{max-width:860px;margin:0 auto}
.rx-back{color:#56e1e9;text-decoration:none;font-size:14px}
.rx-label{display:block;color:#96a0b5;font-size:13px;margin:16px 0 6px}
.rx-input{width:100%;box-sizing:border-box;padding:12px 14px;border-radius:12px;border:1px solid rgba(150,160,181,.35);background:#0a0d16;color:#eef2ff;font-size:16px;font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace}
.rx-input:focus{outline:2px solid #7c8cff;outline-offset:2px}
.rx-text{min-height:140px;line-height:1.7;resize:vertical}
.rx-flags{display:flex;gap:16px;flex-wrap:wrap;margin:12px 0 4px}
.rx-flags label{display:flex;align-items:center;gap:6px;color:#dbe2f5;font-size:15px;min-height:44px;cursor:pointer}
.rx-flags input{width:20px;height:20px;accent-color:#7c8cff}
.rx-error{display:none;margin:14px 0;padding:12px 14px;border-radius:12px;border:1px solid rgba(255,110,110,.55);background:rgba(255,110,110,.12);color:#ffb4b4;font-size:14px;line-height:1.6;word-break:break-all}
.rx-result{background:rgba(17,22,38,.74);border:1px solid rgba(150,160,181,.25);border-radius:12px;padding:16px;margin:16px 0;white-space:pre-wrap;word-break:break-all;line-height:1.8;color:#eef2ff;font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;font-size:15px;min-height:60px}
.rx-result mark{background:rgba(86,225,233,.35);color:#eef2ff;border-radius:3px;padding:0 1px}
.rx-count{color:#56e1e9;font-size:16px;margin:16px 0 0}
.rx-groups{background:rgba(17,22,38,.74);border:1px solid rgba(150,160,181,.25);border-radius:12px;padding:16px;margin:12px 0;color:#dbe2f5;line-height:1.9;font-size:14px;word-break:break-all}
.rx-groups code{color:#56e1e9;font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace}
.rx-note{color:#96a0b5;font-size:14px;line-height:1.8}
.rx-how{margin-top:36px;line-height:1.9;color:#dbe2f5}
.rx-how h2{color:#eef2ff}
</style>
<div class="rx-wrap">
<a class="rx-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "正規表現テスター" : "Regex Tester"}</h1>
<p class="lead">${ja ? "パターンとテスト文字列を入れると、マッチ箇所をその場でハイライトします。" : "Enter a pattern and a test string to see matches highlighted as you type."}</p>
<label class="rx-label" for="rx-pattern">${ja ? "正規表現パターン" : "Pattern"}</label>
<input id="rx-pattern" class="rx-input" type="text" placeholder="${ja ? "例: (\\d{4})-(\\d{2})-(\\d{2})" : "e.g. (\\d{4})-(\\d{2})-(\\d{2})"}" autocomplete="off" autocapitalize="off" spellcheck="false">
<div class="rx-flags">
<label><input type="checkbox" id="rx-flag-g" checked> g (${ja ? "全体" : "global"})</label>
<label><input type="checkbox" id="rx-flag-i"> i (${ja ? "大小文字を区別しない" : "ignore case"})</label>
<label><input type="checkbox" id="rx-flag-m"> m (${ja ? "複数行" : "multiline"})</label>
<label><input type="checkbox" id="rx-flag-s"> s (${ja ? ". が改行にも一致" : "dot matches newline"})</label>
</div>
<label class="rx-label" for="rx-text">${ja ? "テスト文字列" : "Test string"}</label>
<textarea id="rx-text" class="rx-input rx-text" placeholder="${ja ? "ここにテストしたい文字列を入力…" : "Type the text to test against…"}"></textarea>
<div class="rx-error" id="rx-error"></div>
<p class="rx-count" id="rx-count"></p>
<div class="rx-result" id="rx-result"></div>
<div class="rx-groups" id="rx-groups" style="display:none"></div>
<p class="rx-note">${ja ? "処理はすべてブラウザ内で完結し、入力内容がサーバーへ送信されることはありません。" : "Everything runs inside your browser; your input is never sent to a server."}</p>
<div class="rx-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>正規表現パターンとテスト文字列を入力すると、マッチした部分がハイライト表示され、件数とキャプチャグループ（丸括弧で囲んだ部分）の一覧が表示されます。パターンが不正な場合はエラーメッセージが出ます。</p>
<ul>
<li>g: 文字列全体からすべてのマッチを探します。オフにすると最初の1件だけ表示します。</li>
<li>i: 大文字・小文字を区別しません。m: ^ と $ が各行の先頭・末尾にも一致します。s: . が改行文字にも一致します。</li>
<li>JavaScriptの正規表現エンジンで評価しているので、Web開発での確認にそのまま使えます。</li>
</ul>` : `
<p>Type a regular expression pattern and a test string. Matching parts are highlighted, along with the match count and a list of capture groups (the parts in parentheses). Invalid patterns show an error message instead.</p>
<ul>
<li>g: find all matches in the whole string. Turn it off to see only the first match.</li>
<li>i: ignore letter case. m: ^ and $ also match at line starts and ends. s: . also matches newline characters.</li>
<li>Patterns are evaluated with JavaScript's regex engine, so results match what you get in web development.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var patternEl = document.getElementById("rx-pattern");
  var textEl = document.getElementById("rx-text");
  var errorEl = document.getElementById("rx-error");
  var countEl = document.getElementById("rx-count");
  var resultEl = document.getElementById("rx-result");
  var groupsEl = document.getElementById("rx-groups");
  var flagIds = ["g", "i", "m", "s"];
  function esc(s) {
    return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");
  }
  function update() {
    var pattern = patternEl.value;
    var text = textEl.value;
    var flags = "";
    flagIds.forEach(function (f) {
      if (document.getElementById("rx-flag-" + f).checked) flags += f;
    });
    errorEl.style.display = "none";
    groupsEl.style.display = "none";
    groupsEl.innerHTML = "";
    if (pattern === "") {
      countEl.textContent = "";
      resultEl.innerHTML = esc(text);
      return;
    }
    var re;
    try {
      re = new RegExp(pattern, flags);
    } catch (e) {
      errorEl.textContent = (JA ? "正規表現のエラー: " : "Regex error: ") + e.message;
      errorEl.style.display = "block";
      countEl.textContent = "";
      resultEl.innerHTML = esc(text);
      return;
    }
    var matches = [];
    var m;
    var guard = 0;
    while ((m = re.exec(text)) !== null) {
      matches.push(m);
      guard++;
      if (guard > 10000) break;
      if (flags.indexOf("g") === -1) break;
      if (m[0] === "") {
        re.lastIndex++;
        if (re.lastIndex > text.length) break;
      }
    }
    countEl.textContent = JA
      ? "マッチ: " + matches.length + " 件"
      : "Matches: " + matches.length;
    var html = "";
    var pos = 0;
    matches.forEach(function (mm) {
      if (mm.index < pos) return;
      html += esc(text.slice(pos, mm.index));
      html += "<mark>" + esc(mm[0]) + "</mark>";
      pos = mm.index + mm[0].length;
    });
    html += esc(text.slice(pos));
    resultEl.innerHTML = html;
    var hasGroups = matches.some(function (mm) { return mm.length > 1; });
    if (hasGroups && matches.length > 0) {
      var gHtml = "<b>" + (JA ? "キャプチャグループ" : "Capture groups") + "</b><br>";
      matches.forEach(function (mm, i) {
        gHtml += "#" + (i + 1) + " <code>" + esc(mm[0]) + "</code>";
        for (var k = 1; k < mm.length; k++) {
          var v = mm[k];
          gHtml += " &nbsp;$" + k + " = <code>" + (v === void 0 ? (JA ? "（なし）" : "(none)") : esc(v)) + "</code>";
        }
        gHtml += "<br>";
      });
      groupsEl.innerHTML = gHtml;
      groupsEl.style.display = "block";
    }
  }
  patternEl.addEventListener("input", update);
  textEl.addEventListener("input", update);
  flagIds.forEach(function (f) {
    document.getElementById("rx-flag-" + f).addEventListener("change", update);
  });
  update();
})();
</script>
</div></section>`;
  }
};
