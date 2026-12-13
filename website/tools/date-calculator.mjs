export default {
  slug: "date-calculator",
  section: "tools",
  title: { en: "Date Calculator — BLAYCE Tools", ja: "日付計算 — BLAYCE ツール集" },
  desc: {
    en: "Add or subtract days from a date, and calculate the number of days between two dates. Results update instantly in your browser.",
    ja: "日付に○日後・○日前を計算したり、2つの日付の間の日数を調べたりできます。結果はその場で表示されます。"
  },
  card: {
    en: "Add/subtract days and count days between two dates.",
    ja: "○日後・○日前の計算と、2つの日付の間の日数を調べます。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.dc-wrap{max-width:860px;margin:0 auto}
.dc-back{color:#56e1e9;text-decoration:none;font-size:14px}
.dc-panel{background:rgba(17,22,38,.74);border:1px solid rgba(150,160,181,.25);border-radius:12px;padding:18px;margin:18px 0}
.dc-panel h2{margin:0 0 14px;font-size:19px;color:#eef2ff}
.dc-row{display:flex;gap:12px;flex-wrap:wrap;align-items:flex-end}
.dc-field{display:flex;flex-direction:column;gap:6px}
.dc-field label{color:#96a0b5;font-size:13px}
.dc-input{box-sizing:border-box;min-height:44px;padding:10px 14px;border-radius:10px;border:1px solid rgba(150,160,181,.35);background:#0a0d16;color:#eef2ff;font-size:16px;color-scheme:dark}
.dc-input:focus{outline:2px solid #7c8cff;outline-offset:2px}
.dc-num{width:130px}
.dc-result{margin-top:16px;font-size:20px;color:#56e1e9;font-variant-numeric:tabular-nums;min-height:30px}
.dc-sub{color:#96a0b5;font-size:14px;line-height:1.8}
.dc-how{margin-top:36px;line-height:1.9;color:#dbe2f5}
.dc-how h2{color:#eef2ff}
</style>
<div class="dc-wrap">
<a class="dc-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "日付計算" : "Date Calculator"}</h1>
<p class="lead">${ja ? "「○日後はいつ？」「あの日まであと何日？」をその場で計算します。" : "Work out what date is N days away, or how many days lie between two dates."}</p>
<div class="dc-panel">
<h2>${ja ? "○日後・○日前を計算" : "Add or subtract days"}</h2>
<div class="dc-row">
<div class="dc-field"><label for="dc-base">${ja ? "基準日" : "Start date"}</label><input type="date" id="dc-base" class="dc-input"></div>
<div class="dc-field"><label for="dc-offset">${ja ? "日数（マイナスで○日前）" : "Days (negative = before)"}</label><input type="number" id="dc-offset" class="dc-input dc-num" value="30" step="1"></div>
</div>
<div class="dc-result" id="dc-add-result">—</div>
<div class="dc-sub" id="dc-add-sub"></div>
</div>
<div class="dc-panel">
<h2>${ja ? "2つの日付の間の日数" : "Days between two dates"}</h2>
<div class="dc-row">
<div class="dc-field"><label for="dc-from">${ja ? "開始日" : "From"}</label><input type="date" id="dc-from" class="dc-input"></div>
<div class="dc-field"><label for="dc-to">${ja ? "終了日" : "To"}</label><input type="date" id="dc-to" class="dc-input"></div>
</div>
<div class="dc-result" id="dc-diff-result">—</div>
<div class="dc-sub" id="dc-diff-sub"></div>
</div>
<div class="dc-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>上の計算では、基準日と日数を入れると「○日後（○日前）」の日付と曜日が表示されます。日数にマイナスの値を入れると過去の日付も計算できます。納期や期限の確認、記念日から○日目の計算などにどうぞ。</p>
<p>下の計算では、開始日と終了日を選ぶと、その間の日数が表示されます。両端の日を含む数え方もあわせて表示するので、「○日間」の解釈違いを避けられます。</p>
<ul>
<li>うるう年や月の日数は自動で考慮されます。</li>
<li>入力した日付はブラウザの中だけで処理され、サーバーへ送信されることは一切ありません。</li>
</ul>` : `
<p>The first calculator takes a start date and a number of days and shows the resulting date with its weekday. Use a negative number to go back in time. Handy for deadlines, delivery dates, or counting milestones.</p>
<p>The second calculator counts the days between two dates, and also shows the inclusive count (including both endpoints) so there is no off-by-one confusion.</p>
<ul>
<li>Leap years and month lengths are handled automatically.</li>
<li>The dates you enter are processed only inside your browser and are never sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var DAY = 86400000;
  function parse(v) {
    if (!v) { return null; }
    var p = v.split("-");
    return new Date(Number(p[0]), Number(p[1]) - 1, Number(p[2]));
  }
  function fmtDate(d) {
    if (JA) {
      var wd = ["日", "月", "火", "水", "木", "金", "土"][d.getDay()];
      return d.getFullYear() + "年" + (d.getMonth() + 1) + "月" + d.getDate() + "日（" + wd + "）";
    }
    var wde = ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"][d.getDay()];
    var mons = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];
    return wde + ", " + mons[d.getMonth()] + " " + d.getDate() + ", " + d.getFullYear();
  }
  function num(n) { return n.toLocaleString(JA ? "ja-JP" : "en-US"); }
  var base = document.getElementById("dc-base");
  var offset = document.getElementById("dc-offset");
  var from = document.getElementById("dc-from");
  var to = document.getElementById("dc-to");
  function todayStr() {
    var t = new Date();
    function pad(x) { return (x < 10 ? "0" : "") + x; }
    return t.getFullYear() + "-" + pad(t.getMonth() + 1) + "-" + pad(t.getDate());
  }
  base.value = todayStr();
  from.value = todayStr();
  function updateAdd() {
    var b = parse(base.value);
    var n = Number(offset.value);
    var res = document.getElementById("dc-add-result");
    var sub = document.getElementById("dc-add-sub");
    if (!b || offset.value === "" || !isFinite(n)) {
      res.textContent = "—"; sub.textContent = ""; return;
    }
    n = Math.trunc(n);
    var d = new Date(b.getFullYear(), b.getMonth(), b.getDate() + n);
    res.textContent = fmtDate(d);
    if (JA) {
      sub.textContent = fmtDate(b) + " の " + (n >= 0 ? num(n) + "日後" : num(-n) + "日前") + " です。";
    } else {
      sub.textContent = num(Math.abs(n)) + (Math.abs(n) === 1 ? " day " : " days ") + (n >= 0 ? "after " : "before ") + fmtDate(b) + ".";
    }
  }
  function updateDiff() {
    var a = parse(from.value);
    var b = parse(to.value);
    var res = document.getElementById("dc-diff-result");
    var sub = document.getElementById("dc-diff-sub");
    if (!a || !b) {
      res.textContent = "—"; sub.textContent = ""; return;
    }
    var diff = Math.round((b - a) / DAY);
    if (JA) {
      res.textContent = num(Math.abs(diff)) + " 日";
      sub.textContent = fmtDate(a) + " から " + fmtDate(b) + " までは " + num(diff) + " 日（両端を含むと " + num(Math.abs(diff) + 1) + " 日間）です。";
    } else {
      res.textContent = num(Math.abs(diff)) + (Math.abs(diff) === 1 ? " day" : " days");
      sub.textContent = "From " + fmtDate(a) + " to " + fmtDate(b) + " is " + num(diff) + " days (" + num(Math.abs(diff) + 1) + " days including both endpoints).";
    }
  }
  base.addEventListener("input", updateAdd);
  offset.addEventListener("input", updateAdd);
  from.addEventListener("input", updateDiff);
  to.addEventListener("input", updateDiff);
  updateAdd();
  updateDiff();
})();
</script>
</div></section>`;
  }
};
