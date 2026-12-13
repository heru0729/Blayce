export default {
  slug: "loan-calculator",
  section: "tools",
  title: { en: "Loan Calculator — BLAYCE Tools", ja: "ローン計算 — BLAYCE ツール集" },
  desc: {
    en: "Calculate monthly payments, total repayment and total interest for a loan from the principal, annual interest rate and term. Everything runs in your browser.",
    ja: "借入金額・年利・返済年数から、毎月の返済額・返済総額・利息総額を元利均等返済で計算します。処理はすべてブラウザ内で完結します。"
  },
  card: {
    en: "Monthly payment and total interest from principal, rate and term.",
    ja: "借入金額・金利・年数から毎月の返済額と利息を計算します。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.ln-wrap{max-width:860px;margin:0 auto}
.ln-back{color:#0284c7;text-decoration:none;font-size:14px}
.ln-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:14px;margin:20px 0}
.ln-field label{display:block;font-size:14px;color:#374151;margin-bottom:6px;font-weight:600}
.ln-input{width:100%;box-sizing:border-box;min-height:48px;padding:10px 14px;border-radius:10px;border:1px solid #d1d5db;background:#ffffff;color:#1f2937;font-size:16px}
.ln-input:focus{outline:2px solid #2563eb;outline-offset:1px}
.ln-stats{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:12px;margin:18px 0}
.ln-stat{background:#ffffff;border:1px solid #e5e7eb;border-radius:12px;padding:16px}
.ln-stat b{display:block;font-size:26px;color:#2563eb;font-variant-numeric:tabular-nums;word-break:break-all}
.ln-stat span{color:#6b7280;font-size:13px}
.ln-note{color:#6b7280;font-size:14px;line-height:1.8}
.ln-how{margin-top:36px;line-height:1.9;color:#374151}
.ln-how h2{color:#111827}
</style>
<div class="ln-wrap">
<a class="ln-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "ローン計算" : "Loan Calculator"}</h1>
<p class="lead">${ja ? "借入金額・年利・返済年数を入れると、元利均等返済の毎月の返済額と利息総額を計算します。" : "Enter the principal, annual interest rate and term to calculate the monthly payment and total interest (amortizing loan)."}</p>
<div class="ln-grid">
  <div class="ln-field"><label for="ln-principal">${ja ? "借入金額（円）" : "Principal"}</label><input id="ln-principal" class="ln-input" type="number" min="0" step="10000" value="3000000"></div>
  <div class="ln-field"><label for="ln-rate">${ja ? "年利（%）" : "Annual rate (%)"}</label><input id="ln-rate" class="ln-input" type="number" min="0" step="0.1" value="2.5"></div>
  <div class="ln-field"><label for="ln-years">${ja ? "返済年数（年）" : "Term (years)"}</label><input id="ln-years" class="ln-input" type="number" min="1" step="1" value="10"></div>
</div>
<div class="ln-stats">
  <div class="ln-stat"><span>${ja ? "毎月の返済額" : "Monthly payment"}</span><b id="ln-monthly">-</b></div>
  <div class="ln-stat"><span>${ja ? "返済総額" : "Total repayment"}</span><b id="ln-total">-</b></div>
  <div class="ln-stat"><span>${ja ? "利息総額" : "Total interest"}</span><b id="ln-interest">-</b></div>
</div>
<p class="ln-note">${ja ? "元利均等返済（毎月の返済額が一定）で計算しています。手数料・ボーナス返済・繰り上げ返済は含みません。実際の返済額は金融機関の条件で変わるため、目安としてご利用ください。" : "Calculated as an amortizing loan with fixed monthly payments. Fees, bonus payments and prepayments are not included; treat the result as an estimate."}</p>
<div class="ln-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "借りたい金額、金利（年利%）、何年で返すかを入力するだけです。住宅ローン・自動車ローン・教育ローンなど、毎月一定額を返すローンの目安に使えます。金利や年数を変えると、利息総額がどれくらい変わるかもすぐ比べられます。" : "Just enter how much you borrow, the annual interest rate, and the term in years. Useful for estimating mortgages, auto loans and other fixed-payment loans, and for comparing how the rate or term changes total interest."}</p>
</div>
</div>
<script>
(function(){
  var p=document.getElementById('ln-principal'),r=document.getElementById('ln-rate'),y=document.getElementById('ln-years');
  var mOut=document.getElementById('ln-monthly'),tOut=document.getElementById('ln-total'),iOut=document.getElementById('ln-interest');
  var yen=${ja ? "true" : "false"};
  function fmt(v){ if(!isFinite(v)) return '-'; var s=Math.round(v).toLocaleString('en-US'); return yen ? s+'円' : s; }
  function calc(){
    var P=parseFloat(p.value),rate=parseFloat(r.value),years=parseFloat(y.value);
    if(!(P>0)||!(years>0)||!(rate>=0)){ mOut.textContent='-'; tOut.textContent='-'; iOut.textContent='-'; return; }
    var n=Math.round(years*12), mr=rate/100/12, monthly;
    if(mr===0){ monthly=P/n; } else { var f=Math.pow(1+mr,n); monthly=P*mr*f/(f-1); }
    var total=monthly*n;
    mOut.textContent=fmt(monthly); tOut.textContent=fmt(total); iOut.textContent=fmt(total-P);
  }
  [p,r,y].forEach(function(el){ el.addEventListener('input',calc); });
  calc();
})();
</script>
</div></section>`;
  }
};
