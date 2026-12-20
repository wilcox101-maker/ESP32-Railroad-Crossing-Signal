#pragma once
#include <pgmspace.h>
#include "config.h"  // SITE_NAME

// Single-page web UI. GET /api/state, GET /api/bells, POST /api/set, POST /api/strike.
static const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>)HTML" SITE_NAME R"HTML(</title>
<style>
:root{--bg:#15120f;--card:#221e1a;--fg:#f1ece2;--mut:#a89f92;--lamp:#ff0a00;--sign:#f2c200;--rail:#8d939a;--tie:#5a3d26}
*{box-sizing:border-box}
/* Ballast: night gravel under the page */
body{margin:0;font-family:system-ui,sans-serif;color:var(--fg);background-color:var(--bg);
 background-image:radial-gradient(#2a241e 1px,transparent 1.5px),radial-gradient(#1d1915 1px,transparent 1.5px);
 background-size:9px 9px,13px 13px;background-position:0 0,4px 6px}
header{padding:12px 16px 10px;display:flex;justify-content:space-between;align-items:center;gap:10px;background:#0e0c0a}
.brand{display:flex;align-items:center;gap:10px}
h1{font-size:1.15rem;margin:0;letter-spacing:.06em;text-transform:uppercase;font-family:"Arial Narrow",Arial,sans-serif;font-stretch:condensed;font-weight:800}
/* Track under the header: two steel rails over wooden ties */
.track{height:20px;background:
 linear-gradient(var(--rail),var(--rail)) 0 4px/100% 3px no-repeat,
 linear-gradient(var(--rail),var(--rail)) 0 13px/100% 3px no-repeat,
 repeating-linear-gradient(90deg,var(--tie) 0 9px,transparent 9px 22px);background-color:#0e0c0a}
main{max-width:540px;margin:auto;padding:14px}
.card{background:var(--card);border-radius:10px;padding:14px;margin-bottom:14px;border:1px solid #352e27;box-shadow:0 2px 0 #0008}
/* Section titles as yellow railway signs */
.card>b,.row>b{display:inline-block;background:var(--sign);color:#111;padding:3px 10px;border-radius:4px;border:2px solid #111;
 box-shadow:0 0 0 2px var(--sign);font-family:"Arial Narrow",Arial,sans-serif;font-weight:800;letter-spacing:.06em;text-transform:uppercase;font-size:.85rem}
/* Lamp panel: the crossing mast's black backplate */
.mast{background:#0b0b0b;border:2px solid #333;border-radius:12px;padding:10px 6px 8px}
.strip{display:flex;gap:3px;justify-content:center;margin:6px 0 4px}
.px{width:15px;height:28px;border-radius:3px;background:#200}
.strip .gap{width:14px}
.xbuck{text-align:center;color:var(--mut);font-size:.75rem;letter-spacing:.3em;margin-top:6px}
.btns{display:flex;gap:10px}
button{flex:1;padding:14px;border:0;border-radius:8px;font-size:1rem;font-weight:600;cursor:pointer;background:#3a332c;color:var(--fg);
 border-bottom:3px solid #0006}
button:active{transform:translateY(1px);border-bottom-width:2px}
button.on{background:#2d7a2d}button.off{background:#b3160a}button.small{padding:9px;font-size:.85rem;font-weight:500}
button.train{width:100%;margin-top:10px;background:#7a5a12;font-size:1.05rem}
button.danger{background:transparent;border:2px solid #b3160a;color:#ff8a80;margin-top:14px}
@keyframes blink{50%{opacity:.35}}
.pill.live{animation:blink 1.3s step-end infinite}
label{display:block;margin:12px 0 4px;font-size:.88rem;color:var(--mut)}
.row{display:flex;justify-content:space-between;align-items:center;gap:10px}
input[type=range]{width:100%}
input{accent-color:var(--sign)}
select,input[type=number]{width:100%;padding:8px;border-radius:6px;border:1px solid #444;background:#111;color:var(--fg)}
input[type=color]{width:56px;height:34px;border:0;background:none;padding:0}
.sw{display:flex;gap:6px;flex-wrap:wrap}.sw span{width:26px;height:26px;border-radius:50%;cursor:pointer;border:2px solid #444}
.val{color:var(--fg);font-variant-numeric:tabular-nums}
.status{font-size:.85rem;color:var(--mut)}
.pill{display:inline-block;padding:2px 9px;border-radius:999px;font-size:.78rem;background:#333}
.pill.live{background:#b3160a}
.hint{font-size:.75rem;color:var(--mut);margin-top:3px}
</style></head><body>
<header><div class="brand">
<svg width="40" height="40" viewBox="0 0 40 40" aria-hidden="true"><g transform="translate(20 20)">
<rect x="-19" y="-4" width="38" height="8" rx="1" fill="#f4f1e8" stroke="#111" stroke-width="1.5" transform="rotate(35)"/>
<rect x="-19" y="-4" width="38" height="8" rx="1" fill="#f4f1e8" stroke="#111" stroke-width="1.5" transform="rotate(-35)"/>
<circle r="2" fill="#111"/></g></svg>
<h1>)HTML" SITE_NAME R"HTML(</h1></div><span id="pill" class="pill">idle</span></header>
<div class="track"></div>
<main>
<div class="card mast">
 <div class="strip" id="strip"></div>
 <div class="xbuck">LED 1-12 &nbsp;·&nbsp; LED 13-24</div>
</div>

<div class="card">
 <div class="btns">
  <button class="on" onclick="setv({mode:1})">ON</button>
  <button class="off" onclick="setv({mode:0})">OFF</button>
 </div>
 <div class="btns" style="margin-top:10px">
  <button class="small" onclick="setv({mode:2})">Lamp test (steady)</button>
  <button class="small" onclick="post('/api/strike')">Test bell</button>
 </div>
 <label>Volume <span class="val" id="vol2_v"></span>%</label>
 <input type="range" id="vol2" min="0" max="100" step="1">
 <div class="hint">Output limited to ~2.5 W peak for the 3 W / 4 Ω speaker.</div>
 <p class="status" id="status">—</p>
</div>

<div class="card">
 <b>Trains</b>
 <button class="train" id="trainbtn" onclick="post('/api/scene',S&&S.train?'stop=1':'')">&#128642; A train comes by</button>
 <div class="hint">The crossing comes on, the horn sounds the crossing call as the train approaches, then wheels and rumble as it passes, and the crossing clears. On the board: hold Button1 for 3 s.</div>
 <label>Horn signal</label>
 <select id="hcall"></select>
 <div class="btns" style="margin-top:10px">
  <button class="small" onclick="post('/api/horn','type=0&amp;call='+$('hcall').value)">Diesel horn</button>
  <button class="small" onclick="post('/api/horn','type=1&amp;call='+$('hcall').value)">Steam whistle</button>
  <button class="small" onclick="post('/api/locobell')">Engine bell</button>
 </div>
 <label>Auto demo: a train comes by every</label>
 <select id="demo"><option value="0">Off</option><option value="2">~2 min</option><option value="5">~5 min</option><option value="10">~10 min</option><option value="20">~20 min</option><option value="30">~30 min</option><option value="60">~60 min</option></select>
</div>

<div class="card">
 <b>Country preset</b>
 <select id="preset" style="margin-top:8px"></select>
 <div class="hint">Sets the pattern, colour, speed, white lamp and bell to match that country's crossings. Bells are synthesised; the US, Japanese, French and German ones are fitted to recordings of real crossings.</div>
</div>

<div class="card">
 <b>Lights</b>
 <label>Pattern</label>
 <select id="pat">
  <option value="0">Alternating (standard)</option>
  <option value="1">Alternating with dark gap</option>
  <option value="2">Unison (both together)</option>
  <option value="3">Alternating double-flash</option>
  <option value="4">Wig-wag sweep</option>
  <option value="5">Amber, then flashing red (UK)</option>
  <option value="6">Amber, then steady red (Germany)</option>
 </select>
 <label>Colour</label>
 <div class="row"><input type="color" id="col">
  <div class="sw" id="sw"></div></div>
 <label>Speed <span class="val" id="fpm_v"></span> flashes/min per lamp</label>
 <input type="range" id="fpm" min="20" max="120" step="1">
 <div class="hint">US MUTCD range is 35–65.</div>
 <label>Brightness <span class="val" id="bri_v"></span></label>
 <input type="range" id="bri" min="10" max="255" step="1">
 <label>Lamp style</label>
 <select id="style"><option value="0">LED signal (instant)</option><option value="1">Incandescent (filament fade)</option></select>
 <label>White "safe" lamp when clear (LED 5-8 &amp; 17-20)</label>
 <select id="idle"><option value="0">Off</option><option value="1">Flashing</option><option value="2">Steady</option></select>
 <label>Amber phase time (s)</label>
 <input type="number" id="amber" min="0" max="30">
</div>

<div class="card">
 <div class="row"><b>Bell</b><label style="margin:0"><input type="checkbox" id="bell"> enabled</label></div>
 <label>Bell type</label>
 <select id="btype"></select>
 <label>Volume <span class="val" id="vol_v"></span>%</label>
 <input type="range" id="vol" min="0" max="100" step="1">
 <label>Rate <span class="val" id="brate_v"></span> /min</label>
 <input type="range" id="brate" min="30" max="1200" step="10">
 <label style="margin-top:8px"><input type="checkbox" id="sync"> Strike in time with the flashing lights</label>
 <label>Tune <span class="val" id="tune_v"></span>%</label>
 <input type="range" id="tune" min="50" max="200" step="1">
 <label>Silence bell after (s, 0 = ring throughout)</label>
 <input type="number" id="bstop" min="0" max="600">
</div>

<div class="card">
 <b>Timing &amp; settings</b>
 <label>Auto-clear after (s, 0 = never)</label>
 <input type="number" id="auto" min="0" max="3600">
 <label>Trigger input clear delay (s)</label>
 <input type="number" id="tclr" min="0" max="600">
 <button class="danger" onclick="if(confirm('Reset all settings to the defaults (preset 1, USA / Canada classic gong)?'))post('/api/reset')">Reset all settings</button>
 <div class="hint">Puts every setting back to the defaults and clears the crossing. The Wi-Fi name and password don't change.</div>
</div>
<p class="status" id="net"></p>
</main>
<script>
const $=id=>document.getElementById(id);
let S=null,t0=performance.now(),base=0;
const N=24,px=[];
(function(){const st=$('strip');for(let i=0;i<N;i++){if(i===12){const g=document.createElement('div');g.className='gap';st.appendChild(g);}
 const d=document.createElement('div');d.className='px';st.appendChild(d);px.push(d);}})();
['#ff0a00','#ff2000','#ff6a00','#ffb000','#ffffff','#00ff40','#0060ff'].forEach(c=>{const s=document.createElement('span');
 s.style.background=c;s.onclick=()=>setv({col:c});$('sw').appendChild(s);});
function post(u,b){return fetch(u,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:b||''}).then(r=>r.json()).then(s=>{t0=performance.now();apply(s);}).catch(()=>{});}
function setv(o){post('/api/set',new URLSearchParams(o).toString());}
for(const id of ['fpm','bri','vol','brate','tune']){
 $(id).addEventListener('input',e=>$(id+'_v').textContent=e.target.value);
 $(id).addEventListener('change',e=>setv({[id]:e.target.value}));}
for(const id of ['style','pat','btype','bstop','auto','tclr','amber','idle','preset','demo']) $(id).onchange=e=>setv({[id]:e.target.value});
$('sync').onchange=e=>setv({sync:e.target.checked?1:0});
$('vol2').addEventListener('input',e=>{$('vol2_v').textContent=e.target.value;$('vol').value=e.target.value;$('vol_v').textContent=e.target.value;});
$('vol2').addEventListener('change',e=>setv({vol:e.target.value}));
$('vol').addEventListener('input',e=>{$('vol2').value=e.target.value;$('vol2_v').textContent=e.target.value;});
$('col').onchange=e=>setv({col:e.target.value});
$('bell').onchange=e=>setv({bell:e.target.checked?1:0});
fetch('/api/presets').then(r=>r.json()).then(list=>{list.forEach((n,i)=>{const o=document.createElement('option');o.value=i;o.textContent=n;$('preset').appendChild(o);});
 if(S)$('preset').value=S.preset;});
fetch('/api/horncalls').then(r=>r.json()).then(list=>{list.forEach((n,i)=>{const o=document.createElement('option');o.value=i;o.textContent=n;$('hcall').appendChild(o);});});
fetch('/api/bells').then(r=>r.json()).then(list=>{list.forEach((b,i)=>{const o=document.createElement('option');o.value=i;o.textContent=b.name;$('btype').appendChild(o);});
 if(S)$('btype').value=S.btype;});
function apply(s){
 const first=!S;S=s;base=s.elapsed_ms;const ed=document.activeElement;
 for(const id of ['fpm','bri','vol','brate','tune','bstop','auto','tclr','amber']){
  if($(id)!==ed||first)$(id).value=s[id];
  if($(id+'_v'))$(id+'_v').textContent=s[id];}
 for(const id of ['style','pat','btype','idle','preset','demo']) if($(id)!==ed)$(id).value=s[id];
 $('trainbtn').textContent=s.train?'Stop the train':'\u{1F682} A train comes by';
 $('sync').checked=!!s.sync;
 if($('vol2')!==ed)$('vol2').value=s.vol; $('vol2_v').textContent=s.vol;
 if($('col')!==ed)$('col').value=s.col;
 document.documentElement.style.setProperty('--lamp',s.col);
 $('bell').checked=!!s.bell;
 const m=['idle','ACTIVE','lamp test'][s.mode];
 $('pill').textContent=m;$('pill').className='pill'+(s.mode?' live':'');
 $('status').textContent=s.mode?(`Active ${Math.floor(s.elapsed_ms/1000)}s · source: ${s.src}`+(s.ringing?' · bell ringing':'')+` · LEDs ~${s.led_ma} mA`+(s.plim?' (power-capped)':'')):'Crossing clear';
 $('net').textContent=`AP ${s.ap} (${s.apip})`+(s.staip?` · LAN ${s.staip}`:'');
}
// Preview mirrors the firmware patterns (approximate; the strip is the reference).
const win=(p,a,b)=>p>=a&&p<b;
function levels(){
 const out=new Array(N).fill(0);let col=S?S.col:'#ff0a00';
 if(S&&!S.mode&&S.idle){const on=S.idle===2||(performance.now()%1500)<500;
  if(on)for(let i=0;i<N;i++){const k=i%12;if(k>=4&&k<=7)out[i]=.55;}return[out,'#b4c8ff'];}
 if(!S||!S.mode)return[out,col];
 if(S.mode===2){out.fill(1);return[out,col];}
 const T=60000/S.fpm,e=base+(performance.now()-t0),p=(e%T)/T;let l=0,r=0;
 switch(S.pat){
  case 1:l=win(p,0,.42);r=win(p,.5,.92);break;
  case 2:l=r=p<.5;break;
  case 3:l=win(p,0,.12)||win(p,.2,.32);r=win(p,.5,.62)||win(p,.7,.82);break;
  case 4:{const tri=p<.5?p*2:2-p*2,pos=tri*(N-1);for(let i=0;i<N;i++){const d=(i-pos)/2.2;out[i]=Math.exp(-d*d);}return[out,col];}
  case 6:l=r=1;if(e<S.amber*1000)col='#ff6a00';break;
  case 5:if(e<S.amber*1000){l=r=1;col='#ff6a00';}else{const p2=((e-S.amber*1000)%T)/T;l=p2<.5;r=!l;}break;
  default:l=p<.5;r=!l;}
 for(let i=0;i<12;i++){out[i]=+l;out[i+12]=+r;}return[out,col];}
function anim(){const[lv,col]=levels();
 for(let i=0;i<N;i++){const v=lv[i];px[i].style.background=v>0.02?col:'#200';px[i].style.opacity=v>0.02?(0.35+0.65*v):1;
  px[i].style.boxShadow=v>0.5?`0 0 10px 2px ${col}`:'none';}
 requestAnimationFrame(anim);}
function poll(){fetch('/api/state').then(r=>r.json()).then(s=>{t0=performance.now();apply(s);}).catch(()=>{}).finally(()=>setTimeout(poll,1000));}
poll();anim();
</script></body></html>)HTML";
