export default {
  slug: "era-converter",
  section: "tools",
  title: { en: "Japanese Era Converter — BLAYCE Tools", ja: "和暦変換 — BLAYCE ツール集" },
  desc: {
    en: "Convert between western years and Japanese eras (Meiji, Taisho, Showa, Heisei, Reiwa), with exact era boundary dates handled by full date input.",
    ja: "西暦と和暦（明治・大正・昭和・平成・令和）を相互に変換します。日付まで入力すれば、改元の境界日も正確に判定します。"
  },
  card: {
    en: "Convert western years to Japanese eras and back, boundaries included.",
    ja: "西暦⇔和暦を変換。改元の境界日まで正確に判定します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.er-wrap{max-width:860px;margin:0 auto}
.er-back{color:#0284c7;text-decoration:none;font-size:14px}
.er-panel{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:18px;margin:18px 0}
.er-panel label{display:block;color:#6b7280;font-size:14px;margin-bottom:8px}
.er-row{display:flex;gap:10px;flex-wrap:wrap;align-items:center}
.er-input{box-sizing:border-box;min-height:44px;padding:10px 14px;border-radius:10px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px;color-scheme:light}
.er-input:focus{outline:2px solid #2563eb;outline-offset:2px}
.er-result{font-size:24px;font-weight:700;color:#0284c7;margin:12px 0 0;word-break:break-all}
.er-note{color:#6b7280;font-size:14px;line-height:1.8}
.er-table{width:100%;border-collapse:collapse;margin:14px 0;font-size:15px}
.er-table th,.er-table td{border:1px solid #e5e7eb;padding:8px 12px;text-align:left;color:#374151}
.er-table th{background:#eff6ff;color:#1f2937}
.er-how{margin-top:36px;line-height:1.9;color:#374151}
.er-how h2{color:#1f2937}
</style>
<div class="er-wrap">
<a class="er-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "和暦変換" : "Japanese Era Converter"}</h1>
<p class="lead">${ja ? "西暦と和暦（明治・大正・昭和・平成・令和）を相互に変換します。書類の記入や生年月日の確認に便利です。" : "Convert between western years and Japanese eras — Meiji, Taisho, Showa, Heisei and Reiwa — for forms and birthdate checks."}</p>
<div class="er-panel">
<label for="er-date">${ja ? "西暦の日付 → 和暦" : "Western date → Japanese era"}</label>
<div class="er-row">
<input type="date" id="er-date" class="er-input">
</div>
<p class="er-result" id="er-from-date">—</p>
</div>
<div class="er-panel">
<label for="er-era">${ja ? "和暦 → 西暦" : "Japanese era → western year"}</label>
<div class="er-row">
<select id="er-era" class="er-input">
<option value="4">${ja ? "令和" : "Reiwa"}</option>
<option value="3">${ja ? "平成" : "Heisei"}</option>
<option value="2">${ja ? "昭和" : "Showa"}</option>
<option value="1">${ja ? "大正" : "Taisho"}</option>
<option value="0">${ja ? "明治" : "Meiji"}</option>
</select>
<input type="number" id="er-year" class="er-input" min="1" max="99" value="1" style="width:110px" aria-label="${ja ? "年" : "Era year"}">
<span>${ja ? "年" : ""}</span>
</div>
<p class="er-result" id="er-from-era">—</p>
<p class="er-note" id="er-era-note"></p>
</div>
<table class="er-table">
<tr><th>${ja ? "元号" : "Era"}</th><th>${ja ? "期間" : "Period"}</th><th>${ja ? "西暦の目安" : "Western years"}</th></tr>
<tr><td>${ja ? "明治" : "Meiji"}</td><td>1868-01-25 〜 1912-07-29</td><td>1868〜1912</td></tr>
<tr><td>${ja ? "大正" : "Taisho"}</td><td>1912-07-30 〜 1926-12-24</td><td>1912〜1926</td></tr>
<tr><td>${ja ? "昭和" : "Showa"}</td><td>1926-12-25 〜 1989-01-07</td><td>1926〜1989</td></tr>
<tr><td>${ja ? "平成" : "Heisei"}</td><td>1989-01-08 〜 2019-04-30</td><td>1989〜2019</td></tr>
<tr><td>${ja ? "令和" : "Reiwa"}</td><td>2019-05-01 〜</td><td>2019〜</td></tr>
</table>
<div class="er-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>上の欄に西暦の日付を入れると、対応する和暦がその場で表示されます。下の欄では元号と年を選ぶと西暦に変換します。元年は「1年」として入力してください。</p>
<ul>
<li>改元した年は2つの元号が重なります。たとえば2019年は4月30日まで平成31年、5月1日から令和元年です。日付まで入力すれば境界を正確に判定します。</li>
<li>昭和64年は1989年1月1日から1月7日までの7日間だけ、平成31年は2019年1月1日から4月30日までです。</li>
<li>入力した内容はブラウザの中だけで処理され、サーバーへ送信されることはありません。</li>
</ul>` : `
<p>Enter a western date in the top panel to see the corresponding Japanese era date. In the bottom panel, pick an era and year to get the western year. The first year of an era (gannen) is entered as year 1.</p>
<ul>
<li>Transition years contain two eras: 2019 is Heisei 31 until April 30 and Reiwa 1 from May 1. Entering the full date resolves the boundary exactly.</li>
<li>Showa 64 lasted only seven days (Jan 1–7, 1989), and Heisei 31 ended on April 30, 2019.</li>
<li>Everything is processed inside your browser and never sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var eras = [
    { ja: "明治", en: "Meiji", start: [1868, 1, 25], base: 1867 },
    { ja: "大正", en: "Taisho", start: [1912, 7, 30], base: 1911 },
    { ja: "昭和", en: "Showa", start: [1926, 12, 25], base: 1925 },
    { ja: "平成", en: "Heisei", start: [1989, 1, 8], base: 1988 },
    { ja: "令和", en: "Reiwa", start: [2019, 5, 1], base: 2018 }
  ];
  var dateInput = document.getElementById("er-date");
  var eraSelect = document.getElementById("er-era");
  var yearInput = document.getElementById("er-year");
  function cmp(a, b) {
    if (a[0] !== b[0]) { return a[0] - b[0]; }
    if (a[1] !== b[1]) { return a[1] - b[1]; }
    return a[2] - b[2];
  }
  function fromDate() {
    var out = document.getElementById("er-from-date");
    var v = dateInput.value;
    if (!v) { out.textContent = "—"; return; }
    var p = v.split("-");
    var d = [Number(p[0]), Number(p[1]), Number(p[2])];
    if (cmp(d, eras[0].start) < 0) {
      out.textContent = JA ? "明治より前の日付です" : "Before the Meiji era";
      return;
    }
    var era = eras[0];
    for (var i = 0; i < eras.length; i++) {
      if (cmp(d, eras[i].start) >= 0) { era = eras[i]; }
    }
    var y = d[0] - era.base;
    var yLabel = JA ? (y === 1 ? "元年" : y + "年") : "year " + y;
    out.textContent = JA
      ? era.ja + yLabel + d[1] + "月" + d[2] + "日"
      : era.en + " " + y + " (" + d[0] + "-" + ("0" + d[1]).slice(-2) + "-" + ("0" + d[2]).slice(-2) + ")";
  }
  function fromEra() {
    var out = document.getElementById("er-from-era");
    var note = document.getElementById("er-era-note");
    var era = eras[Number(eraSelect.value)];
    var y = Number(yearInput.value);
    if (!y || y < 1) { out.textContent = "—"; note.textContent = ""; return; }
    var western = era.base + y;
    out.textContent = JA ? "西暦" + western + "年" : String(western);
    var idx = eras.indexOf(era);
    var next = eras[idx + 1];
    var msgs = [];
    if (y === 1) {
      msgs.push(JA
        ? era.ja + "元年は" + era.start[0] + "年" + era.start[1] + "月" + era.start[2] + "日からです。"
        : era.en + " 1 began on " + era.start[0] + "-" + ("0" + era.start[1]).slice(-2) + "-" + ("0" + era.start[2]).slice(-2) + ".");
    }
    if (next && western === next.start[0]) {
      msgs.push(JA
        ? western + "年" + next.start[1] + "月" + next.start[2] + "日からは" + next.ja + "元年になります。"
        : "From " + next.start[0] + "-" + ("0" + next.start[1]).slice(-2) + "-" + ("0" + next.start[2]).slice(-2) + " it becomes " + next.en + " 1.");
    }
    if (next && western > next.start[0]) {
      msgs.push(JA
        ? "※" + era.ja + "は" + (next.start[0] - era.base) + "年までです。"
        : "Note: " + era.en + " ended at year " + (next.start[0] - era.base) + ".");
    }
    note.textContent = msgs.join(" ");
  }
  var today = new Date();
  dateInput.value = today.getFullYear() + "-" + ("0" + (today.getMonth() + 1)).slice(-2) + "-" + ("0" + today.getDate()).slice(-2);
  dateInput.addEventListener("input", fromDate);
  dateInput.addEventListener("change", fromDate);
  eraSelect.addEventListener("change", fromEra);
  yearInput.addEventListener("input", fromEra);
  fromDate();
  fromEra();
})();
</script>
</div></section>`;
  }
};
