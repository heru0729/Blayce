(function(){
"use strict";
var root=document.getElementById("ic-root");if(!root)return;
var best=Number(localStorage.getItem("ic-best")||0);
var score=0,level=1,timeLeft=60,timer=null,answer=-1,locked=false;
function esc(s){return String(s).replace(/[&<>"']/g,function(c){return{"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c]})}
function home(){
 clearInterval(timer);
 root.innerHTML='<div class="ic-card"><div class="ic-emoji">🎨</div><h1>色ちがい探し</h1>'+
 '<p class="ic-lead">並んだタイルの中で、1枚だけ色がちがう。<br>60秒で何枚見つけられる？<br>進むほどタイルが増えて、色の差は小さくなる。</p>'+
 (best?'<p class="ic-lead">ベスト記録：<b>'+best+'問</b></p>':'')+
 '<button class="ic-primary" id="ic-start">スタート</button></div>';
 document.getElementById("ic-start").onclick=start;
}
function start(){score=0;level=1;timeLeft=60;round();
 timer=setInterval(function(){timeLeft--;var el=document.getElementById("ic-time");if(el)el.textContent=timeLeft;
  if(timeLeft<=0)finish();},1000);}
function round(){
 locked=false;
 var n=Math.min(3+Math.floor((level-1)/3),8); // 3x3 -> 8x8
 var hue=Math.floor(Math.random()*360);
 var sat=55+Math.floor(Math.random()*35), li=42+Math.floor(Math.random()*22);
 var diff=Math.max(3,16-Math.floor(level*0.7));
 var dir=Math.random()<0.5?1:-1;
 var base="hsl("+hue+","+sat+"%,"+li+"%)";
 var odd="hsl("+hue+","+sat+"%,"+(li+diff*dir)+"%)";
 answer=Math.floor(Math.random()*n*n);
 var tiles="";
 for(var i=0;i<n*n;i++)tiles+='<button class="ic-tile" data-i="'+i+'" style="background:'+(i===answer?odd:base)+'" aria-label="タイル"></button>';
 root.innerHTML='<div class="ic-card"><div class="ic-hud">'+
  '<div><span>のこり</span><b id="ic-time">'+timeLeft+'</b>秒</div>'+
  '<div><span>スコア</span>'+score+'問</div>'+
  '<div><span>レベル</span>'+level+'</div></div>'+
  '<div class="ic-grid" style="grid-template-columns:repeat('+n+',1fr)">'+tiles+'</div>'+
  '<p class="ic-msg" id="ic-msg">1枚だけ色がちがうよ</p></div>';
 var btns=root.querySelectorAll(".ic-tile");
 btns.forEach(function(b){b.onclick=function(){
  if(locked||timeLeft<=0)return;
  if(Number(b.dataset.i)===answer){locked=true;score++;level++;
   document.getElementById("ic-msg").textContent="正解！";
   setTimeout(function(){if(timeLeft>0)round();},180);
  }else{b.classList.add("wrong");timeLeft=Math.max(0,timeLeft-3);
   var el=document.getElementById("ic-time");if(el)el.textContent=timeLeft;
   document.getElementById("ic-msg").textContent="ちがう！ −3秒";
   if(timeLeft<=0)finish();}
 };});
}
function rank(s){return s>=25?"鷹の目":s>=20?"色覚マスター":s>=15?"かなり鋭い":s>=10?"ふつうに鋭い":s>=6?"まあまあ":"修行あるのみ"}
function finish(){
 clearInterval(timer);
 if(score>best){best=score;localStorage.setItem("ic-best",String(best));}
 var text="色ちがい探しで60秒に"+score+"問クリア！ ランク「"+rank(score)+"」 #Blayceゲーム研究所";
 root.innerHTML='<div class="ic-card"><div class="ic-emoji">🎨</div><h1>結果</h1>'+
 '<div class="ic-score">'+score+'問</div><div class="ic-rank">'+esc(rank(score))+'</div>'+
 '<p class="ic-lead">ベスト記録：'+best+'問</p>'+
 '<div class="ic-actions"><button class="ic-primary" id="ic-again">もう一回</button>'+
 '<a class="ic-ghost" style="text-decoration:none;display:inline-flex;align-items:center" target="_blank" rel="noopener" href="https://twitter.com/intent/tweet?text='+encodeURIComponent(text)+'&url='+encodeURIComponent("https://blayce.f5.si/ja/game-lab/iro-chigai/")+'">Xでシェア</a></div></div>';
 document.getElementById("ic-again").onclick=start;
}
home();
})();
