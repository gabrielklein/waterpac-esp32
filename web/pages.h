#pragma once
constexpr char setup_page[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title data-i18n="Set up Boiler">Set up Boiler</title>
<style>
:root{font-family:system-ui,sans-serif;color:#16332e;background:#eef4f1;color-scheme:light}*{box-sizing:border-box}body{margin:0;min-height:100vh;display:grid;place-items:center;padding:24px 16px}.card{width:100%;background:white;border:1px solid #dae5df;border-radius:22px;padding:28px;box-shadow:0 18px 60px #16332e0b}.brand{font-weight:750;letter-spacing:.08em;color:#22735c;font-size:14px}h1{font-size:28px;letter-spacing:-.04em;margin:12px 0 8px}h2{font-size:22px;letter-spacing:-.03em;margin:0 0 8px}p{line-height:1.6;margin:8px 0 20px;color:#5a7068}ol{display:flex;padding:0;list-style:none;gap:8px;margin:24px 0}li{flex:1;font-size:12px;border-top:3px solid #e3ebe6;padding-top:9px;color:#64776e}li[aria-current=step]{color:#17654e;border-color:#258368;font-weight:700}button,input{font:inherit}button{cursor:pointer;border:1px solid #c9dad1;border-radius:11px;background:white;color:#194c3d;padding:12px 15px;min-height:46px}button:disabled{opacity:.55;cursor:wait}.primary{background:#1c7256;border-color:#1c7256;color:white}.actions{display:flex;gap:10px;margin-top:18px;flex-wrap:wrap}.actions button{flex:1}label{display:block;font-size:14px;font-weight:650;margin:18px 0 8px}input{display:block;width:100%;border:1px solid #becfc5;padding:13px;border-radius:10px;background:#fbfdfc;color:#16332e}button:focus-visible,input:focus-visible{outline:3px solid #7fcab0;outline-offset:3px}.networks{display:grid;gap:8px;margin:16px 0;max-height:290px;overflow:auto}.network{width:100%;display:flex;justify-content:space-between;align-items:center;text-align:left;gap:10px}.network strong{overflow-wrap:anywhere}.network small{white-space:nowrap;color:#62796d;font-size:11px}.note{font-size:12px}.message{min-height:24px;margin:16px 0 0;font-size:14px;overflow-wrap:anywhere}.message[data-error=true]{color:#9b3528}.waiting{width:34px;height:34px;border:3px solid #d6e9df;border-top-color:#1c7256;border-radius:50%;animation:spin 1s linear infinite;margin:24px 0}.success{font-size:30px;color:#1c7256;margin:18px 0}.address{display:block;color:#17654e;overflow-wrap:anywhere;margin:14px 0}footer{border-top:1px solid #e3ebe6;margin-top:24px;padding-top:15px;font-size:12px;color:#72847b}footer a{color:inherit}[hidden]{display:none!important}@keyframes spin{to{transform:rotate(360deg)}}@media(prefers-reduced-motion:reduce){.waiting{animation:none}}@media(max-width:400px){.card{padding:20px}h1{font-size:25px}}
</style></head><body><main class="card"><script src="/language.js"></script><header><div class="brand">BOILER</div><h1 data-i18n="Let’s connect your boiler.">Let’s connect your boiler.</h1><p data-i18n="A few steps to connect to your Wi-Fi network.">A few steps to connect to your Wi-Fi network.</p></header>
<ol data-label="Progress"><li id="step1" aria-current="step" data-i18n="1 · Network">1 · Network</li><li id="step2" data-i18n="2 · Credentials">2 · Credentials</li><li id="step3" data-i18n="3 · Connection">3 · Connection</li></ol>
<section id="choose"><h2 data-icon="📶" data-i18n="Your Wi-Fi network">Your Wi-Fi network</h2><p class="note" data-i18n="2.4 GHz networks only. You can also enter a hidden network.">2.4 GHz networks only. You can also enter a hidden network.</p><div class="actions"><button id="scan" class="primary" type="button" data-i18n="Scan for networks">Scan for networks</button></div><div id="networks" class="networks" data-label="Available networks"></div><button id="manual" type="button" data-i18n="Enter network manually">Enter network manually</button></section>
<section id="credentials" hidden><h2 data-icon="🔑" data-i18n="Network credentials">Network credentials</h2><form id="form"><label for="ssid" data-i18n="Network name (SSID)">Network name (SSID)</label><input id="ssid" maxlength="32" required autocomplete="off" spellcheck="false" autocapitalize="none"><label for="password" data-i18n="Wi-Fi password">Wi-Fi password</label><input id="password" type="password" maxlength="63" autocomplete="new-password"><p class="note" data-i18n="Leave this field empty only for an open network. No other settings are needed.">Leave this field empty only for an open network. No other settings are needed.</p><div class="actions"><button id="back" type="button" data-i18n="Back">Back</button><button id="connect" class="primary" type="submit" data-i18n="Connect Boiler">Connect Boiler</button></div></form></section>
<section id="progress" hidden><h2 id="connectionTitle" data-i18n="Connecting">Connecting</h2><div id="spinner" class="waiting" aria-hidden="true"></div><p id="connectionText" data-i18n="Boiler is checking your credentials. This can take 30 seconds.">Boiler is checking your credentials. This can take 30 seconds.</p><div id="successMark" class="success" hidden aria-hidden="true">✓</div><a id="address" class="address" hidden></a><button id="retry" type="button" hidden data-i18n="Try again">Try again</button></section>
<p id="result" class="message" role="status" aria-live="polite"></p><footer><span data-i18n="Manual setup address">Manual setup address</span> <a href="http://192.168.4.1/setup">192.168.4.1/setup</a><br><span data-i18n="Local setup · No Internet connection required.">Local setup · No Internet connection required.</span></footer></main>
<script>
const ids=['choose','credentials','progress','step1','step2','step3','scan','networks','manual','form','ssid','password','back','connect','connectionTitle','connectionText','spinner','successMark','address','retry','result'];
const ui=Object.fromEntries(ids.map(id=>[id,document.getElementById(id)]));
let busy=false,scanning=false;
function message(text,error=false){localize(ui.result,text);ui.result.dataset.error=String(error)}
function step(n){['choose','credentials','progress'].forEach((id,i)=>ui[id].hidden=i!==n-1);[1,2,3].forEach(i=>{if(i===n)ui['step'+i].setAttribute('aria-current','step');else ui['step'+i].removeAttribute('aria-current')});message('')}
function edit(name){ui.ssid.value=name;ui.password.value='';step(2);(name?ui.password:ui.ssid).focus()}
const pause=ms=>new Promise(resolve=>setTimeout(resolve,ms));
async function request(path,options={}){
const controller=new AbortController();const timer=setTimeout(()=>controller.abort(),7000);
try{const r=await fetch(path,{...options,cache:'no-store',signal:controller.signal});
if(!r.ok){if(r.status===431)throw Error('Reload the page to try again.');if(r.status===409)throw Error('A Wi-Fi operation is already in progress. Wait, then try again.');if(r.status===503)throw Error('Wi-Fi is temporarily unavailable. Try again in 10 seconds.');throw Error('Request denied');}
return await r.json();}finally{clearTimeout(timer)}}
ui.manual.onclick=()=>{if(!busy)edit('')};
ui.back.onclick=()=>{if(!busy){ui.password.value='';step(1)}};
ui.retry.onclick=()=>{busy=false;ui.connect.disabled=false;ui.back.disabled=false;edit(ui.ssid.value)};
ui.scan.onclick=async()=>{
if(scanning||busy)return;scanning=true;ui.scan.disabled=true;ui.manual.disabled=true;message('Scanning…');
try{
let data;
const until=Date.now()+25000;
while(Date.now()<until){
 try{data=await request('/setup/scan')}
 catch(e){
  if(e.name!=='AbortError'&&e.name!=='TypeError')throw e;
  message('Reconnecting to Boiler…');await pause(1000);continue;
 }
 if(data.state==='ready')break;
 if(data.state!=='scanning')throw Error('Scan interrupted. Try again or enter the SSID.');
 await pause(3000);
}
if(!data||data.state!=='ready'||!Array.isArray(data.networks))throw Error('Scan interrupted. Try again or enter the SSID.');
ui.networks.replaceChildren();const seen=new Set();let count=0;
for(const n of data.networks){if(typeof n.ssid!=='string'||!n.ssid||seen.has(n.ssid))continue;seen.add(n.ssid);count++;
const button=document.createElement('button');button.type='button';button.className='network';const name=document.createElement('strong');name.textContent=n.ssid;const info=document.createElement('small');const security=document.createElement('span'),quality=document.createElement('span');
localize(security,n.secure?'Secured':'Open');localize(quality,n.rssi>=-60?'Strong signal':n.rssi>=-75?'Medium signal':'Weak signal');
info.append(security,' · ',quality);button.append(name,info);button.onclick=()=>{if(!scanning&&!busy)edit(n.ssid)};ui.networks.append(button)}
ui.result.dataset.count=count;message(count?'Networks found · {0}':'No networks found. Enter the network name manually.');
}catch(e){message(e.name==='AbortError'?'Scan interrupted. Try again or enter the SSID.':e.name==='TypeError'?'Request interrupted. Check the display before trying again.':e.message,true)}finally{scanning=false;ui.scan.disabled=false;ui.manual.disabled=false}};
function failed(text){localize(ui.connectionTitle,'Check your connection');localize(ui.connectionText,text);ui.spinner.hidden=true;ui.retry.hidden=false;message('The credentials have not been confirmed. You can try again.',true)}
async function follow(){
for(let i=0;i<40;i++){
let data;try{data=await request('/setup/status')}catch(e){failed('The setup access point may have closed. Check the IP on the display; otherwise reconnect to the Boiler network.');return}
if(data.state==='success'){
localize(ui.connectionTitle,'Boiler is connected');localize(ui.connectionText,'Rejoin your usual Wi-Fi network, then open this address. The Boiler access point will close in a few seconds.');ui.spinner.hidden=true;ui.successMark.hidden=false;
if(typeof data.ip==='string'&&/^(\d{1,3}\.){3}\d{1,3}$/.test(data.ip)){ui.address.href='http://'+data.ip+'/';ui.address.textContent='http://'+data.ip+'/';ui.address.hidden=false}return}
if(data.state==='saving')localize(ui.connectionText,'Connected. Saving the network…');
else if(data.state==='timeout'||data.state==='failed'){failed('Unable to connect. Check the network name, password and Wi-Fi range.');return}
else if(data.state==='storage_error'){failed('The network could not be saved. Try again.');return}
else if(data.state!=='connecting'){failed('No connection in progress. Try again.');return}
await pause(1000)}failed('Verification is taking too long. Check the display before trying again.')}
ui.form.onsubmit=async e=>{
e.preventDefault();if(busy||scanning)return;
const name=ui.ssid.value,pass=ui.password.value;
if(!name||new TextEncoder().encode(name).length>32){message('The SSID must contain 1 to 32 bytes.',true);return}
const length=new TextEncoder().encode(pass).length;if(length!==0&&(length<8||length>63)){message('The password must contain 8 to 63 bytes, or be empty for an open network.',true);return}
busy=true;ui.connect.disabled=true;ui.back.disabled=true;ui.password.value='';message('Sending credentials…');
try{const token=await request('/setup/token');if(typeof token.token!=='string'||!token.token)throw Error('Reload the page to try again.');
await request('/setup/wifi',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded','X-Setup-Token':token.token},body:new URLSearchParams({ssid:name,password:pass}).toString()});
step(3);ui.spinner.hidden=false;ui.successMark.hidden=true;ui.address.hidden=true;ui.retry.hidden=true;localize(ui.connectionTitle,'Connecting');localize(ui.connectionText,'Boiler is checking your credentials. This can take 30 seconds.');await follow();
}catch(e){busy=false;ui.connect.disabled=false;ui.back.disabled=false;message(e.name==='AbortError'?'Request interrupted. Check the display before trying again.':e.name==='TypeError'?'Request interrupted. Check the display before trying again.':e.message,true)}};
</script></body></html>)HTML";
constexpr char pageHead[] = R"HTML(<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Boiler Atlantic</title>
<style> :root{font-family:Inter,ui-sans-serif,system-ui,sans-serif;color:#193c35;background:#f1f5f3;color-scheme:light}*{box-sizing:border-box}body{width:100%;margin:0;padding:36px 24px 64px}h1{font-size:clamp(28px,5vw,40px);letter-spacing:-.045em;margin:8px 0}h2{font-size:21px;letter-spacing:-.025em;margin:0}p{line-height:1.6}a{color:#14654d}header{display:flex;justify-content:space-between;align-items:center;gap:20px;margin-bottom:28px}.eyebrow{font-size:12px;font-weight:800;letter-spacing:.15em;text-transform:uppercase;color:#57786b}.subtitle{color:#637b72;margin:8px 0}.nav-link,button{display:inline-flex;align-items:center;justify-content:center;gap:8px;font:inherit;font-size:14px;font-weight:700;min-height:46px;padding:12px 18px;border:1px solid #17664f;border-radius:11px;background:#17664f;color:white;text-decoration:none;cursor:pointer;transition:background .15s,box-shadow .15s,transform .1s}button:hover,.nav-link:hover{background:#104c3b;box-shadow:0 4px 12px #173c3520}button:active,.nav-link:active{transform:translateY(2px);background:#092f25}button:disabled{opacity:.55;cursor:wait;transform:none;box-shadow:none}button:focus-visible,a:focus-visible,input:focus-visible,textarea:focus-visible,select:focus-visible{outline:3px solid #5bb997;outline-offset:4px}[hidden]{display:none!important}small,.hint{color:#627a70;font-size:13px;line-height:1.6}footer{margin-top:24px;font-size:12px;color:#627a70}@media(max-width:600px){body{padding:24px 14px 40px}header{align-items:flex-start}.nav-link{padding:10px 12px;white-space:nowrap}}@media(prefers-reduced-motion:reduce){*{transition:none!important;scroll-behavior:auto!important}}.wifi-panel,.power-panel{margin-bottom:20px}#wifiMeter{display:block;width:100%;height:16px;margin:12px 0}.power-panel h2{font-size:36px;margin-top:12px;font-variant-numeric:tabular-nums}.gauge-track{height:16px;background:linear-gradient(90deg,#248467,#e1eee5 49.7%,#f9e2de 50.3%,#cf493f);border-radius:12px;position:relative;margin-top:28px}.gauge-zero{position:absolute;left:50%;height:24px;top:-4px;width:1px;background:#45675b}#powerMarker{position:absolute;top:-7px;height:30px;width:4px;background:#183f34;border:1px solid white;border-radius:3px;transform:translateX(-50%)}.gauge-scale{display:flex;justify-content:space-between;font-size:12px;color:#627a70;margin-top:12px}.power-values{display:grid;grid-template-columns:1fr 1fr;gap:12px;border-top:1px solid #e5ece8;padding-top:18px}.power-values>div{display:flex;flex-direction:column;gap:8px}.power-values>div:last-child{text-align:right}.power-values span{font-size:13px;color:#627a70}.power-values strong{font-size:24px;font-variant-numeric:tabular-nums}.header-actions{display:flex;gap:8px;flex-wrap:wrap}header{flex-wrap:wrap}.overview{display:grid;grid-template-columns:1fr 1fr;gap:16px;margin-bottom:24px}.status-card,.readings{background:#fff;border:1px solid #dae5df;border-radius:18px;box-shadow:0 5px 22px #193c3504}.status-card{padding:20px}.status-card p{margin:10px 0 0;font-weight:600;font-size:14px}.section-heading{padding:22px 24px;border-bottom:1px solid #e5ece8;display:flex;justify-content:space-between;align-items:center;gap:12px}.live{font-size:12px;color:#17664f;background:#e9f5ef;padding:6px 10px;border-radius:20px}.table-wrap{overflow-x:auto}table{width:100%;border-collapse:collapse;text-align:left}th{font-size:11px;letter-spacing:.09em;text-transform:uppercase;color:#6c8278;background:#fafcfb}td,th{padding:16px 24px;border-bottom:1px solid #edf1ef}td{font-size:14px;overflow-wrap:anywhere}td:nth-child(2){white-space:nowrap;font-size:12px;color:#6c8278;font-family:ui-monospace,monospace}td:nth-child(3){font-size:19px;font-weight:700;font-variant-numeric:tabular-nums}td:nth-child(4){white-space:nowrap;font-size:12px;color:#6c8278}tbody tr:last-child td{border-bottom:0}.stale td,.stale{color:#9b621b!important}#empty{padding:24px;margin:0;color:#637b72}@media(max-width:600px){.overview{grid-template-columns:1fr;gap:10px}td,th{padding:14px 12px}.section-heading{padding:18px}}
button,select{font:inherit;padding:12px;border-radius:10px;border:1px solid #aac7be}
button{background:#126450;color:white;cursor:pointer}label{display:block;margin:18px 0}
.header-actions .nav-link:not([aria-current]){color:#17664f;background:white;border-color:#b7cfc5}
.header-actions .nav-link:not([aria-current]):hover{background:#e3f2eb}
.header-actions .nav-link[aria-current]{box-shadow:inset 0 -3px #093f30}
.section-heading{flex-wrap:wrap}
@media(max-width:520px){.header-actions{width:100%;gap:5px}.header-actions .nav-link{font-size:13px;flex:1;padding:9px 5px}}
.overrideNote{margin:16px 0;padding:14px 16px;background:#fff5df;color:#75400b;border:1px solid #edca87;border-left:4px solid #c5790f;border-radius:12px;line-height:1.5;font-size:15px;font-variant-numeric:tabular-nums}
@media(max-width:560px){.header-actions:has(#controlsLink:not([hidden])){display:grid;grid-template-columns:1fr 1fr}}meter{width:100%} [hidden]{display:none!important}
</style><body><script src="/language.js"></script><header><div><div class="eyebrow">Boiler · Atlantic</div><h1 data-i18n="Water heater">Water heater</h1></div>
<nav class="header-actions"><a class="nav-link" href="/" data-icon="🏠" data-i18n="Home">Home</a><a class="nav-link" href="/diagnostics" data-icon="🔎" data-i18n="Diagnostics">Diagnostics</a><a class="nav-link" hidden id="controlsLink" href="/controls" data-icon="🎛️" data-i18n="Controls">Controls</a><a class="nav-link" id="settings" hidden href="/settings" data-icon="⚙️" data-i18n="Settings">Settings</a></nav></header>
<aside class="overrideNote" role="status" data-icon="⚠️" id="readOnly" hidden data-i18n="Read-only profile. Radio commands are disabled."></aside>
<script>
const el=id=>document.getElementById(id);
const selected=document.querySelector('.header-actions a[href="'+location.pathname+'"]');
if(selected){
 if(selected.id!=='controlsLink')selected.hidden=false;
 selected.setAttribute('aria-current','page');
 if(location.pathname!=='/')localize(document.querySelector('header h1'),selected.dataset.i18n);
}
function showProfile(readOnly,full){
 el('controlsLink').hidden=!full||readOnly!==0;
 el('readOnly').hidden=!readOnly;
}
function row(k,v){
 const r=el('rows').insertRow();r.insertCell().textContent=k;r.insertCell().textContent=v;
}
const hex=n=>'0x'+n.toString(16).padStart(2,'0').toUpperCase();
function watchValues(render,extra){
 let lastData;
 document.addEventListener('languagechange',()=>{
  if(lastData)render(lastData);
  if(extra)extra().catch(()=>{});
 });
 async function refresh(){
  try{
   const r=await fetch(location.pathname==='/diagnostics'?'/api/v1/values?hex=1':'/api/v1/values',{signal:AbortSignal.timeout(6000)});
   if(r.status===403){location.replace('/');return}
   if(!r.ok)throw Error();
   lastData=await r.json();
   el('settings').hidden=lastData.access!=='Full';
   showProfile(lastData.readOnly,lastData.access==='Full');
   render(lastData);
   if(extra)await extra();
   localize(el('live'),'Refresh · 2 s');
  }catch{localize(el('live'),'Offline · readings paused')}
  setTimeout(refresh,2000);
 }
 refresh();
}
</script>
)HTML";
constexpr char dashboard[] = R"HTML(
<div class="overview">
<section class="status-card power-panel"><div class="eyebrow" data-icon="🌡️" data-i18n="Tank water · T03">Tank water · T03</div><h2 id="main">—</h2><small id="age" data-i18n="Waiting for a reading">Waiting for a reading</small></section>
<section class="status-card power-panel"><div class="eyebrow" data-icon="📡" data-i18n="Last command">Last command</div><h2 id="mode">—</h2><small id="requested" data-i18n="Waiting for the remote">Waiting for the remote</small></section>
<section class="status-card"><div class="eyebrow" data-icon="📶" data-i18n="Wi-Fi signal">Wi-Fi signal</div><p id="signal">—</p><meter id="quality" max="100" data-label="Wi-Fi signal"></meter></section>
<section class="status-card"><div class="eyebrow" data-icon="📻">CC1101 · 868.26 MHz</div><p id="radio">—</p></section>
<section class="status-card"><div class="eyebrow" data-icon="🔐" data-i18n="Web access">Web access</div><p id="policy">—</p></section>
<section id="devices" class="status-card"><div class="eyebrow" data-icon="🔧" data-i18n="Equipment · last response">Equipment · last response</div>
<div id="chips"></div><small id="status" data-i18n="Waiting for the heater">Waiting for the heater</small></section>
<section id="hours" class="status-card">
<div class="eyebrow" data-icon="⏱️" data-i18n="Operating hours">Operating hours</div>
<div class="totals">
<div><span data-i18n="Heat pump">Heat pump</span><strong id="hpHours">—</strong><small id="hpHoursAge"></small></div>
<div><span data-i18n="Electric heater">Electric heater</span> <small data-i18n="(provisional)">(provisional)</small><strong id="electricHours">—</strong><small id="electricHoursAge"></small></div>
</div></section></div>
<style>
#devices,#hours{grid-column:1/-1}
.totals{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,200px),1fr));gap:16px;margin-top:14px}
.totals strong{display:block;font-size:24px;margin:4px 0;font-variant-numeric:tabular-nums}
.totals small{color:#526b63}
#chips{display:flex;gap:10px;flex-wrap:wrap;margin:14px 0}
#chips span{border-radius:10px;background:#edf2f0;padding:9px 12px;font-size:14px}
#chips .on{background:#096451;color:white}
#devices.stale #chips span{background:#fff0d6;color:#875313}
#rows td:last-child{font:600 15px system-ui;color:#193c35;white-space:normal;text-align:right}
</style>
<section class="readings"><div class="section-heading"><h2 id="section" data-icon="🌡️" data-i18n="Sensors">Sensors</h2><span id="live" class="live" role="status" data-i18n="Connecting…">Connecting…</span></div>
<table><tbody id="rows"></tbody></table></section>
<script>

const temp=v=>v.toLocaleString(lang,{minimumFractionDigits:1,maximumFractionDigits:1})+' °C';
const sensors=['Inlet air','Lower evaporator','Tank water','Upper evaporator','Compressor outlet'];
const devices=[['compressor','Compressor',1],['fan','Fan',8],['electric','Electric heater',4],['external','Boiler request',16]];

function showBoiler(d){
 const c=d.command,e=d.equipment;
 el('mode').textContent=c?({Eco:t('Eco'),Auto:'Auto',Boost:'Boost'}[c.mode]||hex(c.code))+' · '+(c.mode==='Auto'&&c.raw_target===12&&!c.selector?t('Disabled')+' · '+t('Likely scheduled off'):c.target==null?'—':c.target+' °C'):'—';
 el('requested').textContent=c?t('{0} s ago',c.age)+(c.selector?' · '+c.test+' '+c.setting:''):t('Waiting for the remote');
 el('requested').classList.toggle('stale',!!c&&d.command_stale);
 el('mode').classList.toggle('stale',!!c&&d.command_stale);
 el('devices').classList.toggle('stale',d.stale&&!!e);
 el('chips').replaceChildren();
 for(const [key,label] of devices){
  const chip=document.createElement('span');
  chip.dataset.icon={compressor:'🔧',fan:'🌀',electric:'⚡',external:'🔥'}[key];
  chip.textContent=t(label)+' · '+(!e?'—':e[key]?t('On'):t('Off'));
  chip.classList.toggle('on',!!e?.[key]);el('chips').append(chip);
 }
 el('status').textContent=e?(d.stale?t('Old reading')+' · ':'')+hex(e.raw)+' · '+t('{0} s ago',d.age):t('Waiting for the heater');
}
function showHours(key,value,age){
  el(key).textContent=value==null?'—':value.toLocaleString(lang)+' h';
  el(key+'Age').textContent=age==null?t('Waiting for a reading'):
    age<60?t('{0} s ago',age):age<3600?t('{0} min ago',Math.floor(age/60)):t('{0} h ago',Math.floor(age/3600));
}
function render(d){
  showHours('hpHours',d.hp_hours,d.hp_hours_age);
  showHours('electricHours',d.electric_hours,d.electric_hours_age);
  el('policy').textContent=t(d.access)+(d.remaining?' · '+d.remaining+' s':'');
  el('signal').textContent=d.rssi+' dBm';
  el('quality').value=2*(d.rssi+100);
  el('radio').textContent=d.online?t('Frames {0} · Replies {1}',d.frames,d.replies):t('SPI / RX error');
  el('main').textContent=d.values?temp(d.values[2]):'—';
  el('age').textContent=d.values?t('{0} s ago',d.age):t('Waiting for a reading');
  el('age').classList.toggle('stale',d.stale);
  showBoiler(d);
  el('rows').replaceChildren();
  for(let i=0;i<5;i++)row('T0'+(i+1)+' · '+t(sensors[i]),d.values?temp(d.values[i]):'—');

}
watchValues(render);
</script></html>)HTML";
constexpr char diagnosticsPage[] = R"HTML(
<style>
#rows td:last-child{text-align:right;font:600 15px ui-monospace,monospace;color:#193c35;white-space:normal}
#rows td{padding:14px 18px}
summary{cursor:pointer;font-weight:650;padding:20px}
details{margin-top:18px} #log td,#log th{padding:10px 14px;font:14px system-ui;white-space:nowrap}
#log .remote{background:#eaf4ff;color:#234f75}
#log .boiler{background:#f3faf6}
#log td:nth-child(2){font-weight:650}
#log th{text-align:left}
#log .remote td:nth-child(3),#log .boiler td:nth-child(4){font-weight:700}
#log td small{display:block;font-weight:400}
@media(max-width:520px){#log td,#log th{padding:9px 7px;font-size:13px}}
#history{margin-bottom:20px}
#receiver{font-size:24px}
.dumps{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,330px),1fr));gap:16px;margin-bottom:24px}
.dumps article{min-width:0;padding:18px}
.dumps h2{font-size:17px;margin-bottom:7px}
.dumps pre{font:clamp(12px,3.2vw,16px)/1.85 ui-monospace,monospace;background:#102f2b;color:#d4f8eb;padding:12px;border-radius:10px;overflow:auto;margin:14px 0 0}
.dumps pre:empty{display:none}
.dumps pre span::before{content:attr(data-offset);color:#8ec9b6;display:inline-block;width:3ch;user-select:none}
.dumps pre span{display:block}
.dumps pre span:hover{background:#245248}
</style>
<main>
<div class="overview">
<section class="status-card"><div class="eyebrow" data-icon="📻">CC1101 · 868.26 MHz</div>
<p id="receiver" role="status">—</p><small id="radio">—</small></section>
<section class="status-card"><div class="eyebrow" data-icon="📶" data-i18n="Wi-Fi signal">Wi-Fi signal</div>
<p id="signal">—</p><meter id="quality" max="100" data-label="Wi-Fi signal"></meter></section>
</div>
<div class="dumps">
<article class="readings"><h2 data-icon="📡" data-i18n="Remote → Boiler · HEX">Remote → Boiler · HEX</h2>
<small id="remoteMeta">—</small><pre id="remoteHex"></pre></article>
<article class="readings"><h2 data-icon="🌡️" data-i18n="Boiler → Remote · HEX">Boiler → Remote · HEX</h2>
<small id="boilerMeta">—</small><pre id="boilerHex"></pre></article>
</div>
<details id="remoteFrames" class="readings"><summary data-i18n="Remote frames · last 60">Remote frames · last 60</summary>
<pre style="white-space:pre-wrap;overflow-wrap:anywhere;max-height:24rem;overflow:auto"></pre></details>
<details id="boilerFrames" class="readings"><summary data-i18n="Boiler frames · last 60">Boiler frames · last 60</summary>
<pre style="white-space:pre-wrap;overflow-wrap:anywhere;max-height:24rem;overflow:auto"></pre></details>
<details id="history" class="readings"><summary data-icon="🕘" data-i18n="History · last 60 frames">History · last 60 frames</summary>
<div class="table-wrap"><table id="log"><thead><tr><th data-i18n="Age"></th><th data-i18n="Source"></th><th data-i18n="Setpoint"></th><th data-i18n="Tank water · T03"></th><th data-i18n="Operating mode"></th><th data-i18n="Active equipment"></th><th>T01</th><th>T02</th><th>T04</th><th>T05</th></tr></thead><tbody></tbody></table></div></details>
<section class="readings"><div class="section-heading"><h2 id="section" data-icon="📻" data-i18n="Radio diagnostics">Radio diagnostics</h2>
<span id="live" class="live" role="status" data-i18n="Connecting…">Connecting…</span></div>
<table><tbody id="rows"></tbody></table></section>
</main>
<script>
const temp=v=>v.toLocaleString(lang,{minimumFractionDigits:1,maximumFractionDigits:1})+' °C';
const devices=[['Compressor',1],['Fan',8],['Electric heater',4],['Boiler request',16]];
let historyPending=false;
async function historyData(){
 if(!el('history').open||historyPending)return;
 historyPending=true;
 const body=el('log').tBodies[0];
 try{
  const r=await fetch('/api/v1/history?events=1',{signal:AbortSignal.timeout(6000)});
  if(!r.ok)throw Error();
  const rows=await r.json();
  body.replaceChildren();
  for(const [age,source,...data] of rows){
   const tr=body.insertRow();
   tr.className=source;
   const cell=v=>{const td=tr.insertCell();td.textContent=v;return td};
   cell(age+' s');
   const remote=source==='remote';
   cell(remote?'📡 '+t('Remote control'):'🌡️ '+t('Water heater'));
   if(remote){
    const [mode,target,known,test,setting,code,previous]=data;
    const off=code===48&&target===12&&test==='-';
    const setpoint=cell(known?target+' °C':off?t('Disabled'):hex(target));
    if(off&&previous){
     const hint=document.createElement('small');
     hint.textContent=t('Last Auto setpoint: {0} °C',previous);
     setpoint.append(hint);
    }
    cell('—');
    cell(mode==='Eco'?t('Eco'):mode==='?'?hex(code):mode);
    cell(test!=='-'?test+' '+setting:off?t('Likely scheduled off'):'—').colSpan=5;
   }else{
    const [bits,t1,t2,t3,t4,t5]=data;
    cell('—');
    cell(temp(t3));
    cell('—');
    cell(devices.filter(([,mask])=>mask&bits).map(([label])=>t(label)).join(', ')||'—');
    for(const v of [t1,t2,t4,t5])cell(temp(v));
   }
  }
  if(!rows.length)body.insertRow().insertCell().textContent=t('Waiting for a reading');
 }catch{
  body.replaceChildren();
  body.insertRow().insertCell().textContent=t('Offline · readings paused');
 }finally{historyPending=false}
}
el('history').ontoggle=historyData;
// These two byte pairs trade places between request and response.
function radioIds(request='',response=''){
 const a=request||'',b=response||'';
 const pair=(first,second)=>!first&&!second?'—':first&&second&&first!==second?'?':'0x'+(first||second);
 return [pair(a.slice(10,14),b.slice(-8,-4)),pair(b.slice(10,14),a.slice(-8,-4))];
}
function showDump(id,raw,age,stale){
 const pre=el(id+'Hex'),meta=el(id+'Meta');
 meta.classList.toggle('stale',!!raw&&stale);
 meta.textContent=raw?t('{0} bytes',raw.length/2)+(age==null?'':' · '+t('{0} s ago',age)):t(id==='remote'?'Waiting for the remote':'Waiting for the heater');
 // Leave a selection intact during refreshes of the same frame.
 if(pre.dataset.raw===raw)return;
 pre.replaceChildren();pre.dataset.raw=raw||'';
 if(!raw)return;
 for(let i=0;i<raw.length;i+=16){
  const line=document.createElement('span');
  line.dataset.offset=hex(i/2).slice(2);
  line.textContent=raw.slice(i,i+16).match(/../g).join(' ');
  pre.append(line);
 }
}
function rejection(reason,offset){
 return t(reason)+(offset>=0?' · '+t('Byte {0}',hex(offset)):'');
}
function frameHistory(source){
 const frameLog=el(source+'Frames');
 let loadingFrames=false;
 async function loadFrames(){
  if(!frameLog.open||loadingFrames)return;
  loadingFrames=true;
  const output=frameLog.querySelector('pre');
  try{
   const response=await fetch('/api/v1/'+source+'-frames');
   if(!response.ok)throw Error();
   const rows=await response.json();
   output.textContent=rows.map(([age,reason,offset,raw])=>
    t('{0} s ago',age)+' · '+(reason?rejection(reason,offset):t('Decoded'))+'\n'+raw.match(/../g).join(' ')
   ).join('\n\n')||t(source==='remote'?'Waiting for the remote':'Waiting for the heater');
  }catch{output.textContent=t('Offline · readings paused')}
  finally{loadingFrames=false}
 }
 frameLog.ontoggle=loadFrames;
 return loadFrames;
}
const loadRemote=frameHistory('remote'),loadBoiler=frameHistory('boiler');
watchValues(d=>{
 loadRemote();loadBoiler();
 showDump('remote',d.remote_hex,d.remote_age??d.command?.age,!!d.remote_reason||d.command_stale);
 if(d.remote_reason)el('remoteMeta').textContent+=' · '+rejection(d.remote_reason,d.remote_offset);
 if(d.remote_rejected)el('remoteMeta').textContent+=' · '+t('Rejected: {0}',d.remote_rejected);
 showDump('boiler',d.boiler_hex,d.boiler_age??(d.values?d.age:null),!!d.reject_reason||d.stale);
 if(d.reject_reason)el('boilerMeta').textContent+=' · '+rejection(d.reject_reason,d.reject_offset);
 if(d.rejected)el('boilerMeta').textContent+=' · '+t('Rejected: {0}',d.rejected);
 el('receiver').textContent=t(d.online?'Listening':'SPI / RX error');
 el('receiver').classList.toggle('stale',!d.online);
 el('radio').textContent=t('Frames {0} · Replies {1}',d.frames,d.replies);
 el('signal').textContent=d.rssi+' dBm';
 el('quality').value=2*(d.rssi+100);
 el('rows').replaceChildren();
   const [remoteId,heaterId]=radioIds(d.remote_hex,d.boiler_hex);
   row(t('Remote radio ID (presumed)'),remoteId);
   row(t('Heater radio ID (presumed)'),heaterId);
   row(t('Network name'),d.hostname||'—');
   row('IP · ESP32',d.ip||'—');
   row('MAC · ESP32',d.mac||'—');
   row(t('Bursts'),d.bursts);row(t('Invalid frames'),d.invalid);row(t('FIFO overflows'),d.overflow);row(t('SPI errors'),d.faults);
   const c=d.command,e=d.equipment;
   row(t('Raw mode and setpoint'),c?hex(c.code)+' '+hex(c.raw_target):'—');
   row(t('Test selector and level'),c?hex(c.selector)+' · '+hex(c.level):'—');
   row(t('Bit 0x02 · possible high speed'),e?(e.possible_high_speed?t('Set'):t('Clear')):'—');
   row(t('Equipment byte'),e?hex(e.raw):'—');
   row(t('Last command'),c?t('{0} s ago',c.age):'—');
   row(t('Last response'),e?t('{0} s ago',d.age):'—');
},historyData);
</script></html>)HTML";
constexpr char controlsPage[] = R"HTML(
<style>
#actions{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,320px),1fr));gap:16px;margin:18px 0}
#actions article,.txpanel{background:white;border:1px solid #d4e3dd;border-radius:18px;padding:clamp(16px,3vw,28px)}
#actions article{display:flex;flex-direction:column;align-items:start}
#actions p{flex:1;color:#47635b}
#actions button{width:100%}
#actions button:disabled{cursor:default;background:#e5ebe8;color:#53665e;border-color:#cedbd5;opacity:1}
#actions .selectors{width:100%;font-size:14px;font-weight:600}
#txMode{border:0;margin:12px 0 0;padding:0;min-width:0}
#txMode legend{padding:0;margin-bottom:6px}
#txMode div{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:5px}
#txMode label{display:flex;gap:5px;align-items:center;justify-content:center;min-height:44px;margin:0;border:1px solid #aac7be;border-radius:10px;cursor:pointer}
#txMode input{accent-color:#126450;margin:0;width:15px;height:15px}
#txMode label:has(:checked){background:#e3f2eb;color:#104c3b;border-color:#126450;box-shadow:inset 0 0 0 1px #126450}
#txMode:disabled label{cursor:default;opacity:.65}
@media(max-width:360px){#txMode label{font-size:13px;gap:3px}}
.selectors>label{display:block;margin:12px 0 0;font-size:14px;font-weight:600}
.selectors select{display:block;width:100%;margin-top:6px;background:white;color:inherit}
.currentValues{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(230px,100%),1fr));gap:14px;margin:12px 0}
.currentValues h2{margin:3px 0}
#refreshHint{margin-bottom:12px}
#actions h2{margin-top:8px}
.txpanel p{margin:8px 0}
#confirmTx{border:none;border-radius:18px;color:inherit;width:min(390px,90%);padding:24px}
#confirmTx::backdrop{background:#102f29aa}
#cancelTx{background:white;color:#17664f}
#feedback{color:#9e3f20}
.overrideNote strong{display:block;margin-bottom:3px}
</style>
<section class="txpanel"><div class="eyebrow" data-icon="🕒" data-i18n="Currently"></div>
<div class="currentValues">
<div><small data-icon="🌡️" data-i18n="Tank water"></small><h2 id="tankNow">—</h2><small id="tankTime"></small></div>
<div><small data-icon="📡" data-i18n="Last command"></small><h2 id="remoteMode">—</h2><small id="cmdTime"></small></div>
</div><small id="ready"></small></section>
<aside class="overrideNote" id="overrideNote"><strong data-icon="⚠️" data-i18n="Temporary setting"></strong><span id="overrideText"></span><div data-i18n="Sending can start heating outside the schedule. A reply does not confirm the new setting."></div></aside>
<div id="actions">
<article><div class="eyebrow" data-icon="🔄">REFRESH</div><h2 data-i18n="Request readings"></h2>
<p data-i18n="Repeats the last Auto or Eco command. This can reapply its settings."></p>
<small id="refreshHint"></small><button disabled id="refreshTx" data-i18n="Request readings"></button></article>
<article><div class="eyebrow" data-icon="🔥" data-i18n="Heating settings"></div>
<div class="selectors">
<fieldset id="txMode" disabled><legend data-i18n="Operating mode"></legend>
<div>
<label><input type="radio" name="mode" value="eco" checked><span data-i18n="Eco">Eco</span></label>
<label><input type="radio" name="mode" value="auto">Auto</label>
<label><input type="radio" name="mode" value="boost">Boost</label>
</div></fieldset>
<label><span data-i18n="Setpoint"></span><select id="txTemp"></select></label>
</div>
<p data-i18n="May change the mode and target even outside the heating schedule."></p>
<button disabled id="ecoTx"></button></article>
</div>
<section class="txpanel"><div class="eyebrow" data-icon="📋" data-i18n="Last attempt"></div>
<p id="outcome" role="status">—</p><small id="when"></small>
<p id="feedback" role="alert"></p><small data-i18n="A reply does not confirm a change of settings."></small></section>
<dialog id="confirmTx"><h2 id="choice"></h2><p id="warning"></p><div id="confirmOverride" class="overrideNote" hidden><strong data-icon="⚠️" data-i18n="Temporary setting"></strong><span id="confirmText"></span><div data-i18n="Sending can start heating outside the schedule. A reply does not confirm the new setting."></div></div><p id="timer"></p>
<button id="cancelTx" autofocus data-i18n="Cancel"></button> <button id="sendTx" data-icon="📤" data-i18n="Send once"></button></dialog>
<script>
el('settings').hidden=false;
const resultKeys=['—','Pending','Expired','Wake the remote and try again.','Radio unavailable or busy','Transmission uncertain','Waiting for the heater','Sent · no reply within 500 ms','Reply after {0} ms'];
const box=el('confirmTx');
let info,action='',ticket='',until=0,busy=false,version=0;
const txMode=el('txMode'), txTemp=el('txTemp');
function presetTitle(key){
 const m=/^(eco|auto|boost)([0-9]{2})$/.exec(key);
 if(!m)return key;
 return (m[1]==='eco'?t('Eco'):m[1]==='auto'?'Auto':'Boost')+' · '+m[2]+' °C';
}
function updatePresets(){
 const mode=txMode.querySelector('input:checked').value;
 const old=txTemp.value;
 const list=(info?.options||[]).filter(key=>key.startsWith(mode));
 if(txTemp.options.length!==list.length||txTemp.options[0]?.value!==list[0]){
  txTemp.replaceChildren(...list.map(key=>new Option(key.slice(-2)+' °C',key)));
  const same=mode+old.slice(-2);
  txTemp.value=list.includes(same)?same:list.includes(mode+'50')?mode+'50':list[0]||'';
 }
 txTemp.disabled=busy||list.length<2||!info;
 txMode.disabled=busy||!info;
 el('ecoTx').dataset.icon={eco:'🌿',auto:'🔄',boost:'🚀'}[mode];
 el('ecoTx').textContent=t('Apply {0}',presetTitle(txTemp.value));
 el('ecoTx').disabled=busy||!info?.eco||!!info.wait||!txTemp.value;
}
txMode.onchange=txTemp.onchange=updatePresets;
// The remote normally polls every ten minutes, independently of local sends.
let receivedAt=0;
function overrideMessage(age){
 if(!Number.isFinite(age)||age<0||age>=600)
  return t('The remote may override this setting on its next automatic check or when you wake it.');
 const left=600-Math.floor(age);
 return t('The remote may override this setting in about {0} min {1} s, or sooner if you wake it.',Math.floor(left/60),String(left%60).padStart(2,'0'));
}
function updateOverride(){
 const age=info?.online && info.cmdAge>=0 ? info.cmdAge+(Date.now()-receivedAt)/1000 : -1;
 const message=overrideMessage(age);
 for(const id of ['overrideText','confirmText']){
  const node=el(id);
  if(node.textContent!==message)node.textContent=message;
 }
}
function renderControls(){
 updateOverride();
 const d=info;
 el('refreshTx').disabled=busy||!d?.refresh||!!d.wait;
 updatePresets();
 if(!d)return;
 showProfile(d.readOnly,true);
 el('overrideNote').hidden=el('actions').hidden=!!d.readOnly;
 const ageLabel=age=>(age>720?t('Old reading')+' · ':'')+t('{0} s ago',age);
 const mode=d.mode==='Eco'?t('Eco'):d.mode;
 el('tankNow').textContent=d.tankAge>=0?d.tank.toLocaleString(lang,{minimumFractionDigits:1,maximumFractionDigits:1})+' °C':'—';
 el('tankTime').textContent=d.tankAge>=0?ageLabel(d.tankAge):t('Waiting for a reading');
 el('remoteMode').textContent=d.mode==='?'?'—':mode+' · '+(d.off?t('Disabled'):d.known?d.target+' °C':'—');
 const detail=d.off?[t('Likely scheduled off'),d.previous?t('Last Auto setpoint: {0} °C',d.previous):'']:[];
 el('cmdTime').textContent=[...detail,d.cmdAge>=0?ageLabel(d.cmdAge):t('Waiting for the remote')].filter(Boolean).join(' · ');
 el('ready').textContent=d.readOnly?'':!d.online?t('Radio unavailable or busy'):d.wait?t('Available in {0} s',d.wait):!d.eco?t('Wake the remote and try again.'):t('Ready');
 el('refreshHint').textContent=d.refresh?'':t('Requires an Auto or Eco exchange within 12 minutes. Wake the remote.');
 el('outcome').textContent=d.last?presetTitle(d.last)+' · '+t(resultKeys[d.state],d.ms):'—';
 el('when').textContent=d.last?t('{0} s ago',d.age):'';
}
function fail(){
 info=null;
 localize(el('feedback'),'Check the connection and last attempt before trying again.');
 renderControls();
}
async function loadControls(){
 if(busy)return;
 const v=++version;
 try{
  const r=await fetch('/api/controls',{signal:AbortSignal.timeout(5000)});
  if(r.status===403){location.replace('/');return}
  if(!r.ok)throw Error();
  const data=await r.json();
  if(v===version){info=data;receivedAt=Date.now();renderControls()}
 }catch{if(v===version)fail()}
}
async function postTx(phase){
 const r=await fetch('/api/controls',{method:'POST',headers:{'X-Setup-Token':info.token},body:new URLSearchParams({phase,action,ticket}),signal:AbortSignal.timeout(5000)});
 if(!r.ok)throw Error();
 return r.json();
}
async function choose(which){
 if(busy||!info)return;
 busy=true;version++;action=which;ticket='';renderControls();
 localize(el('feedback'),'');
 until=Date.now()+15000;
 try{
  ticket=(await postTx('arm')).ticket;
  const btn=el(which==='refresh'?'refreshTx':'ecoTx');
  el('choice').textContent=btn.textContent;
  el('warning').textContent=btn.closest('article').querySelector('p').textContent;
  el('confirmOverride').hidden=which==='refresh';
  box.showModal();tick();
 }catch{busy=false;fail()}
}
async function finish(phase){
 if(!box.open)return;
 box.close();
 if(Date.now()>=until)phase='cancel';
 try{await postTx(phase)}catch{fail()}
 finally{busy=false;ticket='';await loadControls()}
}
function tick(){
 updateOverride();
 if(!box.open)return;
 const left=Math.ceil((until-Date.now())/1000);
 if(left<=0){finish('cancel');return}
 el('timer').textContent=t('Confirm within {0} s',left);
}
el('refreshTx').onclick=()=>choose('refresh');
el('ecoTx').onclick=()=>choose(txTemp.value);
el('sendTx').onclick=()=>finish('send');
el('cancelTx').onclick=()=>finish('cancel');
box.oncancel=e=>{e.preventDefault();finish('cancel')};
document.addEventListener('languagechange',renderControls);
setInterval(tick,250);
async function pollControls(){await loadControls();setTimeout(pollControls,2000)}
pollControls();
</script></body></html>
)HTML";
constexpr char settingsPage[] = R"HTML(
<section class="readings" style="padding:clamp(14px,4vw,32px)">
<form id="prefs"><label><span data-icon="🔐" data-i18n="Web access">Web access</span> <select name="policy"><option value="2" data-i18n="Full">Full</option><option value="1" data-i18n="View">View</option><option value="0" data-i18n="None">None</option></select></label>
<label><input name="rotate" type="checkbox" value="1"> <span data-i18n="Rotate display 180°">Rotate display 180°</span></label>
<p data-i18n="To restore full access, press S2 if enabled or send FULL over USB.">To restore full access, press S2 if enabled or send FULL over USB.</p>
<button disabled data-icon="💾" data-i18n="Save">Save</button></form>
<hr><button id="reset" disabled data-icon="🗑️" data-i18n="Forget Wi-Fi">Forget Wi-Fi</button><p id="result" role="status"></p></section>
<style>
#broker{padding:clamp(14px,4vw,32px);margin-top:20px}
#broker h2{margin-bottom:12px}
#broker label{margin:10px 0;font-size:15px}
#broker input:not([type=checkbox]),#broker textarea{width:100%;padding:10px;border:1px solid #aac7be;border-radius:9px;font:inherit;margin-top:6px}
#broker textarea{font:13px monospace}
#broker fieldset{border:none;border-top:1px solid #deebe4;margin:20px 0 0;padding:10px 0;min-width:0}
#broker legend{font-weight:bold;padding-right:10px}
#broker small{display:block;color:#526861;margin:8px 0;overflow-wrap:anywhere}
#broker .pair{display:grid;grid-template-columns:minmax(0,1fr) 96px;gap:14px}
#broker input[type=checkbox]{accent-color:#126450}
#broker button:disabled{opacity:.5}
#brokerStatus{padding:12px;background:#edf5f1;border-radius:10px;overflow-wrap:anywhere}
</style>
<section class="readings" id="pairing">
<style>
#pairing{padding:clamp(14px,4vw,32px);margin-top:20px}
#pairing select{display:block;max-width:100%;width:100%;margin-top:6px;background:white;color:inherit}
#pairing .pairGrid{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,265px),1fr));gap:12px}
#pairing label{min-width:0;margin:10px 0}
#pairInfo{display:block;margin:8px 0 16px}
#pairSave{margin-top:8px}
</style>
<h2 data-icon="📡" data-i18n="Radio pairing"></h2>
<p data-i18n="Listening for FL exchanges at 868.26 MHz. Wake your remote to identify your pair."></p>
<div class="pairGrid">
<label><span data-i18n="Remote ID → Heater ID"></span><select id="pairIds" disabled></select></label>
<label><span data-i18n="Radio profile"></span><select id="pairProfile" disabled></select></label>
</div>
<small id="pairInfo"></small>
<p data-i18n="Selection only affects WaterPAC. Check the IDs before saving. Changing profiles restarts the ESP32 and clears its history."></p>
<button id="pairSave" disabled data-i18n="Save and restart"></button>
<p id="pairResult" role="status"></p>
</section>
<script>
function initPairing(token){
 const ids=el('pairIds'),profile=el('pairProfile'),save=el('pairSave'),result=el('pairResult');
 let data,stopped=false;
 const names=['FL · Raw frames only','FL · Sensors (read-only)','FL · Sensors (read-only)','HP 270 CH · Control'];
 const pairLabel=id=>'0x'+id.slice(0,4)+' → 0x'+id.slice(4);
 function draw(){
  if(!data||stopped)return;
  const list=new Map(data.devices.map(row=>[row[0],row]));
  if(data.selected!=='00000000'&&!list.has(data.selected))list.set(data.selected,null);
  if(data.control&&!list.has('A1A2B1B2'))list.set('A1A2B1B2',null);
  const id=ids.value||data.selected;
  const options=[...list.keys()].map(k=>new Option(pairLabel(k)+(k===data.selected?' ✓':''),k));
  if(data.selected==='00000000')options.unshift(new Option(t('Select a pair'),''));
  if(ids.dataset.options!==JSON.stringify(options.map(o=>o.text))){
   ids.replaceChildren(...options);ids.value=list.has(id)?id:data.selected==='00000000'?'':data.selected;
   ids.dataset.options=JSON.stringify(options.map(o=>o.text));
  }
  ids.disabled=!list.size;
  const row=list.get(ids.value);
  const home=data.control&&ids.value==='A1A2B1B2';
  const known=profile.dataset.ids===ids.value;
  const choice=known?Number(profile.value):ids.value===data.selected?data.profile:0;
  const allowed=[0];
  if(ids.value===data.selected&&[1,2].includes(data.profile))allowed.push(data.profile);
  if(row?.[4]){
   const detected=row[1]===44?1:2;
   if(!allowed.includes(detected))allowed.push(detected);
  }
  if(home)allowed.push(3);
  const labels=allowed.map(i=>t(names[i])+([1,2].includes(i)?' · '+t('{0} bytes',i===1?44:48):''));
  if(profile.dataset.labels!==labels.join('|')){
   profile.replaceChildren(...labels.map((name,i)=>new Option(name,String(allowed[i]))));
   profile.dataset.labels=labels.join('|');
  }
  profile.dataset.ids=ids.value;
  profile.value=String(allowed.includes(choice)?choice:0);
  profile.disabled=!ids.value||allowed.length===1;
  save.disabled=!ids.value||(ids.value===data.selected&&Number(profile.value)===data.profile);
  el('pairInfo').textContent=row?t('{0} bytes',row[1])+' · '+t('{0} exchanges',row[2])+' · '+t('{0} s ago',row[3]):t('Waiting for a matching reply');
 }
 ids.onchange=profile.onchange=draw;
 document.addEventListener('languagechange',draw);
 async function pollPairs(){
  if(stopped)return;
  try{
   const r=await fetch('/api/radio',{signal:AbortSignal.timeout(5000)});
   if(r.status===403){location.replace('/');return}
   if(!r.ok)throw Error();
   data=await r.json();
   if(!stopped){localize(result,'');draw()}
  }catch{if(!stopped){save.disabled=true;localize(result,'Offline · readings paused')}}
  if(!stopped)setTimeout(pollPairs,4000);
 }
 save.onclick=async()=>{
  if(!confirm(pairLabel(ids.value)+' · '+profile.selectedOptions[0].text+'\n'+t('Save and restart')+'?'))return;
  stopped=true;save.disabled=ids.disabled=profile.disabled=true;
  try{
   const r=await fetch('/api/radio',{method:'POST',headers:{'X-Setup-Token':token},
    body:new URLSearchParams({ids:ids.value,profile:profile.value}),signal:AbortSignal.timeout(6000)});
   if(!r.ok)throw Error();
   localize(result,'Saved. Reconnect after restart.');
  }catch{localize(result,'Could not save. Reload the page.')}
 };
 pollPairs();
}
</script>
<section class="readings" id="broker">
<h2 data-icon="📨">MQTT</h2>
<div id="brokerStatus" role="status">—</div>
<form id="mqttForm" autocomplete="off">
<fieldset disabled id="brokerFields">
<label><input name="enabled" type="checkbox"> <span data-i18n="Enable MQTT"></span></label>
<div class="pair"><label><span data-i18n="Broker host"></span><input name="host" maxlength="128" placeholder="mqtt.example.org" autocapitalize="none" spellcheck="false"></label>
<label><span data-i18n="Port"></span><input name="port" type="number" required min="1" max="65535"></label></div>
<label><span data-i18n="Topic prefix"></span><input name="root" maxlength="96" autocapitalize="none" spellcheck="false"></label>
<small data-i18n="No trailing slash, spaces or wildcards."></small>
<label><input name="tls" type="checkbox"> <span data-i18n="Use TLS"></span></label>
<div id="tlsOptions" hidden>
<label><span data-i18n="Time server"></span><input name="ntp" maxlength="128" spellcheck="false" autocapitalize="none"></label>
<label><span data-i18n="Private CA certificate (PEM)"></span><textarea name="ca" rows="4" maxlength="3072" spellcheck="false"></textarea></label>
<small id="caStatus"></small>
<label><input type="checkbox" name="clearCA"> <span data-i18n="Remove private CA"></span></label>
</div>
</fieldset>
<fieldset disabled id="loginFields"><legend data-icon="🔑" data-i18n="Credentials"></legend>
<small data-i18n="Settings use local HTTP. Only enter secrets on a trusted network."></small>
<small id="loginStatus"></small>
<label><span data-i18n="Username"></span><input name="user" maxlength="64" autocomplete="off" autocapitalize="none" spellcheck="false"></label>
<label><span data-i18n="Password"></span><input name="password" type="password" maxlength="128" autocomplete="new-password"></label>
<label><input type="checkbox" name="clearLogin"> <span data-i18n="Remove credentials"></span></label>
<small data-i18n="Leave secrets blank to keep them. Re-enter or clear credentials if the host, port or TLS changes."></small>
</fieldset>
<fieldset disabled id="outputs"><legend data-icon="📤" data-i18n="Published data"></legend>
<label><input type="checkbox" name="state"> <span data-i18n="JSON state"></span></label>
<label><input type="checkbox" name="text"> <span data-i18n="Summary topics"></span></label>
<label><input type="checkbox" name="raw"> <span data-i18n="Raw FL frames (hex)"></span></label>
<label><input type="checkbox" name="individual"> <span data-i18n="Individual sensors and equipment"></span></label>
<label><input type="checkbox" name="discovery"> <span data-i18n="Home Assistant discovery (requires JSON)"></span></label>
</fieldset>
<button disabled type="submit" data-icon="💾" data-i18n="Save MQTT"></button>
<p id="mqttResult" role="status"></p>
</form></section>
<script>
async function initBroker(token){
 const f=document.getElementById('mqttForm'),fields=f.elements,submit=f.querySelector('button');
 const result=document.getElementById('mqttResult'),statusBox=document.getElementById('brokerStatus');
 let current,editing=false;
 function renderStatus(){
  if(!current)return;
  statusBox.textContent=t(current.status)+' · '+t('Accepted messages')+' '+current.accepted+' · '+t('Dropped frames')+' '+current.dropped+(current.error?' · '+t(current.error):'');
 }
 function update(){
  fields.host.required=fields.enabled.checked;
  document.getElementById('tlsOptions').hidden=!fields.tls.checked;
  fields.ntp.required=fields.tls.checked;
  fields.discovery.disabled=!fields.state.checked;
  if(fields.discovery.disabled)fields.discovery.checked=false;
  fields.user.disabled=fields.password.disabled=fields.clearLogin.checked;
  fields.ca.disabled=fields.clearCA.checked||!fields.tls.checked;
  fields.clearCA.disabled=!fields.tls.checked;
 }
 fields.tls.onchange=()=>{
  if(['1883','8883'].includes(fields.port.value))fields.port.value=fields.tls.checked?'8883':'1883';
 };
 f.onchange=update;
 document.addEventListener('languagechange',renderStatus);
 async function load(reset){
  const r=await fetch('/api/mqtt',{cache:'no-store',signal:AbortSignal.timeout(6000)});
  if(r.status===403){location.replace('/');return}
  if(!r.ok)throw Error();
  current=await r.json();renderStatus();
  if(!reset)return;
  for(const k of ['host','port','root','ntp'])fields[k].value=current[k];
  for(const k of ['enabled','tls','state','text','raw','individual','discovery'])fields[k].checked=!!current[k];
  for(const k of ['user','password','ca'])fields[k].value='';
  fields.clearLogin.checked=fields.clearCA.checked=false;
  localize(document.getElementById('caStatus'),current.privateCA?'Private CA saved':'Built-in CA bundle');
  localize(document.getElementById('loginStatus'),current.login?'Credentials saved':'No credentials saved');
  for(const group of f.querySelectorAll('fieldset'))group.disabled=false;
  update();submit.disabled=false;
 }
 f.onsubmit=async e=>{
  e.preventDefault();editing=true;submit.disabled=true;localize(result,'');
  try{
   const r=await fetch('/api/mqtt',{method:'POST',headers:{'X-Setup-Token':token},body:new URLSearchParams(new FormData(f))});
   if(r.status===403){location.replace('/');return}
   if(r.status===400){localize(result,'Check broker settings, credentials and certificate.');return}
   if(!r.ok)throw Error();
   fields.password.value=fields.user.value=fields.ca.value='';
   localize(result,'MQTT settings saved');
   await load(true);
  }catch{localize(result,'Could not save. Reload the page.')}
  finally{editing=false;submit.disabled=false}
 };
 async function poll(){
  try{if(!editing&&!document.hidden)await load(!current)}
  catch{statusBox.textContent=t('Offline · readings paused')}
  setTimeout(poll,5000);
 }
 poll();
}
</script>
<section class="readings" id="ota">
<h2 data-icon="⬆️" data-i18n="Firmware update">Firmware update</h2>
<p><span data-i18n="Installed version">Installed version</span> <strong id="firmwareVersion">—</strong></p>
<p data-i18n="Choose a trusted WaterPAC firmware.bin for Tenstar. Keep power connected.">Choose a trusted WaterPAC firmware.bin for Tenstar. Keep power connected.</p>
<form id="otaForm" autocomplete="off">
<input type="file" name="imageFile" required accept=".bin" aria-label="firmware.bin" style="width:100%;min-width:0">
<button name="install" disabled data-i18n="Install and restart">Install and restart</button>
<progress hidden max="100" value="0" style="width:100%"></progress>
<p role="status"></p>
</form></section>
<script>
function initOta(token){
 const f=document.querySelector('#otaForm'),status=f.querySelector('p'),bar=f.querySelector('progress');
 const install=f.elements.install,file=f.elements.imageFile;
 file.onchange=()=>{install.disabled=!file.files.length};
 f.onsubmit=e=>{
  e.preventDefault();
  const image=file.files[0];
  if(install.disabled||!image||!confirm(t('Install firmware and restart WaterPAC?')))return;
  const body=new FormData(),xhr=new XMLHttpRequest();
  body.append('firmware',image);
  xhr.open('POST','/api/ota');
  xhr.setRequestHeader('X-Setup-Token',token);
  xhr.setRequestHeader('X-OTA-Size',String(image.size));
  install.disabled=file.disabled=true;
  bar.value=0;bar.hidden=false;
  localize(status,'Uploading and verifying firmware…');
  xhr.upload.onprogress=e=>{if(e.lengthComputable)bar.value=100*e.loaded/e.total};
  xhr.timeout=180000;
  xhr.onloadend=()=>{
   if(xhr.status===200&&xhr.response?.restart){
    bar.value=100;
    localize(status,'Firmware installed. Reload after WaterPAC restarts.');
    return;
   }
   bar.hidden=true;
   install.disabled=file.disabled=false;
   localize(status,xhr.status===400?'Firmware rejected. Check the file.':
     xhr.status===0?'Connection lost. Check WaterPAC before retrying.':'Update failed. Please try again.');
  };
  xhr.responseType='json';
  xhr.send(body);
 };
}
</script>
<script>
const form=document.querySelector('form'),reset=document.querySelector('#reset'),msg=document.querySelector('#result');
async function init(){
 const r=await fetch('/api/settings');if(!r.ok)throw Error();
 const d=await r.json();
 showProfile(d.readOnly,true);
 initPairing(d.token);
 initBroker(d.token);
 document.querySelector('#firmwareVersion').textContent=d.version||'—';
 initOta(d.token);
 form.policy.value=d.policy;form.rotate.checked=d.rotate;
 async function save(body){
  try{
   const r=await fetch('/api/settings',{method:'POST',headers:{'X-Setup-Token':d.token},body});
   if(!r.ok)throw Error();
   if(body.has('reset'))localize(msg,'Reconnect to the Boiler access point.');
   else location.replace('/');
  }catch{localize(msg,'Could not save. Reload the page.')}
 }
 form.onsubmit=e=>{e.preventDefault();save(new URLSearchParams(new FormData(form)))};
 reset.onclick=()=>{if(confirm(t('Forget the saved network and open Wi-Fi setup?')))save(new URLSearchParams({reset:'1'}))};
 form.querySelector('button').disabled=reset.disabled=false;
}
init().catch(()=>location.replace('/'))
</script></html>)HTML";
constexpr char lockedPage[] = R"HTML(<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><meta http-equiv="refresh" content="5"><title>Boiler</title><body style="font:16px system-ui;margin:2rem"><script src="/language.js"></script>
<h1 data-icon="🔒" data-i18n="Access locked">Access locked</h1><p data-i18n="To restore full access, press S2 if enabled or send FULL over USB.">To restore full access, press S2 if enabled or send FULL over USB.</p></body></html>)HTML";
