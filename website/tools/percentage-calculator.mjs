export default {
  slug: "percentage-calculator",
  section: "tools",
  title: { en: "Percentage Calculator — BLAYCE Tools", ja: "パーセント計算 — BLAYCE ツール集" },
  desc: {
    en: "Calculate X% of Y, what percent X is of Y, and percent increase or decrease between two values. Instant results in your browser.",
    ja: "「YのX%はいくつ？」「XはYの何%？」「増減率は何%？」をその場で計算します。割引や前年比の確認にどうぞ。"
  },
  card: {
    en: "X% of Y, X as a percent of Y, and percent change.",
    ja: "○%はいくつ・何%にあたるか・増減率を計算します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.pc-wrap{max-width:860px;margin:0 auto}
.pc-back{color:#56e1e9;text-decoration:none;font-size:14px}
.pc-panel{background:rgba(17,22,38,.74);border:1px solid rgba(150,160,181,.25);border-radius:12px;padding:18px;margin:18px 0}
.pc-panel h2{margin:0 0 14px;font-size:19px;color:#eef2ff}
.pc-row{display:flex;gap:10px;flex-wrap:wrap;align-items:center;font-size:16px;color:#dbe2f5}
.pc-input{box-sizing:border-box;width:150px;min-height:44px;padding:10px 14px;border-radius:10px;border:1px solid rgba(150,160,181,.35);background:#0a0d16;color:#eef2ff;font-size:16px;font-variant-numeric:tabular-nums}
.pc-input:focus{outline:2px solid #7c8cff;outline-offset:2px}
.pc-result{margin-top:14px;font-size:22px;color:#56e1e9;font-variant-numeric:tabular-nums;min-height:32px;word-break:break-all}
.pc-how{margin-top:36px;line-height:1.9;color:#dbe2f5}
.pc-how h2{color:#eef2ff}
</style>
<div class="pc-wrap">
<a class="pc-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "パーセント計算" : "Percentage Calculator"}</h1>
<p class="lead">${ja ? "割引額、割合、増減率——パーセントまわりの計算をまとめてその場で。" : "Discounts, shares and growth rates — every common percentage calculation in one place."}</p>
<div class="pc-panel">
<h2>${ja ? "○%はいくつ？" : "What is X% of Y?"}</h2>
<div class="pc-row">
<input type="number" id="pc-a1" class="pc-input" value="20" step="any" aria-label="${ja ? "パーセント" : "Percent"}"><span>%</span>
<span>${ja ? "of" : "of"}</span>
<input type="number" id="pc-a2" class="pc-input" value="5000" step="any" aria-label="${ja ? "元の数" : "Base value"}">
</div>
<div class="pc-result" id="pc-a-result">—</div>
</div>
<div class="pc-panel">
<h2>${ja ? "何%にあたる？" : "X is what percent of Y?"}</h2>
<div class="pc-row">
<input type="number" id="pc-b1" class="pc-input" value="30" step="any" aria-label="${ja ? "部分の数" : "Part"}">
<span>${ja ? "は" : "is what % of"}</span>
<input type="number" id="pc-b2" class="pc-input" value="120" step="any" aria-label="${ja ? "全体の数" : "Whole"}">
<span>${ja ? "の何%？" : ""}</span>
</div>
<div class="pc-result" id="pc-b-result">—</div>
</div>
<div class="pc-panel">
<h2>${ja ? "増減率（変化率）" : "Percent change"}</h2>
<div class="pc-row">
<span>${ja ? "変化前" : "From"}</span>
<input type="number" id="pc-c1" class="pc-input" value="100" step="any" aria-label="${ja ? "変化前の値" : "Old value"}">
<span>→</span>
<span>${ja ? "変化後" : "To"}</span>
<input type="number" id="pc-c2" class="pc-input" value="120" step="any" aria-label="${ja ? "変化後の値" : "New value"}">
</div>
<div class="pc-result" id="pc-c-result">—</div>
</div>
<div class="pc-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>3つの計算を用意しています。数値を入れると結果がその場で更新されます。</p>
<ul>
<li>「○%はいくつ？」は、5,000円の20%オフでいくら引かれるか、といった割引計算に。</li>
<li>「何%にあたる？」は、テストの正答率や達成率の計算に。</li>
<li>「増減率」は、前年比・前月比のような変化の割合に。増えた場合はプラス、減った場合はマイナスで表示します。</li>
<li>計算はすべてブラウザの中で行われ、入力値がサーバーへ送信されることはありません。</li>
</ul>` : `
<p>Three calculators in one page; results update as you type.</p>
<ul>
<li>"What is X% of Y?" is for discounts and portions — for example 20% off 5,000.</li>
<li>"X is what percent of Y?" is for scores and completion rates.</li>
<li>"Percent change" is for growth or decline versus a previous value, shown positive for increases and negative for decreases.</li>
<li>Everything is calculated inside your browser; your numbers are never sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  function val(id) {
    var el = document.getElementById(id);
    if (el.value === "") { return null; }
    var n = Number(el.value);
    return isFinite(n) ? n : null;
  }
  function fmt(n) {
    var rounded = Math.round(n * 10000) / 10000;
    return rounded.toLocaleString(JA ? "ja-JP" : "en-US", { maximumFractionDigits: 4 });
  }
  function set(id, text) { document.getElementById(id).textContent = text; }
  function update() {
    var a1 = val("pc-a1"), a2 = val("pc-a2");
    if (a1 === null || a2 === null) {
      set("pc-a-result", "—");
    } else {
      var r = a2 * a1 / 100;
      set("pc-a-result", JA
        ? fmt(a2) + " の " + fmt(a1) + "% は " + fmt(r) + " です"
        : fmt(a1) + "% of " + fmt(a2) + " is " + fmt(r));
    }
    var b1 = val("pc-b1"), b2 = val("pc-b2");
    if (b1 === null || b2 === null || b2 === 0) {
      set("pc-b-result", "—");
    } else {
      var p = b1 / b2 * 100;
      set("pc-b-result", JA
        ? fmt(b1) + " は " + fmt(b2) + " の " + fmt(p) + "% です"
        : fmt(b1) + " is " + fmt(p) + "% of " + fmt(b2));
    }
    var c1 = val("pc-c1"), c2 = val("pc-c2");
    if (c1 === null || c2 === null || c1 === 0) {
      set("pc-c-result", "—");
    } else {
      var ch = (c2 - c1) / Math.abs(c1) * 100;
      var sign = ch > 0 ? "+" : "";
      set("pc-c-result", JA
        ? fmt(c1) + " → " + fmt(c2) + " は " + sign + fmt(ch) + "% の変化です"
        : fmt(c1) + " → " + fmt(c2) + " is a " + sign + fmt(ch) + "% change");
    }
  }
  ["pc-a1", "pc-a2", "pc-b1", "pc-b2", "pc-c1", "pc-c2"].forEach(function (id) {
    document.getElementById(id).addEventListener("input", update);
  });
  update();
})();
</script>
</div></section>`;
  }
};
