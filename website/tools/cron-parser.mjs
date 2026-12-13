export default {
  slug: "cron-parser",
  section: "tools",
  title: { en: "Cron Expression Explainer — BLAYCE Tools", ja: "Cron式解説 — BLAYCE ツール集" },
  desc: {
    en: "Paste a 5-field cron expression to get a plain-language explanation of each field and the next 5 run times, computed in your browser.",
    ja: "Cron式（5フィールド）を入力すると、各フィールドの意味を日本語で解説し、次回から5回分の実行予定時刻を表示します。"
  },
  card: {
    en: "Explain a cron expression and preview its next 5 run times.",
    ja: "Cron式の意味を解説し、次回5回分の実行時刻を表示します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.cr-wrap{max-width:860px;margin:0 auto;color:#1f2937}
.cr-back{color:#0284c7;text-decoration:none;font-size:14px}
.cr-panel{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:18px;margin:18px 0}
.cr-panel label{display:block;color:#6b7280;font-size:14px;margin-bottom:8px}
.cr-input{width:100%;box-sizing:border-box;min-height:44px;padding:10px 14px;border-radius:10px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px;font-family:ui-monospace,SFMono-Regular,Consolas,monospace}
.cr-input:focus{outline:2px solid #2563eb;outline-offset:2px}
.cr-presets{display:flex;flex-wrap:wrap;gap:8px;margin-top:12px}
.cr-presets button{min-height:44px;padding:8px 14px;border-radius:10px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:14px;cursor:pointer;font-family:ui-monospace,SFMono-Regular,Consolas,monospace}
.cr-presets button:hover{border-color:#2563eb;color:#2563eb}
.cr-summary{font-size:18px;line-height:1.8;margin:18px 0}
.cr-summary b{color:#2563eb}
.cr-error{color:#dc2626;font-size:15px;line-height:1.8}
.cr-table{width:100%;border-collapse:collapse;margin:14px 0;font-size:15px;background:#ffffff}
.cr-table th,.cr-table td{border:1px solid #e5e7eb;padding:8px 12px;text-align:left}
.cr-table th{background:#f9fafb;color:#1f2937}
.cr-table td.cr-code{font-family:ui-monospace,SFMono-Regular,Consolas,monospace}
.cr-next{margin:14px 0;padding-left:22px;line-height:2;font-variant-numeric:tabular-nums}
.cr-note{color:#6b7280;font-size:14px;line-height:1.8}
.cr-how{margin-top:36px;line-height:1.9;color:#374151}
.cr-how h2{color:#1f2937}
.cr-how code{background:#f3f4f6;border-radius:4px;padding:1px 6px;font-size:14px}
</style>
<div class="cr-wrap">
<a class="cr-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "Cron式解説" : "Cron Expression Explainer"}</h1>
<p class="lead">${ja ? "Cron式を入力すると、意味を日本語で解説し、次回から5回分の実行予定時刻を表示します。" : "Enter a cron expression to get a plain-language explanation and the next five run times."}</p>
<div class="cr-panel">
<label for="cr-expr">${ja ? "Cron式（分 時 日 月 曜日）" : "Cron expression (minute hour day month weekday)"}</label>
<input type="text" id="cr-expr" class="cr-input" value="0 9 * * 1-5" spellcheck="false" autocomplete="off">
<div class="cr-presets">
<button type="button" data-expr="* * * * *">* * * * *</button>
<button type="button" data-expr="*/15 * * * *">*/15 * * * *</button>
<button type="button" data-expr="0 0 * * *">0 0 * * *</button>
<button type="button" data-expr="0 9 * * 1-5">0 9 * * 1-5</button>
<button type="button" data-expr="30 3 1 * *">30 3 1 * *</button>
<button type="button" data-expr="0 0 29 2 *">0 0 29 2 *</button>
</div>
</div>
<p class="cr-summary" id="cr-summary"></p>
<p class="cr-error" id="cr-error"></p>
<table class="cr-table" id="cr-fields" style="display:none">
<thead><tr><th>${ja ? "フィールド" : "Field"}</th><th>${ja ? "値" : "Value"}</th><th>${ja ? "意味" : "Meaning"}</th></tr></thead>
<tbody id="cr-rows"></tbody>
</table>
<h2 style="font-size:18px" id="cr-next-title">${ja ? "次回の実行予定（あなたの端末の時刻）" : "Next runs (your local time)"}</h2>
<ol class="cr-next" id="cr-next"></ol>
<p class="cr-note">${ja ? "日（day of month）と曜日（day of week）の両方が指定されている場合、標準的なcronの仕様どおり、どちらか一方に一致すれば実行されるものとして計算しています。" : "When both day-of-month and day-of-week are restricted, standard cron semantics apply: a run happens when either matches."}</p>
<div class="cr-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>Cron式は「分 時 日 月 曜日」の5つのフィールドで実行スケジュールを表します。上の入力欄に式を入れると、その場で意味と次回の実行時刻が表示されます。</p>
<ul>
<li><code>*</code> は「すべて」、<code>*/15</code> は「15ごと」、<code>1-5</code> は範囲、<code>1,15</code> は複数指定です。</li>
<li>月は <code>JAN</code>〜<code>DEC</code>、曜日は <code>SUN</code>〜<code>SAT</code> の英語略称も使えます（曜日は0と7が日曜）。</li>
<li>実行予定はあなたの端末のタイムゾーンで計算しています。サーバーのタイムゾーンが違う場合は時刻がずれるのでご注意ください。</li>
<li>入力した式はブラウザの中だけで処理され、サーバーへ送信されることは一切ありません。</li>
</ul>` : `
<p>A cron expression describes a schedule with five fields: minute, hour, day of month, month, and day of week. Type one above to see what it means and when it will next run.</p>
<ul>
<li><code>*</code> means every value, <code>*/15</code> every 15, <code>1-5</code> a range, and <code>1,15</code> a list.</li>
<li>Months accept <code>JAN</code>–<code>DEC</code> and weekdays <code>SUN</code>–<code>SAT</code> (0 and 7 are both Sunday).</li>
<li>Next runs are computed in your device's time zone; a server in another zone will fire at different wall-clock times.</li>
<li>The expression is processed only inside your browser and is never sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var input = document.getElementById("cr-expr");
  var MONTHS = { JAN: 1, FEB: 2, MAR: 3, APR: 4, MAY: 5, JUN: 6, JUL: 7, AUG: 8, SEP: 9, OCT: 10, NOV: 11, DEC: 12 };
  var DOWS = { SUN: 0, MON: 1, TUE: 2, WED: 3, THU: 4, FRI: 5, SAT: 6 };
  var FIELDS = [
    { key: "minute", min: 0, max: 59, ja: "分", en: "Minute" },
    { key: "hour", min: 0, max: 23, ja: "時", en: "Hour" },
    { key: "dom", min: 1, max: 31, ja: "日", en: "Day of month" },
    { key: "month", min: 1, max: 12, ja: "月", en: "Month", names: MONTHS },
    { key: "dow", min: 0, max: 7, ja: "曜日", en: "Day of week", names: DOWS }
  ];
  function parseValue(token, field) {
    var upper = token.toUpperCase();
    if (field.names && Object.prototype.hasOwnProperty.call(field.names, upper)) {
      return field.names[upper];
    }
    if (!/^\\d+$/.test(token)) { return null; }
    return parseInt(token, 10);
  }
  function parseField(text, field) {
    var values = {};
    var parts = text.split(",");
    for (var i = 0; i < parts.length; i++) {
      var part = parts[i];
      var step = 1;
      var rangePart = part;
      var slash = part.indexOf("/");
      if (slash !== -1) {
        rangePart = part.slice(0, slash);
        var stepText = part.slice(slash + 1);
        if (!/^\\d+$/.test(stepText)) { return null; }
        step = parseInt(stepText, 10);
        if (step < 1) { return null; }
      }
      var lo, hi;
      if (rangePart === "*") {
        lo = field.min; hi = field.max;
      } else if (rangePart.indexOf("-") !== -1) {
        var seg = rangePart.split("-");
        if (seg.length !== 2) { return null; }
        lo = parseValue(seg[0], field);
        hi = parseValue(seg[1], field);
        if (lo === null || hi === null) { return null; }
      } else {
        lo = parseValue(rangePart, field);
        if (lo === null) { return null; }
        hi = slash !== -1 ? field.max : lo;
      }
      if (lo < field.min || hi > field.max || lo > hi) { return null; }
      for (var v = lo; v <= hi; v += step) {
        values[field.key === "dow" && v === 7 ? 0 : v] = true;
      }
    }
    return values;
  }
  function sortedKeys(set) {
    return Object.keys(set).map(Number).sort(function (a, b) { return a - b; });
  }
  var dowJa = ["日曜", "月曜", "火曜", "水曜", "木曜", "金曜", "土曜"];
  var dowEn = ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"];
  function describeField(field, text, set) {
    var vals = sortedKeys(set);
    var full = field.key === "dow" ? 7 : field.max - field.min + 1;
    if (text === "*") {
      return JA ? "毎" + field.ja : "Every " + field.en.toLowerCase();
    }
    function label(v) {
      if (field.key === "dow") { return JA ? dowJa[v] : dowEn[v]; }
      if (field.key === "month") { return JA ? v + "月" : ["Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"][v - 1]; }
      if (field.key === "minute") { return JA ? v + "分" : "minute " + v; }
      if (field.key === "hour") { return JA ? v + "時" : v + ":00"; }
      return JA ? v + "日" : "day " + v;
    }
    if (vals.length === full) {
      return JA ? "毎" + field.ja : "Every " + field.en.toLowerCase();
    }
    if (vals.length <= 8) {
      return vals.map(label).join(JA ? "・" : ", ");
    }
    return JA ? vals.length + "個の値（" + text + "）" : vals.length + " values (" + text + ")";
  }
  function matches(date, sets, restricted) {
    if (!sets[0][date.getMinutes()]) { return false; }
    if (!sets[1][date.getHours()]) { return false; }
    if (!sets[3][date.getMonth() + 1]) { return false; }
    var domOk = !!sets[2][date.getDate()];
    var dowOk = !!sets[4][date.getDay()];
    if (restricted[2] && restricted[4]) { return domOk || dowOk; }
    return domOk && dowOk;
  }
  function fmtDate(d) {
    function pad(n) { return (n < 10 ? "0" : "") + n; }
    var base = d.getFullYear() + "-" + pad(d.getMonth() + 1) + "-" + pad(d.getDate()) + " " + pad(d.getHours()) + ":" + pad(d.getMinutes());
    return base + " (" + (JA ? dowJa[d.getDay()] : dowEn[d.getDay()]) + ")";
  }
  function esc(s) {
    return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
  }
  function update() {
    var expr = input.value.trim().replace(/\\s+/g, " ");
    var summary = document.getElementById("cr-summary");
    var error = document.getElementById("cr-error");
    var table = document.getElementById("cr-fields");
    var rows = document.getElementById("cr-rows");
    var nextList = document.getElementById("cr-next");
    summary.innerHTML = ""; error.textContent = ""; rows.innerHTML = ""; nextList.innerHTML = "";
    table.style.display = "none";
    if (!expr) { return; }
    var parts = expr.split(" ");
    if (parts.length !== 5) {
      error.textContent = JA ? "Cron式は5つのフィールド（分 時 日 月 曜日）で入力してください。" : "A cron expression needs 5 fields: minute hour day month weekday.";
      return;
    }
    var sets = [];
    var restricted = [];
    for (var i = 0; i < 5; i++) {
      var set = parseField(parts[i], FIELDS[i]);
      if (!set) {
        error.textContent = JA
          ? "「" + FIELDS[i].ja + "」フィールド（" + parts[i] + "）が不正です。範囲は " + FIELDS[i].min + "〜" + FIELDS[i].max + " です。"
          : "Invalid " + FIELDS[i].en + " field (" + parts[i] + "). Allowed range: " + FIELDS[i].min + "-" + FIELDS[i].max + ".";
        return;
      }
      sets.push(set);
      restricted.push(parts[i] !== "*");
    }
    var descs = FIELDS.map(function (field, i) { return describeField(field, parts[i], sets[i]); });
    summary.innerHTML = JA
      ? "この式は <b>" + esc(descs[3]) + "の" + esc(descs[2]) + "・" + esc(descs[4]) + "、" + esc(descs[1]) + "の" + esc(descs[0]) + "</b> に実行されます。"
      : "Runs at <b>" + esc(descs[0]) + " past " + esc(descs[1]) + ", on " + esc(descs[2]) + " / " + esc(descs[4]) + ", in " + esc(descs[3]) + "</b>.";
    rows.innerHTML = FIELDS.map(function (field, i) {
      return "<tr><td>" + (JA ? field.ja : field.en) + "</td><td class=\\"cr-code\\">" + esc(parts[i]) + "</td><td>" + esc(descs[i]) + "</td></tr>";
    }).join("");
    table.style.display = "";
    var found = [];
    var cursor = new Date();
    cursor.setSeconds(0, 0);
    cursor.setMinutes(cursor.getMinutes() + 1);
    var limit = 60 * 24 * 366 * 4;
    for (var stepCount = 0; stepCount < limit && found.length < 5; stepCount++) {
      if (matches(cursor, sets, restricted)) { found.push(new Date(cursor.getTime())); }
      cursor.setMinutes(cursor.getMinutes() + 1);
    }
    if (!found.length) {
      nextList.innerHTML = "<li>" + (JA ? "今後4年以内に実行予定がありません（存在しない日付の可能性があります）。" : "No runs in the next 4 years (the date may never occur).") + "</li>";
    } else {
      nextList.innerHTML = found.map(function (d) { return "<li>" + fmtDate(d) + "</li>"; }).join("");
    }
  }
  input.addEventListener("input", update);
  var presets = document.querySelectorAll(".cr-presets button");
  presets.forEach(function (btn) {
    btn.addEventListener("click", function () {
      input.value = btn.getAttribute("data-expr");
      update();
    });
  });
  update();
})();
</script>
</div></section>`;
  }
};
