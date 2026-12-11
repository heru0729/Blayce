export default {
  slug: "unit-converter",
  section: "tools",
  title: { en: "Unit Converter — BLAYCE Tools", ja: "単位変換 — BLAYCE ツール集" },
  desc: {
    en: "Convert length, weight, temperature, data size and time units instantly in your browser, with a full table of every unit in the category.",
    ja: "長さ・重さ・温度・データ容量・時間の単位をブラウザ上で即座に変換できる単位変換ツール。同カテゴリの全単位一覧も表示します。"
  },
  card: {
    en: "Length, weight, temperature, data and time, converted instantly.",
    ja: "長さ・重さ・温度・データ・時間を即変換。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
  <p><a href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a></p>
  <h1>${ja ? "単位変換" : "Unit Converter"}</h1>
  <p class="lead">${ja ? "長さ・重さ・温度・データ容量・時間をリアルタイム変換。" : "Convert length, weight, temperature, data size and time in real time."}</p>

  <style>
    .uc-wrap{display:grid;gap:16px;max-width:720px}
    .uc-cats{display:flex;gap:8px;flex-wrap:wrap}
    .uc-cat{min-height:44px;padding:8px 16px;border-radius:999px;border:1px solid rgba(255,255,255,.2);background:rgba(17,22,38,.74);color:#96a0b5;font-size:15px;cursor:pointer}
    .uc-cat.uc-active{border-color:#7c8cff;color:#eef2ff;background:rgba(124,140,255,.2)}
    .uc-grid{display:grid;grid-template-columns:1fr auto 1fr;gap:10px;align-items:end}
    .uc-field{display:grid;gap:6px}
    .uc-field label{font-size:14px;color:#96a0b5}
    .uc-input,.uc-select{width:100%;min-height:52px;font-size:18px;padding:10px 12px;background:#0a0d16;color:#eef2ff;border:1px solid rgba(255,255,255,.18);border-radius:10px;box-sizing:border-box}
    .uc-swap{min-height:52px;min-width:52px;border-radius:10px;border:1px solid rgba(124,140,255,.55);background:rgba(124,140,255,.14);color:#eef2ff;font-size:20px;cursor:pointer}
    .uc-result{background:rgba(17,22,38,.74);border:1px solid rgba(86,225,233,.35);border-radius:14px;padding:18px;text-align:center;font-size:24px;font-weight:700;word-break:break-all}
    .uc-result .uc-arrow{color:#56e1e9;margin:0 8px}
    .uc-table{width:100%;border-collapse:collapse;font-size:16px}
    .uc-table td{padding:10px 12px;border-bottom:1px solid rgba(255,255,255,.09)}
    .uc-table td:last-child{text-align:right;font-family:ui-monospace,Menlo,Consolas,monospace}
    .uc-table tr.uc-current td{color:#56e1e9;font-weight:700}
    @media (max-width:560px){.uc-grid{grid-template-columns:1fr}.uc-swap{width:100%}}
  </style>

  <div class="uc-wrap">
    <div class="uc-cats" id="uc-cats"></div>
    <div class="uc-grid">
      <div class="uc-field">
        <label for="uc-value">${ja ? "数値" : "Value"}</label>
        <input type="number" class="uc-input" id="uc-value" value="1" step="any" inputmode="decimal">
        <select class="uc-select" id="uc-from" aria-label="${ja ? "変換元の単位" : "From unit"}"></select>
      </div>
      <button type="button" class="uc-swap" id="uc-swap" aria-label="${ja ? "単位を入れ替え" : "Swap units"}">⇄</button>
      <div class="uc-field">
        <label for="uc-to">${ja ? "変換先" : "Convert to"}</label>
        <select class="uc-select" id="uc-to" aria-label="${ja ? "変換先の単位" : "To unit"}"></select>
      </div>
    </div>
    <div class="uc-result" id="uc-result"></div>
    <table class="uc-table"><tbody id="uc-table"></tbody></table>
  </div>

  <h2>${ja ? "使い方" : "How to use"}</h2>
  ${ja
    ? `<p>カテゴリ（長さ・重さ・温度・データ容量・時間）を選び、数値を入力して変換元と変換先の単位を指定すると、結果がリアルタイムに表示されます。⇄ボタンで変換元と変換先を入れ替えられます。</p>
  <p>下の一覧には同じカテゴリの全単位への換算値がまとめて表示されるので、まとめて見比べたいときにも便利です。データ容量は 1KB = 1024B の2進換算です。</p>`
    : `<p>Choose a category (length, weight, temperature, data size or time), type a value, and pick the from/to units. The result updates in real time, and the ⇄ button swaps the two units.</p>
  <p>The table below shows the value converted into every unit in the category at once, which is handy for comparing. Data sizes use binary steps (1 KB = 1024 B).</p>`}

  <script>
  (function () {
    var JA = ${ja};
    var CATS = [
      { key: "length", ja: "長さ", en: "Length", units: [
        { sym: "mm", ja: "ミリメートル (mm)", en: "Millimeter (mm)", f: 0.001 },
        { sym: "cm", ja: "センチメートル (cm)", en: "Centimeter (cm)", f: 0.01 },
        { sym: "m", ja: "メートル (m)", en: "Meter (m)", f: 1 },
        { sym: "km", ja: "キロメートル (km)", en: "Kilometer (km)", f: 1000 },
        { sym: "in", ja: "インチ (in)", en: "Inch (in)", f: 0.0254 },
        { sym: "ft", ja: "フィート (ft)", en: "Foot (ft)", f: 0.3048 },
        { sym: "yd", ja: "ヤード (yd)", en: "Yard (yd)", f: 0.9144 },
        { sym: "mi", ja: "マイル (mi)", en: "Mile (mi)", f: 1609.344 }
      ]},
      { key: "weight", ja: "重さ", en: "Weight", units: [
        { sym: "g", ja: "グラム (g)", en: "Gram (g)", f: 0.001 },
        { sym: "kg", ja: "キログラム (kg)", en: "Kilogram (kg)", f: 1 },
        { sym: "t", ja: "トン (t)", en: "Tonne (t)", f: 1000 },
        { sym: "oz", ja: "オンス (oz)", en: "Ounce (oz)", f: 0.028349523125 },
        { sym: "lb", ja: "ポンド (lb)", en: "Pound (lb)", f: 0.45359237 }
      ]},
      { key: "temp", ja: "温度", en: "Temperature", temp: true, units: [
        { sym: "°C", ja: "摂氏 (°C)", en: "Celsius (°C)" },
        { sym: "°F", ja: "華氏 (°F)", en: "Fahrenheit (°F)" },
        { sym: "K", ja: "ケルビン (K)", en: "Kelvin (K)" }
      ]},
      { key: "data", ja: "データ容量", en: "Data size", units: [
        { sym: "B", ja: "バイト (B)", en: "Byte (B)", f: 1 },
        { sym: "KB", ja: "キロバイト (KB)", en: "Kilobyte (KB)", f: 1024 },
        { sym: "MB", ja: "メガバイト (MB)", en: "Megabyte (MB)", f: 1048576 },
        { sym: "GB", ja: "ギガバイト (GB)", en: "Gigabyte (GB)", f: 1073741824 },
        { sym: "TB", ja: "テラバイト (TB)", en: "Terabyte (TB)", f: 1099511627776 }
      ]},
      { key: "time", ja: "時間", en: "Time", units: [
        { sym: JA ? "秒" : "s", ja: "秒", en: "Second (s)", f: 1 },
        { sym: JA ? "分" : "min", ja: "分", en: "Minute (min)", f: 60 },
        { sym: JA ? "時間" : "h", ja: "時間", en: "Hour (h)", f: 3600 },
        { sym: JA ? "日" : "d", ja: "日", en: "Day (d)", f: 86400 }
      ]}
    ];

    var catBox = document.getElementById("uc-cats");
    var valueInput = document.getElementById("uc-value");
    var fromSel = document.getElementById("uc-from");
    var toSel = document.getElementById("uc-to");
    var resultBox = document.getElementById("uc-result");
    var tableBody = document.getElementById("uc-table");
    var cat = CATS[0];

    function toBase(catObj, idx, v) {
      if (catObj.temp) {
        if (idx === 0) return v;
        if (idx === 1) return (v - 32) * 5 / 9;
        return v - 273.15;
      }
      return v * catObj.units[idx].f;
    }
    function fromBase(catObj, idx, base) {
      if (catObj.temp) {
        if (idx === 0) return base;
        if (idx === 1) return base * 9 / 5 + 32;
        return base + 273.15;
      }
      return base / catObj.units[idx].f;
    }
    function fmt(n) {
      if (!Number.isFinite(n)) return "-";
      if (n === 0) return "0";
      var abs = Math.abs(n);
      if (abs >= 1e12 || abs < 1e-6) return n.toExponential(6).replace(/\\.?0+e/, "e");
      var s = String(Math.round(n * 1e8) / 1e8);
      return s;
    }

    function fillSelects() {
      [fromSel, toSel].forEach(function (sel) {
        sel.innerHTML = "";
        cat.units.forEach(function (u, i) {
          var opt = document.createElement("option");
          opt.value = String(i);
          opt.textContent = JA ? u.ja : u.en;
          sel.appendChild(opt);
        });
      });
      fromSel.value = "0";
      toSel.value = cat.units.length > 2 ? "2" : "1";
    }

    function render() {
      var v = parseFloat(valueInput.value);
      var fromIdx = parseInt(fromSel.value, 10);
      var toIdx = parseInt(toSel.value, 10);
      if (!Number.isFinite(v)) {
        resultBox.textContent = JA ? "数値を入力してください" : "Enter a number";
        tableBody.innerHTML = "";
        return;
      }
      var base = toBase(cat, fromIdx, v);
      var converted = fromBase(cat, toIdx, base);
      resultBox.innerHTML = "";
      var left = document.createElement("span");
      left.textContent = fmt(v) + " " + cat.units[fromIdx].sym;
      var arrow = document.createElement("span");
      arrow.className = "uc-arrow";
      arrow.textContent = "=";
      var right = document.createElement("span");
      right.textContent = fmt(converted) + " " + cat.units[toIdx].sym;
      resultBox.appendChild(left);
      resultBox.appendChild(arrow);
      resultBox.appendChild(right);

      tableBody.innerHTML = "";
      cat.units.forEach(function (u, i) {
        var tr = document.createElement("tr");
        if (i === toIdx) tr.className = "uc-current";
        var td1 = document.createElement("td");
        td1.textContent = JA ? u.ja : u.en;
        var td2 = document.createElement("td");
        td2.textContent = fmt(fromBase(cat, i, base)) + " " + u.sym;
        tr.appendChild(td1);
        tr.appendChild(td2);
        tableBody.appendChild(tr);
      });
    }

    CATS.forEach(function (c, i) {
      var b = document.createElement("button");
      b.type = "button";
      b.className = "uc-cat" + (i === 0 ? " uc-active" : "");
      b.textContent = JA ? c.ja : c.en;
      b.addEventListener("click", function () {
        cat = c;
        Array.prototype.forEach.call(catBox.children, function (el) { el.classList.remove("uc-active"); });
        b.classList.add("uc-active");
        fillSelects();
        render();
      });
      catBox.appendChild(b);
    });

    valueInput.addEventListener("input", render);
    fromSel.addEventListener("change", render);
    toSel.addEventListener("change", render);
    document.getElementById("uc-swap").addEventListener("click", function () {
      var tmp = fromSel.value;
      fromSel.value = toSel.value;
      toSel.value = tmp;
      render();
    });

    fillSelects();
    render();
  })();
  </script>
</div></section>`;
  }
};
