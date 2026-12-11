export default {
  slug: "color-converter",
  section: "tools",
  title: { en: "Color Converter — BLAYCE Tools", ja: "カラー変換 — BLAYCE ツール集" },
  desc: {
    en: "Convert colors between HEX, RGB, HSL and HSV instantly in your browser. Pick a color, copy any format with one tap.",
    ja: "HEX / RGB / HSL / HSV をブラウザ上で相互変換できるカラー変換ツール。カラーピッカーとパレット付き、各形式をワンタップでコピーできます。"
  },
  card: {
    en: "Convert HEX, RGB, HSL and HSV with a picker and palette.",
    ja: "HEX・RGB・HSL・HSVをピッカーとパレットで相互変換。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
  <p><a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a></p>
  <h1>${ja ? "カラー変換" : "Color Converter"}</h1>
  <p class="lead">${ja ? "HEX・RGB・HSL・HSV をその場で相互変換。色を選んで、好きな形式をコピーするだけ。" : "Convert between HEX, RGB, HSL and HSV on the spot. Pick a color and copy the format you need."}</p>

  <style>
    .col-wrap{display:grid;gap:16px;max-width:720px}
    .col-preview{border-radius:14px;min-height:130px;display:flex;align-items:center;justify-content:center;font-size:26px;font-weight:700;letter-spacing:.04em;border:1px solid rgba(255,255,255,.14);transition:background .15s,color .15s}
    .col-controls{display:flex;gap:12px;flex-wrap:wrap;align-items:stretch}
    .col-picker{width:72px;min-height:52px;padding:4px;background:#0a0d16;border:1px solid rgba(255,255,255,.18);border-radius:10px;cursor:pointer}
    .col-hex{flex:1;min-width:160px;min-height:52px;font-size:18px;padding:10px 14px;background:#0a0d16;color:#eef2ff;border:1px solid rgba(255,255,255,.18);border-radius:10px;box-sizing:border-box}
    .col-row{display:flex;gap:10px;align-items:center;background:rgba(17,22,38,.74);border:1px solid rgba(255,255,255,.1);border-radius:12px;padding:10px 12px}
    .col-label{width:52px;flex:none;font-weight:700;color:#56e1e9}
    .col-value{flex:1;font-family:ui-monospace,Menlo,Consolas,monospace;font-size:16px;word-break:break-all}
    .col-copy{min-height:44px;padding:8px 16px;border-radius:10px;border:1px solid rgba(124,140,255,.55);background:rgba(124,140,255,.14);color:#eef2ff;font-size:15px;cursor:pointer;flex:none}
    .col-copy:active{background:rgba(124,140,255,.32)}
    .col-palette{display:grid;grid-template-columns:repeat(auto-fill,minmax(44px,1fr));gap:8px}
    .col-swatch{min-height:44px;border-radius:10px;border:1px solid rgba(255,255,255,.16);cursor:pointer;padding:0}
    .col-note{color:#96a0b5;font-size:14px;margin:0}
  </style>

  <div class="col-wrap">
    <div class="col-preview" id="col-preview">#7C8CFF</div>
    <div class="col-controls">
      <input type="color" class="col-picker" id="col-picker" value="#7c8cff" aria-label="${ja ? "カラーピッカー" : "Color picker"}">
      <input type="text" class="col-hex" id="col-hex" value="#7C8CFF" spellcheck="false" autocomplete="off" aria-label="HEX" placeholder="#RRGGBB">
    </div>
    <div class="col-row"><span class="col-label">HEX</span><span class="col-value" id="col-v-hex"></span><button type="button" class="col-copy" data-copy="col-v-hex">${ja ? "コピー" : "Copy"}</button></div>
    <div class="col-row"><span class="col-label">RGB</span><span class="col-value" id="col-v-rgb"></span><button type="button" class="col-copy" data-copy="col-v-rgb">${ja ? "コピー" : "Copy"}</button></div>
    <div class="col-row"><span class="col-label">HSL</span><span class="col-value" id="col-v-hsl"></span><button type="button" class="col-copy" data-copy="col-v-hsl">${ja ? "コピー" : "Copy"}</button></div>
    <div class="col-row"><span class="col-label">HSV</span><span class="col-value" id="col-v-hsv"></span><button type="button" class="col-copy" data-copy="col-v-hsv">${ja ? "コピー" : "Copy"}</button></div>
    <p class="col-note">${ja ? "よく使う色" : "Common colors"}</p>
    <div class="col-palette" id="col-palette"></div>
  </div>

  <h2>${ja ? "使い方" : "How to use"}</h2>
  ${ja
    ? `<p>カラーピッカーで色を選ぶか、HEXコード（例: #7C8CFF、#F80 のような短縮形も可）を入力すると、HEX・RGB・HSL・HSV の4形式が即座に表示されます。各行の「コピー」ボタンでその形式の文字列をクリップボードにコピーできます。</p>
  <p>プレビュー面の文字色は背景の明度に応じて自動で白・黒に切り替わるので、文字を乗せたときの見え方も確認できます。下のパレットはよく使う色の一覧で、タップするとその色に切り替わります。</p>`
    : `<p>Pick a color with the color picker or type a HEX code (for example #7C8CFF; shorthand like #F80 also works), and the HEX, RGB, HSL and HSV values update instantly. Use the Copy button on each row to copy that format to your clipboard.</p>
  <p>The text on the preview swatch automatically switches between white and black based on the color's brightness, so you can check legibility at a glance. Tap any color in the palette below to jump to it.</p>`}

  <script>
  (function () {
    var JA = ${ja};
    var picker = document.getElementById("col-picker");
    var hexInput = document.getElementById("col-hex");
    var preview = document.getElementById("col-preview");
    var out = {
      hex: document.getElementById("col-v-hex"),
      rgb: document.getElementById("col-v-rgb"),
      hsl: document.getElementById("col-v-hsl"),
      hsv: document.getElementById("col-v-hsv")
    };

    function pad2(n) { var s = n.toString(16).toUpperCase(); return s.length < 2 ? "0" + s : s; }

    function parseHex(str) {
      var s = String(str).trim().replace(/^#/, "");
      if (/^[0-9a-fA-F]{3}$/.test(s)) {
        s = s.charAt(0) + s.charAt(0) + s.charAt(1) + s.charAt(1) + s.charAt(2) + s.charAt(2);
      }
      if (!/^[0-9a-fA-F]{6}$/.test(s)) return null;
      return {
        r: parseInt(s.slice(0, 2), 16),
        g: parseInt(s.slice(2, 4), 16),
        b: parseInt(s.slice(4, 6), 16)
      };
    }

    function rgbToHslHsv(r, g, b) {
      var rn = r / 255, gn = g / 255, bn = b / 255;
      var max = Math.max(rn, gn, bn), min = Math.min(rn, gn, bn);
      var d = max - min;
      var h = 0;
      if (d !== 0) {
        if (max === rn) h = 60 * (((gn - bn) / d) % 6);
        else if (max === gn) h = 60 * ((bn - rn) / d + 2);
        else h = 60 * ((rn - gn) / d + 4);
      }
      if (h < 0) h += 360;
      var l = (max + min) / 2;
      var sHsl = d === 0 ? 0 : d / (1 - Math.abs(2 * l - 1));
      var sHsv = max === 0 ? 0 : d / max;
      return { h: h, sHsl: sHsl * 100, l: l * 100, sHsv: sHsv * 100, v: max * 100 };
    }

    function render(rgb, syncInput) {
      var hex = "#" + pad2(rgb.r) + pad2(rgb.g) + pad2(rgb.b);
      var conv = rgbToHslHsv(rgb.r, rgb.g, rgb.b);
      out.hex.textContent = hex;
      out.rgb.textContent = "rgb(" + rgb.r + ", " + rgb.g + ", " + rgb.b + ")";
      out.hsl.textContent = "hsl(" + Math.round(conv.h) + ", " + Math.round(conv.sHsl) + "%, " + Math.round(conv.l) + "%)";
      out.hsv.textContent = "hsv(" + Math.round(conv.h) + ", " + Math.round(conv.sHsv) + "%, " + Math.round(conv.v) + "%)";
      preview.style.background = hex;
      var lum = (0.299 * rgb.r + 0.587 * rgb.g + 0.114 * rgb.b) / 255;
      preview.style.color = lum > 0.6 ? "#10131f" : "#ffffff";
      preview.textContent = hex;
      picker.value = hex.toLowerCase();
      if (syncInput) hexInput.value = hex;
    }

    picker.addEventListener("input", function () {
      var rgb = parseHex(picker.value);
      if (rgb) render(rgb, true);
    });
    hexInput.addEventListener("input", function () {
      var rgb = parseHex(hexInput.value);
      if (rgb) render(rgb, false);
    });
    hexInput.addEventListener("blur", function () {
      var rgb = parseHex(hexInput.value);
      if (rgb) render(rgb, true);
    });

    var copyBtns = document.querySelectorAll(".col-copy");
    Array.prototype.forEach.call(copyBtns, function (btn) {
      btn.addEventListener("click", function () {
        var text = document.getElementById(btn.getAttribute("data-copy")).textContent;
        function done() {
          var old = btn.textContent;
          btn.textContent = JA ? "コピー済み" : "Copied";
          setTimeout(function () { btn.textContent = old; }, 1200);
        }
        if (navigator.clipboard && navigator.clipboard.writeText) {
          navigator.clipboard.writeText(text).then(done, done);
        } else {
          var ta = document.createElement("textarea");
          ta.value = text;
          document.body.appendChild(ta);
          ta.select();
          try { document.execCommand("copy"); } catch (e) { /* ignore */ }
          document.body.removeChild(ta);
          done();
        }
      });
    });

    var palette = ["#000000", "#333333", "#666666", "#999999", "#CCCCCC", "#FFFFFF",
      "#EF4444", "#F97316", "#F59E0B", "#EAB308", "#84CC16", "#22C55E",
      "#10B981", "#14B8A6", "#06B6D4", "#0EA5E9", "#3B82F6", "#6366F1",
      "#7C8CFF", "#8B5CF6", "#A855F7", "#D946EF", "#EC4899", "#F43F5E",
      "#56E1E9", "#FF6B6B", "#FFD93D", "#6BCB77", "#4D96FF", "#9B5DE5"];
    var palBox = document.getElementById("col-palette");
    palette.forEach(function (hex) {
      var b = document.createElement("button");
      b.type = "button";
      b.className = "col-swatch";
      b.style.background = hex;
      b.title = hex;
      b.setAttribute("aria-label", hex);
      b.addEventListener("click", function () {
        var rgb = parseHex(hex);
        if (rgb) render(rgb, true);
      });
      palBox.appendChild(b);
    });

    render({ r: 124, g: 140, b: 255 }, true);
  })();
  </script>
</div></section>`;
  }
};
