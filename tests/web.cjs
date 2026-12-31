// Run with Node and Playwright. The browser only sees simulated HTTP responses.
const { chromium } = require(process.env.PLAYWRIGHT_CORE || 'playwright');
const assert = require('node:assert/strict');
const src = require('node:fs').readFileSync('web/pages.h','utf8');
const html = Object.fromEntries([...src.matchAll(/char (\w+)\[\] = R"HTML\(([\s\S]*?)\)HTML";/g)].map(m=>[m[1],m[2]]));
let language=require('node:fs').readFileSync('web/language.h','utf8').split('R"JS(')[1].split(')JS"')[0];
if(process.env.TEST_PACKED){
 const packed=require('node:fs').readFileSync('.pio/build/tenstar/generated/packed_web.h','utf8');
 const revision=packed.match(/revision\[\] = "(\w+)"/)[1];
 const files=[...packed.matchAll(/unsigned char (\w+)Data\[\] = \{([^}]+)\}/g)];
 assert.equal(files.length,5);
 for(const [,name,values] of files){
  const zipped=Buffer.from(values.trim().split(',').filter(Boolean).map(Number));
  const text=require('node:zlib').gunzipSync(zipped).toString();
  const expected=name==='language'?language:(html.pageHead+html[name]).replace('/language.js"', '/language.js?v='+revision+'"');
  assert.equal(text,expected);
  console.log(name,Buffer.byteLength(text),'->',zipped.length);
  if(name==='language')language=text;
  else html[name]=text;
 }
 html.pageHead='';
}
const languageSource=language;
(async()=>{
 const browser=await chromium.launch();
 try {
 const errors=[];
 const page=await browser.newPage({viewport:{width:360,height:740}});
 page.on("pageerror",e=>errors.push(e.message));
 page.setDefaultTimeout(3000);
 let data={values:null,frames:0,replies:0,access:'View',online:true,rssi:-60};
 const remoteHex='464C150060A1A207464832007001000074000000B1B21877';
 const boilerHex='464C2D0060B1B208450000006F021D0061007F006400080265012F007600471D730070007E30000077017A00A1A24D77';
 let profile=3;
 const tx=[]; let blocked=false;
 let post, scans=0, mqttPost, mqttToken;
 const broker={host:'',port:1883,root:'boiler/test',ntp:'pool.ntp.org',status:'Disabled',accepted:0,dropped:0,state:1,text:1,raw:1};
 let uploads=0;
 await page.route('**/*',route=>{
  const readOnly=Number(profile!==3);
  const req=route.request(),path=new URL(req.url()).pathname;
  if(path==='/api/v1/remote-frames')return route.fulfill({json:[[4,'Unexpected command field',12,remoteHex]]});
  if(path==='/api/v1/boiler-frames')return route.fulfill({json:[[5,'Unknown sensor flags',15,boilerHex]]});
  if(path==='/language.js')return route.fulfill({contentType:'application/javascript; charset=utf-8',body:languageSource});
  if(path==='/locked')return route.fulfill({contentType:'text/html; charset=utf-8',body:html.lockedPage});
  if(path==='/setup/scan' && ++scans===1)return route.abort('connectionreset');
  if(req.method()==='POST')post=req.postData();
  if(path==='/api/ota'){
   assert.equal(req.method(),'POST');
   assert.equal(req.headers()['x-setup-token'],'mock');
   assert.equal(req.headers()['x-ota-code'],undefined);
   assert.equal(req.headers()['x-ota-size'],'3');
   assert(post.includes('name="firmware"; filename="firmware.bin"'));
   return route.fulfill(++uploads===1?{status:400,json:{}}:{json:{restart:true}});
  }
  if(path==='/api/controls'){
   if(req.method()==='POST'){
    const body=new URLSearchParams(post);
    tx.push([body.get('action'),body.get('phase'),body.get('ticket'),req.headers()['x-setup-token']]);
    if(body.get('phase')==='send')blocked=true;
    return route.fulfill({json:{ticket:'one'}});
   }
   return route.fulfill({json:{token:'key',readOnly,options:[...Array.from({length:13},(_,i)=>'auto'+(50+i)),...Array.from({length:16},(_,i)=>'eco'+(40+i)),'boost62'],mode:'Auto',target:12,off:1,known:0,previous:55,cmdAge:4,tank:52.4,tankAge:4,refresh:1,eco:1,online:1,wait:blocked?59:0,last:blocked?'REFRESH':'',state:8,age:1,ms:103}});
  }
  if(path==='/api/mqtt' && req.method()==='POST'){
   mqttPost=new URLSearchParams(post);mqttToken=req.headers()['x-setup-token'];
   Object.assign(broker,{port:8883,host:mqttPost.get('host'),login:1,status:'Connected',enabled:1,tls:1,discovery:1});
  }
  const json={
   '/api/radio':{selected:'A1A2B1B2',control:1,profile,devices:[['11223344',48,2,7,1],['22334455',44,1,5,0]]},
   '/api/mqtt':broker,
   '/setup/scan':{state:'ready',networks:[{ssid:'A & B',secure:true,rssi:-50}]},
   '/setup/token':{token:'mock'},'/setup/wifi':{},'/setup/status':{state:'success',ip:'192.168.1.20'},
   '/api/v1/history':new URL(req.url()).searchParams.get('events')==='1'?[[400,'boiler',13,10,0,44,-1,74],[400,'remote','Boost',62,1,'-','?',56],[600,'remote','Auto',12,0,'-','?',48,55],[610,'remote','Eco',50,1,'P2','HI',72]]:[],'/api/v1/values':new URL(req.url()).searchParams.get('hex')==='1'?{...data,readOnly,hostname:"WaterPAC-123456",mac:"00:00:00:12:34:56",ip:"192.168.4.1",remote_hex:remoteHex,boiler_hex:boilerHex}:{...data,readOnly},'/api/settings':{version:'2026.03.07',readOnly,policy:2,rotate:true,token:'mock'}
  }[path];
  return route.fulfill(json?{json}:{contentType:'text/html; charset=utf-8',body:path==='/setup'?html.setup_page:html.pageHead+(path==='/controls'?html.controlsPage:path==='/settings'?html.settingsPage:path==='/diagnostics'?html.diagnosticsPage:html.dashboard)});
 });
 async function checkWidth(selector){
  for(const width of [1920,360]){
   await page.setViewportSize({width,height:740});
   const fits=await page.locator(selector).first().evaluate(node=>{
    const css=getComputedStyle(document.body);
    const viewport=document.documentElement.clientWidth;
    const available=viewport-parseFloat(css.paddingLeft)-parseFloat(css.paddingRight);
    return Math.abs(node.getBoundingClientRect().width-available)<2 &&
      document.documentElement.scrollWidth<=viewport;
   });
   assert(fits,page.url()+' at '+width);
  }
 }
 const go=path=>page.goto('http://192.168.4.1'+path);
 const language=code=>page.selectOption('#language',code);
 await go('/setup');
 await checkWidth('.card');
 assert.equal(await page.inputValue('#language'),'en');
 assert.equal(await page.textContent('#scan'),'Scan for networks');
 await language('de');
 assert.equal(await page.textContent('#scan'),'Netzwerke suchen');
 await page.click('#scan');
 await page.click('.network');
 assert.equal(scans,2);
 await page.fill('#password','example+1');
 await language('it');
 assert.equal(await page.textContent('#connect'),'Connetti Boiler');
 assert.equal(await page.inputValue('#password'),'example+1');
 await page.click('#connect');
 await page.waitForSelector('#address');
 assert.equal(new URLSearchParams(post).get('ssid'),'A & B');
 assert.equal(new URLSearchParams(post).get('password'),'example+1');
 await go('/');
 await checkWidth('.overview');
 assert.equal(await page.inputValue('#language'),'it');
 assert.equal(await page.textContent('h1'),'Scaldacqua');
 await language('en');
 await page.waitForSelector('#rows tr');
 assert.equal(await page.textContent('#main'),'—');
 assert.equal(await page.textContent('#hpHours'),'—');
 assert.equal(await page.textContent('#electricHours'),'—');
 Object.assign(data,{hp_hours:9122,hp_hours_age:65,electric_hours:0,electric_hours_age:7200});
 assert(await page.isHidden('#settings'));assert(await page.isHidden('#controlsLink'));
 assert.equal(await page.textContent('#mode'),'—');
 assert.equal(await page.locator('#chips .on').count(),0);
 data={...data,command:{mode:'Boost',code:56,target:62,raw_target:62,age:721,selector:0,level:0},equipment:{raw:13,fan:true,electric:true,compressor:true,external:false,possible_high_speed:false},values:[10,0,44,-1,74],age:720,stale:false,command_stale:true,access:'Full',replies:1,frames:2,overflow:0};
 await page.waitForSelector('#mode.stale');
 assert.equal(await page.textContent('#hpHours'),'9,122 h');
 assert.equal(await page.textContent('#electricHours'),'0 h');
 assert.equal(await page.textContent('#hpHoursAge'),'1 min ago');
 assert.equal(await page.textContent('#electricHoursAge'),'2 h ago');
 assert.equal(await page.locator('#age.stale,#devices.stale').count(),0);
 data={...data,command:{...data.command,age:1},age:721,stale:true,command_stale:false};
 await page.waitForSelector('#age.stale');
 assert.equal(await page.locator('#mode.stale').count(),0);
 assert.equal(await page.textContent('#main'),'44.0 °C');
 for(const [code,title] of [['de','Warmwasserbereiter'],['it','Scaldacqua'],['fr','Chauffe-eau']]){
  await language(code);
  assert.equal(await page.textContent('h1'),title);
  assert.equal(await page.getAttribute('html','lang'),code);
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 }
 assert.equal(await page.locator('nav [data-icon]').count(),4);
 assert.equal(await page.getAttribute('#chips [data-icon="⚡"]','data-icon'),'⚡');
 assert.equal(await page.textContent('#main'),'44,0 °C');
 assert.equal(await page.textContent('#electricHoursAge'),'Il y a 2 h');
 assert.equal(await page.locator('#rows tr').count(),5);
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 assert.equal(await page.textContent('#mode'),'Boost · 62 °C');
 assert.equal(await page.locator('#chips .on').count(),3);
 assert(await page.isVisible('#devices.stale'));
 assert.equal(await page.locator('#history').count(),0);
 assert.equal(await page.textContent('nav [aria-current]'),'Accueil');
 assert.equal(await page.textContent('nav a[href="/diagnostics"]'),'Diagnostic');
 assert.equal(await page.locator('#receiver').count(),0);
 await page.click('nav a[href="/diagnostics"]');
 await checkWidth('.dumps');
 await page.click('#remoteFrames summary');
 await page.waitForFunction(()=>document.querySelector('#remoteFrames pre').textContent.includes('Octet 0x0C'));
 await page.click('#remoteFrames summary');
 await page.click('#boilerFrames summary');
 await page.waitForFunction(()=>document.querySelector('#boilerFrames pre').textContent.includes('Octet 0x0F'));
 await page.click('#boilerFrames summary');
 await page.waitForSelector('#rows tr');
 assert.equal(await page.locator('#rows tr').count(),15);
 assert.deepEqual(await page.locator('#rows tr td:last-child').allTextContents().then(a=>a.slice(0,5)),['0xA1A2','0xB1B2','WaterPAC-123456','192.168.4.1','00:00:00:12:34:56']);
 assert.deepEqual(await page.evaluate(()=>radioIds()),['—','—']);
 assert.deepEqual(await page.evaluate(b=>radioIds('',b),boilerHex),['0xA1A2','0xB1B2']);
 assert.deepEqual(await page.evaluate(([a,b])=>radioIds(a,b.replace('A1A2','6060')),[remoteHex,boilerHex]),['?','0xB1B2']);
 assert.equal(await page.locator('#devices,#main').count(),0);
 await page.click('#history summary');
 await page.waitForSelector('#log tbody tr');
 assert.equal(await page.locator('#log tbody tr').count(),4);
 assert.match(await page.textContent('#log .boiler'),/🌡️ Chauffe-eau.*44,0 °C.*Compresseur, Ventilateur, Résistance/);
 assert.equal(await page.textContent('#log th:nth-child(3)'),'Consigne');
 assert.deepEqual(await page.locator('#log tbody tr td:nth-child(3)').allTextContents(),
  ['—','62 °C','DésactivéDernière consigne Auto de 55 °C','50 °C']);
 assert.equal(await page.textContent('#log .boiler td:nth-child(4)'),'44,0 °C');
 assert.match(await page.textContent('#log tbody'),/ÉcoP2 HI/);
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 assert.equal(await page.textContent('nav [aria-current]'),'Diagnostic');
 assert.equal(await page.textContent('#receiver'),'En écoute');
 for(const [id,raw] of [['remote',remoteHex],['boiler',boilerHex]]){
  assert.equal((await page.textContent('#'+id+'Hex')).replaceAll(' ',''),raw);
  assert.equal(await page.locator('#'+id+'Hex span').count(),raw.length/16);
  assert((await page.textContent('#'+id+'Meta')).startsWith(raw.length/2+' octets'));
  assert(await page.locator('#'+id+'Hex').evaluate(n=>n.scrollWidth<=n.clientWidth));
 }
 assert.equal(await page.getAttribute('#boilerHex span:last-child','data-offset'),'28');
 assert(await page.isVisible('#boilerMeta.stale'));
 assert.equal(await page.locator('#remoteMeta.stale').count(),0);
 assert.match(await page.textContent('#rows'),/0x0D/);
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 assert.equal(await page.textContent('#section'),'Diagnostic radio');
 await language('de');
 assert.equal(await page.textContent('#section'),'Funkdiagnose');
 await page.click('#controlsLink');
 await checkWidth('#actions');
 await page.waitForSelector('#refreshTx:enabled');
 assert.equal(await page.textContent('nav [aria-current]'),'Steuerung');
 await language('fr');
 assert.equal(await page.textContent('#remoteMode'),'Auto · Désactivé');
 assert.match(await page.textContent('#overrideText'),/environ 9 min .*réveilles le boîtier/);
 assert.match(await page.evaluate(()=>overrideMessage(599)),/0 min 01 s/);
 for(const age of [-1,600,721])assert.match(await page.evaluate(a=>overrideMessage(a),age),/prochain échange automatique/);
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 assert.equal(await page.locator('#txMode input[type=radio]').count(),3);
 assert(await page.getByRole('radio',{name:'Éco'}).isChecked());
 assert.equal(await page.textContent('#tankNow'),'52,4 °C');
 assert.match(await page.textContent('#cmdTime'),/55 °C/);
 assert.equal(await page.locator('#txTemp option').count(),16);
 assert.equal(await page.inputValue('#txTemp'),'eco50');
 await page.selectOption('#txTemp','eco40');
 assert(await page.isEnabled('#ecoTx'));
 await page.selectOption('#txTemp','eco55');
 assert(await page.isEnabled('#ecoTx'));
 await page.check('#txMode input[value=auto]');
 assert.equal(await page.locator('#txTemp option').count(),13);
 await page.selectOption('#txTemp','auto62');
 assert(await page.isEnabled('#ecoTx'));
 await page.selectOption('#txTemp','auto54');
 await page.click('#ecoTx');
 await page.waitForSelector('#confirmTx[open]');
 assert.match(await page.textContent('#choice'),/Auto · 54 °C/);
 assert(await page.isVisible('#confirmOverride'));
 assert.match(await page.textContent('#confirmOverride'),/peut remplacer/);
 assert.match(await page.textContent('#confirmOverride'),/déclencher la chauffe/);
 await page.click('#cancelTx');
 await page.waitForSelector('#txMode:enabled');
 await page.check('#txMode input[value=boost]');
 assert.equal(await page.locator('#txMode input:checked').count(),1);
 assert.equal(await page.inputValue('#txTemp'),'boost62');
 assert.equal(await page.getAttribute('#ecoTx','data-icon'),'🚀');
 for(const code of ['en','it','de','fr']){
   await language(code);
   assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
   assert(await page.locator('#controlsLink').evaluate(n=>getComputedStyle(n,'::before').content.includes('🎛')));
 }
 assert(await page.isDisabled('#txTemp'));
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 await page.check('#txMode input[value=eco]');
 await page.selectOption('#txTemp','eco52');
 assert.match(await page.textContent('#ecoTx'),/52 °C/);
 await page.click('#refreshTx');await page.waitForSelector('#confirmTx[open]');
 assert(await page.isHidden('#confirmOverride'));
 assert.match(await page.textContent('#warning'),/Répète/);
 await page.click('#sendTx');
 await page.waitForFunction(()=>document.querySelector('#outcome').textContent.includes('103 ms'));
 assert(await page.isDisabled('#ecoTx'));
 assert.deepEqual(tx,[['auto54','arm','','key'],['auto54','cancel','one','key'],['refresh','arm','','key'],['refresh','send','one','key']]);
 await language('de');
 await page.click('#settings');
 await checkWidth('.readings');
 await page.waitForSelector('#prefs button:enabled');
 assert(await page.isVisible('#settings'));
 assert.equal(await page.textContent('nav [aria-current]'),'Einstellungen');
 await language('fr');
 assert.equal(await page.textContent('nav [aria-current]'),'Réglages');
 assert.equal(await page.locator('nav a:visible').count(),4);
 await language('de');
 assert(await page.isChecked('[name=rotate]'));
 assert.equal(await page.textContent('#prefs button'),'Speichern');
 await page.waitForSelector('#mqttForm button:enabled');
 assert.equal(await page.textContent('#mqttForm button'),'MQTT speichern');
 const field=name=>page.locator('#mqttForm [name='+name+']');
 assert(!await field('enabled').isChecked());
 assert.equal(await field('port').inputValue(),'1883');
 await field('enabled').check();
 await field('host').fill('mqtt.example.org');
 await field('tls').check();
 assert.equal(await field('port').inputValue(),'8883');
 await field('user').fill('demo');
 await field('password').fill('test&+123');
 await field('state').uncheck();
 assert(await field('discovery').isDisabled());
 await field('state').check();
 await field('discovery').check();
 await language('fr');
 assert.equal(await page.textContent('#mqttForm button'),'Enregistrer MQTT');
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 await page.click('#mqttForm button');
 await page.waitForFunction(()=>document.querySelector('#brokerStatus').textContent.includes('Connecté'));
 assert.equal(mqttToken,'mock');
 assert.equal(mqttPost.get('password'),'test&+123');
 assert.equal(mqttPost.get('root'),'boiler/test');
 assert(mqttPost.has('discovery'));
 assert.equal(await field('user').inputValue(),'');
 assert.equal(await field('password').inputValue(),'');
 await field('clearLogin').check();
 assert(await field('password').isDisabled());
 assert.equal(await page.textContent('#firmwareVersion'),'2026.03.07');
 assert(await page.isDisabled('#otaForm [name=install]'));
 await page.setInputFiles('#otaForm input[type=file]',{name:'firmware.bin',mimeType:'application/octet-stream',buffer:Buffer.from('abc')});
 for(const result of ['Firmware rejected','Firmware installed']){
  await page.waitForSelector('#otaForm [name=install]:enabled');
  page.once('dialog',d=>d.accept());
  await page.click('#otaForm [name=install]');
  await page.waitForFunction(prefix=>document.querySelector('#otaForm p').dataset.i18n.startsWith(prefix),result);
  assert.equal(await page.isDisabled('#otaForm [name=install]'),uploads===2);
 }
 assert.equal(await page.locator('#otaForm progress').evaluate(el=>el.value),100);
 await page.waitForSelector('#pairIds:enabled');
 assert.equal(await page.inputValue('#pairIds'),'A1A2B1B2');
 assert.equal(await page.inputValue('#pairProfile'),'3');
 assert(await page.isDisabled('#pairSave'));
 await page.selectOption('#pairIds','22334455');
 assert(await page.isDisabled('#pairProfile'));
 assert.equal(await page.inputValue('#pairProfile'),'0');
 await page.selectOption('#pairIds','11223344');
 assert.equal(await page.locator('#pairProfile option').count(),2);
 await page.selectOption('#pairProfile','2');
 await language('it');
 assert.equal(await page.inputValue('#pairProfile'),'2');
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
 page.once('dialog',d=>d.accept());
 await page.click('#pairSave');
 await page.waitForFunction(()=>document.querySelector('#pairResult').textContent.includes('Salvato'));
 assert.equal(new URLSearchParams(post).get('ids'),'11223344');
 assert.equal(new URLSearchParams(post).get('profile'),'2');
 await page.selectOption('select[name=policy]','1');
 await language('it');
 assert.equal(await page.inputValue('select[name=policy]'),'1');
 await page.click('#prefs button');
 assert.equal(new URLSearchParams(post).get('policy'),'1');
 await page.waitForURL('http://192.168.4.1/');
 data.access='Full';
 for(profile of [0,1,2]){
  for(const path of ['/','/diagnostics','/settings']){
   await go(path);
   await page.waitForSelector('#readOnly');
   assert.match(await page.textContent('#readOnly'),/sola lettura/);
   assert(await page.isHidden('#controlsLink'));
   assert(await page.isVisible('#settings'));
  }
 }
 await go('/controls');
 await page.waitForSelector('#readOnly');
 assert(await page.isHidden('#controlsLink'));
 assert(await page.isHidden('#actions'));
 assert(await page.isHidden('#overrideNote'));
 await go('/locked');
 assert.equal(await page.textContent('h1'),'Accesso bloccato');
 assert.deepEqual(errors,[]);
 console.log('Portal, dashboard, diagnostics and settings OK');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
