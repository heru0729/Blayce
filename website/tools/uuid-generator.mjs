export default {
  slug: "uuid-generator",
  section: "tools",
  title: { en: "UUID Generator — BLAYCE Tools", ja: "UUID生成 — BLAYCE ツール集" },
  desc: {
    en: "Generate random version 4 UUIDs in bulk, with an uppercase toggle and one-click copy. Everything runs in your browser.",
    ja: "ランダムなバージョン4 UUIDをまとめて生成。大文字切り替えとワンクリックコピー付き。処理はすべてブラウザ内で完結します。"
  },
  card: {
    en: "Generate v4 UUIDs in bulk and copy them in one click.",
    ja: "v4 UUIDをまとめて生成してワンクリックでコピー。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.uu-wrap{max-width:760px;margin:0 auto}
.uu-back{color:#56e1e9;text-decoration:none;font-size:14px}
.uu-panel{background:rgba(17,22,38,.74);border:1px solid rgba(150,160,181,.25);border-radius:16px;padding:24px 20px;margin:18px 0}
.uu-controls{display:flex;gap:14px;flex-wrap:wrap;align-items:flex-end}
.uu-field{display:flex;flex-direction:column;gap:6px}
.uu-field label{color:#96a0b5;font-size:13px}
.uu-select{min-height:48px;padding:10px 14px;border-radius:10px;border:1px solid rgba(150,160,181,.35);background:#0a0d16;color:#eef2ff;font-size:16px}
.uu-select:focus{outline:2px solid #7c8cff;outline-offset:2px}
.uu-check{display:flex;align-items:center;gap:8px;min-height:48px;color:#dbe2f5;font-size:15px;cursor:pointer}
.uu-check input{width:20px;height:20px;accent-color:#7c8cff}
.uu-btn{min-height:48px;padding:12px 26px;border-radius:10px;border:1px solid rgba(86,225,233,.7);background:rgba(86,225,233,.15);color:#eef2ff;font-size:16px;cursor:pointer}
.uu-btn:hover{background:rgba(86,225,233,.3)}
.uu-btn-sub{border-color:rgba(124,140,255,.6);background:rgba(124,140,255,.15)}
.uu-btn-sub:hover{background:rgba(124,140,255,.3)}
.uu-list{list-style:none;margin:20px 0 0;padding:0}
.uu-list li{display:flex;align-items:center;gap:10px;padding:8px 0;border-bottom:1px solid rgba(150,160,181,.18)}
.uu-list code{flex:1;min-width:0;overflow-x:auto;white-space:nowrap;color:#eef2ff;font-size:15px;font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace}
.uu-copy{min-height:44px;padding:8px 16px;border-radius:8px;border:1px solid rgba(124,140,255,.6);background:rgba(124,140,255,.15);color:#eef2ff;font-size:14px;cursor:pointer;flex:none}
.uu-copy:hover{background:rgba(124,140,255,.3)}
.uu-note{color:#96a0b5;font-size:14px;line-height:1.8}
.uu-how{margin-top:36px;line-height:1.9;color:#dbe2f5}
.uu-how h2{color:#eef2ff}
</style>
<div class="uu-wrap">
<a class="uu-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "UUID生成" : "UUID Generator"}</h1>
<p class="lead">${ja ? "ランダムなバージョン4 UUIDを、必要な個数だけまとめて生成します。" : "Generate as many random version 4 UUIDs as you need, all at once."}</p>
<div class="uu-panel">
<div class="uu-controls">
<div class="uu-field">
<label for="uu-count">${ja ? "個数" : "How many"}</label>
<select class="uu-select" id="uu-count">
<option value="1">1</option><option value="5" selected>5</option><option value="10">10</option><option value="20">20</option><option value="50">50</option><option value="100">100</option>
</select>
</div>
<label class="uu-check"><input type="checkbox" id="uu-upper"> ${ja ? "大文字にする" : "Uppercase"}</label>
<button type="button" class="uu-btn" id="uu-generate">${ja ? "生成する" : "Generate"}</button>
<button type="button" class="uu-btn uu-btn-sub" id="uu-copy-all">${ja ? "すべてコピー" : "Copy all"}</button>
</div>
<ul class="uu-list" id="uu-list"></ul>
</div>
<p class="uu-note">${ja ? "形式は 8-4-4-4-12 桁の16進数（バージョン4・variant 1）です。テストデータやIDの仮置きにどうぞ。" : "Format is 8-4-4-4-12 hexadecimal digits (version 4, variant 1). Handy for test data and placeholder IDs."}</p>
<div class="uu-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>個数を選んで「生成する」を押すと、UUIDが一覧で表示されます。各行の「コピー」で1件ずつ、「すべてコピー」で改行区切りの全件をコピーできます。大文字にしたい場合はチェックを入れてください（表示中のUUIDにもその場で反映されます）。</p>
<ul>
<li>生成にはブラウザの暗号学的乱数（crypto.randomUUID）を使っています。衝突の心配はまずありません。</li>
<li>UUIDはブラウザの中で生成され、サーバーへ送信されることは一切ありません。</li>
</ul>` : `
<p>Pick a count and press Generate to list fresh UUIDs. Copy them one by one with each row's button, or grab them all newline-separated with Copy all. Tick Uppercase to switch letter case, including for UUIDs already on screen.</p>
<ul>
<li>UUIDs are created with your browser's cryptographic randomness (crypto.randomUUID), so collisions are practically impossible.</li>
<li>Generation happens entirely inside your browser; nothing is sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var countSel = document.getElementById("uu-count");
  var upperCheck = document.getElementById("uu-upper");
  var list = document.getElementById("uu-list");
  var current = [];
  function makeUuid() {
    if (window.crypto && crypto.randomUUID) return crypto.randomUUID();
    var bytes = new Uint8Array(16);
    if (window.crypto && crypto.getRandomValues) {
      crypto.getRandomValues(bytes);
    } else {
      for (var i = 0; i < 16; i++) bytes[i] = Math.floor(Math.random() * 256);
    }
    bytes[6] = (bytes[6] & 0x0f) | 0x40;
    bytes[8] = (bytes[8] & 0x3f) | 0x80;
    var hex = "";
    for (var j = 0; j < 16; j++) {
      var h = bytes[j].toString(16);
      hex += h.length === 1 ? "0" + h : h;
    }
    return hex.slice(0, 8) + "-" + hex.slice(8, 12) + "-" + hex.slice(12, 16) + "-" + hex.slice(16, 20) + "-" + hex.slice(20);
  }
  function display(uuid) {
    return upperCheck.checked ? uuid.toUpperCase() : uuid.toLowerCase();
  }
  function copyText(text, btn) {
    function done() {
      var old = btn.textContent;
      btn.textContent = JA ? "コピー済み" : "Copied";
      setTimeout(function () { btn.textContent = old; }, 1500);
    }
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(text).then(done, function () { fallback(); });
    } else {
      fallback();
    }
    function fallback() {
      var ta = document.createElement("textarea");
      ta.value = text;
      ta.style.position = "fixed";
      ta.style.opacity = "0";
      document.body.appendChild(ta);
      ta.select();
      try { document.execCommand("copy"); } catch (e) {}
      document.body.removeChild(ta);
      done();
    }
  }
  function render() {
    list.innerHTML = "";
    current.forEach(function (uuid) {
      var li = document.createElement("li");
      var code = document.createElement("code");
      code.textContent = display(uuid);
      var btn = document.createElement("button");
      btn.type = "button";
      btn.className = "uu-copy";
      btn.textContent = JA ? "コピー" : "Copy";
      btn.addEventListener("click", function () { copyText(display(uuid), btn); });
      li.appendChild(code);
      li.appendChild(btn);
      list.appendChild(li);
    });
  }
  function generate() {
    var n = parseInt(countSel.value, 10);
    current = [];
    for (var i = 0; i < n; i++) current.push(makeUuid());
    render();
  }
  document.getElementById("uu-generate").addEventListener("click", generate);
  document.getElementById("uu-copy-all").addEventListener("click", function () {
    copyText(current.map(display).join("\\n"), this);
  });
  upperCheck.addEventListener("change", render);
  generate();
})();
</script>
</div></section>`;
  }
};
