export default {
  slug: "tax-calculator",
  section: "tools",
  title: { en: "Consumption Tax Calculator — BLAYCE Tools", ja: "消費税計算 — BLAYCE ツール集" },
  desc: {
    en: "Convert between tax-exclusive and tax-inclusive prices at 10% or 8% Japanese consumption tax, with rounding options and a discount-plus-tax mode.",
    ja: "税抜価格と税込価格を相互に計算します。税率10%・8%、端数処理（四捨五入・切り捨て・切り上げ）、割引＋消費税の同時計算に対応しています。"
  },
  card: {
    en: "Tax-exclusive ⇄ tax-inclusive at 10% / 8%, with rounding and discount options.",
    ja: "税抜⇔税込を10%・8%で計算。端数処理と割引計算にも対応。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.tx-wrap{max-width:860px;margin:0 auto;color:#1f2937}
.tx-back{color:#0284c7;text-decoration:none;font-size:14px}
.tx-panel{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:18px;margin:18px 0}
.tx-row{display:flex;flex-wrap:wrap;gap:14px}
.tx-field{flex:1 1 180px}
.tx-field label{display:block;color:#6b7280;font-size:14px;margin-bottom:8px}
.tx-input{width:100%;box-sizing:border-box;min-height:44px;padding:10px 14px;border-radius:10px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:16px}
.tx-input:focus{outline:2px solid #2563eb;outline-offset:2px}
.tx-seg{display:flex;flex-wrap:wrap;gap:8px;margin:14px 0 4px}
.tx-seg button{min-height:44px;padding:10px 18px;border-radius:10px;border:1px solid #e5e7eb;background:#ffffff;color:#1f2937;font-size:15px;cursor:pointer}
.tx-seg button[aria-pressed="true"]{background:#2563eb;border-color:#2563eb;color:#ffffff}
.tx-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:12px;margin:18px 0}
.tx-stat{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:14px}
.tx-stat b{display:block;font-size:24px;color:#2563eb;font-variant-numeric:tabular-nums;word-break:break-all}
.tx-stat span{color:#6b7280;font-size:13px}
.tx-note{color:#6b7280;font-size:14px;line-height:1.8}
.tx-how{margin-top:36px;line-height:1.9;color:#374151}
.tx-how h2{color:#1f2937}
</style>
<div class="tx-wrap">
<a class="tx-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "消費税計算" : "Consumption Tax Calculator"}</h1>
<p class="lead">${ja ? "税抜価格と税込価格を相互に計算します。税率10%・8%、端数処理の切り替え、割引してから税をかける計算にも対応しています。" : "Convert between tax-exclusive and tax-inclusive prices at Japan's 10% or 8% consumption tax rates, with rounding options and a discount mode."}</p>
<div class="tx-panel">
<div class="tx-row">
<div class="tx-field">
<label for="tx-amount">${ja ? "金額（円）" : "Amount (yen)"}</label>
<input type="number" id="tx-amount" class="tx-input" inputmode="decimal" min="0" value="1000">
</div>
<div class="tx-field">
<label for="tx-discount">${ja ? "割引率（%・任意）" : "Discount % (optional)"}</label>
<input type="number" id="tx-discount" class="tx-input" inputmode="decimal" min="0" max="100" value="0">
</div>
</div>
<div class="tx-seg" role="group" aria-label="${ja ? "計算の向き" : "Direction"}">
<button type="button" id="tx-dir-ex" aria-pressed="true">${ja ? "税抜 → 税込" : "Excl. → Incl."}</button>
<button type="button" id="tx-dir-in" aria-pressed="false">${ja ? "税込 → 税抜" : "Incl. → Excl."}</button>
</div>
<div class="tx-seg" role="group" aria-label="${ja ? "税率" : "Tax rate"}">
<button type="button" id="tx-rate-10" aria-pressed="true">10%</button>
<button type="button" id="tx-rate-8" aria-pressed="false">${ja ? "8%（軽減税率）" : "8% (reduced)"}</button>
</div>
<div class="tx-seg" role="group" aria-label="${ja ? "端数処理" : "Rounding"}">
<button type="button" id="tx-round-round" aria-pressed="true">${ja ? "四捨五入" : "Round half up"}</button>
<button type="button" id="tx-round-floor" aria-pressed="false">${ja ? "切り捨て" : "Round down"}</button>
<button type="button" id="tx-round-ceil" aria-pressed="false">${ja ? "切り上げ" : "Round up"}</button>
</div>
</div>
<div class="tx-grid">
<div class="tx-stat"><b id="tx-main">—</b><span id="tx-main-label">${ja ? "税込価格" : "Tax-inclusive price"}</span></div>
<div class="tx-stat"><b id="tx-tax">—</b><span>${ja ? "消費税額" : "Tax amount"}</span></div>
<div class="tx-stat"><b id="tx-base">—</b><span id="tx-base-label">${ja ? "税抜価格" : "Tax-exclusive price"}</span></div>
</div>
<p class="tx-note" id="tx-note"></p>
<div class="tx-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
${ja ? `
<p>金額を入力し、「税抜 → 税込」か「税込 → 税抜」かを選ぶと、その場で結果が表示されます。税率は標準税率10%と、飲食料品などに適用される軽減税率8%を切り替えられます。</p>
<ul>
<li>端数処理は四捨五入・切り捨て・切り上げから選べます。お店によって処理方法が違うので、レシートの金額と合わないときは切り替えてみてください。</li>
<li>割引率を入れると、割引後の価格に消費税をかけた金額を計算します。「税込 → 税抜」のときは、割引前の税抜価格を逆算します。</li>
<li>入力した金額はブラウザの中だけで処理され、サーバーへ送信されることは一切ありません。</li>
</ul>` : `
<p>Enter an amount and choose the direction — tax-exclusive to tax-inclusive, or the reverse. Switch between the standard 10% rate and the reduced 8% rate used for food and beverages in Japan.</p>
<ul>
<li>Rounding can be half-up, down, or up. Shops differ, so switch modes if your receipt total does not match.</li>
<li>With a discount percentage, tax is applied after the discount; in reverse mode the pre-discount exclusive price is worked back out.</li>
<li>Amounts you enter are processed only inside your browser and are never sent to any server.</li>
</ul>`}
</div>
</div>
<script>
(function () {
  var JA = ${ja};
  var dir = "ex", rate = 0.10, mode = "round";
  var amountEl = document.getElementById("tx-amount");
  var discountEl = document.getElementById("tx-discount");
  function fmt(n) { return "¥" + Math.round(n).toLocaleString(JA ? "ja-JP" : "en-US"); }
  function applyRound(x) {
    if (mode === "floor") { return Math.floor(x); }
    if (mode === "ceil") { return Math.ceil(x); }
    return Math.round(x);
  }
  function press(ids, activeId) {
    ids.forEach(function (id) {
      document.getElementById(id).setAttribute("aria-pressed", id === activeId ? "true" : "false");
    });
  }
  function set(id, text) { document.getElementById(id).textContent = text; }
  function update() {
    var amount = parseFloat(amountEl.value);
    var discount = parseFloat(discountEl.value);
    if (!isFinite(discount) || discount < 0) { discount = 0; }
    if (discount > 100) { discount = 100; }
    if (!isFinite(amount) || amount < 0) {
      set("tx-main", "—"); set("tx-tax", "—"); set("tx-base", "—");
      document.getElementById("tx-note").textContent = "";
      return;
    }
    var keep = 1 - discount / 100;
    var base, incl, tax;
    if (dir === "ex") {
      base = amount;
      var discounted = base * keep;
      incl = applyRound(discounted * (1 + rate));
      tax = incl - applyRound(discounted);
      set("tx-main-label", JA ? "税込価格" : "Tax-inclusive price");
      set("tx-base-label", JA ? "税抜価格（割引前）" : "Tax-exclusive (before discount)");
    } else {
      incl = amount;
      var discountedBase = applyRound(incl / (1 + rate));
      tax = incl - discountedBase;
      base = keep > 0 ? applyRound(discountedBase / keep) : discountedBase;
      set("tx-main-label", JA ? "税抜価格（割引前）" : "Tax-exclusive (before discount)");
      set("tx-base-label", JA ? "税込価格" : "Tax-inclusive price");
    }
    set("tx-main", fmt(dir === "ex" ? incl : base));
    set("tx-tax", fmt(tax));
    set("tx-base", fmt(dir === "ex" ? base : incl));
    var ratePct = Math.round(rate * 100);
    document.getElementById("tx-note").textContent = JA
      ? "税率" + ratePct + "%" + (discount > 0 ? "、" + discount + "%割引後" : "") + "の計算です。端数処理は" + (mode === "floor" ? "切り捨て" : mode === "ceil" ? "切り上げ" : "四捨五入") + "。"
      : "Calculated at " + ratePct + "% tax" + (discount > 0 ? " after a " + discount + "% discount" : "") + ", rounding " + (mode === "floor" ? "down" : mode === "ceil" ? "up" : "half up") + ".";
  }
  function bind(id, fn) { document.getElementById(id).addEventListener("click", function () { fn(); update(); }); }
  bind("tx-dir-ex", function () { dir = "ex"; press(["tx-dir-ex", "tx-dir-in"], "tx-dir-ex"); });
  bind("tx-dir-in", function () { dir = "in"; press(["tx-dir-ex", "tx-dir-in"], "tx-dir-in"); });
  bind("tx-rate-10", function () { rate = 0.10; press(["tx-rate-10", "tx-rate-8"], "tx-rate-10"); });
  bind("tx-rate-8", function () { rate = 0.08; press(["tx-rate-10", "tx-rate-8"], "tx-rate-8"); });
  bind("tx-round-round", function () { mode = "round"; press(["tx-round-round", "tx-round-floor", "tx-round-ceil"], "tx-round-round"); });
  bind("tx-round-floor", function () { mode = "floor"; press(["tx-round-round", "tx-round-floor", "tx-round-ceil"], "tx-round-floor"); });
  bind("tx-round-ceil", function () { mode = "ceil"; press(["tx-round-round", "tx-round-floor", "tx-round-ceil"], "tx-round-ceil"); });
  amountEl.addEventListener("input", update);
  discountEl.addEventListener("input", update);
  update();
})();
</script>
</div></section>`;
  }
};
