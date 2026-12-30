(function(){
"use strict";
var root=document.getElementById("p10-root");if(!root)return;
var best=localStorage.getItem("p10-best");
best=best===null?null:Number(best);
var startAt=0,raf=null,running=false;
function home(){
 cancelAnimationFrame(raf);running=false;
 root.innerHTML='<div class="p10-card"><div class="p10-emoji">⏱️</div><h1>ぴったり10秒</h1>'+
 '<p class="p10-lead">スタートすると時計が動き出す。<br>でも3秒を過ぎると、時計は見えなくなる。<br>体感だけで、ぴったり10.00秒で止められる？</p>'+
 (best!==null?'<p class="p10-lead">ベスト誤差：<b>'+best.toFixed(2)+'秒</b></p>':'')+
 '<button class="p10-primary" id="p10-start">スタート</button></div>';
 document.getElementById("p10-start").onclick=start;
}
function start(){
 running=true;startAt=performance.now();
 root.innerHTML='<div class="p10-card"><div class="p10-clock" id="p10-clock">0.00</div>'+
 '<p class="p10-msg" id="p10-msg">10.00秒で止めてね</p>'+
 '<button class="p10-stop" id="p10-stop">STOP</button></div>';
 document.getElementById("p10-stop").onclick=stop;
 var clock=document.getElementById("p10-clock"),msg=document.getElementById("p10-msg");
 (function tick(){
  if(!running)return;
  var t=(performance.now()-startAt)/1000;
  if(t<3){clock.textContent=t.toFixed(2);}
  else{clock.textContent="?.??";clock.classList.add("hidden-time");
   msg.textContent="ここからは体感勝負";}
  if(t>30){stop();return;}
  raf=requestAnimationFrame(tick);
 })();
}
function rank(diff){
 if(diff===0)return"完全一致！人間時計";
 if(diff<=0.05)return"人間時計";
 if(diff<=0.15)return"プロ級の体内時計";
 if(diff<=0.30)return"かなり正確";
 if(diff<=0.60)return"まあまあ正確";
 if(diff<=1.00)return"ふつう";
 return"体内時計、要修理";
}
function stop(){
 if(!running)return;running=false;cancelAnimationFrame(raf);
 var t=(performance.now()-startAt)/1000;
 var diff=Math.abs(t-10);
 var isBest=best===null||diff<best;
 if(isBest){best=diff;localStorage.setItem("p10-best",String(best));}
 var dir=t<10?"早い":t>10?"遅い":"ぴったり";
 var text="ぴったり10秒チャレンジ："+t.toFixed(2)+"秒でストップ！ 誤差"+diff.toFixed(2)+"秒、ランク「"+rank(diff)+"」 #Blayceゲーム研究所";
 root.innerHTML='<div class="p10-card"><div class="p10-emoji">⏱️</div><h1>結果</h1>'+
 '<div class="p10-result">'+t.toFixed(2)+'秒</div>'+
 '<div class="p10-rank">'+rank(diff)+'</div>'+
 '<p class="p10-lead">誤差 '+diff.toFixed(2)+'秒（'+dir+'）'+(isBest?"<br><b>ベスト更新！</b>":"<br>ベスト誤差："+best.toFixed(2)+"秒")+'</p>'+
 '<div class="p10-actions"><button class="p10-primary" id="p10-again">もう一回</button>'+
 '<a class="p10-ghost" style="text-decoration:none;display:inline-flex;align-items:center" target="_blank" rel="noopener" href="https://twitter.com/intent/tweet?text='+encodeURIComponent(text)+'&url='+encodeURIComponent("https://blayce.f5.si/ja/game-lab/pittari-10/")+'">Xでシェア</a></div></div>';
 document.getElementById("p10-again").onclick=start;
}
home();
})();
