export default {
  slug: "calendar-maker",
  section: "tools",
  title: { en: "Calendar Maker — BLAYCE Tools", ja: "カレンダー作成 — BLAYCE ツール集" },
  desc: {
    en: "Create a printable monthly calendar for any year and month, with Sunday or Monday week start and your own title. Everything runs in your browser.",
    ja: "好きな年月で印刷できる月間カレンダーを作成します。週の開始曜日とタイトルも変更可能。処理はすべてブラウザ内で完結します。"
  },
  card: { en: "Make a printable monthly calendar for any month.", ja: "好きな月の印刷用カレンダーを作成。" },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.cal-wrap{max-width:820px;margin:0 auto}.cal-back{color:#0284c7;text-decoration:none;font-size:14px}
.cal-panel{background:#fff;border:1px solid #e5e7eb;border-radius:16px;padding:24px 20px;margin:18px 0}
.cal-controls{display:flex;gap:12px;flex-wrap:wrap;align-items:flex-end;margin-bottom:18px}
.cal-field{display:flex;flex-direction:column;gap:6px}.cal-field label{color:#6b7280;font-size:13px}
.cal-select,.cal-input{min-height:48px;padding:10px 12px;border-radius:10px;border:1px solid #e5e7eb;background:#fff;color:#1f2937;font-size:16px}
.cal-btn{min-height:48px;padding:12px 24px;border-radius:10px;border:1px solid #7dd3fc;background:#e0f2fe;color:#1f2937;font-size:16px;cursor:pointer}
.cal-btn:hover{background:#bae6fd}
.cal-title{font-size:28px;font-weight:750;color:#111827;text-align:center;margin:8px 0 16px}
.cal-table{width:100%;border-collapse:collapse;table-layout:fixed}
.cal-table th{border:1px solid #d1d5db;background:#f3f4f6;color:#374151;padding:10px 4px;font-size:15px;text-align:center}
.cal-table td{border:1px solid #d1d5db;height:76px;vertical-align:top;padding:6px 8px;font-size:17px;color:#1f2937}
.cal-table td.sun{color:#dc2626}.cal-table td.sat{color:#2563eb}
.cal-table td.today{background:#eff6ff;font-weight:700}
.cal-note{color:#6b7280;font-size:14px;line-height:1.8}
.cal-how{margin-top:36px;line-height:1.9;color:#374151}.cal-how h2{color:#1f2937}
@media print{
  body *{visibility:hidden}
  #cal-print, #cal-print *{visibility:visible}
  #cal-print{position:absolute;inset:0}
}
</style>
<div class="cal-wrap">
<a class="cal-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "カレンダー作成" : "Calendar Maker"}</h1>
<p class="lead">${ja ? "年月を選ぶと月間カレンダーができます。印刷して壁に貼ったり、予定表にしたりできます。" : "Pick a year and month to generate a monthly calendar you can print."}</p>
<div class="cal-panel">
<div class="cal-controls">
<div class="cal-field"><label for="cal-year">${ja ? "年" : "Year"}</label>
<select class="cal-select" id="cal-year"></select></div>
<div class="cal-field"><label for="cal-month">${ja ? "月" : "Month"}</label>
<select class="cal-select" id="cal-month"></select></div>
<div class="cal-field"><label for="cal-start">${ja ? "週の始まり" : "Week starts"}</label>
<select class="cal-select" id="cal-start">
<option value="0" selected>${ja ? "日曜日" : "Sunday"}</option>
<option value="1">${ja ? "月曜日" : "Monday"}</option>
</select></div>
<div class="cal-field"><label for="cal-custom">${ja ? "タイトル（任意）" : "Title (optional)"}</label>
<input class="cal-input" id="cal-custom" type="text" maxlength="40" placeholder="${ja ? "例：2026年1月の予定" : "e.g. January plans"}"></div>
<button type="button" class="cal-btn" id="cal-print-btn">${ja ? "印刷する" : "Print"}</button>
</div>
<div id="cal-print">
<p class="cal-title" id="cal-title"></p>
<table class="cal-table" id="cal-table"></table>
</div>
</div>
<p class="cal-note">${ja ? "祝日は表示されません。必要な場合は印刷後に書き込んでください。" : "Public holidays are not shown. Add them by hand after printing if needed."}</p>
<div class="cal-how"><h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `<p>年と月を選ぶとカレンダーが表示されます。週の始まり（日曜／月曜）とタイトルも変更できます。「印刷する」を押すとカレンダー部分だけが印刷されます。</p>
<ul><li>今月の今日の日付には色が付きます。</li>
<li>予定を書き込むスペースとして各マスを広めに取っています。</li></ul>`
: `<p>Choose a year and month and the calendar appears. You can change the week start and title. The Print button prints only the calendar area.</p>
<ul><li>Today's date is highlighted in the current month.</li>
<li>Cells are tall enough to write plans in by hand.</li></ul>`}
</div></div>
<script>
(function () {
  var JA = ${ja};
  var yearSel = document.getElementById("cal-year");
  var monthSel = document.getElementById("cal-month");
  var startSel = document.getElementById("cal-start");
  var customInput = document.getElementById("cal-custom");
  var titleEl = document.getElementById("cal-title");
  var table = document.getElementById("cal-table");
  var printBtn = document.getElementById("cal-print-btn");
  var now = new Date();
  for (var y = now.getFullYear() - 5; y <= now.getFullYear() + 10; y++) {
    var opt = document.createElement("option");
    opt.value = y; opt.textContent = JA ? y + "年" : String(y);
    if (y === now.getFullYear()) opt.selected = true;
    yearSel.appendChild(opt);
  }
  var MONTHS_EN = ["January","February","March","April","May","June","July","August","September","October","November","December"];
  for (var m = 0; m < 12; m++) {
    var mopt = document.createElement("option");
    mopt.value = m; mopt.textContent = JA ? (m + 1) + "月" : MONTHS_EN[m];
    if (m === now.getMonth()) mopt.selected = true;
    monthSel.appendChild(mopt);
  }
  function render() {
    var year = parseInt(yearSel.value, 10);
    var month = parseInt(monthSel.value, 10);
    var weekStart = parseInt(startSel.value, 10);
    titleEl.textContent = customInput.value.trim() ||
      (JA ? year + "年" + (month + 1) + "月" : MONTHS_EN[month] + " " + year);
    var names = JA ? ["日","月","火","水","木","金","土"] : ["Sun","Mon","Tue","Wed","Thu","Fri","Sat"];
    var html = "<thead><tr>";
    for (var i = 0; i < 7; i++) html += "<th>" + names[(weekStart + i) % 7] + "</th>";
    html += "</tr></thead><tbody>";
    var first = new Date(year, month, 1);
    var daysInMonth = new Date(year, month + 1, 0).getDate();
    var offset = (first.getDay() - weekStart + 7) % 7;
    var cells = offset + daysInMonth;
    var rows = Math.ceil(cells / 7);
    for (var r = 0; r < rows; r++) {
      html += "<tr>";
      for (var c = 0; c < 7; c++) {
        var day = r * 7 + c - offset + 1;
        var weekday = (weekStart + c) % 7;
        if (day < 1 || day > daysInMonth) {
          html += "<td></td>";
        } else {
          var cls = weekday === 0 ? "sun" : weekday === 6 ? "sat" : "";
          if (year === now.getFullYear() && month === now.getMonth() && day === now.getDate()) cls += " today";
          html += '<td class="' + cls + '">' + day + "</td>";
        }
      }
      html += "</tr>";
    }
    html += "</tbody>";
    table.innerHTML = html;
  }
  [yearSel, monthSel, startSel].forEach(function (el) { el.addEventListener("change", render); });
  customInput.addEventListener("input", render);
  printBtn.addEventListener("click", function () { window.print(); });
  render();
})();
</script>
</div></section>`;
  }
};
