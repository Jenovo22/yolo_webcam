const {spawn}=require('node:child_process');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path'),assert=require('node:assert/strict');
const dir=fs.mkdtempSync(path.join(os.tmpdir(),'matrix-delivery-')),pause=ms=>new Promise(r=>setTimeout(r,ms));
let chrome,daemon,ws;
(async()=>{try{
 daemon=spawn('.runtime/native-build/bridge-host/linux_cam_daemon',['serve','--synthetic','--state-dir',path.join(dir,'state'),'--host','127.0.0.1','--port','3336'],{stdio:'ignore'});
 for(let i=0;i<70;i++){try{if((await fetch('http://127.0.0.1:3336/health')).ok)break;}catch{}await pause(100);}
 chrome=spawn('/usr/bin/google-chrome',['--headless','--no-sandbox','--disable-gpu','--remote-allow-origins=*','--remote-debugging-port=9336',`--user-data-dir=${path.join(dir,'chrome')}`,'about:blank'],{stdio:'ignore'});
 let tabs;for(let i=0;i<70;i++){try{tabs=await(await fetch('http://127.0.0.1:9336/json')).json();if(tabs.some(t=>t.type==='page'))break;}catch{}await pause(100);}
 ws=new WebSocket(tabs.find(t=>t.type==='page').webSocketDebuggerUrl);await new Promise((r,j)=>{ws.onopen=r;ws.onerror=j;});
 let id=0;const pending=new Map(),exceptions=[];
 ws.onmessage=e=>{const m=JSON.parse(e.data);if(m.id){const p=pending.get(m.id);if(p){pending.delete(m.id);m.error?p.reject(m.error):p.resolve(m.result);}}else if(m.method==='Runtime.exceptionThrown')exceptions.push(m.params);};
 const call=(method,params={})=>new Promise((resolve,reject)=>{const n=++id;pending.set(n,{resolve,reject});ws.send(JSON.stringify({id:n,method,params}));});
 await call('Runtime.enable');await call('Page.enable');
 const ev=async expression=>{const r=await call('Runtime.evaluate',{expression,returnByValue:true});if(r.exceptionDetails)throw Error(JSON.stringify(r.exceptionDetails));return r.result.value;};
 const urls=['http://127.0.0.1:3336/verification.html','file://'+path.resolve('entregables/03_matriz_verificacion.html')];
 for(const url of urls){
  await call('Emulation.setDeviceMetricsOverride',{width:1440,height:1000,deviceScaleFactor:1,mobile:false});
  await call('Page.navigate',{url});await pause(700);
  assert.equal(await ev("document.querySelectorAll('details.case').length"),29,url);
  assert((await ev('document.body.textContent')).includes('Sergio Alejandro Gil Rios'));
  await ev("document.getElementById('status').value='confirmed';document.getElementById('status').dispatchEvent(new Event('change'))");
  assert.equal(await ev("document.querySelectorAll('details.case').length"),2);
  await ev("document.getElementById('status').value='excluded';document.getElementById('status').dispatchEvent(new Event('change'))");
  assert.equal(await ev("document.querySelectorAll('details.case').length"),1);
  assert.equal(await ev("document.querySelector('details.case').id"),'ENT-05');
  await ev("document.getElementById('clear').click();document.getElementById('expand').click()");
  assert.equal(await ev("document.querySelectorAll('details.case[open]').length"),29);
  const leftover=await ev("document.getElementById('remaining-cases').textContent");
  assert(!leftover.includes('Grabar'));assert(!leftover.includes('Completar reporte individual'));
  await ev("document.getElementById('collapse').click()");
  await call('Emulation.setDeviceMetricsOverride',{width:390,height:844,deviceScaleFactor:1,mobile:false});await pause(150);
  assert(await ev('document.documentElement.scrollWidth<=window.innerWidth'),url+' horizontal overflow');
 }
 assert.equal(exceptions.length,0,JSON.stringify(exceptions));
 console.log('Matrix Chrome OK: canonical HTTP and entrega file;29rows, confirmed/excluded filters, names, expand/collapse, current limits,390px no overflow, no JS exceptions.');
}finally{if(ws)ws.close();if(chrome)chrome.kill('SIGTERM');if(daemon)daemon.kill('SIGTERM');await pause(500);fs.rmSync(dir,{recursive:true,force:true});}})().catch(e=>{console.error(e);process.exitCode=1;});
