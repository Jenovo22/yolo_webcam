/* SSE detection channel; telemetry polling is only a fallback for notifications. */
(function(root) {
  'use strict';
  class AlertPolicy {
    constructor(cooldown=15000) { this.cooldown=cooldown; this.lastSound=-Infinity; this.seen=new Set(); }
    consume(event, {enabled=false, now=0, wallNow=Date.now()}={}) {
      if(!event || !event.time) return false;
      const key=event.id || event.time+'|'+JSON.stringify(event.detections||[]);
      if(this.seen.has(key)) return false;
      this.seen.add(key);
      if(this.seen.size>200) this.seen.delete(this.seen.values().next().value);
      const age=wallNow-Date.parse(event.time);
      return enabled && !event.replayed && event.kind==='detection' && Array.isArray(event.detections) && event.detections.length>0 && Number.isFinite(age) && age>=-1000 && age<=10000 && now-this.lastSound>=this.cooldown;
    }
    played(now) { this.lastSound=now; }
  }
  function mount() {
    const banner=document.getElementById('model-alert'), text=document.getElementById('model-alert-text');
    const button=document.getElementById('sound-toggle'), transport=document.getElementById('alerts-transport');
    const policy=new AlertPolicy();
    let enabled=false, context=null, stream=null, live=false, baseline=false, current=null, fallbackCursor=null;
    const clock=()=>root.performance ? root.performance.now() : Date.now();
    const describe=d=>(d.label==='knife'?'Cuchillo':d.label==='pistol'?'Pistola':String(d.label))+' · '+(Number(d.confidence)*100).toFixed(1)+'%';
    button.disabled=true; button.textContent='Preparando sonido';
    function readyControls() { if(button.disabled) {button.disabled=false;button.textContent='Activar sonido';} }
    function render(detections, timestamp, prefix='') {
      current={detections,time:timestamp};
      banner.dataset.alert=String(detections.length>0);
      text.textContent=detections.length ? prefix+detections.map(describe).join(' · ')+' · '+new Date(timestamp).toLocaleTimeString('es') : 'Sin detecciones actuales. El historial conserva los cambios anteriores.';
    }
    function tone() {
      if(!enabled || !context || context.state!=='running') return false;
      try {
        const elapsed=Date.now()-Number(localStorage.getItem('linux-cam.last-tone')||0);
        if(elapsed>=0 && elapsed<policy.cooldown) return false;
      } catch(error) { /* Per-page policy remains active without storage. */ }
      try {
        const oscillator=context.createOscillator(), gain=context.createGain(), now=context.currentTime;
        oscillator.type='sine'; oscillator.frequency.value=660;
        gain.gain.setValueAtTime(0,now);
        gain.gain.linearRampToValueAtTime(.06,now+.015);
        gain.gain.linearRampToValueAtTime(0,now+.3);
        oscillator.connect(gain);gain.connect(context.destination);
        oscillator.start(now);oscillator.stop(now+.31);
        oscillator.onended=()=>{oscillator.disconnect();gain.disconnect();};
        // Only successful scheduling consumes the cooldown.
        policy.played(clock());
        try {localStorage.setItem('linux-cam.last-tone',String(Date.now()));} catch(error) {}
        return true;
      } catch(error) {enabled=false;button.textContent='Activar sonido';button.setAttribute('aria-pressed','false');return false;}
    }
    button.addEventListener('click',async()=>{
      if(enabled){enabled=false;button.textContent='Activar sonido';button.setAttribute('aria-pressed','false');return;}
      try {
        const AudioContext=root.AudioContext||root.webkitAudioContext;
        if(!AudioContext) throw Error('Audio no disponible');
        context=context||new AudioContext({latencyHint:'interactive'});
        await context.resume();
        if(context.state!=='running') throw Error('Audio bloqueado');
        enabled=true;button.textContent='Desactivar sonido';button.setAttribute('aria-pressed','true');
        // Explicit user action may signal a currently fresh positive result once.
        if(current && current.detections.length && Date.now()-Date.parse(current.time)<10000 && clock()-policy.lastSound>=policy.cooldown) tone();
      }catch(error){enabled=false;button.textContent='Sonido no disponible';button.setAttribute('aria-pressed','false');}
    });
    function receive(event) {
      const audible=policy.consume(event,{enabled,now:clock()});
      if(!event.replayed) {
        if(event.kind==='detection' || event.kind==='detection_clear') {
          current={detections:event.detections||[],time:event.time,runtime_id:event.runtime_id,frame_sequence:event.frame_sequence};
          const prefix=event.detection_mode==='manual'?'Captura analizada · ':'Análisis del fotograma #'+(event.frame_sequence||'?')+' · ';
          render(current.detections,event.captured_at||current.time,prefix);
          current={...current,runtime_id:event.runtime_id,frame_sequence:event.frame_sequence};
        } else if(event.kind==='runtime_state' && ['error','stopped','reconnecting','completed'].includes(event.state) || ['factory_reset','configuration','camera_test'].includes(event.kind)) {
          current=null;banner.dataset.alert='false';text.textContent='Procesamiento actualizado; consulte el estado del worker.';
        }
        if(audible) tone();
      }
      root.dispatchEvent(new CustomEvent('camera-signal',{detail:event}));
    }
    if(root.EventSource) {
      stream=new root.EventSource('/events');
      stream.addEventListener('ready',event=>{
        live=true;readyControls();transport.textContent='Alertas en directo · SSE';transport.dataset.mode='live';
        try {if(JSON.parse(event.data).reset){baseline=false;current=null;}}catch(error){}
      });
      stream.addEventListener('signal',event=>{try{receive(JSON.parse(event.data));}catch(error){transport.textContent='Evento no válido; esperando siguiente señal.';}});
      stream.addEventListener('resync',()=>{baseline=false;current=null;banner.dataset.alert='false';text.textContent='Resincronizando estado; no se reproducirá el historial.';});
      stream.onerror=()=>{live=false;current=null;banner.dataset.alert='false';text.textContent='Canal directo interrumpido; consultando el estado del detector.';transport.textContent='Reconectando alertas · respaldo por consulta';transport.dataset.mode='fallback';};
    } else {transport.textContent='Respaldo por consulta · SSE no disponible';transport.dataset.mode='fallback';}
    root.addEventListener('pagehide',()=>{if(stream)stream.close();if(context)context.close();});
    return {
      update(data) {
        const history=Array.isArray(data.events)?[...data.events].reverse():[];
        if(!baseline) {
          // Establish history without consuming sound time or playing a backlog.
          if(!live)for(const event of history) policy.consume({...event,replayed:true},{enabled:false,now:clock()});
          fallbackCursor=history.length ? history[history.length-1].id : null;
          baseline=true;readyControls();
        } else if(!live) {
          let after=fallbackCursor===null;
          for(const event of history) {
            if(after) receive(event);
            if(event.id===fallbackCursor) after=true;
          }
          if(history.length) fallbackCursor=history[history.length-1].id;
        } else if(history.length) fallbackCursor=history[history.length-1].id;
        const fresh=data.state==='running' && Date.now()-Date.parse(data.last_frame_at||'')<10000;
        // Do not overwrite an earlier SSE inference signal with a pre-JPEG snapshot.
        if(current && current.runtime_id===data.runtime_id && Number(data.sequence)<current.frame_sequence) return;
        if(data.settings&&data.settings.detection_mode==='manual'){
          const job=data.manual||{};
          if(job.state==='completed'){render(Array.isArray(job.detections)?job.detections:[],job.captured_at,'Captura analizada · ');if(!job.detections||!job.detections.length)text.textContent='Captura analizada sin detecciones; no describe el vídeo actual.';}
          else{banner.dataset.alert='false';text.textContent=job.busy?'Analizando una captura; la vista previa no se analiza.':'Modo manual: pulse Detectar ahora. La vista previa no se analiza.';current=null;}
          return;
        }
        const inference=data.inference||{};
        if(fresh&&inference.frame_sequence>0) {
          render(Array.isArray(data.detections)?data.detections:[],inference.captured_at||data.last_frame_at,
            (inference.fresh?'Resultado del fotograma actual · ':'Último resultado del fotograma #'+inference.frame_sequence+' · '));
          current={...current,runtime_id:data.runtime_id,frame_sequence:inference.frame_sequence};
        } else if(!current || !live) {
          banner.dataset.alert='false';
          text.textContent=fresh&&inference.state==='running'
            ? 'La cámara sigue en vivo; la inferencia está procesando el último fotograma.'
            : 'Sin lectura activa del detector.';
          current=null;
        }
      },
      unavailable() {if(!live){banner.dataset.alert='false';text.textContent='No hay conexión actual con el detector.';current=null;}}
    };
  }
  root.CamAlerts={AlertPolicy,mount};
  if(typeof module!=='undefined' && module.exports)module.exports={AlertPolicy};
})(typeof window!=='undefined'?window:globalThis);
