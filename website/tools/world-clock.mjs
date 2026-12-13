export default {
  slug: "world-clock",
  section: "tools",
  title: { en: "World Clock — BLAYCE Tools", ja: "世界時計 — BLAYCE ツール集" },
  desc: {
    en: "See the current time in Tokyo, Seoul, Beijing, Singapore, Sydney, Dubai, London, Paris, New York, Los Angeles, Honolulu and UTC, updated every second.",
    ja: "東京・ソウル・北京・シンガポール・シドニー・ドバイ・ロンドン・パリ・ニューヨーク・ロサンゼルス・ホノルル・UTCの現在時刻を1秒ごとに更新して表示します。"
  },
  card: {
    en: "Current time in 12 major cities and UTC, updating every second.",
    ja: "世界の主要都市12か所とUTCの現在時刻をリアルタイム表示します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.wc-wrap{max-width:860px;margin:0 auto}
.wc-back{color:#0284c7;text-decoration:none;font-size:14px}
.wc-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(190px,1fr));gap:12px;margin:18px 0}
.wc-city{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:14px}
.wc-city b{display:block;font-size:26px;color:#0284c7;font-variant-numeric:tabular-nums}
.wc-city .wc-name{color:#1f2937;font-size:15px;font-weight:600}
.wc-city .wc-date{color:#6b7280;font-size:13px}
.wc-note{color:#6b7280;font-size:14px;line-height:1.8}
.wc-how{margin-top:36px;line-height:1.9;color:#374151}
.wc-how h2{color:#1f2937}
</style>
<div class="wc-wrap">
<a class="wc-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "世界時計" : "World Clock"}</h1>
<p class="lead">${ja ? "世界の主要都市の現在時刻を、1秒ごとに更新して表示します。海外との会議や旅行の時差確認にどうぞ。" : "The current time in major cities around the world, updated every second — handy for meetings and travel across time zones."}</p>
<div class="wc-grid" id="wc-grid"></div>
<p class="wc-note">${ja ? "時刻はお使いの端末の時計をもとに、各都市のタイムゾーン（夏時間を含む）で表示しています。" : "Times are based on your device clock and shown in each city's time zone, including daylight saving time."}</p>
<div class="wc-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>ページを開くだけで、東京をはじめとする12都市とUTC（協定世界時）の現在時刻と日付が表示されます。表示は1秒ごとに自動で更新されるので、時差を気にしながらそのまま時計として使えます。</p>
<ul>
<li>ロンドン・パリ・ニューヨークなど夏時間を採用している都市は、時期によって時差が1時間変わります。この時計は夏時間を自動で反映します。</li>
<li>日付が日本と違う都市は、カード内の日付で確認できます。日付変更線をまたぐホノルルなどは日本より1日遅れていることがあります。</li>
<li>計算はすべてブラウザの中で行われ、サーバーへ送信されることはありません。</li>
</ul>` : `
<p>Just open the page to see the current time and date in 12 cities plus UTC (Coordinated Universal Time). The display updates every second, so you can leave it open as a live clock.</p>
<ul>
<li>Cities that observe daylight saving time, such as London, Paris and New York, shift by one hour depending on the season. This clock applies DST automatically.</li>
<li>Check the date on each card — cities across the date line, like Honolulu, may be a day behind Tokyo.</li>
<li>Everything is calculated inside your browser; nothing is sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var cities = [
    { tz: "Asia/Tokyo", ja: "東京", en: "Tokyo" },
    { tz: "Asia/Seoul", ja: "ソウル", en: "Seoul" },
    { tz: "Asia/Shanghai", ja: "北京", en: "Beijing" },
    { tz: "Asia/Singapore", ja: "シンガポール", en: "Singapore" },
    { tz: "Australia/Sydney", ja: "シドニー", en: "Sydney" },
    { tz: "Asia/Dubai", ja: "ドバイ", en: "Dubai" },
    { tz: "Europe/London", ja: "ロンドン", en: "London" },
    { tz: "Europe/Paris", ja: "パリ", en: "Paris" },
    { tz: "America/New_York", ja: "ニューヨーク", en: "New York" },
    { tz: "America/Los_Angeles", ja: "ロサンゼルス", en: "Los Angeles" },
    { tz: "Pacific/Honolulu", ja: "ホノルル", en: "Honolulu" },
    { tz: "UTC", ja: "UTC（協定世界時）", en: "UTC" }
  ];
  var grid = document.getElementById("wc-grid");
  var cards = cities.map(function (c) {
    var div = document.createElement("div");
    div.className = "wc-city";
    var name = document.createElement("span");
    name.className = "wc-name";
    name.textContent = JA ? c.ja : c.en;
    var time = document.createElement("b");
    time.textContent = "--:--:--";
    var date = document.createElement("span");
    date.className = "wc-date";
    div.appendChild(name);
    div.appendChild(time);
    div.appendChild(date);
    grid.appendChild(div);
    return {
      time: time,
      date: date,
      timeFmt: new Intl.DateTimeFormat(JA ? "ja-JP" : "en-GB", {
        timeZone: c.tz, hour: "2-digit", minute: "2-digit", second: "2-digit", hour12: false
      }),
      dateFmt: new Intl.DateTimeFormat(JA ? "ja-JP" : "en-US", {
        timeZone: c.tz, month: "short", day: "numeric", weekday: "short"
      })
    };
  });
  function update() {
    var now = new Date();
    cards.forEach(function (card) {
      card.time.textContent = card.timeFmt.format(now);
      card.date.textContent = card.dateFmt.format(now);
    });
  }
  update();
  setInterval(update, 1000);
})();
</script>
</div></section>`;
  }
};
