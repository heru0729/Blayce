export default {
  slug: "tip-calculator",
  section: "tools",
  title: { en: "Bill Splitter & Tip Calculator — BLAYCE Tools", ja: "割り勘計算 — BLAYCE ツール集" },
  desc: {
    en: "Split a bill evenly with rounding to 1, 10 or 100 yen, adjust the organizer's share, or add a tip percentage before splitting.",
    ja: "合計金額と人数から1人あたりの割り勘額を計算します。1円・10円・100円単位の丸め、幹事の多め・少なめ調整、チップ計算にも対応。"
  },
  card: {
    en: "Split the bill with rounding, organizer adjustment and tip options.",
    ja: "丸め・幹事調整・チップ対応の割り勘計算です。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.tp-wrap{max-width:860px;margin:0 auto}
.tp-back{color:#0284c7;text-decoration:none;font-size:14px}
.tp-panel{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:18px;margin:18px 0}
.tp-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:14px}
.tp-panel label{display:block;color:#6b7280;font-size:14px;margin-bottom:8px}
.tp-input{box-sizing:border-box;width:100%;min-height:44px;padding:10px 14px;border-radius:10px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px;color-scheme:light}
.tp-input:focus{outline:2px solid #2563eb;outline-offset:2px}
.tp-stats{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:12px;margin:18px 0}
.tp-stat{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:14px}
.tp-stat b{display:block;font-size:24px;color:#0284c7;font-variant-numeric:tabular-nums;word-break:break-all}
.tp-stat span{color:#6b7280;font-size:13px}
.tp-note{color:#6b7280;font-size:14px;line-height:1.8}
.tp-how{margin-top:36px;line-height:1.9;color:#374151}
.tp-how h2{color:#1f2937}
</style>
<div class="tp-wrap">
<a class="tp-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "割り勘計算" : "Bill Splitter & Tip Calculator"}</h1>
<p class="lead">${ja ? "合計金額と人数を入れるだけで、1人あたりの金額が分かります。丸め単位や幹事の負担調整にも対応しています。" : "Enter the total and the number of people to get each person's share, with rounding, organizer adjustment and tip options."}</p>
<div class="tp-panel">
<div class="tp-grid">
<div>
<label for="tp-total">${ja ? "合計金額（円）" : "Bill total"}</label>
<input type="number" id="tp-total" class="tp-input" min="0" value="10000">
</div>
<div>
<label for="tp-people">${ja ? "人数" : "People"}</label>
<input type="number" id="tp-people" class="tp-input" min="1" max="999" value="4">
</div>
<div>
<label for="tp-tip">${ja ? "チップ（%）" : "Tip (%)"}</label>
<input type="number" id="tp-tip" class="tp-input" min="0" max="100" value="0">
</div>
<div>
<label for="tp-round">${ja ? "丸め単位" : "Round each share to"}</label>
<select id="tp-round" class="tp-input">
<option value="1">1${ja ? "円" : ""}</option>
<option value="10" selected>10${ja ? "円" : ""}</option>
<option value="100">100${ja ? "円" : ""}</option>
<option value="500">500${ja ? "円" : ""}</option>
<option value="1000">1000${ja ? "円" : ""}</option>
</select>
</div>
<div>
<label for="tp-organizer">${ja ? "幹事の調整" : "Organizer adjustment"}</label>
<select id="tp-organizer" class="tp-input">
<option value="0">${ja ? "なし（全員同じ）" : "None (everyone equal)"}</option>
<option value="more">${ja ? "幹事が多めに払う" : "Organizer pays more"}</option>
<option value="less">${ja ? "幹事が少なめに払う" : "Organizer pays less"}</option>
</select>
</div>
</div>
</div>
<div class="tp-stats">
<div class="tp-stat"><b id="tp-per">—</b><span>${ja ? "1人あたり" : "Per person"}</span></div>
<div class="tp-stat"><b id="tp-org">—</b><span>${ja ? "幹事の負担" : "Organizer pays"}</span></div>
<div class="tp-stat"><b id="tp-collected">—</b><span>${ja ? "集まる合計" : "Total collected"}</span></div>
<div class="tp-stat"><b id="tp-diff">—</b><span>${ja ? "差額（余り／不足）" : "Difference"}</span></div>
</div>
<p class="tp-note" id="tp-note"></p>
<div class="tp-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>合計金額と人数を入力すると、1人あたりの金額がその場で計算されます。飲み会やランチの割り勘で、小銭を避けたいときは丸め単位を100円や500円にすると集金が楽になります。</p>
<ul>
<li>丸めは切り上げで計算します。集まった合計が会計より多くなった分は「差額」に表示されるので、幹事の取り分や次回の繰り越しにどうぞ。</li>
<li>「幹事が多め／少なめ」を選ぶと、他のメンバーは丸めた金額のまま、端数分を幹事が負担・調整する形で計算します。</li>
<li>海外ではチップ（%）を入れてから割ると、チップ込みの1人あたりが分かります。</li>
<li>入力した内容はブラウザの中だけで処理され、サーバーへ送信されることはありません。</li>
</ul>` : `
<p>Enter the bill total and number of people and each share is calculated instantly. Rounding each share up to the nearest 100 or 500 makes collecting cash much easier.</p>
<ul>
<li>Shares are rounded up. Any extra collected beyond the bill is shown as the difference.</li>
<li>With the organizer adjustment, everyone else pays the rounded share and the organizer absorbs the remainder — paying more or less than the others.</li>
<li>Add a tip percentage to split the bill including tip.</li>
<li>Everything is processed inside your browser and never sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var totalEl = document.getElementById("tp-total");
  var peopleEl = document.getElementById("tp-people");
  var tipEl = document.getElementById("tp-tip");
  var roundEl = document.getElementById("tp-round");
  var orgEl = document.getElementById("tp-organizer");
  function fmt(n) {
    var s = Math.round(n).toLocaleString(JA ? "ja-JP" : "en-US");
    return JA ? s + " 円" : s;
  }
  function set(id, text) { document.getElementById(id).textContent = text; }
  function update() {
    var total = Number(totalEl.value);
    var people = Math.floor(Number(peopleEl.value));
    var tip = Number(tipEl.value);
    var unit = Number(roundEl.value);
    if (!(total > 0) || !(people >= 1)) {
      set("tp-per", "—"); set("tp-org", "—"); set("tp-collected", "—"); set("tp-diff", "—");
      document.getElementById("tp-note").textContent = "";
      return;
    }
    if (!(tip >= 0)) { tip = 0; }
    var grand = total * (1 + tip / 100);
    var exact = grand / people;
    var per = Math.ceil(exact / unit) * unit;
    var org = per;
    var collected;
    if (orgEl.value === "more" || orgEl.value === "less") {
      var others = people - 1;
      var otherPer = orgEl.value === "more"
        ? Math.floor(exact / unit) * unit
        : Math.ceil(exact / unit) * unit;
      if (orgEl.value === "more" && otherPer === 0) { otherPer = unit; }
      org = grand - otherPer * others;
      if (org < 0) { org = 0; }
      per = otherPer;
      collected = per * others + org;
      set("tp-per", fmt(per));
      set("tp-org", fmt(org));
    } else {
      collected = per * people;
      set("tp-per", fmt(per));
      set("tp-org", fmt(per));
    }
    var diff = collected - grand;
    set("tp-collected", fmt(collected));
    set("tp-diff", (diff > 0 ? "+" : "") + fmt(diff));
    var note = "";
    if (tip > 0) {
      note = JA
        ? "チップ込みの合計は " + fmt(grand) + " です。"
        : "Total including tip: " + fmt(grand) + ".";
    }
    if (orgEl.value !== "0" && people === 1) {
      note += JA ? " 1人の場合は幹事調整は意味を持ちません。" : " Organizer adjustment needs at least 2 people.";
    }
    document.getElementById("tp-note").textContent = note;
  }
  [totalEl, peopleEl, tipEl].forEach(function (el) {
    el.addEventListener("input", update);
  });
  [roundEl, orgEl].forEach(function (el) {
    el.addEventListener("change", update);
  });
  update();
})();
</script>
</div></section>`;
  }
};
