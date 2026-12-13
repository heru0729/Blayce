export default {
  slug: "eto-calculator",
  section: "tools",
  title: { en: "Zodiac (Eto) Calculator — BLAYCE Tools", ja: "干支計算 — BLAYCE ツール集" },
  desc: {
    en: "Find the Chinese zodiac animal (eto) and the full sexagenary sign for any birth year, with an age quick-reference table and traditional yakudoshi (unlucky years).",
    ja: "生まれた年から干支と十干十二支を表示します。年齢早見表と、厄年（前厄・本厄・後厄）の目安もあわせて確認できます。"
  },
  card: {
    en: "Zodiac animal and sexagenary sign by birth year, plus age table and yakudoshi.",
    ja: "生年から干支・十干十二支を表示。年齢早見表と厄年つき。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.et-wrap{max-width:860px;margin:0 auto;color:#1f2937}
.et-back{color:#0284c7;text-decoration:none;font-size:14px}
.et-panel{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:18px;margin:18px 0}
.et-row{display:flex;flex-wrap:wrap;gap:14px;align-items:flex-end}
.et-field{flex:1 1 180px}
.et-field label{display:block;color:#6b7280;font-size:14px;margin-bottom:8px}
.et-input{width:100%;box-sizing:border-box;min-height:44px;padding:10px 14px;border-radius:10px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px}
.et-input:focus{outline:2px solid #2563eb;outline-offset:2px}
.et-seg{display:flex;gap:8px}
.et-seg button{min-height:44px;padding:10px 18px;border-radius:10px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:15px;cursor:pointer}
.et-seg button[aria-pressed="true"]{background:#2563eb;border-color:#2563eb;color:#ffffff}
.et-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:12px;margin:18px 0}
.et-stat{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:14px}
.et-stat b{display:block;font-size:24px;color:#2563eb;font-variant-numeric:tabular-nums;word-break:break-all}
.et-stat span{color:#6b7280;font-size:13px}
.et-note{color:#6b7280;font-size:14px;line-height:1.8}
.et-table{width:100%;border-collapse:collapse;margin:14px 0;font-size:15px;background:#ffffff}
.et-table th,.et-table td{border:1px solid #e5e7eb;padding:8px 12px;text-align:left}
.et-table th{background:#f9fafb;color:#1f2937}
.et-table tr.et-now td{background:#eff6ff;font-weight:700}
.et-how{margin-top:36px;line-height:1.9;color:#374151}
.et-how h2{color:#1f2937}
</style>
<div class="et-wrap">
<a class="et-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "干支計算" : "Zodiac (Eto) Calculator"}</h1>
<p class="lead">${ja ? "生まれた年を入れると、干支と十干十二支、年齢早見表、厄年の目安を表示します。" : "Enter a birth year to see the zodiac animal (eto), the full sexagenary sign, an age quick-reference table, and traditional yakudoshi years."}</p>
<div class="et-panel">
<div class="et-row">
<div class="et-field">
<label for="et-year">${ja ? "生まれた年（西暦）" : "Birth year"}</label>
<input type="number" id="et-year" class="et-input" inputmode="numeric" min="1900" max="2100" value="2000">
</div>
<div class="et-field">
<label>${ja ? "厄年の判定" : "Yakudoshi for"}</label>
<div class="et-seg">
<button type="button" id="et-sex-m" aria-pressed="true">${ja ? "男性" : "Men"}</button>
<button type="button" id="et-sex-f" aria-pressed="false">${ja ? "女性" : "Women"}</button>
</div>
</div>
</div>
</div>
<div class="et-grid">
<div class="et-stat"><b id="et-eto">—</b><span>${ja ? "干支" : "Zodiac animal"}</span></div>
<div class="et-stat"><b id="et-kanshi">—</b><span>${ja ? "十干十二支" : "Sexagenary sign"}</span></div>
<div class="et-stat"><b id="et-yaku">—</b><span id="et-yaku-label">${ja ? "今年の厄年判定（数え年）" : "Yakudoshi this year (kazoe age)"}</span></div>
</div>
<h2 style="font-size:18px">${ja ? "年齢早見表" : "Age quick-reference"}</h2>
<table class="et-table">
<thead><tr><th>${ja ? "西暦" : "Year"}</th><th>${ja ? "干支" : "Eto"}</th><th>${ja ? "満年齢（その年に迎える年齢）" : "Age turned that year"}</th><th>${ja ? "数え年" : "Kazoe age"}</th></tr></thead>
<tbody id="et-rows"></tbody>
</table>
<p class="et-note" id="et-note"></p>
<div class="et-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>生まれた年を入力すると、その年の干支（子・丑・寅…）と、十干と組み合わせた十干十二支（甲子・乙丑…）を表示します。干支は12年、十干十二支は60年で一巡します（還暦は生まれた年の十干十二支に戻る年です）。</p>
<ul>
<li>年齢早見表は、入力した生年をもとに前後の年の満年齢と数え年を表示します。数え年は生まれた年を1歳とし、正月に1つ増える数え方です。</li>
<li>厄年は慣習的なもので、一般に男性は数え年25歳・42歳・61歳、女性は19歳・33歳・37歳・61歳が本厄とされ、その前後が前厄・後厄です。地域や神社によって扱いが異なる場合があります。</li>
<li>干支の切り替わりは本来立春（2月4日ごろ）とする考え方もありますが、このツールでは西暦の年で判定しています。1月・2月生まれの方はご注意ください。</li>
<li>入力した年はブラウザの中だけで処理され、サーバーへ送信されることは一切ありません。</li>
</ul>` : `
<p>Enter a birth year to see its zodiac animal (eto: Rat, Ox, Tiger, …) and the full sexagenary sign combining the ten heavenly stems with the twelve branches. The animal cycle repeats every 12 years; the full sign every 60 years (the 60th birthday, kanreki, returns to the birth sign).</p>
<ul>
<li>The table shows, for years around the current one, the age turned that year and the traditional kazoe age (1 at birth, increasing each New Year).</li>
<li>Yakudoshi (unlucky years) are a folk custom: hon-yaku at kazoe ages 25, 42 and 61 for men, and 19, 33, 37 and 61 for women, flanked by mae-yaku and ato-yaku. Practices vary by region and shrine.</li>
<li>Traditionally the zodiac year may turn at Risshun (around February 4); this tool uses the calendar year, so January/February births may differ by custom.</li>
<li>The year you enter is processed only inside your browser and is never sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var sex = "m";
  var yearEl = document.getElementById("et-year");
  var animalsJa = ["子（ね）", "丑（うし）", "寅（とら）", "卯（う）", "辰（たつ）", "巳（み）", "午（うま）", "未（ひつじ）", "申（さる）", "酉（とり）", "戌（いぬ）", "亥（い）"];
  var animalsEn = ["Rat", "Ox", "Tiger", "Rabbit", "Dragon", "Snake", "Horse", "Goat", "Monkey", "Rooster", "Dog", "Pig"];
  var branches = ["子", "丑", "寅", "卯", "辰", "巳", "午", "未", "申", "酉", "戌", "亥"];
  var stems = ["甲", "乙", "丙", "丁", "戊", "己", "庚", "辛", "壬", "癸"];
  function mod(n, m) { return ((n % m) + m) % m; }
  function etoIndex(year) { return mod(year - 2020, 12); }
  function kanshi(year) {
    var i = mod(year - 1984, 60);
    return stems[i % 10] + branches[i % 12];
  }
  function yakuFor(kazoe) {
    var hon = sex === "m" ? [25, 42, 61] : [19, 33, 37, 61];
    for (var i = 0; i < hon.length; i++) {
      if (kazoe === hon[i]) { return JA ? "本厄" : "Hon-yaku (main)"; }
      if (kazoe === hon[i] - 1) { return JA ? "前厄" : "Mae-yaku (before)"; }
      if (kazoe === hon[i] + 1) { return JA ? "後厄" : "Ato-yaku (after)"; }
    }
    return JA ? "厄年ではありません" : "Not a yakudoshi year";
  }
  function set(id, text) { document.getElementById(id).textContent = text; }
  function update() {
    var birth = parseInt(yearEl.value, 10);
    var rows = document.getElementById("et-rows");
    if (!isFinite(birth) || birth < 1900 || birth > 2100) {
      set("et-eto", "—"); set("et-kanshi", "—"); set("et-yaku", "—");
      rows.innerHTML = "";
      document.getElementById("et-note").textContent = "";
      return;
    }
    var idx = etoIndex(birth);
    set("et-eto", JA ? animalsJa[idx] : animalsEn[idx] + " (" + branches[idx] + ")");
    set("et-kanshi", kanshi(birth));
    var now = new Date().getFullYear();
    var kazoeNow = now - birth + 1;
    set("et-yaku", yakuFor(kazoeNow));
    var html = "";
    for (var y = now - 2; y <= now + 5; y++) {
      var age = y - birth;
      var kazoe = age + 1;
      html += "<tr" + (y === now ? " class=\\"et-now\\"" : "") + "><td>" + y + (JA ? "年" : "") + "</td><td>" +
        (JA ? animalsJa[etoIndex(y)] : animalsEn[etoIndex(y)]) + "</td><td>" +
        (age < 0 ? "—" : age + (JA ? "歳" : "")) + "</td><td>" +
        (kazoe < 1 ? "—" : kazoe + (JA ? "歳" : "")) + "</td></tr>";
    }
    rows.innerHTML = html;
    var hon = sex === "m" ? [25, 42, 61] : [19, 33, 37, 61];
    var honYears = hon.map(function (a) { return birth + a - 1; });
    document.getElementById("et-note").textContent = JA
      ? (sex === "m" ? "男性" : "女性") + "の本厄は数え年" + hon.join("・") + "歳で、" + birth + "年生まれの場合は" + honYears.join("年・") + "年が本厄の年です（前後1年が前厄・後厄）。"
      : "Hon-yaku kazoe ages for " + (sex === "m" ? "men" : "women") + " are " + hon.join(", ") + "; for someone born in " + birth + " those fall in " + honYears.join(", ") + " (with mae-yaku and ato-yaku in the adjacent years).";
  }
  function bindSex(id, value) {
    document.getElementById(id).addEventListener("click", function () {
      sex = value;
      document.getElementById("et-sex-m").setAttribute("aria-pressed", sex === "m" ? "true" : "false");
      document.getElementById("et-sex-f").setAttribute("aria-pressed", sex === "f" ? "true" : "false");
      update();
    });
  }
  bindSex("et-sex-m", "m");
  bindSex("et-sex-f", "f");
  yearEl.addEventListener("input", update);
  update();
})();
</script>
</div></section>`;
  }
};
