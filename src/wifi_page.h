#pragma once
// Wi-Fi setup page, served at /wifi. While the crossing is not on a home Wi-Fi, a phone that joins
// its own Wi-Fi is sent here by the captive portal, and on to the play page if no network is in range (WLED greets a new light the same way,
// with "Wi-Fi settings" or "to the controls"). Network names are put in with textContent only.
static const char WIFI_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Crossing Wi-Fi setup</title>
<style>
body{margin:0;font-family:system-ui,sans-serif;color:#f1ece2;background:#15120f}
main{max-width:480px;margin:0 auto;padding:16px}
h1{font-size:1.3rem;margin:6px 0 4px}p{color:#a89f92;font-size:.9rem;margin:6px 0 12px}
.card{background:#221e1a;border:1px solid #352e27;border-radius:10px;padding:14px;margin-bottom:14px}
button{display:block;width:100%;box-sizing:border-box;padding:13px;margin-top:8px;border:0;border-radius:8px;font-size:1rem;font-weight:600;background:#3a332c;color:#f1ece2;text-align:left}
button.go{background:#2d7a2d;text-align:center}button.play{background:#f2c200;color:#15120f;text-align:center}
button.sel{outline:3px solid #f2c200}
input{box-sizing:border-box;width:100%;padding:11px;border-radius:6px;border:1px solid #444;background:#111;color:#f1ece2;font-size:1rem;margin-top:6px}
label{display:block;margin-top:12px;font-size:.88rem;color:#a89f92}
#msg{font-weight:700;color:#f2c200;min-height:1.3em;margin-top:10px}
</style></head><body><main>
<h1>&#128642; Put the crossing on your Wi-Fi</h1>
<p>Pick your home Wi-Fi and the crossing will join it. Then every phone and computer at home can open it, with no switching networks.</p>
<div class="card">
 <b>Wi-Fi near the crossing</b>
 <div id="list">Looking&hellip;</div>
 <button onclick="scan()" style="text-align:center">Look again</button>
 <label>Wi-Fi name</label><input id="ssid" maxlength="32" autocomplete="off" autocapitalize="none" spellcheck="false">
 <label>Password</label><input id="pass" type="password" maxlength="63" autocomplete="new-password">
 <button class="go" onclick="join()">Join this Wi-Fi</button>
 <div id="msg"></div>
</div>
<button class="play" onclick="location.href='/'">Skip: just play with the crossing</button>
<p style="margin-top:12px">Skipping is fine: the crossing works on its own Wi-Fi. You can set this up later in Train Conductor Settings.</p>
</main><script>
const $=id=>document.getElementById(id);let tries=0,timer=0,first=true;
function bars(r){return r>-55?'▂▄▆█':r>-67?'▂▄▆':r>-78?'▂▄':'▂';}
function scan(){const L=$('list');L.textContent='Looking…';
 (function go(){fetch('/api/wifi/scan').then(r=>r.json()).then(j=>{if(j.scanning){setTimeout(go,700);return;}
  L.textContent='';const auto=first;first=false;
  if(!j.nets.length){if(auto){location.replace('/');return;}L.textContent='No Wi-Fi found. The crossing needs 2.4 GHz Wi-Fi.';return;}
  j.nets.forEach(n=>{const b=document.createElement('button');b.textContent=`${n.lock?'🔒':'🔓'} ${n.ssid}  ${bars(n.rssi)}`;
   b.onclick=()=>{[...L.children].forEach(c=>c.classList.remove('sel'));b.classList.add('sel');$('ssid').value=n.ssid;$('pass').value='';$('pass').focus();};
   L.appendChild(b);});}).catch(()=>{L.textContent='Could not look for Wi-Fi.';});})();}
function watch(){fetch('/api/wifi').then(r=>r.json()).then(w=>{
  if(w.connected){clearInterval(timer);$('msg').textContent=`Joined ${w.ssid}! Now put this phone on ${w.ssid} and open http://${w.host}/ or http://${w.ip}/`;}
  else if(++tries>16){clearInterval(timer);$('msg').textContent='It could not join. Check the password and try again.';}
 }).catch(()=>{});}
function join(){const s=$('ssid').value.trim(),p=$('pass').value;
 if(!s){$('msg').textContent='Pick or type a Wi-Fi name first.';return;}
 if(p.length&&p.length<8){$('msg').textContent='Wi-Fi passwords are at least 8 characters.';return;}
 $('msg').textContent=`Joining ${s}…`;tries=0;clearInterval(timer);
 fetch('/api/wifi/save',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},
  body:'ssid='+encodeURIComponent(s)+'&pass='+encodeURIComponent(p)}).then(r=>r.json()).then(w=>{
   if(w.error){$('msg').textContent=w.error;return;}timer=setInterval(watch,1500);}).catch(()=>{timer=setInterval(watch,1500);});}
fetch('/api/wifi').then(r=>r.json()).then(w=>{if(w.ssid&&!w.connected)$('msg').textContent=`The crossing is set up for ${w.ssid}, but can't reach it here.`;}).catch(()=>{});
scan();
</script></body></html>)HTML";
