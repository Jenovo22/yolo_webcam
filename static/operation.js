/* Configuration and camera discovery/probe: mutations require local token. */
'use strict';
const el = id => document.getElementById(id);
const notifications = window.CamAlerts.mount();
const nativeModelPresets={yolov8_fast:{path:'models/ncnn160-fp32',size:160},yolov8:{path:'models/best_map_ncnn_320',size:320},yolov8_rect:{path:'models/best_map_ncnn_320x256',size:320},yolov8_640:{path:'models/best_map_ncnn_640',size:640},yolov8_fp16:{path:'models/best_map_ncnn_320_fp16',size:320},yolofastestv2:{path:'models/yolofastestv2_coco_352',size:352},yolofastestv2_custom:{path:'models/yolofastestv2_knife_pistol_352_candidate',size:352},yolofastestv2_epoch60:{path:'models/yolofastestv2_knife_pistol_352_candidate_epoch60',size:352}};
function syncModelPreset(path){
  const select=el('model-preset');if(!select)return;
  const key=Object.keys(nativeModelPresets).find(key=>path===nativeModelPresets[key].path||path.endsWith('/'+nativeModelPresets[key].path));
  select.value=key||'';
  if(key)el('image_size').value=nativeModelPresets[key].size;
}
const stateLabels = {needs_setup:'Configuración inicial',starting:'Iniciando',running:'Procesando',reconnecting:'Reconectando cámara',completed:'Vídeo finalizado',error:'Error',stopped:'Detenido',testing_camera:'Probando cámara'};
let populated = false, streamKey = null, sequence = null, retryAt = 0;
let latestSignal = null, recentEvents = [], manualImageKey = null, detecting = false, statusFailures = 0;
function renderMutationQueue(snapshot){
  const status=el('operation-status'),history=el('operation-history');
  if(!status)return;
  const words={queued:'en cola',running:'en curso',completed:'completada',failed:'falló'};
  const active=snapshot.history.find(item=>item.id===snapshot.active_id);
  status.textContent=active?'Operación #'+active.id+' '+active.label+' '+words[active.state]+' · '+snapshot.pending+' pendientes':snapshot.pending?'Procesando '+snapshot.pending+' operaciones en cola':snapshot.history.length?'Última operación #'+snapshot.history[snapshot.history.length-1].id+' '+words[snapshot.history[snapshot.history.length-1].state]:'';
  if(!history)return;
  history.replaceChildren();
  for(const item of snapshot.history.slice(-20).reverse()){
    const li=document.createElement('li');
    li.textContent='#'+item.id+' · '+item.label+' · '+words[item.state]+(item.error?': '+item.error:'');
    history.append(li);
  }
  history.hidden=snapshot.history.length===0;
}
const mutationQueue=new window.ConfigMutationQueue(renderMutationQueue);
function mutationLabel(path){return path==='/configure'?'Guardar configuración':path==='/factory-reset'?'Restablecer configuración':path==='/camera-test'?'Probar cámara':path==='/detect'?'Detectar captura':path;}
function list(id, items, fallback) { el(id).replaceChildren(); for (const text of items.length ? items : [fallback]) { const li=document.createElement('li');li.textContent=text;el(id).append(li); } }
function detectionText(d, timestamp) {return (d.label==='knife'?'Cuchillo':d.label==='pistol'?'Pistola':String(d.label))+' · '+(d.confidence*100).toFixed(1)+'% · '+new Date(timestamp).toLocaleTimeString('es')+' · xyxy ['+(Array.isArray(d.xyxy)?d.xyxy.map(n=>Number(n).toFixed(1)).join(', '):'sin dato')+']';}
function showEvents(items) {recentEvents=items.slice(0,8);list('events',recentEvents.map(e=>new Date(e.time).toLocaleString('es')+' · '+e.kind+' · '+e.message+(e.detections?' · '+e.detections.map(d=>d.label+' '+Math.round(d.confidence*100)+'%').join(', '):'')),'Sin eventos.');}
window.addEventListener('camera-signal',event=>{
  const signal=event.detail;
  if(signal.kind==='factory_reset')recentEvents=[];
  showEvents([signal,...recentEvents.filter(item=>item.id!==signal.id)]);
  if(signal.replayed)return;
  if(signal.kind==='detection'||signal.kind==='detection_clear'){
    latestSignal=signal;
    list('detections',(signal.detections||[]).map(d=>detectionText(d,signal.captured_at||signal.time)),'Sin detecciones actuales.');
  }else if(['runtime_state','factory_reset','configuration','camera_test'].includes(signal.kind)){
    latestSignal=null;list('detections',[],'Consulte el estado actualizado de la fuente.');
  }
});
function stopVideo(message) { streamKey=null;el('video').removeAttribute('src');el('video').style.display='none';el('placeholder').hidden=false;el('placeholder').textContent=message; }
el('video').addEventListener('error', () => { if (!streamKey) return;stopVideo('Vídeo temporalmente no disponible; reintentando.');retryAt=Date.now()+3000; });
// Use unsaved form values for editing; status describes only the active runtime.
function updateModeControls(){
  const mode=el('detection_mode');if(!mode)return;
  const manual=mode.value==='manual', stream=el('stream_mode');
  if(el('tracking-options'))el('tracking-options').hidden=manual||stream?.value!=='continuous';
  if(el('inference-fps-input'))el('inference-fps-input').disabled=manual;
  if(stream)stream.disabled=manual;
}
function showManual(data){
  const manual=data.settings&&data.settings.detection_mode==='manual', job=data.manual||{};
  el('manual-panel').hidden=!manual;
  el('video-mode-label').textContent=data.stream?.kind==='inference'?'SOLO FOTOGRAMAS ANALIZADOS':manual?'VISTA PREVIA · SIN ANÁLISIS':(data.settings?.draw_boxes?'VIDEO CONTINUO · SEGUIMIENTO':'VIDEO CONTINUO · CAJAS OCULTAS');
  el('fps-label').textContent='FPS vista publicada';
  el('processing-label').textContent=manual?'Análisis de captura':'Procesamiento del análisis';
  el('latency-label').textContent=manual?'Total de la solicitud':'Ciclo de captura y salida';
  el('frames-label').textContent=manual?'Fotogramas de vista previa':'Inferencias completadas';
  el('detections-heading').textContent=manual?'Última captura analizada':'Último resultado de inferencia';
  el('detections-note').textContent=manual?'Este resultado pertenece a la captura indicada, no al vídeo en vivo.':'YOLO confirma detecciones; TRACK estima cajas entre inferencias y puede desviarse. Ocultar cajas no desactiva alertas. Confianza no equivale a precisión validada.';
  if(el('detect-now'))el('detect-now').disabled=!manual||detecting||job.busy||data.state!=='running';
  if(!manual){el('manual-result').hidden=true;el('manual-result').removeAttribute('src');manualImageKey=null;return;}
  const labels={idle:'Pulse Detectar ahora para analizar una captura.',loading:'Cargando modelo por primera vez. La vista previa continúa; puede tardar.',processing:'Analizando la captura. Espere; no se encolan solicitudes.',completed:'Análisis terminado.',error:'Error al analizar: '+(job.error||'sin detalle'),cancelled:'Análisis cancelado o procesamiento detenido.'};
  el('manual-status').textContent=labels[job.state]||'Esperando una captura.';
  el('manual-time').textContent=job.captured_at?'Capturada: '+new Date(job.captured_at).toLocaleString('es')+' · Solicitud: '+String(job.id||'')+(job.inference_ms!==null&&job.inference_ms!==undefined?' · Análisis: '+job.inference_ms+' ms':'')+(job.total_ms!==null&&job.total_ms!==undefined?' · Total (incluye carga inicial): '+job.total_ms+' ms':''):'';
  const completed=job.state==='completed'&&job.id;
  if(completed){
    const key=String(data.runtime_id)+':'+job.id;
    if(key!==manualImageKey){manualImageKey=key;el('manual-result').src='/detection-result.jpg?id='+encodeURIComponent(job.id);}
    el('manual-result').hidden=false;
  }else{manualImageKey=null;el('manual-result').hidden=true;el('manual-result').removeAttribute('src');}
  const detections=completed&&Array.isArray(job.detections)?job.detections:[];
  list('manual-detections',detections.map(d=>detectionText(d,job.captured_at)),completed?'Sin detecciones en esta captura.':'Sin resultado de la solicitud actual.');
  list('detections',detections.map(d=>detectionText(d,job.captured_at)),completed?'Sin detecciones en esta captura.':'No hay una captura analizada disponible.');
  el('processing').textContent=job.inference_ms??'—';el('latency').textContent=job.total_ms??'—';
}
async function update() {
  const controller = new AbortController(), timeout=setTimeout(()=>controller.abort(),15000);
  try {
    const response=await fetch('/status',{signal:controller.signal,cache:'no-store'});
    if(!response.ok)throw Error('Estado HTTP '+response.status);
    const data=await response.json(), m=data.metrics||{};
    statusFailures=0;
    el('state').textContent=stateLabels[data.state]||data.state;el('state').dataset.state=data.state;
    el('worker-status').textContent='Worker: '+(data.worker_alive?'activo':data.state==='testing_camera'?'pausado para prueba':'sin actividad')+' · Fuente: '+(data.source_status||'sin dato')+' · '+(data.source?data.source.kind+' '+data.source.value:'sin configurar')+' · Motor: '+(data.backend?data.backend.name:'pendiente')+(data.backend&&data.backend.precision?' '+data.backend.precision:'')+(data.backend&&data.backend.target?' · '+data.backend.target:'')+(data.backend?.architecture?' · '+data.backend.architecture:'');
    el('error').textContent=data.last_error||'';
    // Keep model selection available during bring-up, before a detector is loaded.
    if(el('model-preset-field'))el('model-preset-field').hidden=false;if(el('native-stream-options'))el('native-stream-options').hidden=!data.backend?.architecture;if(el('native-output-fps'))el('native-output-fps').hidden=!data.backend?.architecture;
    const resolutionWarning=el('own-model-resolution-warning');if(resolutionWarning)resolutionWarning.hidden=!(data.backend?.architecture==='yolov8'&&Number(data.backend?.input_width)<=160);
    const modelWarning=el('model-capability-warning');if(modelWarning){modelWarning.textContent=data.backend?.warning||'';modelWarning.hidden=!data.backend?.warning;}
    if(el('image_size')){
      // ncnn models have a fixed exported input; the server reads its manifest.
      el('image_size').readOnly=data.backend?.name==='ncnn';
      el('image_size').min='32';el('image_size').max='2048';el('image_size').step='32';
    }
    el('fps').textContent=m.preview_fps??m.captured_fps??m.fps??'—';el('inference-fps').textContent=data.settings&&data.settings.detection_mode==='manual'?'—':(m.inference_fps??'—');el('processing').textContent=m.processing_ms??'—';el('latency').textContent=m.latency_ms??'—';el('frames').textContent=m.frames_processed??0;
    el('latency-label').textContent=data.settings?.detection_mode==='manual'?'Total de la solicitud':'Ciclo de captura y salida';
    el('camera-read-ms').textContent=Number.isFinite(m.camera_read_ms)?m.camera_read_ms.toFixed(1):'—';
    el('video-encode-ms').textContent=Number.isFinite(m.video_encode_ms)?m.video_encode_ms.toFixed(1):'—';
    const instrument=data.instrumentation||{};
    el('cpu').textContent=Number.isFinite(instrument.process_cpu_percent_one_core)?instrument.process_cpu_percent_one_core.toFixed(1):'—';
    el('rss').textContent=Number.isFinite(instrument.process_rss_bytes)?(instrument.process_rss_bytes/1048576).toFixed(1):'—';
    const detail=instrument.cpu_detail||{};
    const cores=el('cpu-cores');cores.replaceChildren();
    const coreItems=(detail.cores||[]).filter(core=>core.cpu>=0);
    if(!coreItems.length){const empty=document.createElement('p');empty.className='muted';empty.textContent='Sin datos por núcleo en este sistema.';cores.append(empty);}
    for(const core of coreItems){const card=document.createElement('div');card.className='cpu-core';card.setAttribute('role','listitem');const heading=document.createElement('div');heading.className='cpu-core-heading';const name=document.createElement('span');name.textContent='CPU '+core.cpu;const value=document.createElement('strong');value.textContent=Number.isFinite(core.system_usage_percent)?core.system_usage_percent.toFixed(1)+'%':'Midiendo…';heading.append(name,value);const meter=document.createElement('div');meter.className='cpu-meter';const fill=document.createElement('span');fill.style.width=(Number.isFinite(core.system_usage_percent)?Math.max(0,Math.min(100,core.system_usage_percent)):0)+'%';meter.append(fill);card.append(heading,meter);cores.append(card);}
    const threadList=el('cpu-threads');threadList.replaceChildren();
    const threadItems=(detail.threads||[]).slice().sort((a,b)=>(Number(b.cpu_percent_one_core)||0)-(Number(a.cpu_percent_one_core)||0));
    for(const thread of threadItems){const li=document.createElement('li');const usage=Number.isFinite(thread.cpu_percent_one_core)?thread.cpu_percent_one_core.toFixed(1)+'%':'Midiendo…';li.textContent=(thread.name||'hilo')+' · TID '+thread.tid+' · '+usage+' de un núcleo · último CPU '+(thread.last_cpu>=0?thread.last_cpu:'—');threadList.append(li);}
    if(!threadItems.length){const li=document.createElement('li');li.textContent='No se pudieron leer los hilos del proceso.';threadList.append(li);}
    if(!populated&&el('configuration')){for(const[key,value]of Object.entries(data.settings)){const input=el('configuration').elements.namedItem(key);if(input){if(input.type==='checkbox')input.checked=value;else input.value=value;}}syncModelPreset(String(data.settings.model_path||''));updateModeControls();populated=true;el('setup').open=!data.configured;}
    const fresh=Date.now()-Date.parse(data.last_frame_at||'')<20000;
    const key=data.runtime_id||JSON.stringify(data.settings);
    // Subscribe after capture starts: JPEG publication itself waits for a subscriber.
    if(data.state==='running'&&fresh){
      if(sequence!==null&&data.sequence<sequence)stopVideo('Procesamiento reiniciado.');
      if(streamKey!==key&&Date.now()>=retryAt){streamKey=key;el('video').src='/video_feed?t='+Date.now();el('video').style.display='block';el('placeholder').hidden=true;}
    }else stopVideo(data.configured?'Sin imagen actual: '+(stateLabels[data.state]||data.state):'Complete la configuración inicial.');
    sequence=data.sequence??null;
    const inference=data.inference||{};
    const shownAt=data.stream?.captured_at||data.last_frame_at;
    const displayLag=Date.parse(data.last_frame_at||'')-Date.parse(shownAt||'');
    el('frame-info').textContent=shownAt?'Fotograma mostrado: '+new Date(shownAt).toLocaleString('es')+' · '+(data.dimensions?data.dimensions.width+' × '+data.dimensions.height:'sin dimensiones')+(Number.isFinite(displayLag)&&displayLag>0?' · desfase frente a captura actual '+Math.round(displayLag)+' ms':'')+(data.settings&&data.settings.detection_mode==='continuous'?' · Inferencia '+(inference.state||'pendiente')+' · Resultado del fotograma #'+(inference.frame_sequence||0)+(inference.fresh?' (actual)':' (anterior)'):''):'';
    const current=data.state==='running'&&fresh&&Array.isArray(data.detections)?data.detections:[];
    if(!latestSignal||latestSignal.runtime_id!==data.runtime_id||Number(data.sequence)>=latestSignal.frame_sequence)list('detections',current.map(d=>detectionText(d,inference.captured_at||data.last_frame_at)),'Sin detecciones del último análisis.');
    showManual(data);
    el('instrumentation').textContent=JSON.stringify(data.instrumentation,null,2);
    showEvents(data.events||[]);
    notifications.update(data);
  }catch(error){
    statusFailures+=1;
    const message=error.name==='AbortError'?'Tiempo de espera agotado consultando el estado.':error.message;
    if(statusFailures<3&&streamKey){
      el('worker-status').textContent='Telemetría demorada ('+statusFailures+'/3); manteniendo vista previa…';
      el('error').textContent='';
    }else{
      el('state').textContent='Sin conexión';el('state').dataset.state='offline';el('worker-status').textContent='Telemetría no disponible; consulte el canal de alertas.';el('error').textContent=message;for(const id of ['fps','inference-fps','processing','latency','frames','cpu','rss'])el(id).textContent='—';if(!streamKey)stopVideo('Sin telemetría; esperando reconexión.');notifications.unavailable();
    }
  }
  finally{clearTimeout(timeout);setTimeout(update,2500);}
}
function mutate(path,body){
  // Snapshot at submit time so queued saves retain the values the operator sent.
  const snapshot=JSON.parse(JSON.stringify(body));
  const queued=mutationQueue.enqueue(mutationLabel(path),async id=>{
    el('notice').textContent='Operación #'+id+' en curso…';
    const response=await fetch(path,{method:'POST',headers:{'Content-Type':'application/json','X-Setup-Token':setupToken},body:JSON.stringify(snapshot)});
    let data={};
    try{data=await response.json();}catch(_){data={};}
    if(path==='/camera-test'){
      el('camera-result').hidden=false;el('camera-result').dataset.ok=String(data.ok===true);
      el('camera-result').textContent=(data.name||'Cámara')+' · '+(data.device||el('source').value)+'\nEstado: '+(data.state||response.status)+(data.resolution?' · '+data.resolution.width+' × '+data.resolution.height:'')+'\n'+(data.error||'Se obtuvo un fotograma.')+'\n'+(data.restore_error?'Error al restaurar: '+data.restore_error:data.runtime_restored?'El runtime anterior se está reanudando; consulte su estado.':'No había un runtime configurado que reanudar.')+'\nSelección de prueba no guardada.';
    }
    if(!response.ok)throw Error(data.error||'No se completó la operación');
    el('notice').textContent=path==='/camera-test'?'Operación #'+id+' completada: prueba finalizada; pulse Guardar solo si desea cambiar la fuente.':'Operación #'+id+' completada correctamente.';
    if(path!=='/camera-test'&&path!=='/detect'){populated=false;stopVideo('Actualizando procesamiento.');}
    return data;
  });
  return queued.promise.catch(error=>{el('notice').textContent='Operación #'+queued.id+' fallida: '+(error&&error.message?error.message:String(error));return null;});
}
async function cameras(){
  if(!el('camera-choice'))return;
  try{
    const response=await fetch('/cameras',{cache:'no-store'});if(!response.ok)throw Error('No se pudo enumerar cámaras');const data=await response.json();
    const select=el('camera-choice');select.replaceChildren();const manual=document.createElement('option');manual.value='';manual.textContent='Entrada manual / elegir dispositivo';select.append(manual);
    for(const camera of data.cameras||[]){const option=document.createElement('option');option.value=camera.device;option.textContent=camera.name+' · '+camera.device+' · '+(camera.readable&&camera.writable?'permisos disponibles':'revisar permisos');select.append(option);}
    el('camera-list-note').textContent=(data.cameras||[]).length?'La enumeración no abre los dispositivos. Algunas entradas pueden no proporcionar vídeo.':'Sin /dev/video* enumerados; puede indicar una entrada manual o usar un vídeo local.';
  }catch(error){el('camera-list-note').textContent=error.message+'; conserve la entrada manual.';}
}
if(el('configuration')){
  el('detection_mode').addEventListener('change',updateModeControls);
  el('stream_mode').addEventListener('change',updateModeControls);
  if(el('model-preset'))el('model-preset').addEventListener('change',event=>{const preset=nativeModelPresets[event.target.value];if(preset){el('model_path').value=preset.path;el('image_size').value=preset.size;const warning=event.target.value==='yolofastestv2_epoch60'?'Pesos de la época 60: candidato FP32 352×352, cuchillo/pistola; seleccione y guarde para aplicarlo. ':event.target.value==='yolofastestv2_custom'?'Candidato FastestV2 época 52: valide precisión antes de uso. ':event.target.value==='yolov8_fp16'?'Perfil FP16 experimental: valide paridad y precisión antes de uso. ':preset.size===160?'Perfil rápido 160: conserva cuchillo y pistola, pero puede perder objetos pequeños. ':'';el('notice').textContent=warning+'Detector seleccionado; pulse Guardar e iniciar para aplicarlo.';}});
  el('model_path').addEventListener('input',event=>syncModelPreset(event.target.value));
  el('configuration').addEventListener('submit',event=>{event.preventDefault();const body=Object.fromEntries(new FormData(event.target));for(const key of ['confidence','image_size','width','height','fps','output_fps','video_delay_ms','inference_fps','jpeg_quality','inference_threads'])if(key in body)body[key]=Number(body[key]);body.loop_video=el('loop_video').checked;if(el('native-stream-options')&&!el('native-stream-options').hidden){body.draw_boxes=el('draw_boxes').checked;}else{delete body.draw_boxes;delete body.stream_mode;delete body.inference_fps;delete body.output_fps;delete body.video_delay_ms;}mutate('/configure',body);});
  if(el('detect-now'))el('detect-now').addEventListener('click',async()=>{
    if(detecting)return;detecting=true;el('detect-now').disabled=true;
    el('manual-result').hidden=true;el('manual-result').removeAttribute('src');manualImageKey=null;
    el('manual-status').textContent='Solicitando una captura para análisis…';
    try{const result=await mutate('/detect',{});if(!result)el('manual-status').textContent='No se aceptó la solicitud; consulte el aviso y el estado.';}
    finally{detecting=false;}
  });
  el('camera-choice').addEventListener('change',event=>{if(event.target.value){el('source').value=event.target.value;el('source_kind').value='camera';}});
  el('refresh-cameras').addEventListener('click',cameras);
  el('probe-camera').addEventListener('click',()=>{if(el('source_kind').value!=='camera'){el('notice').textContent='Seleccione Cámara USB para probar un dispositivo.';return;}mutate('/camera-test',{source:el('source').value,width:Number(el('width').value),height:Number(el('height').value)});});
  el('reset').addEventListener('click',()=>{if(window.confirm('¿Restablecer configuración y volver al bring-up? Modelo y vídeos se conservan.'))mutate('/factory-reset',{confirm:'RESET'});});
}
cameras();update();
