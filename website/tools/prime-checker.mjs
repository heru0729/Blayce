export default {
  slug: "prime-checker",
  section: "tools",
  title: { en: "Prime Number Checker & Factorization — BLAYCE Tools", ja: "素数判定・素因数分解 — BLAYCE ツール集" },
  desc: {
    en: "Check whether a number is prime and factor it into primes, with nearby primes shown. Runs entirely in your browser.",
    ja: "入力した数が素数かどうかを判定し、素因数分解と近くの素数も表示します。処理はすべてブラウザ内で完結します。"
  },
  card: {
    en: "Check primality and factor numbers into primes.",
    ja: "素数判定と素因数分解ができます。"
  },
  body: (lang) => {
    const ja = lang === "ja";
    return `
<section class="section"><div class="container">
<style>
.pc-wrap{max-width:860px;margin:0 auto}
.pc-back{color:#0284c7;text-decoration:none;font-size:14px}
.pc-field label{display:block;font-size:14px;color:#374151;margin-bottom:6px;font-weight:600}
.pc-input{width:100%;max-width:420px;box-sizing:border-box;min-height:52px;padding:10px 14px;border-radius:10px;border:1px solid #d1d5db;background:#fff;color:#1f2937;font-size:20px}
.pc-input:focus{outline:2px solid #2563eb;outline-offset:1px}
.pc-result{background:#eff6ff;border:1px solid #dbeafe;border-radius:12px;padding:20px;margin:20px 0;text-align:center}
.pc-result b{display:block;font-size:30px;color:#2563eb;word-break:break-all}
.pc-result span{display:block;color:#374151;font-size:16px;margin-top:8px;line-height:1.9;word-break:break-all}
.pc-how{margin-top:36px;line-height:1.9;color:#374151}
.pc-how h2{color:#111827}
</style>
<div class="pc-wrap">
<a class="pc-back" href="../">${ja ? "← ツール集に戻る" : "← Back to Tools"}</a>
<h1>${ja ? "素数判定・素因数分解" : "Prime Number Checker"}</h1>
<p class="lead">${ja ? "整数を入れると、素数かどうかと素因数分解の結果を表示します。" : "Enter an integer to check primality and see its prime factorization."}</p>
<div class="pc-field"><label for="pc-n">${ja ? "調べたい整数" : "Integer to check"}</label><input id="pc-n" class="pc-input" type="number" min="0" step="1" value="2027"></div>
<div class="pc-result"><b id="pc-verdict">-</b><span id="pc-detail"></span></div>
<div class="pc-how">
<h2>${ja ? "使い方" : "How to use"}</h2>
<p>${ja ? "素数は1と自分自身以外では割り切れない2以上の整数です。このツールは試し割りで判定と素因数分解を行い、直前・直後の素数も表示します。大きな数（おおよそ1兆を超えるもの）は計算に時間がかかる場合があります。数学の宿題やプログラミングの確認にどうぞ。" : "A prime is an integer above 1 divisible only by 1 and itself. This tool checks primality by trial division, shows the prime factorization, and lists the nearest primes below and above. Very large inputs (beyond about a trillion) may take a while."}</p>
</div>
</div>
<script>
(function(){
  var JA=${ja};
  var input=document.getElementById('pc-n'),verdict=document.getElementById('pc-verdict'),detail=document.getElementById('pc-detail');
  function factorize(n){
    var factors=[],d=2;
    while(d*d<=n){
      while(n%d===0){factors.push(d);n=n/d;}
      d+=d===2?1:2;
    }
    if(n>1)factors.push(n);
    return factors;
  }
  function isPrime(n){
    if(n<2)return false;
    if(n%2===0)return n===2;
    for(var d=3;d*d<=n;d+=2){if(n%d===0)return false;}
    return true;
  }
  function update(){
    var n=Math.floor(Math.abs(parseFloat(input.value)));
    if((n!==n)||input.value===''){verdict.textContent='-';detail.textContent='';return;}
    if(n<2){
      verdict.textContent=JA?'素数ではありません':'Not prime';
      detail.textContent=JA?'素数は2以上の整数です。':'Primes start at 2.';
      return;
    }
    var factors=factorize(n);
    var prime=factors.length===1;
    verdict.textContent=prime?(JA?n+' は素数です':n+' is prime'):(JA?n+' は素数ではありません':n+' is not prime');
    var grouped=[];
    factors.forEach(function(f){
      if(grouped.length&&grouped[grouped.length-1][0]===f)grouped[grouped.length-1][1]++;
      else grouped.push([f,1]);
    });
    var expr=grouped.map(function(g){return g[1]>1?g[0]+'^'+g[1]:''+g[0];}).join(' × ');
    var prev=n-1;while(prev>=2&&!isPrime(prev))prev--;
    var next=n+1;while(!isPrime(next))next++;
    var lines=[];
    if(!prime)lines.push((JA?'素因数分解： ':'Factorization: ')+n+' = '+expr);
    lines.push((JA?'直前の素数： ':'Previous prime: ')+(prev>=2?prev:'-')+(JA?'　直後の素数： ':'   Next prime: ')+next);
    detail.textContent=lines.join('\\n');
    detail.style.whiteSpace='pre-line';
  }
  input.addEventListener('input',update);
  update();
})();
</script>
</div></section>`;
  }
};
