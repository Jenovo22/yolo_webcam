// PC synthetic browser regression. Requires host daemon build, Node22+ and Chrome.
// Run: node tests/test_dashboard_browser.cjs (CHROME_BIN may override Chrome path).
const {spawn}=require('node:child_process');
const fs=require('node:fs'), os=require('node:os'), path=require('node:path'),assert=require('node:assert/strict');
process.chdir(path.resolve(__dirname,'..'));
const dir=fs.mkdtempSync(path.join(os.tmpdir(),'linux-cam-browser-'));
const pause=ms=>new Promise(r=>setTimeout(r,ms));
const daemon=spawn('.runtime/native-build/bridge-host/linux_cam_daemon',['serve','--inference-only','--synthetic','--state-dir',path.join(dir,'state'),'--host','127.0.0.1','--port','3334'],{stdio:'ignore'});
let chrome,ws;
(async()=>{
 try{
  for(let i=0;i<60;i++){try{if((await fetch('http://127.0.0.1:3334/status')).ok)break;}catch{}await pause(100);}
  chrome=spawn(process.env.CHROME_BIN||'/usr/bin/google-chrome',['--headless','--no-sandbox','--disable-gpu','--remote-allow-origins=*','--remote-debugging-port=9334',`--user-data-dir=${path.join(dir,'chrome')}`,'http://127.0.0.1:3334/control'],{stdio:'ignore'});
  let tabs;
  for(let i=0;i<80;i++){try{tabs=await(await fetch('http://127.0.0.1:9334/json')).json();if(tabs.some(t=>t.type==='page'))break;}catch{}await pause(100);}
  ws=new WebSocket(tabs.find(t=>t.type==='page').webSocketDebuggerUrl);
  await new Promise((r,j)=>{ws.onopen=r;ws.onerror=j;});
  let id=0;const pending=new Map(),exceptions=[];
  ws.onmessage=e=>{const m=JSON.parse(e.data);if(m.id){const p=pending.get(m.id);if(p){pending.delete(m.id);m.error?p.reject(m.error):p.resolve(m.result);}}else if(m.method==='Runtime.exceptionThrown')exceptions.push(m.params.exceptionDetails);};
  const call=(method,params={})=>new Promise((resolve,reject)=>{const n=++id;pending.set(n,{resolve,reject});ws.send(JSON.stringify({id:n,method,params}));});
  await call('Runtime.enable');
  const evaluate=async expression=>{const r=await call('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true});if(r.exceptionDetails)throw Error(JSON.stringify(r.exceptionDetails));return r.result.value;};
  await pause(3500);
  assert.equal(await evaluate("document.getElementById('model-preset-field').hidden"),false);
  assert.equal(await evaluate("!!document.querySelector('option[value=yolofastestv2_epoch60]')"),true);
  assert.equal(await evaluate("document.getElementById('image_size').readOnly"),true);
  await evaluate("(()=>{const s=document.getElementById('model-preset');s.value='yolofastestv2_epoch60';s.dispatchEvent(new Event('change'));document.getElementById('detection_mode').value='continuous';document.getElementById('detection_mode').dispatchEvent(new Event('change'));document.getElementById('inference_threads').value=4;document.getElementById('confidence').value=0.3;document.getElementById('source').value='/dev/video0';document.getElementById('configuration').requestSubmit();})()");
  let status;
  for(let i=0;i<100;i++){status=await(await fetch('http://127.0.0.1:3334/status')).json();if(status.backend?.model_loaded&&status.metrics?.frames_inferred>0)break;await pause(100);}
  if(!status.backend.model_loaded)console.error(status);assert.equal(status.backend.model_loaded,true);assert.equal(status.settings.image_size,352);assert.equal(status.settings.inference_threads,4);assert(status.metrics.frames_inferred>0);
  await evaluate("(()=>{const f=document.getElementById('configuration'),c=document.getElementById('confidence');for(const v of [0.31,0.32,0.33]){c.value=v;f.requestSubmit();}})()");
  for(let i=0;i<150;i++){status=await(await fetch('http://127.0.0.1:3334/status')).json();if(status.settings.confidence===0.33)break;await pause(100);}
  assert.equal(status.settings.confidence,0.33);
  await pause(3000);
  const history=await evaluate("document.getElementById('operation-history').textContent");assert(!history.includes('falló'));assert.equal((history.match(/completada/g)||[]).length,4);
  await evaluate("(()=>{const mode=document.getElementById('detection_mode');mode.value='manual';mode.dispatchEvent(new Event('change'));document.getElementById('configuration').requestSubmit();})()");
  for(let i=0;i<100;i++){status=await(await fetch('http://127.0.0.1:3334/status')).json();if(status.settings.detection_mode==='manual'&&status.state==='running')break;await pause(100);}
  assert.equal(status.settings.detection_mode,'manual');
  await pause(3000);
  assert.equal(await evaluate("document.getElementById('manual-panel').hidden"),false);
  status=await(await fetch('http://127.0.0.1:3334/status')).json();assert(status.metrics.frames_published>0,'manual preview must publish with browser subscriber');
  assert.equal(await evaluate("document.getElementById('detect-now').disabled"),false);
  assert.equal(await evaluate("document.getElementById('tracking-options').hidden"),true);
  const before=status.metrics.frames_inferred;
  await pause(800);status=await(await fetch('http://127.0.0.1:3334/status')).json();assert.equal(status.metrics.frames_inferred,before);
  await evaluate("document.getElementById('detect-now').click()");
  for(let i=0;i<150;i++){status=await(await fetch('http://127.0.0.1:3334/status')).json();if(status.manual.state==='completed')break;await pause(100);}
  assert.equal(status.manual.state,'completed');
  const jpg=await fetch('http://127.0.0.1:3334/detection-result.jpg?id='+encodeURIComponent(status.manual.id));assert.equal(jpg.status,200);assert((await jpg.arrayBuffer()).byteLength>100);
  await pause(3000);assert.equal(await evaluate("document.getElementById('manual-result').hidden"),false);
  await evaluate("(()=>{const m=document.getElementById('detection_mode'),s=document.getElementById('stream_mode');m.value='continuous';m.dispatchEvent(new Event('change'));s.value='continuous';s.dispatchEvent(new Event('change'));})()");
  assert.equal(await evaluate("document.getElementById('tracking-options').hidden"),false);
  await pause(3000);assert.equal(await evaluate("document.getElementById('tracking-options').hidden"),false,'status poll must not hide unsaved tracking options');
  await evaluate("document.getElementById('draw_boxes').checked=true;document.getElementById('video_delay_ms').value=1000;document.getElementById('configuration').requestSubmit()");
  for(let i=0;i<100;i++){status=await(await fetch('http://127.0.0.1:3334/status')).json();if(status.settings.detection_mode==='continuous'&&status.settings.stream_mode==='continuous'&&status.metrics.frames_inferred>0)break;await pause(100);}
  assert.equal(status.settings.stream_mode,'continuous');assert.equal(status.settings.detection_mode,'continuous');assert.equal(status.settings.video_delay_ms,1000);assert(status.metrics.frames_inferred>0);
  await pause(3500);status=await(await fetch('http://127.0.0.1:3334/status')).json();assert(status.metrics.frames_published>0,'tracked preview must publish with browser subscriber');
  await evaluate("window.confirm=()=>true;document.getElementById('reset').click()");
  for(let i=0;i<100;i++){status=await(await fetch('http://127.0.0.1:3334/status')).json();if(!status.configured)break;await pause(100);}
  assert.equal(status.configured,false);assert.equal(exceptions.length,0,JSON.stringify(exceptions));
  console.log('Chrome OK: inference-only launch permits continuous → manual single JPEG result → tracked continuous (1s delay); draft controls survive polling; queued saves/reset; no uncaught JS exceptions. Synthetic PC only.');
 }finally{if(ws)ws.close();if(chrome)chrome.kill('SIGTERM');daemon.kill('SIGTERM');await pause(500);fs.rmSync(dir,{recursive:true,force:true});}
})().catch(e=>{console.error(e);process.exitCode=1;});
