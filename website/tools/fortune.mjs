export default {
  slug: "fortune",
  section: "tools",
  title: { en: "Fortune Draw (Omikuji) — BLAYCE Tools", ja: "おみくじ — BLAYCE ツール集" },
  desc: {
    en: "Draw a Japanese omikuji fortune in your browser, from great blessing to bad luck, with fortunes for wishes, work, love and health. Everything runs in your browser.",
    ja: "ブラウザで引けるおみくじです。大吉から凶まで、願事・仕事・恋愛・健康の運勢付き。処理はすべてブラウザ内で完結します。"
  },
  card: { en: "Draw an omikuji fortune with category readings.", ja: "大吉から凶まで。項目別の運勢付きおみくじ。" },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.fo-wrap{max-width:620px;margin:0 auto}.fo-back{color:#0284c7;text-decoration:none;font-size:14px}
.fo-panel{background:#fff;border:1px solid #e5e7eb;border-radius:16px;padding:28px 20px;margin:18px 0;text-align:center}
.fo-box{width:120px;height:150px;margin:0 auto 20px;border:3px solid #b45309;border-radius:14px;background:#fffbeb;display:flex;align-items:center;justify-content:center;font-size:44px;color:#92400e}
.fo-box.shaking{animation:fo-shake .12s infinite}
@keyframes fo-shake{0%{transform:rotate(-3deg)}50%{transform:rotate(3deg)}100%{transform:rotate(-3deg)}}
.fo-btn{min-height:52px;padding:14px 36px;border-radius:10px;border:1px solid #f59e0b;background:#fef3c7;color:#92400e;font-size:18px;font-weight:700;cursor:pointer}
.fo-btn:hover{background:#fde68a}.fo-btn:disabled{opacity:.4;cursor:default}
.fo-result{display:none;margin-top:24px;border:2px solid #f59e0b;border-radius:14px;padding:22px 18px;background:#fffbeb;text-align:left}
.fo-rank{font-size:44px;font-weight:800;color:#b45309;text-align:center;margin:0 0 8px}
.fo-message{text-align:center;color:#374151;line-height:1.9;margin:0 0 16px}
.fo-table{width:100%;border-collapse:collapse}
.fo-table th,.fo-table td{border-top:1px solid #fde68a;padding:10px 8px;text-align:left;color:#374151}
.fo-table th{width:110px;color:#92400e}
.fo-note{color:#6b7280;font-size:14px;line-height:1.8}
.fo-how{margin-top:36px;line-height:1.9;color:#374151}.fo-how h2{color:#1f2937}
</style>
<div class="fo-wrap">
<a class="fo-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "おみくじ" : "Fortune Draw (Omikuji)"}</h1>
<p class="lead">${ja ? "今日の運勢を引いてみましょう。願事・仕事・恋愛・健康の項目別運勢も出ます。" : "Draw today's fortune, with readings for wishes, work, love and health."}</p>
<div class="fo-panel">
<div class="fo-box" id="fo-box">籤</div>
<button type="button" class="fo-btn" id="fo-draw">${ja ? "おみくじを引く" : "Draw a fortune"}</button>
<div class="fo-result" id="fo-result"></div>
</div>
<p class="fo-note">${ja ? "おみくじは娯楽です。大事な判断は自分で決めましょう。引き直しは何回でもできますが、最初の一回が今日の運勢です。" : "This is for entertainment. Make important decisions yourself. You can redraw, but the first draw is today's fortune."}</p>
<div class="fo-how"><h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `<p>「おみくじを引く」を押すと、筒が揺れて結果が表示されます。大吉・吉・中吉・小吉・末吉・凶のいずれかと、項目別の運勢が出ます。</p>
<ul><li>凶が出ても大丈夫。おみくじは「気をつけよう」という合図です。</li>
<li>朝の占いや、友達と比べ合う遊びにどうぞ。</li></ul>`
: `<p>Press the button and the box shakes before revealing your fortune: from Great Blessing down to Bad Luck, with category readings.</p>
<ul><li>Even Bad Luck is just a reminder to take care.</li>
<li>Try it as a morning ritual or compare with friends.</li></ul>`}
</div></div>
<script>
(function () {
  var JA = ${ja};
  var RANKS = JA ? [
    { name: "大吉", weight: 12, message: "何をやってもうまくいく一日。新しいことに挑戦するなら今日です。" },
    { name: "吉", weight: 24, message: "穏やかに良い一日。計画通りに進めれば実りがあります。" },
    { name: "中吉", weight: 22, message: "まずまずの運勢。小さな幸運を見逃さないように。" },
    { name: "小吉", weight: 18, message: "控えめな運勢。焦らず一歩ずつ進みましょう。" },
    { name: "末吉", weight: 14, message: "今は我慢のとき。後半に運気が上がってきます。" },
    { name: "凶", weight: 10, message: "今日は慎重に。無理をせず、早めに休むのが吉です。" }
  ] : [
    { name: "Great Blessing", weight: 12, message: "Everything goes your way today. A perfect day to try something new." },
    { name: "Blessing", weight: 24, message: "A calm, good day. Stick to your plan and it will pay off." },
    { name: "Middle Blessing", weight: 22, message: "Decent luck. Keep an eye out for small wins." },
    { name: "Small Blessing", weight: 18, message: "Modest luck. Take things one step at a time." },
    { name: "Future Blessing", weight: 14, message: "Patience for now; your luck rises later." },
    { name: "Bad Luck", weight: 10, message: "Be careful today. Do not push it, and rest early." }
  ];
  var CATEGORIES = JA ? [
    ["願事", ["叶うでしょう", "努力次第で叶います", "時間がかかります", "今は控えめに"]],
    ["仕事", ["順調に進みます", "協力者が現れます", "確認を怠らないで", "無理な残業は避けて"]],
    ["恋愛", ["良い出会いがあります", "素直な気持ちが伝わります", "焦りは禁物です", "相手の話を聞いて"]],
    ["健康", ["絶好調です", "軽い運動がおすすめ", "睡眠をしっかりと", "冷えに注意して"]]
  ] : [
    ["Wishes", ["They will come true", "Effort will be rewarded", "It will take time", "Hold back for now"]],
    ["Work", ["Smooth progress ahead", "A helper will appear", "Double-check everything", "Avoid overworking"]],
    ["Love", ["A good meeting awaits", "Honesty will reach them", "Do not rush", "Listen to your partner"]],
    ["Health", ["In great shape", "Light exercise helps", "Get enough sleep", "Watch out for chills"]]
  ];
  var box = document.getElementById("fo-box");
  var drawBtn = document.getElementById("fo-draw");
  var result = document.getElementById("fo-result");
  function pickRank() {
    var total = RANKS.reduce(function (a, r) { return a + r.weight; }, 0);
    var roll = Math.random() * total;
    for (var i = 0; i < RANKS.length; i++) {
      roll -= RANKS[i].weight;
      if (roll < 0) return i;
    }
    return RANKS.length - 1;
  }
  function draw() {
    drawBtn.disabled = true;
    result.style.display = "none";
    box.classList.add("shaking");
    setTimeout(function () {
      box.classList.remove("shaking");
      var rankIndex = pickRank();
      var rank = RANKS[rankIndex];
      box.textContent = JA ? rank.name : "籤";
      result.innerHTML = "";
      var rankEl = document.createElement("p");
      rankEl.className = "fo-rank"; rankEl.textContent = rank.name;
      result.appendChild(rankEl);
      var msgEl = document.createElement("p");
      msgEl.className = "fo-message"; msgEl.textContent = rank.message;
      result.appendChild(msgEl);
      var table = document.createElement("table");
      table.className = "fo-table";
      CATEGORIES.forEach(function (cat) {
        var tr = document.createElement("tr");
        var th = document.createElement("th"); th.textContent = cat[0];
        var td = document.createElement("td");
        var level = Math.min(3, Math.max(0, Math.round(rankIndex * 3 / (RANKS.length - 1)) + (Math.random() < 0.3 ? 1 : 0) - (Math.random() < 0.3 ? 1 : 0)));
        td.textContent = cat[1][level];
        tr.appendChild(th); tr.appendChild(td);
        table.appendChild(tr);
      });
      result.appendChild(table);
      result.style.display = "block";
      drawBtn.disabled = false;
      drawBtn.textContent = JA ? "もう一度引く" : "Draw again";
    }, 900);
  }
  drawBtn.addEventListener("click", draw);
})();
</script>
</div></section>`;
  }
};
