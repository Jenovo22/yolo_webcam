# Runtime C++ nativo

## Qué ejecuta el servicio

El proceso de operación es linux_cam_daemon, escrito en C++17. Carga los modelos ncnn directamente desde sus archivos param/bin; Flask, Ultralytics y PyTorch no forman parte del runtime de cámara. Las herramientas offline de entrenamiento, exportación, calibración y evaluación pueden seguir usando Python.

El default para bring-up nuevo es `models/best_map_ncnn_320x256`, FP32 con entrada 320×256 (el campo `image_size` sigue siendo 320); en Raspberry Pi 4 usa cuatro hilos y en host uno. Las configuraciones persistidas conservan su ruta y parámetros anteriores, así que una configuración existente de Pi debe guardarse con `inference_threads=4` para usar los cuatro núcleos. La captura parte de 30 FPS, la salida del dashboard se limita a 15 FPS, la inferencia continua a 5 FPS y el video de seguimiento usa 1.500 ms de retardo con buffer de hasta 32 MiB. El runtime acepta FP16 cuando el build ncnn anuncia un backend compatible; el build RISC-V scalar actual tiene `NCNN_ZFH=OFF` y lo rechaza. Acepta INT8 solo si el build incluye `NCNN_INT8` y el manifest cumple la validación de calibración. No se cambia el default FP32. La precisión no está validada y las mediciones de Lichee son puntuales, no FPS sostenidos. La cámara objetivo es USB/V4L2. Los archivos de vídeo locales no están implementados: `source_kind=video` devuelve HTTP 422.

## Compilar y ejecutar en PC Linux

Se necesita un compilador C++17 y una instalación de ncnn que CMake pueda encontrar. Si el árbol de build del host ya está configurado:

~~~bash
cmake --build .runtime/native-build/bridge-host -j2
./.runtime/native-build/bridge-host/linux_cam_daemon serve \
  --root "$PWD" \
  --model-dir "$PWD/models/best_map_ncnn_320x256" \
  --host 127.0.0.1 --port 3001
~~~

También se puede ejecutar native/run_daemon.sh; por defecto selecciona un binario que pase su prueba aislada de ncnn. Para una sesión sintética en PC se admite --synthetic; eso sirve para verificar el contrato de software y no sustituye una prueba con webcam.

Abra http://127.0.0.1:3001. Si no existe configuración guardada, aparece bring-up sin abrir la cámara ni cargar el modelo. Seleccione una cámara USB, pruébela y pulse «Guardar e iniciar».

La captura y la inferencia continua usan workers separados. El worker de inferencia consume una sola ranura del fotograma más reciente; si YOLO tarda, los fotogramas pendientes antiguos se sustituyen por el último, sin acumular una cola para inferencia. En modo manual, «Detectar ahora» analiza una copia de la captura más reciente y presenta su resultado anotado por separado, asociado a un ID de resultado; los IDs anteriores devuelven 404.

`fps` controla captura; `output_fps` limita la publicación y compresión del dashboard; `inference_fps` limita el inicio de inferencias continuas. En el modo `continuous` con seguimiento, `video_delay_ms` selecciona el retraso del video (0–3000 ms, default 1500). El buffer se limita a 32 MiB y 160 fotogramas, de modo que a resoluciones grandes puede entregar menos retardo. La captura continúa y la inferencia consume la ranura del frame más reciente, sin cola de trabajo acumulada. El dashboard y `/status` separan `preview_fps`, `captured_fps` (se conserva `fps` para clientes antiguos) e `inference_fps`, medido al completar inferencias. `/status` informa worker, secuencias/horas de captura e inferencia, latencia, carga del modelo, CPU por núcleo/hilo y tiempos separados de lectura V4L2 y codificación JPEG. Una configuración v1 antigua sin `inference_fps` hereda `fps`; un bring-up nuevo parte de captura 30, inferencia 5 y salida 15 FPS. En modo manual, `inference_fps` no aplica.

## Cambiar pesos sin conflicto de tamaño

El servidor lee `input_size`, `input_width` e `input_height` del manifest del
modelo seleccionado. Al guardar, sustituye un `image_size` anterior por el valor
del modelo; también normaliza ese dato al recuperar una configuración guardada
y al restablecer el bring-up. Cambiar entre 320, 640 y FastestV2 352 no requiere
corregir el tamaño manualmente. La captura USB mantiene ancho y alto propios.
El dashboard muestra la entrada como dato de solo lectura para ncnn y ofrece
los candidatos épocas 52 y 60 incluso antes de cargar el primer detector.

La adaptación requiere un directorio ncnn válido con manifest y archivos
param/bin compatibles. No convierte archivos `.pt`, no repara pesos dañados y
no sustituye la validación de precisión. Un modelo inválido se rechaza antes de
detener la configuración activa. Cuatro hilos permiten al backend paralelo de
Pi 4 utilizar los cuatro núcleos; la ocupación y la mejora dependen del modelo.

## Resultado de inferencia gris con vista previa correcta

Algunas cámaras UVC entregan MJPEG baseline sin segmentos DHT (tablas Huffman).
El navegador puede mostrar ese JPEG usando tablas predeterminadas, mientras
que el decodificador de píxeles empleado para inferencia necesita las tablas
explícitas. La captura directa conserva el JPEG y por sí sola no comprueba
la decodificación utilizada por el modelo.

El runtime completa las tablas predeterminadas ausentes antes de decodificar
el fotograma seleccionado. Conserva las tablas que la cámara sí proporciona
y los bytes originales del preview. Esta corrección se aplica tanto a la
inferencia continua como a la captura manual; no cambia pesos ni umbrales.
La comprobación local de compatibilidad no sustituye una nueva ejecución en
la Lichee ni valida precisión de detección.

La regresión local se reprodujo con un JPEG real de la cámara (320×240,
APP0 AVI1, sin DHT): el decodificador anterior devolvía todos los píxeles
con valor 128. Con la reparación recupera variaciones de intensidad y color.
La prueba nativa también comprueba igualdad píxel a píxel entre un JPEG
completo y su versión sin DHT reparada, conservación de tablas personalizadas
y rechazo de un segmento DHT truncado. La captura real queda fuera de Git.

Para ejecutar la regresión generada en PC, con ncnn ya instalado:

~~~bash
cmake -S native -B .runtime/native-build/test-mjpeg-host \
  -Dncnn_DIR="$PWD/.runtime/native-build/install-host/lib/cmake/ncnn" \
  -DLINUX_CAM_BUILD_TESTS=ON
cmake --build .runtime/native-build/test-mjpeg-host --target test_mjpeg_dht -j2
ctest --test-dir .runtime/native-build/test-mjpeg-host --output-on-failure
~~~

## Persistencia y seguridad

La configuración de versión 1 se guarda de forma atómica en .runtime/config.json, o en APP_STATE_DIR / --state-dir si se especifica. Factory reset guarda los valores predeterminados con configured=false, detiene y une los workers y conserva los modelos y medios.

La escucha predeterminada es loopback. Las operaciones de configuración requieren el token aleatorio de la página y una conexión local. Si se enlaza a una dirección no loopback, deben definirse DASHBOARD_USERNAME y DASHBOARD_PASSWORD; el acceso externo usa HTTP Basic y las mutaciones permanecen bloqueadas. Basic Auth sobre HTTP no cifra el tráfico.

/cameras enumera nodos y nombres mediante sysfs sin abrir /dev/video*. «Probar cámara» pausa al worker, obtiene una captura y trata de restaurar la configuración anterior. El reset no elimina la carpeta de modelos ni los vídeos.

## Vista mínima y selección del video

`--inference-only` selecciona la vista mínima y valores iniciales continuos
solo cuando no hay configuración guardada. Respeta el modo elegido en el
dashboard: en manual `/` muestra el dashboard para ofrecer Detectar ahora; en
continuo muestra el recuadro de video. `/control` siempre conserva las opciones.
El modo guardado
`stream_mode` prevalece sobre el valor inicial del perfil: `continuous` muestra
la cámara entre resultados y `inference` publica solo el frame realmente
analizado por YOLO. `draw_boxes` decide si se dibujan cajas; ocultarlas conserva
detecciones, alertas e historial, incluso en las capturas manuales.

En video continuo, la captura conserva una copia limpia y el worker de YOLO analiza el fotograma más reciente. La salida con seguimiento se toma del buffer acotado, y consulta el estado del tracker usando el timestamp del fotograma mostrado; nunca aplica una detección futura a una imagen anterior. El tracker requiere dos inferencias asociadas para confirmar una pista, asocia por clase/IoU/distancia/tamaño, suaviza la caja y estima velocidad. Las pistas confirmadas se sostienen hasta 1.200 ms de ausencia y el historial temporal se conserva hasta seis segundos. `TRACK` es una estimación sin optical flow ni nuevas inferencias, puede desviarse ante oclusiones/movimientos bruscos, y no modifica las detecciones ni alertas originales de YOLO. La confirmación y persistencia reducen parpadeo visual; no constituyen evidencia de menor tasa de falsos positivos o negativos.

Sin cajas activas o con `draw_boxes=false`, el JPEG MJPEG se pasa directamente
al cliente, evitando decode/encode. Los cuadros BGR o anotados se codifican una
vez para todos los clientes. Sin suscriptores se evita codificar la salida;
la inferencia sigue autónoma. Un fallo de codificación incrementa
`metrics.video_encode_errors` y no detiene la cámara ni el detector. Una
excepción C++ del worker de inferencia se informa sin terminar todo el daemon.
Los errores fatales nativos y el rendimiento físico necesitan diagnóstico en
la plataforma objetivo; estas medidas no garantizan recuperación de un driver.

El preset **YOLOv8 · cuchillos y pistolas · 320×256** selecciona
`models/best_map_ncnn_320x256` con ambas clases. `best.pt` no se carga directamente:
el daemon usa `.param`/`.bin` y manifest. `--model-dir` solo define el modelo
inicial; una configuración existente prevalece hasta guardar otro preset en
`/control`. FastestV2 COCO incluye knife, pero no pistol.

También está disponible en **Configuración y mantenimiento → Detector nativo**
el preset **YOLO-FastestV2 personalizado · cuchillo y pistola · 352×352 · candidato**.
Selecciona `models/yolofastestv2_knife_pistol_352_candidate`; `image_size` queda
en 352, mientras el ancho y alto de captura son ajustes independientes. La
segunda opción **candidato época 60** selecciona
`models/yolofastestv2_knife_pistol_352_candidate_epoch60`, también FP32, 352×352
y clases `knife`/`pistol`; no cambia el modelo predeterminado. Ambos candidatos
pasaron el probe nativo en CPU host, pero siguen pendientes de prueba en Pi y
evaluación etiquetada; elegirlos no demuestra exactitud del detector.

### Verificación y benchmarks del candidato en PC (2026-12-08)

Se compiló el daemon host, y el comando siguiente reportó `ok:true`, target
`host-cpu`, entrada 352×352, primera inferencia 7.8 ms y RSS 19.7 MiB:

```bash
.runtime/native-build/bridge-host/linux_cam_daemon probe \
  --model-dir "$PWD/models/yolofastestv2_knife_pistol_352_candidate" --threads 1
```
CTest pasó **6/6**. El smoke del dashboard confirmó el preset, modelo cargado,
clases, estado `streaming` y recepción de JPEG por `/video_feed`, con runtime
sintético.

El benchmark nativo del detector usó imagen negra sintética BGR 320×240, cinco
calentamientos y 100 medidas en cada una de tres repeticiones por ajuste. La
latencia mediana agregada fue 4.691 ms con un hilo, 4.632 ms con dos y 4.801 ms
con cuatro. Incluye preproceso, ncnn y decoder/NMS; excluye captura, JPEG y HTTP.
Para el flujo completo se conectó un consumidor MJPEG durante 60.19 s, con
fuente sintética 320×240, cajas habilitadas y captura/salida/inferencia
solicitadas a 60 FPS: se contaron 3,577 inferencias (59.4 FPS) y 2,376 frames
publicados (39.5 FPS); el proceso promedió 49.4% de un núcleo y RSS mediano fue
29.6 MiB. Son cifras del PC; no predicen el rendimiento de Pi ni incluyen una
cámara física.

La suite Python completa de esa sesión registró 36 aprobados y cinco fallos por
`cv2` ausente; excluyendo `tests/test_ncnn.py` pasaron 27 pruebas y 29 subtests.
No se instalaron paquetes para cambiar el entorno. `node --check
static/operation.js`, `git diff --check` y la validación JSON también pasaron.
El resumen y los datos por ejecución están en el [informe del benchmark PC](benchmarks/yolofastestv2-pc/summary.md).

### Raspberry Pi 4: compilar y seleccionar época 60

Desde el clone Git de la Raspberry y con ncnn ARM64 instalado, detén el servicio
anterior y ejecuta:

```bash
cd ~/yolo_webcam-actualizado
git switch main
git pull --ff-only origin main
cmake --build .runtime/native-build/bridge-rpi4 --target linux_cam_daemon -j3
.runtime/native-build/bridge-rpi4/linux_cam_daemon probe \
  --model-dir "$PWD/models/yolofastestv2_knife_pistol_352_candidate_epoch60" \
  --threads 4
native/run_daemon.sh --target rpi4 \
  --model-dir "$PWD/models/yolofastestv2_knife_pistol_352_candidate_epoch60" -- \
  --threads 4 --host 127.0.0.1 --port 3001
```

En el dashboard selecciona **candidato época 60**; el servidor fija 352 como tamaño
del modelo. Configura `inference_threads=4` y guarda. El perfil persistido en
`.runtime/config.json` prevalece sobre `--model-dir` y `--threads`; verifica
`model_path`, dimensiones 352×352 y `inference_threads=4` en `/status`. Los
envíos de configuración en el dashboard ahora se encolan FIFO; cada uno
conserva su snapshot del formulario y muestra su estado e historial.

El empaquetado no mide precisión ni rendimiento sostenido en Pi. Para atribuir
calidad hacen falta imágenes etiquetadas; para FPS, una medición en la placa con
la cámara real.

**Decoder y límites de validación.** El decoder C++ selecciona una sola clase
argmax por anchor antes del filtro y NMS por clase; upstream NMS multi-label
puede generar más de una clase por anchor. Esta diferencia está documentada y
no se ha comparado todavía numéricamente con una ejecución upstream. La
precisión/recall con positivos y negativos etiquetados, la captura USB real y
la compilación/medición en Raspberry Pi siguen pendientes. El candidato carga
y funciona en el host, pero no está validado para precisión.

```bash
native/run_daemon.sh --target rpi4 \
  --model-dir "$PWD/models/best_map_ncnn_320x256" -- \
  --host 127.0.0.1 --port 3001 --threads 4 --inference-only
```

En `/control`, configure modo de detección continuo, seleccione «Video mostrado»
y «Dibujar cajas», y guarde. `/status.settings` informa las opciones persistidas;
`stream.kind` identifica el modo efectivo, `stream.draw_boxes` la superposición,
y `metrics` distingue `captured_fps`, `preview_fps` e `inference_fps`.
El video solo analizado actualiza al ritmo real de inferencia, que puede ser
mucho menor al límite solicitado. El dashboard conserva un stream de imagen
activo si demora `/status`; reintenta cuando la imagen informa un error real.
La página mínima de continuo no consulta métricas ni abre SSE; el dashboard manual y `/control` sí mantienen estado y alertas.

Para Raspberry Pi 4 comenzar con el export 320×256, cámara 320×240, cuatro hilos, salida 15 FPS y JPEG 55; comparar 2/3/4 hilos en la placa antes de cambiar límites. Mida temperatura, CPU por núcleo e inferencia sostenida antes de aumentar carga o tamaño. Los targets RISC-V y sus binarios
empaquetados conservan su evidencia histórica; recompilar si se desean estos
controles allí. Consulte [migración Raspberry Pi](rpi4_migration.md) para los
límites de validación y los registros anteriores.

## Target Lichee: antecedente de reconstrucción

Los binarios `native/lib/c906*` y `native/lib/riscv64-scalar` se retiraron: correspondían a otra plataforma y no incluían los controles actuales. Se conservan toolchains y `native/build.sh` para reconstrucción explícita. El launcher solo puede elegir ejecutables que existan y pasen probe; no se distribuye garantía de compatibilidad RISC-V. La operación vigente es Pi 4/host. Consulte [limpieza](repository_cleanup.md).

## Medición pasiva del runtime en el dispositivo

### Verificación remota en Lichee RV Dock (2026-12-05)

Con autorización del usuario se accedió por SSH a la placa y se actualizó
`main` a `0e52ef3`. El modelo FP32 320×320 coincidió por SHA-256 con el PC.
El estado inicial mostró `detection_mode=manual`, inferencia continua en
`idle` y cero `frames_inferred`; la última solicitud manual sí había terminado
sin error. Se respaldó la configuración en
`.runtime/diagnostics/config.before-continuous.json`, se activó continuo vía
la API y se reinició el daemon `c906-novec` actualizado. Se conservaron cámara
320×240, captura 30 FPS, límite de inferencia 5 FPS, confianza 0,5 y un hilo.

Tras el cambio se observó avance de 37 a 40 y luego 63 inferencias, sin error;
las muestras de tiempo de análisis variaron entre 3,77 y 5,71 segundos.
Con esos mismos parámetros, el PC completó 1.535 inferencias y mantuvo
aproximadamente 5 FPS de análisis (límite configurado). Son observaciones de
esas sesiones, no una validación de rendimiento sostenido o precisión.

Se comparó exactamente un JPEG real de la placa, conservado fuera de Git,
con `benchmark --image`: PC y C906-novec devolvieron 2.100 anchors y ninguna
caja a confianza 0,5. Máximo knife: PC 0,0474228 / placa 0,0474223;
máximo pistol: PC 0,00184142 / placa 0,00184144. La comparación verifica
coherencia numérica en esa captura, sin convertir una detección vacía en
evidencia de precisión. El benchmark de placa coincidió con inferencia
continua activa y no debe usarse como medida aislada de latencia.

La ejecución confirmada corresponde a `c906-novec`: no acredita RVV,
el target vectorial ni FP16/INT8. Las pruebas de ciclo de vida y la evaluación
etiquetada permanecen pendientes. La conectividad SSH fue intermitente.

### Distinguir inferencia detenida de detecciones vacías

`state=running` confirma captura, pero el estado del modelo está en
`inference.state` y sus errores en `last_error`. En continuo,
`metrics.frames_inferred` debe aumentar entre dos consultas a `/status`;
en manual aumenta la actividad de `manual` al pulsar Detectar ahora.
El video limpio no incluye las cajas del último resultado.

Para comparar exactamente un fotograma entre PC y placa, `benchmark --image`
ahora comparte la reparación DHT de la cámara y reporta `diagnostics.anchors`,
`max_class_score` por clase y `anchors_above_threshold`. Una inferencia válida
puede tener cero detecciones si ninguna confianza supera el umbral.

~~~bash
./.runtime/native-build/bridge-host/linux_cam_daemon benchmark \
  --model-dir "$PWD/models/best_map_ncnn_320" \
  --image /tmp/cam-video0-check/scene-00000.jpg \
  --threads 1 --conf 0.5 --runs 3 --warmup 1
~~~

Registro local del 5 de diciembre de 2026: el daemon host con cámara USB real,
FP32 320×320, confianza 0,5 y un hilo completó 2.577 inferencias sin errores
(muestra puntual: 27,8 FPS de inferencia, 19,3 ms). Se usó un directorio de
estado aislado; la configuración habitual no se modificó. La captura previa
de la lámpara produjo 2.100 anchors y ninguna caja: con el decoder nativo,
los máximos fueron 0,001629 para knife y 0,005457 para pistol. Al comparar
los mismos píxeles decodificados con OpenCV, ncnn y best.pt coincidieron
con rtol=1e-3 y atol=1e-3. Esto verifica ejecución y paridad sobre esa escena;
no acredita detecciones positivas, precisión ni funcionamiento de la placa.

Con el daemon ya iniciado localmente en el dispositivo, ejecute el sampler desde la raíz del repo. No lanza ni detiene procesos, no cambia configuración y solo consulta GET /status, /proc, free -b (con fallback a /proc/meminfo) y sensores térmicos de sysfs. Acepta solo loopback y produce CSV más resumen JSON:

~~~bash
python3 native/measure_runtime.py \
  --url http://127.0.0.1:3001 \
  --duration 180 --interval 1 \
  --output-dir .runtime/measurements
~~~

Si hay más de un daemon y la autodetección no puede elegir uno, indique su PID:

~~~bash
python3 native/measure_runtime.py --pid 1234 --duration 180 --interval 1
~~~

El resumen agrega mínimo, media, p95 y máximo para FPS, tiempo y latencia de inferencia, CPU de un núcleo, RSS, RAM disponible y temperatura. `/status.instrumentation.cpu_detail` añade carga del sistema por núcleo y CPU individual por TID; `last_cpu` es solo el último núcleo observado y no una atribución del uso total del hilo, pues puede migrar. `metrics.camera_read_ms` incluye el bloqueo/lectura V4L2, mientras `metrics.video_encode_ms` mide exclusivamente llamadas de codificación JPEG. Describe únicamente esa ejecución y esa máquina; no se ha generado aquí una medición de Lichee.

## Comparación local FP32/FP16 o FP32/INT8

El runner verifica dimensiones 320 × 320, hashes de los archivos ncnn y que ambos manifests compartan source_pt_sha256 antes de ejecutar el binario C++ existente. El benchmark sintético negro sirve solo para tiempo/RSS y acuerdo entre salidas. Precisión/recall requiere --images con imágenes y --labels con etiquetas YOLO correspondientes:

~~~bash
python3 native/compare_models.py \
  --model-dir-fp32 models/best_map_ncnn_320 \
  --model-dir-candidate models/best_map_ncnn_320_fp16 \
  --daemon .runtime/native-build/bridge-host/linux_cam_daemon \
  --images /ruta/dataset/images --labels /ruta/dataset/labels \
  --runs 3 --warmup 1 --output .runtime/native-build/ab-fp16.json
~~~

Sin dataset, omita --images y --labels; entonces se mide un frame negro sintético y no se informan métricas de calidad. Con etiquetas se reporta precisión/recall/F1 a confianza fija e IoU 0,50; no es COCO mAP. El resultado de host no predice la Lichee ni requiere detener o reconfigurar el servicio actual.

En la comparación host ya registrada (40 inferencias medidas, 5 calentamientos, un hilo, frame negro 320×240), FP32 obtuvo mediana 18,10 ms y RSS 68.496 kB; FP16, 18,57 ms y 67.044 kB. En ese host FP16 fue ~2,6 % más lento y redujo el .bin de 12.049.608 a 6.048.328 bytes (~49,8 %). Coinciden en el hash de origen 1bd459…; ambos dieron cero detecciones sobre el frame negro. No es evaluación de exactitud ni resultado de la placa. La comparación numérica sintética contra FP32 tampoco pasó tolerancia estricta para FP16 (error absoluto máx. 0,600708; medio 0,01470), por lo que hace falta un conjunto etiquetado antes de elegirlo.

INT8 queda como optimización secundaria. No hay artefacto calibrado del proyecto: el calibrador requiere al menos 30 imágenes representativas y recomienda 300 o más para estimar rangos de activación; las etiquetas no son necesarias para esa estimación. La evaluación etiquetada sí se necesita para medir calidad. Para calibrar localmente use ncnn_tools.py calibrate como se indica en [herramientas ncnn](ncnn_c906.md). No se creó ni se da por probado un modelo INT8.

## Interacción operativa

La [guía de interacción](user_interaction.md) y el [diagrama del usuario](diagrams/user-interaction.html)
muestran las acciones y respuestas de `/control`. `static/operation.js` separa
los valores en edición del estado activo de `/status`; los campos de seguimiento
responden inmediatamente a la selección. Con captura activa, el navegador abre
`/video_feed` sin esperar un JPEG previo: el servidor solo publica con suscriptor.
La regresión [Chrome](../tests/test_dashboard_browser.cjs) recorre guardados,
continuo→manual→JPEG puntual→seguimiento y reset con estado aislado y fuente sintética.
