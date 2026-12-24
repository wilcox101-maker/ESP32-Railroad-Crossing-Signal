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
/* Stays at the top while the page scrolls: name, state, a task bar about the board, and the
   controls that must always be in reach: ON, OFF, Reset and the volume */
.top{position:sticky;top:0;z-index:9;box-shadow:0 3px 8px #000a}
/* The info chips wrap onto a second line on a narrow phone, so none is ever cut off */
.bar{display:flex;flex-wrap:wrap;justify-content:center;gap:4px 5px;padding:0 8px 6px;background:#0e0c0a;font-size:.7rem;color:var(--mut);white-space:nowrap}
.bar span{background:#1d1915;border:1px solid #352e27;border-radius:6px;padding:1px 6px}
.bar b{color:var(--fg);font-weight:600}
header{padding:12px 16px 8px;display:flex;justify-content:space-between;align-items:center;gap:10px;background:#0e0c0a}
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
/* The two lamps, each a ring of 12 LEDs, drawn where the LEDs really sit (from the eye calibration) */
.strip{display:flex;gap:26px;justify-content:center;margin:8px 0 4px}
.ring{position:relative;width:112px;height:112px;border-radius:50%;background:#050505;border:3px solid #2a2a2a}
.px{position:absolute;width:16px;height:16px;margin:-8px 0 0 -8px;border-radius:50%;background:#200}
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
.cliprow{display:flex;gap:6px;align-items:center;margin-top:8px}.cliprow b{width:1.4em;text-align:right}.cliprow input[type=text]{flex:1;min-width:0}.cliprow button{flex:0 0 auto;padding:9px 9px;font-size:.95rem}.cliprow input[type=file]{display:none}
.wlist{display:flex;flex-wrap:wrap;gap:6px;margin-top:8px}.wlist button{flex:1 1 45%;text-align:left}
input{accent-color:var(--sign)}
select,input[type=number],input[type=text],input[type=password],input[type=file]{box-sizing:border-box;width:100%;padding:8px;border-radius:6px;border:1px solid #444;background:#111;color:var(--fg)}
input[type=color]{width:56px;height:34px;border:0;background:none;padding:0}
.sw{display:flex;gap:6px;flex-wrap:wrap}.sw span{width:26px;height:26px;border-radius:50%;cursor:pointer;border:2px solid #444}
.val{color:var(--fg);font-variant-numeric:tabular-nums}
.status{font-size:.85rem;color:var(--mut)}
.pill{display:inline-block;padding:2px 9px;border-radius:999px;font-size:.78rem;background:#333}
.pill.live{background:#b3160a}
.hint{font-size:.75rem;color:var(--mut);margin-top:3px}
/* Kid-sized controls */
.banner{text-align:center;font-size:1.25rem;font-weight:800;padding:12px 10px;margin:0 0 14px;border-radius:10px;
 background:#2a241e;border:2px dashed #4a4036}
.banner.live{background:#3a1410;border-color:#b3160a}
.ctl{background:#0e0c0a;padding:2px 12px 4px}
.ctl .btns,.ctl .kidvol{max-width:512px;margin:auto}
.ctl button{flex:2;padding:11px 4px;font-size:1.3rem;font-weight:900;letter-spacing:.08em;white-space:nowrap}
.ctl button.rst{flex:1 0 auto;padding:11px 10px;font-size:.9rem;font-weight:700;letter-spacing:0;background:#3a332c}
/* A phone on its side is short: controls on one line, no track */
@media(max-height:480px) and (orientation:landscape){.top header{padding:5px 16px 4px}.top svg{width:26px;height:26px}.top .track{display:none}
 .ctl{display:flex;gap:14px;align-items:center;padding-bottom:6px}.ctl .btns,.ctl .kidvol{flex:1;margin:0;max-width:none}.ctl button,.ctl button.rst{padding-top:8px;padding-bottom:8px}}
.tiles{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin-top:12px}
.tile{display:flex;flex-direction:column;align-items:center;gap:4px;padding:14px 6px;font-size:1.05rem;font-weight:800;
 background:#3a332c;border:2px solid #4f463c}
.tile span,.snd span{font-size:2.6rem;line-height:1}
.tile:active,.snd:active{background:#4d4339}
.sounds{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin-top:12px}
.snd{display:flex;flex-direction:column;align-items:center;gap:4px;padding:12px 6px;font-weight:700;background:#3a332c}
.snd span{font-size:2rem}.snd.wide{grid-column:span 2;background:#7a5a12}
.xtiles{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px;margin-top:12px}
.xtile{display:flex;flex-direction:column;align-items:center;gap:2px;padding:10px 4px;font-size:.85rem;font-weight:700;background:#3a332c;border:2px solid #4f463c}
.xtile span{font-size:2rem;line-height:1}
.xtile.sel{border-color:var(--sign);background:#4a3f1c}
.snd.chime{background:#3a332c}
/* Kid volume: a thick track and a thumb big enough for small fingers */
.kidvol{display:flex;align-items:center;gap:10px}.kidvol span{font-size:1.7rem;line-height:1}
.kidvol .val{font-size:1.1rem;font-weight:800;min-width:2.2em;text-align:right}
.kidvol input{flex:1;min-width:0;height:44px;margin:0;-webkit-appearance:none;appearance:none;background:transparent}
.kidvol input::-webkit-slider-runnable-track{height:16px;border-radius:8px;background:linear-gradient(90deg,#4a4036,var(--sign))}
.kidvol input::-webkit-slider-thumb{-webkit-appearance:none;width:40px;height:40px;margin-top:-12px;border-radius:50%;background:#f4f1e8;border:4px solid #b3160a}
.kidvol input::-moz-range-track{height:16px;border-radius:8px;background:linear-gradient(90deg,#4a4036,var(--sign))}
.kidvol input::-moz-range-thumb{width:32px;height:32px;border-radius:50%;background:#f4f1e8;border:4px solid #b3160a}
.horns{display:grid;grid-template-columns:repeat(4,1fr);gap:6px;margin-top:10px}
.horns .xtile{padding:8px 2px}
.xtile i{font-style:normal;font-weight:900;color:var(--sign);letter-spacing:.12em;font-size:.95rem}
details.grown{margin-top:6px}
details.grown>summary{cursor:pointer;padding:12px 14px;margin-bottom:14px;border-radius:10px;background:var(--card);
 border:1px solid #352e27;color:var(--mut);font-weight:700;list-style:none}
details.grown>summary::-webkit-details-marker{display:none}
</style></head><body>
<div class="top"><header><div class="brand">
<svg width="40" height="40" viewBox="0 0 40 40" aria-hidden="true"><g transform="translate(20 20)">
<rect x="-19" y="-4" width="38" height="8" rx="1" fill="#f4f1e8" stroke="#111" stroke-width="1.5" transform="rotate(35)"/>
<rect x="-19" y="-4" width="38" height="8" rx="1" fill="#f4f1e8" stroke="#111" stroke-width="1.5" transform="rotate(-35)"/>
<circle r="2" fill="#111"/></g></svg>
<h1 id="sitename">)HTML" SITE_NAME R"HTML(</h1></div><span id="pill" class="pill">idle</span></header>
<div class="bar" id="bar" aria-label="Board status"><span id="b_net">&mdash;</span><span id="b_ip"></span><span id="b_vol"></span><span id="b_mem"></span><span id="b_up"></span><span id="b_fw"></span></div>
<div class="ctl">
 <div class="btns">
  <button class="on" onclick="setv({mode:1})">ON</button>
  <button class="off" onclick="stopAll()">OFF</button>
  <button class="rst" onclick="resetAll()">&#8635; Reset</button>
 </div>
 <div class="kidvol">
  <span>&#128264;</span>
  <input type="range" id="vol2" min="0" max="100" step="5" aria-label="Volume">
  <span>&#128266;</span>
  <span class="val" id="vol2_v"></span>
 </div>
</div>
<div class="track"></div></div>
<main>
<div class="card mast">
 <div class="strip" id="strip"></div>
 <div class="xbuck">LEFT LAMP &nbsp;·&nbsp; RIGHT LAMP</div>
</div>

<div class="banner" id="banner">Crossing is quiet</div>

<div class="card">
 <b>Pick a train!</b>
 <div class="tiles">
  <button class="tile" onclick="train(0)"><span>&#128643;</span>Freight</button>
  <button class="tile" onclick="train(1)"><span>&#128642;</span>Steam</button>
  <button class="tile" onclick="train(2)"><span>&#128646;</span>Passenger</button>
  <button class="tile" onclick="train(3)"><span>&#128644;</span>Bullet</button>
  <button class="tile" onclick="train(4)"><span>&#128648;</span>Europe</button>
  <button class="tile" onclick="train(5)"><span>&#128651;</span>Trolley</button>
 </div>
</div>

<div class="card">
 <b>Pick a crossing!</b>
 <div class="xtiles" id="xtiles"></div>
</div>

<div class="card">
 <b>Train talk!</b>
 <div class="hint">Engineers talk with the horn. Pick a horn, then tap what to say.</div>
 <div class="horns" id="horns"></div>
 <div class="xtiles" id="talk"></div>
</div>

<div class="card">
 <b>Pick a bell!</b>
 <div class="hint">Tap to hear it. It becomes the crossing's bell.</div>
 <div class="xtiles" id="bells"></div>
</div>

<div class="card">
 <b>Make a sound!</b>
 <div class="sounds">
  <button class="snd" onclick="post('/api/horn','type=0&amp;call=0')"><span>&#128227;</span>Horn</button>
  <button class="snd" onclick="post('/api/horn','type=1&amp;call=0')"><span>&#128168;</span>Whistle</button>
  <button class="snd" onclick="post('/api/locobell')"><span>&#128276;</span>Engine bell</button>
  <button class="snd" onclick="post('/api/strike')"><span>&#128680;</span>Crossing bell</button>
  <button class="snd" onclick="fx(0)"><span>&#128642;</span>Choo-choo</button>
  <button class="snd" onclick="fx(3)"><span>&#128740;&#65039;</span>Clickety-clack</button>
  <button class="snd" onclick="fx(1)"><span>&#127788;&#65039;</span>Air brakes</button>
  <button class="snd" onclick="fx(2)"><span>&#128721;</span>Grinding brakes</button>
  <button class="snd" onclick="fx(5)"><span>&#9981;</span>Diesel engine</button>
  <button class="snd" onclick="fx(4)"><span>&#128279;</span>Coupling cars</button>
  <button class="snd wide" onclick="post('/api/allaboard')"><span>&#128075;</span>All aboard!</button>
  <button class="snd wide chime" onclick="fx(6)"><span>&#128649;</span>Station chime</button>
  <button class="snd wide" onclick="post('/api/tune')"><span>&#127925;</span>Signal box tune</button>
 </div>
</div>

<div class="card">
 <b>The eyes</b>
 <div class="hint">Leave the crossing alone for a minute and its lamps turn into eyes. Or wake them up now!</div>
 <div class="sounds" style="margin-top:10px"><button class="snd wide" onclick="post('/api/eyes')"><span>&#128064;</span>Wake up the eyes</button></div>
</div>

<div class="card">
 <b>Night sounds</b>
 <div class="hint">A sleepy night by the tracks. Pick how long (15 or 30 minutes, 1 or 2 hours, or ∞ for all night), and what you want to hear.</div>
 <div class="btns" style="margin-top:10px" id="nmins"></div>
 <p class="status" id="nstat" style="margin:8px 0 0">Night sounds are off</p>
 <div class="xtiles" id="nlay"></div>
</div>

<div class="card" id="mycard" style="display:none">
 <b>My sounds!</b>
 <div class="xtiles" id="mysounds"></div>
</div>

<details class="grown">
<summary>&#9881;&#65039; Train Conductor Settings</summary>

<div class="card">
 <b>Status</b>
 <p class="status" id="status">—</p>
 <div class="hint">Output limited to ~2.5 W peak for the 3 W / 4 Ω speaker.</div>
 <div class="btns" style="margin-top:10px">
  <button class="small" onclick="setv({mode:2})">Lamp test (steady)</button>
 </div>
</div>

<div class="card">
 <b>Auto demo</b>
 <label>Auto demo: a random train comes by every</label>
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
 <label style="margin-top:10px"><input type="checkbox" id="eyes"> Idle eyes: after a minute with nothing happening, the two lamps look around like eyes and change colour</label>
 <label>Amber phase time (s)</label>
 <input type="number" id="amber" min="0" max="30">
</div>

<div class="card">
 <b>Eye calibration</b>
 <div class="hint">Lines the two lamp rings up, so the eyes and the campfire sit the same way up on both. Tap <b>Start</b>: each lamp shows one green spot, which should point straight <b>up</b>. Turn a lamp's spot until it does. Then tap Left and Right: both spots should go to the same side. If one goes the wrong way, tap <b>Flip</b> for that lamp and line it up again.</div>
 <div class="btns" style="margin-top:10px"><button class="small" onclick="ecal('dir=6')">Start (up)</button><button class="small" onclick="ecal('dir=3')">&#9664; Left</button><button class="small" onclick="ecal('dir=9')">Right &#9654;</button><button class="small" onclick="ecal('dir=0')">Down</button></div>
 <label>Left lamp</label>
 <div class="btns"><button class="small" onclick="ecal('eye=0&turn=-1')">&#8634; Turn</button><button class="small" onclick="ecal('eye=0&turn=1')">Turn &#8635;</button><button class="small" onclick="ecal('eye=0&flip=1')">Flip</button></div>
 <label>Right lamp</label>
 <div class="btns"><button class="small" onclick="ecal('eye=1&turn=-1')">&#8634; Turn</button><button class="small" onclick="ecal('eye=1&turn=1')">Turn &#8635;</button><button class="small" onclick="ecal('eye=1&flip=1')">Flip</button></div>
 <label>Match the brightness</label>
 <div class="btns"><button class="small" onclick="ecal('match=1')">Left dimmer</button><button class="small" onclick="ecal('match=-1')">Right dimmer</button></div>
 <div class="hint">If one lamp looks a little brighter than the other (a long wire to the second ring can do that), turn the brighter one down 1 % at a time.</div>
 <div class="btns" style="margin-top:10px"><button class="small" onclick="ecal('done=1')">Done</button></div>
 <p class="status" id="calstat"></p>
 <div class="hint">Each Turn moves the spot half an LED. It is saved as you go, and a settings reset keeps it.</div>
</div>

<div class="card">
 <div class="row"><b>Bell</b><label style="margin:0"><input type="checkbox" id="bell"> enabled</label></div>
 <div class="hint">Choose the bell under "Pick a bell!" above.</div>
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
 <b>Name</b>
 <div class="hint">The name at the top of this page, for example a child's own railroad. Up to 32 letters.</div>
 <div class="btns" style="margin-top:10px"><input type="text" id="nm" maxlength="32" style="flex:3" aria-label="Name"><button class="small" onclick="saveName()">Save</button></div>
 <p class="status" id="nmstat"></p>
</div>

<div class="card">
 <b>Wi-Fi</b>
 <p class="status" id="wstat">&mdash;</p>
 <div class="btns" style="margin-top:8px"><button class="small" onclick="wscan()">Find Wi-Fi networks</button></div>
 <div class="wlist" id="wlist"></div>
 <label>Home Wi-Fi name</label>
 <input type="text" id="wssid" maxlength="32" autocomplete="off" autocapitalize="none" spellcheck="false">
 <label>Password</label>
 <input type="password" id="wpass" maxlength="63" autocomplete="new-password">
 <div class="btns" style="margin-top:10px"><button class="small" onclick="wsave()">Join this Wi-Fi</button><button class="small" onclick="wforget()">Forget it</button></div>
 <div class="hint">The crossing joins your home Wi-Fi and turns its own RR_Crossing Wi-Fi off. Then open http://crossing.local/ (or the address shown above) on a phone or computer on the same Wi-Fi. If it can't join, or the home Wi-Fi goes away, RR_Crossing comes back within about 12 seconds. A settings reset keeps the home Wi-Fi.</div>
</div>

<div class="card">
 <b>My sounds</b>
 <div class="hint">Add up to 10 of your own sounds, 5 seconds each: a voice, a real train, anything. Type a name, then tap 🎙 to record with this phone, or 📁 to upload a sound file from it. The page shortens and converts it. If 🎙 only offers files or video on your phone, record with its own recorder first (Voice Memos on iPhone, then Share and Save to Files) and use 📁.</div>
 <div class="hint" id="cliphint" style="margin-top:6px"></div>
 <div id="cliprows"></div>
 <p class="status" id="clipstat"></p>
</div>

<div class="card">
 <b>Restart</b>
 <div class="hint">Turns the crossing off and on again, like pulling the plug. Nothing is lost: settings, Wi-Fi, My sounds and the name all stay. It is back in about 10 seconds.</div>
 <div class="btns" style="margin-top:10px"><button class="small" onclick="restartNow()">Restart the crossing</button></div>
 <p class="status" id="rsstat"></p>
</div>

<div class="card">
 <b>Firmware update</b>
 <label>New firmware file (.bin)</label>
 <input type="file" id="fwfile" accept=".bin">
 <label>Update password</label>
 <input type="password" id="fwpw" autocomplete="off">
 <div class="btns" style="margin-top:10px"><button class="small" onclick="fwup()">Update</button></div>
 <p class="status" id="fwstat"></p>
 <div class="hint">For grown-ups. The password is the crossing's Wi-Fi password unless it was changed when the firmware was built. If an update is cut off, the crossing keeps running its old firmware.</div>
</div>

<div class="card">
 <b>Timing &amp; settings</b>
 <label>Auto-clear after (s, 0 = never)</label>
 <input type="number" id="auto" min="0" max="3600">
 <label>Trigger input clear delay (s)</label>
 <input type="number" id="tclr" min="0" max="600">
 <button class="danger" onclick="resetAll()">Reset all settings</button>
 <div class="hint">Puts every setting back to the defaults and clears the crossing. The Wi-Fi settings don't change.</div>
</div>
<p class="status" id="net"></p>
</details>
</main>
<script>
const $=id=>document.getElementById(id);
let S=null,t0=performance.now(),base=0;
const N=24,px=[];
const TRAIN_NAMES=['freight train','steam train','passenger train','bullet train','European train','trolley'];
const TRAIN_EMOJI=['\u{1F683}','\u{1F682}','\u{1F686}','\u{1F684}','\u{1F688}','\u{1F68B}'];
(function(){const st=$('strip');for(let e=0;e<2;e++){const r=document.createElement('div');r.className='ring';st.appendChild(r);
 for(let k=0;k<12;k++){const d=document.createElement('div');d.className='px';r.appendChild(d);px.push(d);}}})();
// Put each LED where it sits on its ring: direction 0 is the bottom, 3 the left, 6 the top, 9 the right.
let CALKEY='';
function placeLeds(cal){const key=cal.join();if(key===CALKEY)return;CALKEY=key;
 for(let i=0;i<N;i++){const e=i<12?0:1,k=i%12,rot=cal[2*e]/2,dir=cal[2*e+1]?rot-k:k-rot,a=dir*Math.PI/6;
  px[i].style.left=(50-38*Math.sin(a))+'%';px[i].style.top=(50+38*Math.cos(a))+'%';}}
placeLeds([22,1,0,0]);
['#ff0a00','#ff2000','#ff6a00','#ffb000','#ffffff','#00ff40','#0060ff'].forEach(c=>{const s=document.createElement('span');
 s.style.background=c;s.onclick=()=>setv({col:c});$('sw').appendChild(s);});
function post(u,b){return fetch(u,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:b||''}).then(r=>r.json()).then(s=>{t0=performance.now();apply(s);}).catch(()=>{});}
function setv(o){post('/api/set',new URLSearchParams(o).toString());}
function fx(i){post('/api/fx','type='+i);}
function train(i){post('/api/scene','type='+i);}
// Crossing picker: preset index -> flag/picture and a short name a child can read
const XINGS=[[1,'\u{1F1FA}\u{1F1F8}','USA bell'],[2,'\u{1F1FA}\u{1F1F8}','USA beep'],[3,'\u{1F1EF}\u{1F1F5}','Japan'],
 [4,'\u{1F1E6}\u{1F1FA}','Australia'],[5,'\u{1F1EB}\u{1F1F7}','France'],[6,'\u{1F1E9}\u{1F1EA}','Germany'],
 [7,'\u{1F1E9}\u{1F1EA}','Germany 2'],[8,'\u{1F1F5}\u{1F1F1}','Poland'],[9,'\u{1F1EC}\u{1F1E7}','UK'],
 [10,'\u{1F1F7}\u{1F1FA}','Russia'],[11,'\u{1F570}\u{FE0F}','Old wig-wag']];
XINGS.forEach(([p,e,n])=>{const b=document.createElement('button');b.className='xtile';b.dataset.p=p;
 b.innerHTML=`<span>${e}</span>${n}`;b.onclick=()=>setv({preset:p,mode:1});$('xtiles').appendChild(b);});
function stopAll(){post('/api/scene','stop=1');}
function resetAll(){if(confirm('Reset? This stops everything and puts all settings back to the start. Wi-Fi, My sounds and the eye calibration stay.'))post('/api/reset');}
function tile(box,e,n,extra,go){const b=document.createElement('button');b.className='xtile';
 b.innerHTML=`<span>${e}</span>${n}${extra||''}`;b.onclick=go;$(box).appendChild(b);return b;}
// Train talk: index = horn signal in HORN_CALLS (train_fx.h). - is long, . is short.
let hornK=0;
const HORNB=[['\u{1F683}','Diesel'],['\u{1F682}','Steam'],['\u{1F686}','Passenger'],['\u{1F688}','Europe']].map(([e,n],k)=>
 tile('horns',e,n,'',()=>{hornK=k;HORNB.forEach((b,i)=>b.classList.toggle('sel',i===k));say(3);}));
HORNB[0].classList.add('sel');
function say(c){post('/api/horn','type='+hornK+'&call='+c);}
[[6,'\u26A0\uFE0F','Look out!','.....'],[0,'\u{1F6A7}','Crossing ahead','--.-'],[1,'\u{1F7E2}','Here we go!','--'],
 [2,'\u23EA','Backing up','...'],[4,'\u{1F689}','Station stop','.'],[5,'\u21A9\uFE0F','Curve ahead','-.'],
 [3,'\u{1F44D}','Got it!','..'],[7,'\u{1F6A6}','What signal?','....'],[9,'\u{1F6A9}','OK, stopping','..-'],
 [8,'\u{1F50D}','Check train','.-'],[10,'\u{1F6D1}','Brakes on','.']].forEach(([c,e,n,p])=>
 tile('talk',e,n,'<i>'+p.replace(/-/g,'\u2501 ').replace(/\./g,'\u25CF ').trim()+'</i>',()=>say(c)));
// Bells: index = voice in BELL_VOICES (bells.h)
[[0,'\u{1F514}','US gong'],[1,'\u{1F6CE}\uFE0F','US e-bell'],[2,'\u{1F528}','Big old gong'],[11,'\u{1F682}','Engine bell'],
 [12,'\u{1F68B}','Trolley gong'],[6,'\u{1F1EF}\u{1F1F5}','Japan'],[7,'\u{1F1EB}\u{1F1F7}','France'],[10,'\u{1F1E9}\u{1F1EA}','Germany'],
 [4,'\u{1F1EC}\u{1F1E7}','UK yodel'],[5,'\u{1F1F7}\u{1F1FA}','Russia'],[8,'\u{1F1F5}\u{1F1F1}','Poland'],[3,'\u{1F3B5}','Soft chime'],
 [9,'\u{1F4E2}','Siren']].forEach(([v,e,n])=>{tile('bells',e,n,'',()=>post('/api/bell','type='+v)).dataset.v=v;});
for(const id of ['fpm','bri','vol','brate','tune']){
 $(id).addEventListener('input',e=>$(id+'_v').textContent=e.target.value);
 $(id).addEventListener('change',e=>setv({[id]:e.target.value}));}
for(const id of ['style','pat','bstop','auto','tclr','amber','idle','preset','demo']) $(id).onchange=e=>setv({[id]:e.target.value});
$('sync').onchange=e=>setv({sync:e.target.checked?1:0});
$('eyes').onchange=e=>setv({eyes:e.target.checked?1:0});
$('vol2').addEventListener('input',e=>{$('vol2_v').textContent=e.target.value;$('vol').value=e.target.value;$('vol_v').textContent=e.target.value;});
$('vol2').addEventListener('change',e=>setv({vol:e.target.value}));
$('vol').addEventListener('input',e=>{$('vol2').value=e.target.value;$('vol2_v').textContent=e.target.value;});
$('col').onchange=e=>setv({col:e.target.value});
$('bell').onchange=e=>setv({bell:e.target.checked?1:0});
fetch('/api/presets').then(r=>r.json()).then(list=>{list.forEach((n,i)=>{const o=document.createElement('option');o.value=i;o.textContent=n;$('preset').appendChild(o);});
 if(S)$('preset').value=S.preset;});
function banner(s){
 if(s.train&&s.ttype>=0){const n=TRAIN_NAMES[s.ttype],e=TRAIN_EMOJI[s.ttype];
  return [`${e} The ${n} is coming!`,`${e} Here it goes! ${e}`,'\u{1F44B} Wave at the caboose!',`Bye-bye, ${n}! \u{1F44B}`][s.tphase]||'';}
 if(s.mode===1)return '\u{1F6A8} Crossing is ON';
 if(s.mode===2)return 'Lamp test';
 if(s.lamps===3)return 'Lining up the eyes';
 if(s.night)return '\u{1F319} Night sounds';
 if(s.lamps===1)return '\u{1F440} The eyes are looking around';
 return 'Crossing is quiet';}
function apply(s){
 const first=!S;S=s;base=s.elapsed_ms;const ed=document.activeElement;
 for(const id of ['fpm','bri','vol','brate','tune','bstop','auto','tclr','amber']){
  if($(id)!==ed||first)$(id).value=s[id];
  if($(id+'_v'))$(id+'_v').textContent=s[id];}
 for(const id of ['style','pat','idle','preset','demo']) if($(id)!==ed)$(id).value=s[id];
 document.querySelectorAll('#xtiles .xtile').forEach(b=>b.classList.toggle('sel',+b.dataset.p===s.preset));
 document.querySelectorAll('#bells .xtile').forEach(b=>b.classList.toggle('sel',+b.dataset.v===s.btype));
 $('banner').textContent=banner(s);$('banner').className='banner'+(s.mode?' live':'');
 $('sync').checked=!!s.sync;$('eyes').checked=!!s.eyes;
 if($('vol2')!==ed)$('vol2').value=s.vol; $('vol2_v').textContent=s.vol;
 if($('col')!==ed)$('col').value=s.col;
 document.documentElement.style.setProperty('--lamp',s.col);
 $('bell').checked=!!s.bell;
 const m=['idle','ACTIVE','lamp test'][s.mode];
 $('pill').textContent=m;$('pill').className='pill'+(s.mode?' live':'');
 $('status').textContent=(s.mode?(`Active ${Math.floor(s.elapsed_ms/1000)}s · source: ${s.src}`+(s.ringing?' · bell ringing':'')+` · LEDs ~${s.led_ma} mA`+(s.plim?' (power-capped)':'')):'Crossing clear')+` · memory ${s.heap} KB free (lowest ${s.minheap})`;
 nightShow(s);
 if(s.name&&s.name!==NAME){NAME=s.name;$('sitename').textContent=NAME;document.title=NAME;if(document.activeElement!==$('nm'))$('nm').value=NAME;}
 if(s.cal)placeLeds(s.cal);
 if(s.cal)$('calstat').textContent=`Left lamp: turned ${s.cal[0]/2} LEDs${s.cal[1]?', flipped':''} · Right lamp: turned ${s.cal[2]/2} LEDs${s.cal[3]?', flipped':''}`+(s.match?` · ${s.match>0?'Left':'Right'} lamp dimmed ${Math.abs(s.match)} %`:'');
 // Task bar: which Wi-Fi, address, volume, memory, time since power-up, firmware build
 const up=s.up,ut=up<60?`${up}s`:up<3600?`${Math.floor(up/60)}m`:up<86400?`${Math.floor(up/3600)}h ${Math.floor(up%3600/60)}m`:`${Math.floor(up/86400)}d ${Math.floor(up%86400/3600)}h`;
 $('b_net').textContent=s.staip?`📶 ${s.ssid} ${bars(s.rssi)}`:`📡 ${s.ap||'no Wi-Fi'}`;
 $('b_ip').textContent=s.staip||s.apip;
 $('b_vol').textContent=`🔊 ${s.vol}%`;
 $('b_mem').textContent=`💾 ${s.heap} KB free`;
 $('b_up').textContent=`⏱ ${ut}`;
 $('b_fw').textContent=`v${String(s.fw).split(' ')[0]}`;$('b_fw').title=`Firmware ${s.fw}`;
 $('net').textContent=(s.ap?`Own Wi-Fi ${s.ap} (${s.apip})`:'')+(s.ap&&s.staip?' · ':'')+(s.staip?`Home Wi-Fi ${s.staip} · crossing.local`:'');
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
// While the eyes, the campfire or the calibration spot are on, the rings show the real LEDs
// (/api/leds, four times a second); otherwise they follow the crossing pattern above.
let LIVE=null,liveBusy=false;
setInterval(()=>{if(!S||!S.lamps){LIVE=null;return;}if(liveBusy)return;liveBusy=true;
 fetch('/api/leds').then(r=>r.text()).then(t=>{if(t.length>=N*6)LIVE=t;}).catch(()=>{}).finally(()=>{liveBusy=false;});},250);
function anim(){
 if(LIVE&&S&&S.lamps){for(let i=0;i<N;i++){const r=parseInt(LIVE.substr(6*i,2),16),g=parseInt(LIVE.substr(6*i+2,2),16),b=parseInt(LIVE.substr(6*i+4,2),16),m=Math.max(r,g,b);
   if(m<1){px[i].style.background='#111';px[i].style.opacity=1;px[i].style.boxShadow='none';continue;}
   const c=`rgb(${Math.round(255*r/m)},${Math.round(255*g/m)},${Math.round(255*b/m)})`,v=Math.min(1,Math.sqrt(m/120));   // LEDs look far brighter than their number
   px[i].style.background=c;px[i].style.opacity=0.2+0.8*v;px[i].style.boxShadow=v>0.6?`0 0 10px 2px ${c}`:'none';}
  requestAnimationFrame(anim);return;}
 const[lv,col]=levels();
 for(let i=0;i<N;i++){const v=lv[i];px[i].style.background=v>0.02?col:'#200';px[i].style.opacity=v>0.02?(0.35+0.65*v):1;
  px[i].style.boxShadow=v>0.5?`0 0 10px 2px ${col}`:'none';}
 requestAnimationFrame(anim);}
// Wi-Fi manager (wifi_manager.h). Network names go in with textContent, never as HTML.
const WPOST={method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'}};
function wshow(w){if(!w||w.error){if(w)alert(w.error);return;}
 $('wstat').textContent=(w.connected?`On ${w.ssid}: ${w.ip} · ${w.host}`:(w.ssid?`Trying to join ${w.ssid}…`:'Not on a home Wi-Fi.'))
  +(w.ap?` The crossing's own Wi-Fi ${w.apssid} is on (${w.apip}).`:'');
 if(!$('wssid').value&&w.ssid)$('wssid').value=w.ssid;}
function wpoll(){fetch('/api/wifi').then(r=>r.json()).then(wshow).catch(()=>{});}
function bars(r){return r>-55?'▂▄▆█':r>-67?'▂▄▆':r>-78?'▂▄':'▂';}
function wscan(){const L=$('wlist');L.textContent='Looking…';
 (function go(){fetch('/api/wifi/scan').then(r=>r.json()).then(j=>{if(j.scanning){setTimeout(go,700);return;}
  L.textContent='';if(!j.nets.length){L.textContent='No Wi-Fi found.';return;}
  j.nets.forEach(n=>{const b=document.createElement('button');b.className='small';
   b.textContent=`${n.lock?'🔒':'🔓'} ${n.ssid}  ${bars(n.rssi)}`;
   b.onclick=()=>{$('wssid').value=n.ssid;$('wpass').value='';$('wpass').focus();};L.appendChild(b);});
 }).catch(()=>{L.textContent='Could not look for Wi-Fi.';});})();}
function wsave(){const s=$('wssid').value.trim(),p=$('wpass').value;if(!s)return;
 if(p.length&&p.length<8){alert('Wi-Fi passwords are at least 8 characters.');return;}
 if(!confirm(`Join "${s}"? This page then moves to that Wi-Fi: open http://crossing.local/ there.`))return;
 fetch('/api/wifi/save',{...WPOST,body:'ssid='+encodeURIComponent(s)+'&pass='+encodeURIComponent(p)}).then(r=>r.json()).then(wshow).catch(()=>{});}
function wforget(){if(!confirm('Forget the home Wi-Fi? The crossing goes back to its own RR_Crossing Wi-Fi.'))return;
 $('wssid').value='';$('wpass').value='';fetch('/api/wifi/forget',WPOST).then(r=>r.json()).then(wshow).catch(()=>{});}
wpoll();setInterval(()=>{if(document.querySelector('details.grown').open)wpoll();},4000);
// Eye calibration: every tap is one small change, saved on the board
function ecal(q){post('/api/eyecal',q);}
// Night sounds (night_fx.h): layer bits as in NightLayer
const NLAY=[[1,'🦗','Insects'],[2,'🐸','Frogs'],[4,'🌬️','Wind'],[8,'🌧️','Rain'],[16,'⛈️','Thunder'],[32,'🦉','Animals'],[64,'🚂','Far trains']];
const NTILE=NLAY.map(([bit,e,n])=>tile('nlay',e,n,'',()=>post('/api/night','layers='+((S?S.nlay:127)^bit))));
const NLITE=tile('nlay','🔥','Campfire','',()=>post('/api/night','light='+(S&&S.nlite?0:1)));
const NMIN=[[15,'15m'],[30,'30m'],[60,'1h'],[120,'2h'],[9999,'∞'],[0,'Stop']].map(([m,t])=>{const b=document.createElement('button');b.className='small';
 b.textContent=t;b.onclick=()=>post('/api/night','min='+m);$('nmins').appendChild(b);return [m,b];});
function nightShow(s){NTILE.forEach((b,i)=>b.classList.toggle('sel',!!(s.nlay&NLAY[i][0])));NLITE.classList.toggle('sel',!!s.nlite);
 NMIN.forEach(([m,b])=>b.classList.toggle('on',!!s.night&&m===s.nmin));
 $('nstat').textContent=s.night?(s.nmin>=9999?'Night sounds are on until you tap Stop':`Night sounds: ${Math.max(1,Math.ceil(s.nleft/60))} min left`):'Night sounds are off';}
// My sounds (clip_player.h): the page turns any recording into 5 s of mono 16 kHz mu-law and
// sends it to slot N. Names go in with textContent / value, never as HTML.
function restartNow(){if(!confirm('Restart the crossing? It stops what it is doing and is back in about 10 seconds. Nothing is lost.'))return;
 fetch('/api/restart',{method:'POST'}).then(()=>{$('rsstat').textContent='Restarting… this page carries on by itself when the crossing is back.';setTimeout(()=>{$('rsstat').textContent='';},20000);}).catch(()=>{$('rsstat').textContent='Could not reach the crossing.';});}
// iPhone and iPad: the record button opens the Voice Memos app (its own link, voicememos://).
// A page cannot tell whether the phone followed the link, so if this page is still in front a
// moment later it says what to do by hand.
function voiceMemo(){const st=$('clipstat'),how='Record in Voice Memos, tap Share, then Save to Files. Then come back and tap 📁.';
 st.textContent='Opening Voice Memos… '+how;
 const t=Date.now();window.location.href='voicememos://';
 setTimeout(()=>{if(document.visibilityState==='visible'&&Date.now()-t<2500)st.textContent='Voice Memos did not open from here. Open it yourself: '+how;},1500);}
let NAME='';
function saveName(){post('/api/name','name='+encodeURIComponent($('nm').value)).then(()=>{$('nmstat').textContent='Saved.';});}
const NCLIP=10;let CL=null;
const IOS=/iPhone|iPad|iPod/.test(navigator.userAgent)||(navigator.platform==='MacIntel'&&navigator.maxTouchPoints>1);
function ulaw(x){let s=Math.max(-32635,Math.min(32635,Math.round(x*32767))),sg=s<0?0x80:0;if(s<0)s=-s;s+=0x84;
 let e=7;for(let m=0x4000;(s&m)===0&&e>0;m>>=1)e--;return (~(sg|(e<<4)|((s>>(e+3))&15)))&255;}
async function clipConvert(file){
 const AC=window.AudioContext||window.webkitAudioContext,ac=new AC();
 const buf=await new Promise((ok,no)=>{file.arrayBuffer().then(a=>{const p=ac.decodeAudioData(a,ok,no);if(p&&p.catch)p.catch(no);},no);});
 ac.close&&ac.close();
 const sr=buf.sampleRate,n=Math.min(buf.length,Math.floor(sr*5)),mono=new Float32Array(n);
 for(let c=0;c<buf.numberOfChannels;c++){const d=buf.getChannelData(c);for(let i=0;i<n;i++)mono[i]+=d[i]/buf.numberOfChannels;}
 const step=sr/16000,m=Math.floor(n/step),out=new Float32Array(m);let pk=0;
 for(let i=0;i<m;i++){const a=Math.floor(i*step),b=Math.max(a+1,Math.min(n,Math.floor((i+1)*step)));let s=0;
  for(let k=a;k<b;k++)s+=mono[k];out[i]=s/(b-a);pk=Math.max(pk,Math.abs(out[i]));}   // average = low-pass, then pick
 const g=pk>0.001?0.9/pk:1,u=new Uint8Array(m),fade=Math.min(160,m>>1);
 for(let i=0;i<m;i++){const f=Math.min(1,i/fade,(m-1-i)/fade);u[i]=ulaw(out[i]*g*f);}   // loud as it can be, soft ends
 return u;}
function clipLoad(){fetch('/api/clips').then(r=>r.json()).then(clipShow).catch(()=>{});}
function clipShow(j){if(!j||j.error){if(j)$('clipstat').textContent=j.error;return;}CL=j.clips;
 const K=$('mysounds');K.textContent='';let any=false;
 CL.forEach((c,i)=>{if(!c.ms)return;any=true;const b=document.createElement('button');b.className='xtile';
  const s=document.createElement('span');s.textContent='🎤';b.appendChild(s);b.appendChild(document.createTextNode(c.name||`Sound ${i+1}`));
  b.onclick=()=>post('/api/clip/play','slot='+i);K.appendChild(b);});
 $('mycard').style.display=any?'':'none';
 const R=$('cliprows');if(!R.children.length)for(let i=0;i<NCLIP;i++){const d=document.createElement('div');d.className='cliprow';
  // Two ways in: 🎙 asks the phone to record now (the "capture" hint; a phone that ignores it shows
  // its file picker instead), 📁 picks a file already on the device.
  d.innerHTML=`<b>${i+1}</b><input type="text" maxlength="20" placeholder="Name"><input type="file" accept="audio/*,video/*,.m4a,.mp3,.wav,.aac,.ogg"><input type="file" accept="audio/*" capture><button title="Record now">🎙</button><button title="Upload a file">📁</button><button title="Play">▶</button><button title="Delete">✕</button>`;
  const [,nm,fi,rec,recb,add,pl,del]=d.children;add.onclick=()=>fi.click();fi.onchange=()=>clipSend(i,fi,nm);
  recb.onclick=()=>{if(IOS)voiceMemo();else rec.click();};rec.onchange=()=>clipSend(i,rec,nm);
  pl.onclick=()=>post('/api/clip/play','slot='+i);
  del.onclick=()=>{if(confirm(`Delete sound ${i+1}?`))fetch('/api/clip/delete?slot='+i,{method:'POST'}).then(r=>r.json()).then(clipShow);};
  R.appendChild(d);}
 CL.forEach((c,i)=>{const [,nm,,,,,pl,del]=R.children[i].children;if(document.activeElement!==nm)nm.value=c.ms?c.name:nm.value;
  pl.disabled=del.disabled=!c.ms;pl.style.opacity=del.style.opacity=c.ms?1:.35;});
 $('clipstat').textContent=`${CL.filter(c=>c.ms).length} of ${NCLIP} used · ${j.free_kb} KB free`;}
async function clipSend(i,fi,nm){const f=fi.files[0],st=$('clipstat');if(!f)return;fi.value='';
 try{st.textContent='Converting…';const u=await clipConvert(f);if(!u.length)throw 0;
  st.textContent='Sending…';const d=new FormData();d.append('clip',new Blob([u]),'clip.u');
  const name=(nm.value.trim()||f.name.replace(/\.[^.]*$/,'')).slice(0,20);
  const r=await fetch(`/api/clip?slot=${i}&name=${encodeURIComponent(name)}`,{method:'POST',body:d});
  clipShow(await r.json());post('/api/clip/play','slot='+i);
 }catch(e){st.textContent='This phone could not read that file as sound. Try another recording or file type.';}}
$('cliphint').textContent=IOS?'On an iPhone or iPad: 🎙 opens Voice Memos. Record, trim it, tap Share, then Save to Files. Then come back, tap 📁 and pick it. The first 5 seconds are used.':'🎙 opens this device\u2019s sound recorder. Only the first 5 seconds are kept.';
clipLoad();
function fwup(){const f=$('fwfile').files[0],st=$('fwstat');if(!f){st.textContent='Choose the .bin file first.';return;}
 if(!confirm(`Update the crossing with ${f.name}? It restarts when done.`))return;
 const x=new XMLHttpRequest(),d=new FormData();d.append('firmware',f,f.name);
 x.upload.onprogress=e=>{if(e.lengthComputable)st.textContent=`Sending… ${Math.round(100*e.loaded/e.total)}%`;};
 x.onload=()=>{st.textContent=x.status===200?'Done. The crossing is restarting: reload this page in about 10 seconds.':'Update failed: wrong password, or not a firmware file. The old firmware is still running.';};
 x.onerror=()=>{st.textContent='The connection dropped. If the crossing restarted, reload this page.';};
 x.open('POST','/update?pw='+encodeURIComponent($('fwpw').value));x.send(d);}function poll(){fetch('/api/state').then(r=>r.json()).then(s=>{t0=performance.now();apply(s);}).catch(()=>{}).finally(()=>setTimeout(poll,1000));}
poll();anim();
</script></body></html>)HTML";