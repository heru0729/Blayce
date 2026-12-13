export default {
  slug: "age-calculator",
  section: "tools",
  title: { en: "Age Calculator — BLAYCE Tools", ja: "年齢計算 — BLAYCE ツール集" },
  desc: {
    en: "Enter your birthdate to see your exact age in years, months and days, total days lived, days until your next birthday, and your zodiac sign.",
    ja: "生年月日を入力すると、現在の年齢（○歳○か月○日）、生まれてからの日数、次の誕生日までの日数、星座を表示します。"
  },
  card: {
    en: "Exact age, days lived, next birthday countdown and zodiac sign.",
    ja: "正確な年齢・生まれてからの日数・次の誕生日・星座を表示します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.ag-wrap{max-width:860px;margin:0 auto}
.ag-back{color:#56e1e9;text-decoration:none;font-size:14px}
.ag-panel{background:rgba(17,22,38,.74);border:1px solid rgba(150,160,181,.25);border-radius:12px;padding:18px;margin:18px 0}
.ag-panel label{display:block;color:#96a0b5;font-size:14px;margin-bottom:8px}
.ag-input{box-sizing:border-box;min-height:44px;padding:10px 14px;border-radius:10px;border:1px solid rgba(150,160,181,.35);background:#0a0d16;color:#eef2ff;font-size:16px;color-scheme:dark}
.ag-input:focus{outline:2px solid #7c8cff;outline-offset:2px}
.ag-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:12px;margin:18px 0}
.ag-stat{background:rgba(17,22,38,.74);border:1px solid rgba(150,160,181,.25);border-radius:12px;padding:14px}
.ag-stat b{display:block;font-size:24px;color:#56e1e9;font-variant-numeric:tabular-nums;word-break:break-all}
.ag-stat span{color:#96a0b5;font-size:13px}
.ag-note{color:#96a0b5;font-size:14px;line-height:1.8}
.ag-how{margin-top:36px;line-height:1.9;color:#dbe2f5}
.ag-how h2{color:#eef2ff}
</style>
<div class="ag-wrap">
<a class="ag-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "年齢計算" : "Age Calculator"}</h1>
<p class="lead">${ja ? "生年月日を入れるだけで、現在の年齢・生まれてからの日数・次の誕生日までの日数・星座が分かります。" : "Enter a birthdate to see the exact age, total days lived, countdown to the next birthday, and zodiac sign."}</p>
<div class="ag-panel">
<label for="ag-birth">${ja ? "生年月日" : "Date of birth"}</label>
<input type="date" id="ag-birth" class="ag-input">
</div>
<div class="ag-grid">
<div class="ag-stat"><b id="ag-age">—</b><span>${ja ? "現在の年齢" : "Current age"}</span></div>
<div class="ag-stat"><b id="ag-days">—</b><span>${ja ? "生まれてからの日数" : "Days lived"}</span></div>
<div class="ag-stat"><b id="ag-next">—</b><span>${ja ? "次の誕生日まで" : "Until next birthday"}</span></div>
<div class="ag-stat"><b id="ag-zodiac">—</b><span>${ja ? "星座" : "Zodiac sign"}</span></div>
</div>
<p class="ag-note" id="ag-note"></p>
<div class="ag-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>上の欄に生年月日を入力すると、その場で結果が表示されます。年齢は「○歳○か月○日」の形で正確に計算し、生まれてから今日までの総日数、次の誕生日までの残り日数と曜日、星座もあわせて表示します。</p>
<ul>
<li>年齢は満年齢で計算しています。誕生日当日になると1歳増えます。</li>
<li>2月29日生まれの方は、うるう年でない年は3月1日を誕生日として計算します。</li>
<li>入力した日付はブラウザの中だけで処理され、サーバーへ送信されることは一切ありません。</li>
</ul>` : `
<p>Pick a date of birth above and the results appear instantly: the exact age in years, months and days, the total number of days lived, how many days remain until the next birthday (with its weekday), and the zodiac sign.</p>
<ul>
<li>Age is counted in completed years, increasing on the birthday itself.</li>
<li>For February 29 birthdays, March 1 is treated as the birthday in non-leap years.</li>
<li>The date you enter is processed only inside your browser and is never sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var input = document.getElementById("ag-birth");
  var DAY = 86400000;
  var zodiacJa = ["やぎ座", "みずがめ座", "うお座", "おひつじ座", "おうし座", "ふたご座", "かに座", "しし座", "おとめ座", "てんびん座", "さそり座", "いて座", "やぎ座"];
  var zodiacEn = ["Capricorn", "Aquarius", "Pisces", "Aries", "Taurus", "Gemini", "Cancer", "Leo", "Virgo", "Libra", "Scorpio", "Sagittarius", "Capricorn"];
  var cutoffs = [19, 18, 20, 19, 20, 21, 22, 22, 22, 23, 22, 21];
  function fmt(n) { return n.toLocaleString(JA ? "ja-JP" : "en-US"); }
  function midnight(d) { return new Date(d.getFullYear(), d.getMonth(), d.getDate()); }
  function birthdayInYear(birth, year) {
    var m = birth.getMonth(), d = birth.getDate();
    var dt = new Date(year, m, d);
    if (dt.getMonth() !== m) { dt = new Date(year, 2, 1); }
    return dt;
  }
  function set(id, text) { document.getElementById(id).textContent = text; }
  function clear() {
    set("ag-age", "—"); set("ag-days", "—"); set("ag-next", "—"); set("ag-zodiac", "—");
    document.getElementById("ag-note").textContent = "";
  }
  function update() {
    var v = input.value;
    if (!v) { clear(); return; }
    var parts = v.split("-");
    var birth = new Date(Number(parts[0]), Number(parts[1]) - 1, Number(parts[2]));
    var today = midnight(new Date());
    if (birth > today) {
      clear();
      document.getElementById("ag-note").textContent = JA ? "生年月日が未来の日付になっています。" : "That birthdate is in the future.";
      return;
    }
    var years = today.getFullYear() - birth.getFullYear();
    var anchor = birthdayInYear(birth, birth.getFullYear() + years);
    if (anchor > today) {
      years -= 1;
      anchor = birthdayInYear(birth, birth.getFullYear() + years);
    }
    var months = 0;
    var cursor = new Date(anchor.getFullYear(), anchor.getMonth(), anchor.getDate());
    while (months < 11) {
      var trial = new Date(cursor.getFullYear(), cursor.getMonth() + 1, cursor.getDate());
      if (trial.getDate() !== cursor.getDate()) {
        trial = new Date(cursor.getFullYear(), cursor.getMonth() + 2, 0);
      }
      if (trial > today) { break; }
      cursor = trial;
      months += 1;
    }
    var days = Math.round((today - cursor) / DAY);
    var totalDays = Math.round((today - birth) / DAY);
    var next = birthdayInYear(birth, today.getFullYear());
    if (next < today) { next = birthdayInYear(birth, today.getFullYear() + 1); }
    var until = Math.round((next - today) / DAY);
    var m = birth.getMonth(), d = birth.getDate();
    var zi = d <= cutoffs[m] ? m : m + 1;
    if (JA) {
      set("ag-age", years + "歳 " + months + "か月 " + days + "日");
      set("ag-days", fmt(totalDays) + " 日");
      set("ag-next", until === 0 ? "今日が誕生日！" : "あと " + fmt(until) + " 日");
      set("ag-zodiac", zodiacJa[zi]);
      var wd = ["日", "月", "火", "水", "木", "金", "土"][next.getDay()];
      document.getElementById("ag-note").textContent =
        "次の誕生日は " + next.getFullYear() + "年" + (next.getMonth() + 1) + "月" + next.getDate() + "日（" + wd + "）で、" + (next.getFullYear() - birth.getFullYear()) + "歳になります。";
    } else {
      set("ag-age", years + "y " + months + "m " + days + "d");
      set("ag-days", fmt(totalDays));
      set("ag-next", until === 0 ? "Today!" : fmt(until) + (until === 1 ? " day" : " days"));
      set("ag-zodiac", zodiacEn[zi]);
      var wde = ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"][next.getDay()];
      var mons = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];
      document.getElementById("ag-note").textContent =
        "Next birthday: " + wde + ", " + mons[next.getMonth()] + " " + next.getDate() + ", " + next.getFullYear() + " (turning " + (next.getFullYear() - birth.getFullYear()) + ").";
    }
  }
  input.addEventListener("input", update);
  input.addEventListener("change", update);
  update();
})();
</script>
</div></section>`;
  }
};
