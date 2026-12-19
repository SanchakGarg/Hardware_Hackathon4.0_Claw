// The control page served at http://192.168.4.1 (self-contained: the board's
// network has no internet, so no fonts or scripts are fetched from elsewhere).
#pragma once

#include <pgmspace.h>

const char INDEX_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#0e1626">
<title>Gripper wrist</title>
<style>
:root{--bg:#0e1626;--panel:#142036;--well:#0a1120;--line:#233352;--ink:#e6ecf6;--mute:#8e9ab2;
  --acc:140,191,255;--go:26,199,255;color-scheme:dark}
*{box-sizing:border-box;margin:0}
html{background:var(--bg)}
body{min-height:100vh;color:var(--ink);font:16px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;
  font-variant-numeric:tabular-nums;-webkit-tap-highlight-color:transparent;
  background:radial-gradient(110vmax 70vmax at 12% -15%,rgba(var(--acc),.17),transparent 62%) no-repeat,var(--bg)}
.wrap{max-width:1000px;margin:0 auto;padding:18px 16px 36px;display:grid;gap:18px}
.col{display:grid;gap:18px;align-content:start}
.top{display:flex;justify-content:space-between;align-items:center;gap:12px}
h1{font-size:17px;font-weight:650}
.link{font-size:13px;color:var(--mute);display:flex;align-items:center;gap:7px;text-align:right}
.link::before{content:"";flex:none;width:8px;height:8px;border-radius:50%;background:#56627a}
.link.on::before{background:rgb(41,245,148);box-shadow:0 0 8px rgba(41,245,148,.8)}
.hero{display:grid;grid-template-columns:minmax(124px,172px) 1fr;gap:18px;align-items:center}
.emblem{width:100%;height:auto;display:block;overflow:visible}
.plate{fill:var(--well);stroke:rgba(var(--acc),.28)}
.track{fill:none;stroke:rgba(var(--acc),.16);stroke-width:2}
.arc{fill:none;stroke:rgb(var(--acc));stroke-width:3.5;stroke-linecap:round;transition:stroke-dashoffset .25s linear}
#dots circle{fill:rgb(var(--acc))}
.pct{fill:var(--ink);font:700 40px "Avenir Next Condensed","Roboto Condensed","Arial Narrow",sans-serif-condensed,system-ui,sans-serif;text-anchor:middle}
.pctl{fill:var(--mute);font-size:14px;text-anchor:middle}
.hero>div{min-width:0}
.mode{font:800 64px/.95 "Avenir Next Condensed","Roboto Condensed","Arial Narrow",sans-serif-condensed,system-ui,sans-serif;
  color:rgb(var(--acc));letter-spacing:-.01em;white-space:nowrap}
.sub{margin-top:8px;font-size:15px;color:var(--ink);opacity:.82;max-width:34ch}
.read{display:flex;flex-wrap:wrap;gap:8px 20px;margin-top:14px}
.read dt{font-size:12px;color:var(--mute)}
.read dd{font-size:21px;font-weight:650;margin:0}
.read small{font-size:13px;font-weight:500;color:var(--mute);margin-left:2px}
.controls{display:grid;gap:10px}
.row{display:grid;grid-template-columns:1fr 1fr;gap:10px}
button{font:inherit;font-size:17px;font-weight:650;color:var(--ink);background:var(--panel);border:1px solid var(--line);
  border-radius:14px;min-height:58px;padding:0 16px;cursor:pointer;touch-action:manipulation;
  transition:transform .08s}
button:active:not(:disabled){transform:scale(.97)}
button:disabled{opacity:.35;cursor:default}
button.go{background:rgb(var(--go));border-color:transparent;color:#05121e}
button.go:disabled{background:var(--panel);border-color:var(--line);color:var(--ink)}
button.stop{border-color:rgba(255,51,61,.55)}
:focus-visible{outline:2px solid rgb(var(--go));outline-offset:2px}
.msg{min-height:1.45em;font-size:14px;color:var(--mute)}
.panel{background:var(--panel);border:1px solid var(--line);border-radius:18px;padding:16px}
h2{font-size:16px;font-weight:650}
.head{display:flex;justify-content:space-between;align-items:baseline;gap:6px 14px;flex-wrap:wrap;margin-bottom:10px}
.figs{display:flex;gap:16px;font-size:13px;color:var(--mute)}
.figs b{color:var(--ink);font-size:17px;font-weight:650}
canvas{width:100%;height:200px;display:block}
.ticks{display:flex;justify-content:space-between;font-size:12px;color:var(--mute);margin-top:4px}
.hint{font-size:13px;color:var(--mute);margin:6px 0 4px;max-width:62ch}
.field{display:flex;justify-content:space-between;align-items:baseline;gap:10px;margin-top:16px}
.field label{font-weight:600}
output{font-weight:650}
input[type=range]{width:100%;height:34px;margin:2px 0 0;accent-color:rgb(var(--go))}
.travel{position:relative;height:10px;border-radius:5px;background:var(--well);margin-top:16px}
.span{position:absolute;top:0;bottom:0;border-radius:5px;background:rgba(var(--go),.5)}
.mark{position:absolute;top:-5px;width:4px;height:20px;border-radius:2px;background:var(--ink);margin-left:-2px;transition:left .25s linear}
.num{display:flex;align-items:center;gap:6px;font-weight:600}
.num input{width:86px;font:inherit;font-weight:650;color:var(--ink);background:var(--well);border:1px solid var(--line);
  border-radius:10px;padding:8px 10px;text-align:right}
footer{display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap}
footer button{min-height:44px;font-size:15px;background:transparent}
.meta{display:flex;gap:6px 16px;flex-wrap:wrap;font-size:13px;color:var(--mute)}
body.lost main .col{opacity:.45;pointer-events:none}
@media (min-width:780px){.wrap{grid-template-columns:1fr 1.1fr;column-gap:26px;padding-top:26px}.top,footer{grid-column:1/-1}}
@media (prefers-reduced-motion:reduce){*{transition:none!important}}
</style>
</head>
<body>
<main class="wrap">
  <header class="top">
    <h1>Gripper wrist</h1>
    <p id="link" class="link" role="status">Connecting</p>
  </header>

  <div class="col">
    <section class="hero" aria-live="polite">
      <svg class="emblem" viewBox="0 0 200 200" aria-hidden="true">
        <circle class="plate" cx="100" cy="100" r="97"/>
        <circle class="track" cx="100" cy="100" r="80"/>
        <circle id="arc" class="arc" cx="100" cy="100" r="80" transform="rotate(-90 100 100)"/>
        <g id="dots"></g>
        <text id="pct" class="pct" x="100" y="110">–</text>
        <text class="pctl" x="100" y="133">closed</text>
      </svg>
      <div>
        <p id="mode" class="mode">Connecting</p>
        <p id="sub" class="sub">Looking for the gripper</p>
        <dl class="read">
          <div><dt>Current</dt><dd><span id="amps">–</span><small>A</small></dd></div>
          <div><dt>Pulse</dt><dd><span id="us">–</span><small>µs</small></dd></div>
          <div><dt>Servo power</dt><dd id="pwr">–</dd></div>
        </dl>
      </div>
    </section>

    <section class="controls" aria-label="Controls">
      <div class="row">
        <button id="on" data-c="enable">Power on</button>
        <button id="off" data-c="disable" class="stop">Power off</button>
      </div>
      <div class="row">
        <button id="grip" data-c="grip" class="go">Grip</button>
        <button id="rel" data-c="ungrip">Release</button>
      </div>
      <p id="msg" class="msg" role="status" aria-live="polite"></p>
    </section>
  </div>

  <div class="col">
    <section class="panel">
      <div class="head">
        <h2>Servo current</h2>
        <p class="figs"><span><b id="now">–</b> A now</span><span><b id="peak">–</b> A peak</span></p>
      </div>
      <canvas id="plot" role="img" aria-label="Servo current over the last 10 seconds"></canvas>
      <div class="ticks"><span>10 s ago</span><span>now</span></div>
    </section>

    <section class="panel">
      <h2>Servo range</h2>
      <p class="hint">Each change is saved when you let go. If the gripper is resting at that end it moves there straight away, so you can find each limit by eye.</p>
      <div class="field"><label for="min">Open position (min)</label><output id="minOut" for="min">–</output></div>
      <input id="min" type="range" min="500" max="2500" step="10">
      <div class="field"><label for="max">Closed position (max)</label><output id="maxOut" for="max">–</output></div>
      <input id="max" type="range" min="500" max="2500" step="10">
      <div class="travel" aria-hidden="true"><div id="span" class="span"></div><div id="mark" class="mark" hidden></div></div>
      <div class="ticks"><span id="loT">500 µs</span><span id="hiT">2500 µs</span></div>
      <div class="field"><label for="trip">Trip current</label><span class="num"><input id="trip" type="number" min="0" max="5" step="0.05" inputmode="decimal"> A</span></div>
      <p class="hint">Servo power is cut if the current stays above this for 0.3 s. Set it to 0 to turn the trip off.</p>
    </section>
  </div>

  <footer>
    <button id="demo" data-c="demo">Play demo</button>
    <p class="meta"><span id="pot"></span><span id="who"></span><span id="up"></span></p>
  </footer>
</main>

<script>
const $=id=>document.getElementById(id);
const COL={BOOT:[140,191,255],OFF:[255,51,61],READY:[41,245,148],GRABBED:[255,194,46],FAULT:[255,26,15]};
const GA=[26,199,255],GB=[179,115,255];
const NAME={BOOT:'Starting',OFF:'Off',READY:'Ready',GRIPPING:'Gripping',GRABBED:'Grabbed',OPENING:'Opening',FAULT:'Fault'};
const N=16,MAXN=500,R=80,CIRC=2*Math.PI*R;
const reduce=matchMedia('(prefers-reduced-motion: reduce)').matches;
let st=null,seq=0,data=[],acc=COL.BOOT,mode='',modeT0=0,gen=0,isOnline=false,msgTimer=0;
const drag={min:false,max:false};

// The 16 dots copy the LED ring's animations.
const dots=[];
for(let i=0;i<N;i++){
  const a=2*Math.PI*i/N,c=document.createElementNS('http://www.w3.org/2000/svg','circle');
  c.setAttribute('cx',(100+R*Math.sin(a)).toFixed(2));c.setAttribute('cy',(100-R*Math.cos(a)).toFixed(2));
  c.setAttribute('r',4);$('dots').appendChild(c);dots.push(c);
}
$('arc').style.strokeDasharray=CIRC;$('arc').style.strokeDashoffset=CIRC;
const clamp=(v,a,b)=>Math.min(b,Math.max(a,v));
const breathe=(t,p)=>.5-.5*Math.cos(2*Math.PI*t/p);
function comet(i,h,tail){const d=(((h-i)%N)+N)%N;if(d>N-1)return 1-(N-d);const k=Math.max(0,1-d/tail);return k*k}
function spot(i,p,w){const d=((((i-p)%N)+N+N/2)%N)-N/2;return Math.exp(-d*d/(2*w*w))}
function level(m,t,p,i){
  switch(m){
    case 'OFF':return .15+.1*breathe(t,4)+.5*spot(i,t/7*N,1.3);
    case 'READY':{const h=t/2.2*N;return .12+.88*Math.max(comet(i,h,7),.3*comet(i,h+N/2,4))}
    case 'GRIPPING':case 'OPENING':{const j=m==='OPENING'?(N-i)%N:i,h=t*(.55+.9*p)*N;let v=0;
      for(let k=0;k<3;k++)v=Math.max(v,comet(j,h+k*N/3,3.5));return .12+.3*clamp(p*N-i,0,1)+.8*v}
    case 'GRABBED':return .45+.35*(.5+.5*Math.sin(2*Math.PI*(t*.3+2*i/N)));
    case 'FAULT':{const h=t/.7*N;return .2+.3*breathe(t,.5)+.8*Math.max(comet(i,h,3),comet(i,h+N/2,3))}
    default:return .35+.4*breathe(t+i/N,1.2);
  }
}
function still(m,p,i){return m==='GRIPPING'||m==='OPENING'?.15+.85*clamp(p*N-i,0,1):m==='OFF'?.25:.8}
function tick(now){
  if(st){const t=(now-modeT0)/1000,p=st.anim;
    dots.forEach((d,i)=>{const v=clamp(reduce?still(st.mode,p,i):level(st.mode,t,p,i),0,1);
      d.setAttribute('fill-opacity',(.12+.88*v).toFixed(2));d.setAttribute('r',(3.4+2.6*v).toFixed(2))})}
  requestAnimationFrame(tick);
}
requestAnimationFrame(tick);

function accent(s){return s.mode==='GRIPPING'||s.mode==='OPENING'?GA.map((v,k)=>Math.round(v+(GB[k]-v)*s.anim)):(COL[s.mode]||COL.BOOT)}
function subline(s){
  if(s.demo)return 'Demo: every screen in turn, servo power stays off';
  const pc=Math.round(s.pos*100);
  switch(s.mode){
    case 'BOOT':return 'Starting up';
    case 'OFF':return pc>0?`Servo power off, stopped at ${pc}% closed`:'Servo power off';
    case 'READY':return pc>0?`Stopped at ${pc}% closed`:'Open and ready to grip';
    case 'GRIPPING':return `Closing to ${s.max} µs`;
    case 'OPENING':return `Opening to ${s.min} µs`;
    case 'GRABBED':return s.power?'Holding at the closed position':`Gripped at ${pc}% closed: the fingers stalled on the object, servo power is off and the worm holds it`;
    case 'FAULT':return s.fault==='stuck while opening'?'Stuck while opening: the current stayed above the trip level, so power was cut. Check what is blocking the fingers, then release again.':s.fault==='over-current'?'Power was cut: the current stayed above the trip level. Release or power on to carry on.':`Power was cut: ${s.fault}`;
  }
  return '';
}
// The state word is as big as its column allows.
function fit(){const el=$('mode');el.style.fontSize='';const w=el.clientWidth;
  if(el.scrollWidth>w)el.style.fontSize=Math.floor(64*w/el.scrollWidth)+'px'}
function setMode(t){if($('mode').textContent!==t){$('mode').textContent=t;fit()}}
function dur(s){return s<60?`${s} s`:s<3600?`${Math.floor(s/60)} min`:`${Math.floor(s/3600)} h ${Math.floor(s%3600/60)} min`}
function out(k){$(k+'Out').textContent=$(k).value+' µs'}
function travel(){
  const lo=+$('min').min,hi=+$('min').max,a=+$('min').value,b=+$('max').value,f=v=>clamp((v-lo)/(hi-lo),0,1)*100;
  $('span').style.left=f(Math.min(a,b))+'%';$('span').style.width=Math.abs(f(b)-f(a))+'%';
  const m=$('mark');m.hidden=!(st&&st.power);if(st)m.style.left=f(st.us)+'%';
}

function render(s,settings){
  if(s.mode!==mode){mode=s.mode;modeT0=performance.now()}
  st=s;acc=accent(s);
  document.documentElement.style.setProperty('--acc',acc.join(','));
  setMode(NAME[s.mode]||s.mode);
  $('sub').textContent=subline(s);
  $('pct').textContent=Math.round(s.anim*100)+'%';
  $('arc').style.strokeDashoffset=CIRC*(1-s.anim);
  $('amps').textContent=s.a.toFixed(2);
  $('us').textContent=s.power?s.us:'–';
  $('pwr').textContent=s.power?'On':'Off';
  $('on').disabled=s.power&&!s.demo;
  $('off').disabled=!s.power&&s.mode!=='FAULT'&&!s.demo;
  $('grip').disabled=!s.power||s.pos>=1||s.mode==='GRIPPING';
  $('rel').disabled=s.pos<=0;
  $('demo').textContent=s.demo?'Stop demo':'Play demo';
  $('demo').disabled=!s.demo&&(s.power||s.mode==='FAULT');
  for(const k of ['min','max']){const el=$(k);el.min=s.lo;el.max=s.hi;if(settings&&!drag[k])el.value=s[k];out(k)}
  $('loT').textContent=s.lo+' µs';$('hiT').textContent=s.hi+' µs';
  if(settings&&document.activeElement!==$('trip'))$('trip').value=s.trip.toFixed(2);
  travel();
  $('now').textContent=s.a.toFixed(2);
  $('pot').textContent=`Pot ${s.pot} mV`;
  $('who').textContent=s.clients===1?'1 device on Wi-Fi':`${s.clients} devices on Wi-Fi`;
  $('up').textContent='Up '+dur(s.up);
}

const cv=$('plot'),g=cv.getContext('2d');
function nice(x){const p=Math.pow(10,Math.floor(Math.log10(x))),m=x/p;return(m<=1?1:m<=2?2:m<=2.5?2.5:m<=5?5:10)*p}
function draw(){
  const dpr=window.devicePixelRatio||1,w=cv.clientWidth,h=cv.clientHeight;
  if(!w)return;
  if(cv.width!==Math.round(w*dpr)||cv.height!==Math.round(h*dpr)){cv.width=Math.round(w*dpr);cv.height=Math.round(h*dpr)}
  g.setTransform(dpr,0,0,dpr,0,0);g.clearRect(0,0,w,h);
  const trip=st?st.trip:0;let lo=0,hi=.5,peak=0;
  for(const v of data){if(v<lo)lo=v;if(v>hi)hi=v;if(Math.abs(v)>peak)peak=Math.abs(v)}
  if(trip>0)hi=Math.max(hi,trip*1.12);
  const step=nice((hi-lo)/4);lo=Math.floor(lo/step)*step;hi=Math.ceil(hi*1.04/step)*step;
  const L=44,RP=8,T=10,B=6,W=w-L-RP,H=h-T-B,X=i=>L+W*i/(MAXN-1),Y=v=>T+H*(1-(v-lo)/(hi-lo));
  g.font='11px system-ui,-apple-system,sans-serif';g.lineWidth=1;g.textAlign='right';g.textBaseline='middle';
  for(let k=0;;k++){const v=lo+k*step;if(v>hi+step/2)break;const y=Math.round(Y(v))+.5;
    g.strokeStyle=Math.abs(v)<step/2?'rgba(230,236,246,.3)':'rgba(230,236,246,.08)';
    g.beginPath();g.moveTo(L,y);g.lineTo(w-RP,y);g.stroke();
    g.fillStyle='#8e9ab2';g.fillText(+v.toFixed(2)+' A',L-8,y)}
  if(trip>0){const y=Math.round(Y(trip))+.5;g.setLineDash([6,5]);g.strokeStyle='rgba(255,70,60,.85)';
    g.beginPath();g.moveTo(L,y);g.lineTo(w-RP,y);g.stroke();g.setLineDash([]);
    g.fillStyle='rgb(255,110,100)';g.textAlign='left';g.textBaseline='bottom';g.fillText('Trip '+trip.toFixed(2)+' A',L+6,y-4)}
  const n=data.length,a=acc.join(',');
  if(n>1){
    const off=MAXN-n,trace=()=>{g.beginPath();for(let i=0;i<n;i++){const x=X(off+i),y=Y(data[i]);i?g.lineTo(x,y):g.moveTo(x,y)}};
    trace();g.lineTo(X(MAXN-1),Y(0));g.lineTo(X(off),Y(0));g.closePath();
    const gr=g.createLinearGradient(0,T,0,T+H);gr.addColorStop(0,`rgba(${a},.3)`);gr.addColorStop(1,`rgba(${a},0)`);
    g.fillStyle=gr;g.fill();
    trace();g.strokeStyle=`rgb(${a})`;g.lineWidth=2;g.lineJoin='round';g.stroke();
    g.fillStyle=`rgb(${a})`;g.beginPath();g.arc(X(MAXN-1),Y(data[n-1]),3.5,0,7);g.fill();
  }
  $('peak').textContent=n?peak.toFixed(2):'–';
}
addEventListener('resize',()=>{draw();fit()});

function say(t){$('msg').textContent=t;clearTimeout(msgTimer);msgTimer=setTimeout(()=>$('msg').textContent='',6000)}
const NO_ANSWER='The gripper didn’t answer. Check that this phone is still on its Wi-Fi.';
function online(on){
  isOnline=on;document.body.classList.toggle('lost',!on);$('link').classList.toggle('on',on);
  $('link').textContent=on?'Connected':'Not connected: join the gripper’s Wi-Fi';
  if(!on){setMode('Offline');$('sub').textContent='This page reconnects by itself once you’re back on the gripper’s Wi-Fi.'}
}
async function poll(){
  const g0=gen,ctl=new AbortController(),tm=setTimeout(()=>ctl.abort(),2500);
  try{
    const r=await fetch('/api/state?since='+seq,{signal:ctl.signal,cache:'no-store'});
    const s=await r.json();
    if(s.seq<seq)data=[];
    seq=s.seq;for(const v of s.s)data.push(v);
    if(data.length>MAXN)data.splice(0,data.length-MAXN);
    online(true);render(s,g0===gen);draw();
  }catch(e){if(isOnline||!st)online(false)}
  clearTimeout(tm);setTimeout(poll,isOnline?200:1000);
}

document.querySelectorAll('button[data-c]').forEach(b=>b.addEventListener('click',async()=>{
  b.disabled=true;
  try{const r=await fetch('/api/cmd?c='+b.dataset.c,{method:'POST'});say(await r.text())}catch(e){say(NO_ANSWER)}
}));
async function save(){
  gen++;
  const q=new URLSearchParams({min:$('min').value,max:$('max').value,trip:$('trip').value||'0'});
  try{const r=await fetch('/api/servo?'+q,{method:'POST'});say(await r.text())}catch(e){say(NO_ANSWER)}
  gen++;
}
for(const k of ['min','max']){const el=$(k);
  el.addEventListener('input',()=>{drag[k]=true;out(k);travel()});
  el.addEventListener('change',()=>{drag[k]=false;save()});
}
$('trip').addEventListener('change',save);
fit();poll();
</script>
</body>
</html>
)HTML";
