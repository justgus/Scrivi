// Drawing core transcribed from T01.1; host state replaced with HTML controls.
const c=document.getElementById('trunk'),g=c.getContext('2d');
let sx=0,sy=0,motion=true,t=0,last=0;
const W=900,H=580;
const shapes=Array.from({length:24},(_,i)=>({x:(i*173.73+45)%W,y:(i*117.29+63)%H,r:32+(i*17.29)%104,k:i%3,a:i*1.37,p:i*2.39}));
function outline(k,r){g.beginPath();if(k===0){const w=r,h=r*.67,d=r*.17;[[-w+d,-h],[w-d,-h],[w,-h+d],[w,h-d],[w-d,h],[-w+d,h],[-w,h-d],[-w,-h+d]].forEach(([x,y],j)=>j?g.lineTo(x,y):g.moveTo(x,y))}else{let n=k===1?3:5;for(let j=0;j<n;j++){let a=j*Math.PI*2/n-Math.PI/2;let x=Math.cos(a)*r,y=Math.sin(a)*r;j?g.lineTo(x,y):g.moveTo(x,y)}}g.closePath()}
const entries=[
{x:75,y:100,w:218,h:145,title:'The Glass Orchard',sub:'Complete manuscript',kind:0},
{x:345,y:86,w:190,h:105,title:'An unexpected visitor',sub:'Recovered passage',kind:1},
{x:605,y:122,w:218,h:172,title:'The Northern Road',sub:'Suspended manuscript',kind:0},
{x:190,y:326,w:204,h:116,title:'The conversation at dusk',sub:'Recovered scene',kind:1},
{x:473,y:316,w:170,h:100,title:'A different ending',sub:'Alternative passage',kind:1},
{x:800,y:370,w:220,h:145,title:'The Silent Kingdom',sub:'Complete manuscript',kind:0},
{x:103,y:580,w:210,h:145,title:'The Watchmaker',sub:'Suspended manuscript',kind:0},
{x:450,y:578,w:180,h:110,title:'The forgotten letter',sub:'Recovered passage',kind:1}];
function draw(){g.fillStyle='#e9e2d0';g.fillRect(0,0,W,H);for(const s of shapes){g.save();g.translate(s.x+Math.sin(t*.17+s.p)*23,s.y+Math.cos(t*.13+s.p)*19);g.rotate(s.a+t*.019*(s.k===1?-1:1));let r=s.r*(1+.045*Math.sin(t*.4+s.p));g.strokeStyle='#a99c7c';g.lineWidth=1.5;g.globalAlpha=.55;outline(s.k,r);g.stroke();g.globalAlpha=.36;g.lineWidth=1;outline(s.k,r*.89);g.stroke();if(s.k===0||s.k===2){g.globalAlpha=.24;outline(s.k,r*.67);g.stroke()}g.restore()}
g.save();g.translate(-sx,-sy);entries.forEach((e,i)=>{g.save();g.translate(e.x,e.y);g.rotate((i%3-1)*.035);g.shadowColor='#534a3b55';g.shadowBlur=13;g.shadowOffsetY=6;g.shadowOffsetX=3;g.fillStyle=e.kind?'#f4ead4':['#456359','#655b70','#526d72'][i%3];g.beginPath();g.roundRect(0,0,e.w,e.h,4);g.fill();g.shadowColor='transparent';g.strokeStyle=e.kind?'#b7a98e':'#b7a887';g.lineWidth=1;g.stroke();g.strokeRect(8,8,e.w-16,e.h-16);g.fillStyle=e.kind?'#605747':'#eee2c7';g.font='16px Georgia';g.fillText(e.title,16,31,e.w-32);g.font='12px sans-serif';g.globalAlpha=.75;g.fillText(e.sub,16,51,e.w-32);g.globalAlpha=.65;g.strokeStyle=g.fillStyle;if(e.kind){for(let j=0;j<3;j++){g.beginPath();g.moveTo(16,68+j*9);g.lineTo(e.w-24-j*14,68+j*9);g.stroke()}}else{g.beginPath();g.arc(e.w/2,e.h*.69,22,0,Math.PI*2);g.stroke();g.beginPath();g.moveTo(e.w/2,e.h*.69-17);g.lineTo(e.w/2+13,e.h*.69);g.lineTo(e.w/2,e.h*.69+17);g.lineTo(e.w/2-13,e.h*.69);g.closePath();g.stroke()}g.restore()});g.restore()}
document.getElementById('sx').oninput=e=>{sx=+e.target.value;draw()};document.getElementById('sy').oninput=e=>{sy=+e.target.value;draw()};document.getElementById('motion').onchange=e=>{motion=e.target.checked;draw()};document.getElementById('reset').onclick=()=>{sx=sy=0;document.getElementById('sx').value=0;document.getElementById('sy').value=0;draw()};
function frame(now){if(motion)t+=Math.min(.05,(now-(last||now))/1000);last=now;draw();requestAnimationFrame(frame)}draw();requestAnimationFrame(frame);
