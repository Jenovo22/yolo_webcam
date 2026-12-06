"""Author source-pinned Archify candidates; render with the installed Archify CLI."""
import json
from pathlib import Path
OUT=Path('docs/diagrams')
REV='caed00c9da5d1d945d90e32a808d0de61dcff25d'
def node(id,label,sub,x,y,path,start,end,kind='backend'):
 return dict(id=id,type=kind,label=label,sublabel=sub,pos=[x,y],size=[210,72],sources=[dict(path=path,line=start,end_line=end)])
def edge(a,b,label=''):
 return dict(id=a+'-'+b,**{'from':a,'to':b},label=label)
def make(slug,title,nodes,edges,cards):
 d=dict(schema_version=1,diagram_type='architecture',meta=dict(title=title,output=f'docs/diagrams/{slug}.html',quality_profile='showcase',repository=dict(url='https://github.com/Jenovo22/yolo_webcam',revision=REV,link_mode='local-only')),components=nodes,connections=edges,cards=[dict(dot=color,title=t,items=items) for color,t,items in cards])
 (OUT/(slug+'.json')).write_text(json.dumps(d,ensure_ascii=False,indent=2)+'\n')
r='native/daemon/runtime.cpp'; d='native/daemon/detector.cpp'; h='native/daemon/http_server.cpp'; t='native/daemon/tracker.cpp'; c='native/daemon/v4l2_camera.cpp'
make('software','Arquitectura del software · Linux Cam',[
 node('browser','Dashboard','HTML / CSS / JavaScript',40,230,'templates/index.html',1,45,'frontend'),
 node('http','Servidor HTTP','MJPEG / JSON / SSE',360,230,h,249,308),
 node('control','RuntimeController','Configuración y workers',680,230,r,1347,1410),
 node('config','Configuración local','.runtime/config.json',680,40,r,605,645,'database'),
 node('capture','Worker de captura','V4L2 y publicación',360,460,r,835,1056),
 node('infer','Worker de inferencia','ncnn y resultados',680,460,r,1070,1260),
 ],[edge('browser','http','HTTP'),edge('http','control','rutas'),edge('control','config','guardar'),edge('control','capture','iniciar'),edge('control','infer','iniciar')],[
 ('cyan','Un proceso nativo',['linux_cam_daemon reúne servidor y workers C++17.','El navegador recibe una imagen ya codificada.']),
 ('emerald','Control local',['Bring-up valida y persiste antes de iniciar cámara.','Factory reset devuelve el equipo a configuración inicial.']),
 ('amber','Modos de operación',['Continuo: worker toma el frame más reciente.','Manual: una captura inmutable a petición; sin cola.'])])
make('vision','Arquitectura de visión · pesos propios',[
 node('pixels','Píxeles de cámara','MJPEG a BGR; reparación DHT',40,60,c,460,498),
 node('prep','Preprocesamiento','RGB / letterbox / dividir 255',360,60,d,572,602),
 node('network','Red YOLOv8 / ncnn','FP32 · entrada 320 × 256',680,60,d,604,630),
 node('weights','Modelo exportado','manifest + .param + .bin',680,260,d,511,547,'database'),
 node('filter','Filtrado de cajas','Confianza / NMS por clase',360,260,d,632,700),
 node('output','Resultado original','knife / pistol; coordenadas',40,260,d,666,700),
 ],[edge('pixels','prep','BGR'),edge('prep','network','tensor'),edge('weights','network','cargar'),edge('network','filter','6 × 1680'),edge('filter','output','cajas')],[
 ('cyan','Geometría coherente',['Letterbox conserva la proporción y usa relleno 114.','Las cajas vuelven a coordenadas de la imagen original.']),
 ('emerald','Pesos personalizados',['El daemon carga param/bin; best.pt sirve de origen offline.','knife y pistol conservan su identidad de clase.']),
 ('amber','Límites de precisión',['El perfil actual es FP32; no afirma cuantización INT8.','FastestV2 COCO es otro modelo y no incluye pistol.'])])
make('video','Flujo de video · continuo con seguimiento',[
 node('camera','Cámara USB / V4L2','Captura solicitada: 30 FPS',40,40,c,406,445,'external'),
 node('slot','Último fotograma','Una ranura; reemplaza antiguos',370,40,r,907,924,'messagebus'),
 node('yolo','Inferencia independiente','Límite inicial: 5 FPS',700,40,r,1124,1182),
 node('history','Historial del tracker','Cajas por tiempo de captura',700,260,r,1211,1214),
 node('buffer','Buffer de vista','1500 ms / 32 MiB / 160 frames',40,260,r,934,973,'messagebus'),
 node('overlay','Composición temporal','Cajas del frame mostrado',370,260,r,980,1010),
 node('view','Salida compartida','JPEG / MJPEG; máximo 15 FPS',370,480,r,1036,1051,'frontend'),
 ],[edge('camera','slot','captura'),edge('slot','yolo','más reciente'),edge('yolo','history','resultados'),edge('camera','buffer','copia'),edge('buffer','overlay','frame retrasado'),edge('history','overlay','cajas por tiempo'),edge('overlay','view','publicar')],[
 ('cyan','Dos ritmos independientes',['La captura continúa mientras ncnn procesa otra imagen.','La inferencia no acumula una cola de frames pendientes.']),
 ('emerald','Seguimiento temporal',['Dos resultados asociados confirman una pista.','Velocidad suavizada; expira tras 1200 ms sin observación.']),
 ('amber','Ramas opcionales',['Solo inferencia publica el frame que YOLO analizó.','Manual entrega captura y resultado separados; sin retardo.'])])
make('optimizations','Optimizaciones · costo y observabilidad',[
 node('shape','Entrada rectangular','320 × 256: menos relleno',40,60,'models/best_map_ncnn_320x256/manifest.json',1,22,'database'),
 node('engine','Motor nativo ncnn','Pools / lightmode / hilos',370,60,d,518,545),
 node('latest','Selección reciente','Decodificar solo frame elegido',700,60,r,1124,1176,'messagebus'),
 node('passthrough','MJPEG directo','Sin cajas: conservar JPEG',700,280,r,983,1004),
 node('paced','Salida regulada','Codificar con clientes / 15 FPS',370,280,r,926,947),
 node('monitor','Medición diferenciada','CPU por núcleo / hilo y RSS',40,280,'native/daemon/cpu_monitor.cpp',104,175),
 ],[edge('shape','engine','entrada fija'),edge('latest','engine','frame elegido'),edge('paced','passthrough','si no hay cajas')],[
 ('cyan','Reducir trabajo',['ncnn CPU con pesos ya exportados y memoria reutilizada.','No hay inferencia ni compresión por cliente adicional.']),
 ('emerald','Medir correctamente',['Lectura V4L2 incluye espera; JPEG tiene tiempo separado.','CPU del proceso puede sumar más de un núcleo.']),
 ('amber','Validación pendiente en Pi',['Comparar 2 / 3 / 4 hilos y temperatura sostenida.','Fluidez visual y precisión requieren mediciones distintas.'])])

# Contracts are rendered as named cards as well as source-referenced blocks.
# Archify's strict node schema has no arbitrary tooltip/details field.
contracts = {
 'software': {
 'browser':('templates/ + static/','Presenta controles, imagen y avisos.','Acciones locales, JPEG, JSON y SSE.','HTTP de configuración, vista y audio.'),
 'http':('native/daemon/','Autoriza y transporta peticiones/streams.','Conexiones HTTP, SharedState y controlador.','Respuestas JSON, multipart MJPEG y SSE.'),
 'control':('native/daemon/','Valida ajustes y coordina ciclo de vida.','Rutas autorizadas, configuración y acciones.','Workers iniciados/detenidos, estado y errores.'),
 'config':('.runtime/ (generada)','Conserva ajustes validados entre arranques.','Guardado atómico de RuntimeController.','Configuración persistida; configured=false tras reset.'),
 'capture':('native/daemon/','Posee V4L2 y publica capturas/vista.','Fuente USB y límites de captura/salida.','Último frame, JPEG compartido y tiempos.'),
 'infer':('native/daemon/','Analiza el último frame a cadencia propia.','Captura inmutable, modelo y confianza.','Detecciones crudas, tracker, eventos y métricas.')},
 'vision': {
 'pixels':('native/daemon/','Decodifica MJPEG y completa DHT si falta.','JPEG UVC o píxeles YUYV/sintéticos.','BGR propio validado y dimensiones.'),
 'prep':('native/daemon/','Conserva aspecto y normaliza RGB.','BGR fuente, tamaño del manifest.','Tensor RGB con letterbox 114 y escala 1/255.'),
 'network':('native/daemon/','Ejecuta la red propia en ncnn CPU.','Tensor 1×3×256×320 y pesos cargados.','Head decodificado 6×1680: cajas y dos scores.'),
 'weights':('models/','Define parámetros y contrato del modelo.','Exportación offline desde best.pt.','Manifest, param/bin, clases, dimensiones y hashes.'),
 'filter':('native/daemon/','Filtra confianza, NMS y restaura geometría.','Head, umbral y escala/padding del letterbox.','Cajas válidas en coordenadas de captura.'),
 'output':('native/daemon/','Entrega evidencia original del detector.','Cajas supervivientes y mapping knife/pistol.','Detecciones para estado, alertas y tracker.')},
 'video': {
 'camera':('Externo: USB / kernel Linux','Entrega frames mediante el adaptador V4L2.','Escena óptica y formato/fps solicitados.','Buffers MJPEG o YUYV; errores del dispositivo.'),
 'slot':('native/daemon/','Reemplaza capturas pendientes por la última.','Frame propio, secuencia y reloj de captura.','Una única captura disponible para YOLO.'),
 'yolo':('native/daemon/','Consume el frame reciente sin cola creciente.','Ranura latest-frame, confianza y modelo.','Resultado original y timestamp de origen.'),
 'history':('native/daemon/','Conserva pistas confirmadas y snapshots.','Resultados YOLO con secuencia/tiempo.','Cajas consultables por tiempo de captura.'),
 'buffer':('native/daemon/','Retiene vista retrasada con límites.','Copias de captura y video_delay_ms.','Frame elegible; 32 MiB/160 frames nominales.'),
 'overlay':('native/daemon/','Consulta cajas para la imagen mostrada.','Frame retrasado e historia a su timestamp.','Frame anotado o JPEG original sin cajas.'),
 'view':('native/daemon/ + navegador','Publica una salida para todos los clientes.','JPEG compartido, frame_seq y suscriptores.','Multipart MJPEG; imagen visible en dashboard.')},
 'optimizations': {
 'shape':('models/','Reduce área del tensor manteniendo pesos propios.','Manifest/export fijo 320×256.','Menos celdas que 320×320; precisión por evaluar.'),
 'engine':('native/daemon/','Reutiliza pools y configura paralelismo ncnn.','Pesos, tensor y número de hilos.','Inferencia; memoria reutilizable entre ejecuciones.'),
 'latest':('native/daemon/','Selecciona solo la captura más reciente.','Snapshots sustituidos en ranura de capacidad uno.','Un frame para decodificar y analizar.'),
 'passthrough':('native/daemon/','Evita decode/encode cuando no hay cajas.','MJPEG original y decisión de superposición.','JPEG reenviado sin recompresión.'),
 'paced':('native/daemon/','Limita publicación y evita trabajo sin clientes.','output_fps, clientes activos y frames.','Vista a cadencia limitada; no acelera YOLO.'),
 'monitor':('native/daemon/ + /proc externo','Calcula deltas CPU y reúne telemetría del runtime.','/proc/stat, self/task/*/stat, self/stat, self/status, meminfo, net/dev y reloj monótono.','/status: CPU sistema/núcleos, proceso/hilos, RSS, RAM disponible y red total de interfaces.')}
}
for slug, items in contracts.items():
 p=OUT/(slug+'.json'); obj=json.loads(p.read_text())
 for comp in obj['components']:
  folder, role, ins, outs=items[comp['id']]
  comp['tag']=folder if len(folder)<30 else ('externo' if folder.startswith('Externo') else 'native/daemon/')
  obj['cards'].append(dict(dot='slate',title=comp['label']+' · '+comp['id'],items=['Carpeta: '+folder,'Función: '+role,'Entradas: '+ins,'Salidas: '+outs]))
 p.write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n')

# Module-level code graph: arrows denote calls or transport, never inferred imports.
code_nodes=[
 node('entry','main.cpp','cmd_serve / proceso y señales',360,40,'native/daemon/main.cpp',510,581),
 node('server','http_server.cpp','HttpServer / HTTP y streams',680,40,h,249,308),
 node('ui','operation.js / alerts.js','Dashboard / estado y sonido',1010,40,'static/operation.js',50,105,'frontend'),
 node('runtime','runtime.cpp / .hpp','RuntimeController / ciclo de vida',360,260,r,706,780),
 node('camera','v4l2_camera.cpp','Camera / fuente y decodificación',40,480,c,406,498),
 node('detector','detector.cpp','Detector / modelo y cajas',360,480,d,511,630),
 node('tracker','tracker.cpp','BoxTracker / historia temporal',680,480,t,18,76),
 node('cpu','cpu_monitor.cpp','CpuMonitor / deltas por CPU/TID',1010,480,'native/daemon/cpu_monitor.cpp',104,175),
]
make('code-graph','Grafo del código · módulos y llamadas',code_nodes,[edge('entry','server','crea'),edge('entry','runtime','crea'),edge('server','ui','HTTP / SSE'),edge('runtime','camera','open / read'),edge('runtime','detector','load / infer'),edge('runtime','tracker','update / boxes_at'),edge('runtime','cpu','snapshot_json')],[('cyan','Cómo leer este grafo',['Las flechas del runtime son llamadas entre clases.','HTTP/SSE es transporte hacia el navegador, no un include.']),('amber','Dependencias de compilación',['runtime.hpp incluye detector, tracker, cpu_monitor y cámara.','CMake enlaza ncnn y Threads; OpenMP en Pi 4.'])])
code_contracts={
 'entry':('native/daemon/','Crear controlador y servidor; resolver CLI.','Argumentos, rutas, señales del proceso.','Runtime y HttpServer en un proceso.'),
 'server':('native/daemon/','Despachar solicitudes autorizadas y streams.','Peticiones HTTP y SharedState.','JSON/HTML, multipart MJPEG y eventos SSE.'),
 'ui':('static/ + templates/','Consultar estado y presentar controles/avisos.','/status, JPEG, SSE y acciones del usuario.','DOM, sonido y POST local con token.'),
 'runtime':('native/daemon/','Coordinar workers y producir telemetría.','Config, cámara, /proc/self/stat, self/status, meminfo y net/dev.','Frames/resultados y /status; red total de interfaces, no exclusiva del proceso.'),
 'camera':('native/daemon/','Poseer V4L2 y validar/decode frames.','/dev/video*, MJPEG/YUYV y parámetros.','CapturedFrame propio BGR/JPEG o error.'),
 'detector':('native/daemon/','Cargar manifest y ejecutar ncnn.','Píxeles, param/bin, umbral e hilos.','Detections y diagnóstico por etapas.'),
 'tracker':('native/daemon/','Asociar cajas y consultar su historia.','Detections, secuencia y timestamp origen.','Cajas confirmadas/predichas para display.'),
 'cpu':('native/daemon/','Calcular deltas de CPU Linux.','/proc/stat por CPU; /proc/self/task/*/stat por TID.','cpu_detail.cores y threads en /status; last_cpu solo descriptivo.')}
p=OUT/'code-graph.json';obj=json.loads(p.read_text())
for comp in obj['components']:
 folder,role,ins,outs=code_contracts[comp['id']];comp['tag']=folder
 obj['cards'].append(dict(dot='slate',title=comp['label']+' · '+comp['id'],items=['Carpeta: '+folder,'Función: '+role,'Entradas: '+ins,'Salidas: '+outs]))
p.write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n')

# Functional blocks group the setup/test/write gate and retain its explicit
# conditions. Separate endpoints avoid implying that SSE or metrics traverse JPEG.
F=[]; FC=[]
def block(id,label,x,y,path,a,b,folder,role,ins,outs,extra=None):
 n=node(id,label,role,x,y,path,a,b);n['tag']=folder;F.append(n)
 FC.append(dict(dot='slate',title=label+' · '+id,items=['Carpeta: '+folder,'Función: '+role,'Entradas: '+ins,'Salidas: '+outs]+(extra or [])))
block('boot','Iniciar servicio',40,40,'native/daemon/main.cpp',510,581,'native/daemon/','Crear servidor y controlador','CLI, rutas y señales.','Runtime inicializado y listener HTTP.')
block('gate','Resolver configuración',360,40,r,460,487,'native/daemon/','¿Hay ajustes guardados?','Config validada o estado needs_setup.','Arranque autónomo o bring-up local.')
block('setup','Bring-up y prueba',680,40,r,1347,1480,'native/daemon/','Validar / probar / guardar','Fuente, modelo, opciones y token local.','Ajustes persistidos y workers iniciados.',['Prueba USB opcional: pausa workers, captura/decodifica y restaura; no guarda selección.','Un error de validación mantiene bring-up y se informa por HTTP.'])
F[-1]['sources'].append(dict(path=r,line=1573,end_line=1634))
block('reset','Factory reset',1010,40,r,1482,1570,'native/daemon/','Detener y volver a bring-up','POST local confirmado y token.','Workers unidos; configured=false; pesos conservados.')
block('capture','Captura autónoma',360,260,r,835,926,'native/daemon/','USB y ranura más reciente','MJPEG/YUYV, dimensiones y fps.','Snapshot propio y buffer para vista.',['Fallo USB: estado reconnecting, backoff y reapertura del dispositivo.'])
block('manual','Detectar ahora',40,260,r,1636,1701,'native/daemon/','Modo manual: una solicitud','POST /detect; snapshot último inmutable.','ID único; 409 si ocupado; sin cola.')
block('manualresult','Captura analizada',40,480,r,1702,1860,'native/daemon/','Resultado manual separado','ID, imagen, modelo y confianza.','JPEG /detection-result.jpg, cajas, hora y tiempos.',['Error del trabajo no convierte el preview limpio en un resultado anterior.'])
block('infer','Inferencia continua',680,260,r,1070,1182,'native/daemon/','YOLO a cadencia propia','Último frame, modelo e inference_fps.','Cajas originales y timestamp de origen.',['Fallo de inferencia: se informa error, se limpian cajas y termina ese worker; captura permanece independiente.'])
block('raw','Detecciones y eventos',1010,260,r,1216,1278,'native/daemon/','Resultados originales de YOLO','Clases, scores y cambio de presencia.','/status y /events: historial y audio en navegador.',['El tracker no filtra estas alertas. SSE no atraviesa la compresión JPEG.'])
block('choose','Elegir video mostrado',680,480,r,1183,1255,'native/daemon/','stream_mode y draw_boxes','Modo guardado, frame YOLO y suscriptores.','Solo analizados o continuo con seguimiento.')
block('track','Vista retrasada',680,700,r,926,1055,'native/daemon/','Buffer y tracker por captura','Frame retrasado y snapshots de cajas.','JPEG anotado/limpio a output_fps.',['Confirmación: dos inferencias; extrapolación; expiración tras 1200 ms.','Buffer nominal: hasta32MiB/160frames; puede no alcanzar el retardo solicitado.'])
block('stream','Video compartido',1010,480,h,275,308,'native/daemon/','MJPEG para los clientes','JPEG publicado y secuencia del frame.','/video_feed: navegador muestra la imagen.')
block('metrics','Telemetría',40,700,r,1899,1990,'native/daemon/','Relojes / contadores / proc','Workers; /proc/stat, self/stat, task/*/stat, self/status, meminfo y net/dev.','/status: FPS, ms, CPU, RSS, RAM disponible y red.',['CPU por núcleo es sistema; CPU por hilo es proceso, con migraciones posibles.','Red: suma de interfaces; no tráfico exclusivo del daemon.'])
make('functional','Diagrama funcional · operación y control',F,[edge('boot','gate','iniciar'),edge('gate','setup','sin configurar'),edge('gate','capture','configurada'),edge('setup','capture','guardar válido'),edge('reset','setup','nuevo bring-up'),edge('capture','manual','manual'),edge('manual','manualresult','analizar'),edge('capture','infer','continuo'),edge('infer','raw','cajas crudas'),edge('infer','choose','frame analizado'),edge('choose','stream','solo analizados'),edge('choose','track','continuo'),edge('track','stream','JPEG por tiempo')],[('cyan','Control y datos',['Las salidas manual, de eventos, video y métricas son rutas distintas.','El modo manual y la inferencia continua son excluyentes.']),('amber','Prueba y recuperación',['Bring-up puede probar USB sin guardar su selección.','Factory reset detiene workers y conserva los modelos.'])])
p=OUT/'functional.json';obj=json.loads(p.read_text());obj['cards']+=FC;p.write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n')
# Add persistence and model dependencies to the code graph.
p=OUT/'code-graph.json';obj=json.loads(p.read_text())
for n,folder,role,ins,outs in [
 (node('config','config.json','Estado generado / lectura y guardado',40,260,r,489,645,'database'),'.runtime/ (generada)','Persistir configuración atómicamente','Lectura/escritura por RuntimeController.','Ajustes cargados y marca configured.'),
 (node('weights','manifest / param / bin','Exports propios y presets compatibles',360,700,d,511,547,'database'),'models/','Aportar contrato y pesos al detector','Exportación offline desde checkpoint.','Dimensiones/clases/hash y tensores entrenados.')]:
 n['tag']=folder;obj['components'].append(n);obj['cards'].append(dict(dot='slate',title=n['label']+' · '+n['id'],items=['Carpeta: '+folder,'Función: '+role,'Entradas: '+ins,'Salidas: '+outs]))
obj['connections'] += [edge('runtime','config','leer / guardar'),edge('weights','detector','cargar')]
p.write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n')
# Measured readability repair: remove unused horizontal space (1260 ->1230px).
for slug in ('functional','code-graph'):
 p=OUT/(slug+'.json');obj=json.loads(p.read_text())
 for n in obj['components']:
  if n['pos'][0]>=1010:n['pos'][0]-=30
  elif n['pos'][0]>=680:n['pos'][0]-=15
 p.write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n')

# Keep the measured, passing functional placement chosen in visual review.
p=OUT/'functional.json';obj=json.loads(p.read_text())
for n in obj['components']:
 if n['id']=='setup':n['pos'][1]=150
p.write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n')
# The monitor aggregates CpuMonitor and runtime telemetry; evidence covers both.
p=OUT/'optimizations.json';obj=json.loads(p.read_text())
for n in obj['components']:
 if n['id']=='monitor':n['sources'].append(dict(path=r,line=1899,end_line=1990))
p.write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n')
# The architecture renderer does not display node.tag; show ownership directly
# in sublabels. Each matching contract card carries function and I/O in full.
for slug in ('software','vision','video','optimizations','functional','code-graph'):
 p=OUT/(slug+'.json');obj=json.loads(p.read_text())
 for n in obj['components']:n['sublabel']=n['tag']
 p.write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n')
