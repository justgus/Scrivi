// Core drawing/animation code transcribed from the later design study.
// Portable controls replace the original host-specific state bindings.
const canvas=document.getElementById('tree'),ctx=canvas.getContext('2d');
let season=4.2,breeze=35,playing=true,seed=137,branches=[],roots=[],lastTime=0,clock=0;
const W=1000,H=880;
function rng(s){return function(){s|=0;s=s+0x6D2B79F5|0;let t=Math.imul(s^s>>>15,1|s);t=t+Math.imul(t^t>>>7,61|t)^t;return ((t^t>>>14)>>>0)/4294967296}}
function generate(){
  let r=rng(seed);
  function branch(len,width,angle,depth,level){
    const b={len,width,angle,curve:(r()-.5)*.32,phase:r()*6.28,level,children:[],leaves:[],grain:Array.from({length:6},()=>r())};
    if(depth>0){
      let count=level===0?6:depth>2?3:2;
      for(let i=0;i<count;i++){
        let at=level===0?.35+i*.113:.49+i*.44/(count-1);
        let side=i%2===0?-1:1;
        let angle=side*(level===0?.70+r()*.56:.29+r()*.65);
        b.children.push({at,b:branch(len*(level===0?.62+r()*.25:.48+r()*.25),width*(level===0?.42+r()*.15:.47+r()*.14),angle,depth-1,level+1)});
      }
      if(depth>1)b.children.push({at:.98,b:branch(len*.57,width*.49,(r()-.5)*.35,depth-1,level+1)});
    }
    if(depth<=2&&level>1){
      let count=depth===0?11:8;
      for(let i=0;i<count;i++)b.leaves.push({at:.17+r()*.83,a:(r()>.5?1:-1)*(.38+r()*1.3),size:6+r()*7,m:r(),drop:r(),flower:r(),phase:r()*6.28,shade:r()});
    }
    return b;
  }
  branches=[branch(289,47,0,5,0)];
  roots=Array.from({length:13},(_,i)=>({a:(i/12-.5)*2.65,len:75+r()*110,w:5+r()*13,curve:(r()-.5)*45,forks:Array.from({length:4},()=>({at:.35+r()*.6,a:(r()-.5)*1.9,len:20+r()*45}))}));
}
const mix=(a,b,t)=>Math.round(a+(b-a)*t);
function leafColor(l,fall){
  const a=[104+l.shade*46,133+l.shade*34,70+l.shade*30],b=l.shade>.6?[166,78,42]:l.shade>.3?[196,137,57]:[208,168,74];
  return `rgb(${mix(a[0],b[0],fall)},${mix(a[1],b[1],fall)},${mix(a[2],b[2],fall)})`;
}
function leaf(l,foliage,fall,bloom,t){
  let size=l.size;
  if(l.m<foliage){
    ctx.save();
    ctx.rotate(l.a+Math.sin(t*2.5+l.phase)*breeze*.003);
    const grow=Math.min(1,.45+(foliage-l.m)*5);
    ctx.scale(grow,grow);
    ctx.beginPath();ctx.moveTo(0,0);ctx.quadraticCurveTo(-size*.75,-size*.75,0,-size*2);ctx.quadraticCurveTo(size*.75,-size*.75,0,0);
    ctx.fillStyle=leafColor(l,fall);ctx.fill();ctx.strokeStyle='#52634488';ctx.lineWidth=.55;ctx.stroke();
    ctx.beginPath();ctx.moveTo(0,0);ctx.lineTo(0,-size*1.8);ctx.moveTo(0,-size*.6);ctx.lineTo(-size*.3,-size);ctx.moveTo(0,-size);ctx.lineTo(size*.25,-size*1.35);ctx.strokeStyle='#e2dbac99';ctx.lineWidth=.5;ctx.stroke();
    ctx.restore();
  }
  if(l.flower<bloom*.18){
    ctx.save();ctx.rotate(l.phase);
    const f=3.5+size*.17;ctx.fillStyle='#ecd0cc';ctx.strokeStyle='#b98e8a';ctx.lineWidth=.6;
    for(let j=0;j<5;j++){ctx.save();ctx.rotate(j*Math.PI*2/5);ctx.beginPath();ctx.ellipse(0,-f*.8,f*.66,f,0,0,Math.PI*2);ctx.fill();ctx.stroke();ctx.restore()}
    ctx.beginPath();ctx.arc(0,0,f*.39,0,6.283);ctx.fillStyle='#c4a05a';ctx.fill();ctx.restore();
  }
}
function renderBranch(b,t,foliage,fall,bloom){
  ctx.save();
  const wind=b.level===0?0:(Math.sin(t*.9+b.phase*.25+b.level*.6)+.35*Math.sin(t*2+b.phase))*breeze*.0018*(b.level+1);
  ctx.rotate(b.angle+wind);
  const point=u=>({x:b.curve*b.len*u*u,y:-b.len*u});
  const slope=u=>Math.atan(2*b.curve*u);
  ctx.beginPath();
  for(let i=0;i<=24;i++){
    let u=i/24,p=point(u),w=b.width*(1-u*.88)*.5;
    if(i===0)ctx.moveTo(p.x-w,p.y);else ctx.lineTo(p.x-w,p.y);
  }
  for(let i=24;i>=0;i--){let u=i/24,p=point(u);ctx.lineTo(p.x+b.width*(1-u*.88)*.5,p.y)}
  ctx.closePath();
  const grad=ctx.createLinearGradient(-b.width/2,0,b.width/2,0);
  grad.addColorStop(0,'#796044');grad.addColorStop(.28,'#aa9067');grad.addColorStop(.55,'#b39a72');grad.addColorStop(1,'#72593f');
  ctx.fillStyle=grad;ctx.fill();ctx.strokeStyle='#69543d';ctx.lineWidth=Math.max(.35,b.width*.035);ctx.stroke();
  if(b.width>2){
    ctx.save();ctx.clip();ctx.strokeStyle='#624d3659';ctx.lineWidth=Math.max(.5,b.width*.04);
    b.grain.forEach((v,j)=>{ctx.beginPath();for(let i=0;i<=16;i++){let u=i/16,p=point(u),x=p.x+(v-.5)*b.width*(1-u*.88)+Math.sin(u*14+j)*b.width*.035;i?ctx.lineTo(x,p.y):ctx.moveTo(x,p.y)}ctx.stroke()});ctx.restore();
  }
  for(const c of b.children){let p=point(c.at);ctx.save();ctx.translate(p.x,p.y);ctx.rotate(slope(c.at));renderBranch(c.b,t,foliage,fall,bloom);ctx.restore()}
  for(const l of b.leaves){let p=point(l.at);ctx.save();ctx.translate(p.x,p.y);ctx.rotate(slope(l.at));leaf(l,foliage,fall,bloom,t);ctx.restore()}
  ctx.restore();
}
function draw(){
  ctx.clearRect(0,0,W,H);ctx.fillStyle='#eee5ce';ctx.fillRect(0,0,W,H);
  const m=season,foliage=Math.max(.015,Math.min(1,(m-1.8)/2.4,(10.6-m)/2.0)),fall=Math.max(0,Math.min(1,(m-7.7)/1.8)),bloom=Math.max(0,1-Math.abs(m-3.3)/1.7);
  ctx.save();ctx.translate(500,669);
  for(let i=0;i<roots.length;i++){
    const r=roots[i];ctx.save();ctx.rotate(r.a);
    ctx.beginPath();ctx.moveTo(-r.w/2,-9);ctx.quadraticCurveTo(r.curve-r.w,r.len*.48,r.curve,r.len);ctx.quadraticCurveTo(r.curve+r.w*.3,r.len*.48,r.w/2,-9);ctx.closePath();ctx.fillStyle=i%2?'#947b54':'#a38b63';ctx.fill();ctx.strokeStyle='#786044';ctx.lineWidth=.8;ctx.stroke();
    for(const f of r.forks){ctx.save();ctx.translate(r.curve*f.at*f.at,r.len*f.at);ctx.rotate(f.a);ctx.beginPath();ctx.moveTo(0,0);ctx.quadraticCurveTo(8,f.len*.5,3,f.len);ctx.strokeStyle='#8d7551';ctx.lineWidth=1.6;ctx.stroke();ctx.restore()}
    ctx.restore();
  }
  renderBranch(branches[0],clock,foliage,fall,bloom);
  ctx.restore();
  if(m>8&&m<10.7&&playing){
    let n=Math.round(12*fall);
    for(let i=0;i<n;i++){
      let p=(clock*.065+i*.137)%1,x=500+Math.sin(i*17.7)*260+Math.sin(clock*.7+i)*25,y=250+p*520;
      ctx.save();ctx.translate(x,y);ctx.rotate(clock+i);ctx.fillStyle=i%2?'#b98143':'#ad6042';ctx.beginPath();ctx.ellipse(0,0,3.5,7,0,0,6.283);ctx.fill();ctx.restore();
    }
  }
}
function sync(){document.getElementById('month').textContent=['January','February','March','April','May','June','July','August','September','October','November','December'][Math.min(11,Math.floor(season))];document.getElementById('rest').textContent=playing?'Rest':'Awaken';document.getElementById('breeze-value').textContent=breeze;draw()}
document.getElementById('season').oninput=e=>{season=+e.target.value;sync()};
document.getElementById('breeze').oninput=e=>{breeze=+e.target.value;sync()};
document.getElementById('rest').onclick=()=>{playing=!playing;sync()};
document.getElementById('regenerate').onclick=()=>{seed+=7919;generate();sync()};
generate();sync();
function frame(t){if(playing)clock+=Math.min(.05,(t-(lastTime||t))/1000);lastTime=t;draw();requestAnimationFrame(frame)}
requestAnimationFrame(frame);
