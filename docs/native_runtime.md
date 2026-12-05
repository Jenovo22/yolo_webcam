# Runtime C++ nativo

## Qué ejecuta el servicio

El proceso de operación es linux_cam_daemon, escrito en C++17. Carga los modelos ncnn directamente desde sus archivos param/bin; Flask, Ultralytics y PyTorch no forman parte del runtime de cámara. Las herramientas offline de entrenamiento, exportación, calibración y evaluación pueden seguir usando Python.

El default es models/best_map_ncnn_320, FP32 320 × 320 y un hilo. El runtime acepta FP16 cuando el build ncnn anuncia un backend compatible; el build RISC-V scalar actual tiene NCNN_ZFH=OFF y lo rechaza. Acepta INT8 solo si el build incluye NCNN_INT8 y el manifest cumple la validación de calibración. No se cambia el default FP32. No se afirma precisión validada ni rendimiento en Lichee. La cámara objetivo es USB/V4L2. Los archivos de vídeo locales no están implementados: source_kind=video devuelve HTTP 422.

## Compilar y ejecutar en PC Linux

Se necesita un compilador C++17 y una instalación de ncnn que CMake pueda encontrar. Si el árbol de build del host ya está configurado:

~~~bash
cmake --build .runtime/native-build/bridge-host -j2
./.runtime/native-build/bridge-host/linux_cam_daemon serve \
  --root "$PWD" \
  --model-dir "$PWD/models/best_map_ncnn_320" \
  --host 127.0.0.1 --port 3001
~~~

También se puede ejecutar native/run_daemon.sh; por defecto selecciona un binario que pase su prueba aislada de ncnn. Para una sesión sintética en PC se admite --synthetic; eso sirve para verificar el contrato de software y no sustituye una prueba con webcam.

Abra http://127.0.0.1:3001. Si no existe configuración guardada, aparece bring-up sin abrir la cámara ni cargar el modelo. Seleccione una cámara USB, pruébela y pulse «Guardar e iniciar».

La captura publica una vista previa JPEG limpia en su propio hilo. En modo manual, «Detectar ahora» toma el fotograma más reciente, carga el modelo al primer uso y publica el resultado anotado con un ID; IDs anteriores devuelven 404. En modo continuo, un worker independiente consume una sola ranura del fotograma más reciente. Si la inferencia tarda, reemplaza la entrada pendiente con el último frame y descarta los antiguos; no crea una cola atrasada ni dibuja cajas anteriores sobre el preview.

fps controla captura/vista previa e inference_fps limita el inicio de inferencias continuas. El dashboard y /status separan preview_fps, captured_fps (se conserva fps para clientes antiguos) e inference_fps, que es el rendimiento real medido. /status informa también estado de worker, frame y fecha de la última inferencia, si corresponde al frame de preview actual, latencia de inferencia y si el modelo se cargó. Una configuración v1 antigua sin inference_fps hereda su fps; una configuración nueva parte de 5/5 FPS. En modo manual, inference_fps no aplica.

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

## Vista de inferencia únicamente

El perfil optativo `--inference-only` muestra en `/` un solo recuadro de video
con el fotograma que acaba de analizarse y las cajas de sus detecciones.
La captura no publica un segundo stream sin analizar. El worker usa siempre
la captura más reciente disponible, analiza y publica su propio resultado;
la frecuencia visible depende de la duración real de cada inferencia.
Un análisis de cinco segundos actualiza la imagen aproximadamente cada cinco
segundos, aunque la cámara capture más rápido.

~~~bash
native/run_daemon.sh --target c906-novec -- \
  --host 127.0.0.1 --port 3001 --inference-only
~~~

La página mínima no consulta métricas ni abre SSE; solo mantiene el stream
MJPEG y reintenta si se corta. Se evita anotar y codificar cuando no hay
clientes del stream. Cámara e inferencia siguen operando de forma autónoma.
El modo continuo se impone al cargar el perfil; la API rechaza elegir manual
mientras esté activo. `/control` conserva el dashboard y permite completar
bring-up, cambiar configuración o restablecerla. `/status` conserva métricas
para diagnóstico, incluyendo `stream.kind`, `frames_published` y `jpeg_encodes`.

Para la Lichee se configura confianza mínima **0,3**, entrada del modelo
**320×320**, cámara **320×240 a 5 FPS**, un hilo y JPEG 55. El límite de
inferencia es 5 FPS; es un máximo solicitado, no una promesa de rendimiento.
Las cajas solo aparecen si el modelo supera la confianza configurada.
El arranque sin `--inference-only` conserva la interfaz completa y su preview.

## Target y probes en Lichee RV Dock

El build escalar RISC-V requiere el toolchain Linux glibc de Xuantie en RISCV_ROOT_PATH y el árbol de build .runtime/native-build/bridge-riscv64-scalar. El target scalar se compiló en el PC con el toolchain local extraído en .runtime/native-build/toolchain/Xuantie-900-gcc-linux-6.6.0-glibc-x86_64-V3.2.0:

~~~bash
RISCV_ROOT_PATH="$PWD/.runtime/native-build/toolchain/Xuantie-900-gcc-linux-6.6.0-glibc-x86_64-V3.2.0" \
  cmake --build .runtime/native-build/bridge-riscv64-scalar -j2
~~~

Ese binario se compiló en el PC; no se ejecutó en una Lichee. native/run_daemon.sh mantiene por defecto el fallback automático c906 → c906-novec → scalar. Se puede solicitar una variante y el lanzador abortará si el binario falta o el probe falla, sin cambiar a otro target:

~~~bash
native/run_daemon.sh --target auto
native/run_daemon.sh --target scalar
native/run_daemon.sh --target c906-novec
~~~

Para explorar el soporte del target elegido, ejecute localmente en la placa el probe aislado:

~~~bash
native/lib/c906/linux_cam_daemon probe-isa \
  --model-dir "$PWD/models/best_map_ncnn_320"
native/lib/c906/linux_cam_daemon probe \
  --model-dir "$PWD/models/best_map_ncnn_320"
native/lib/c906/linux_cam_daemon benchmark \
  --model-dir "$PWD/models/best_map_ncnn_320" --runs 10 --warmup 2
~~~

No interprete que seleccionar o cargar el binario c906 demuestra soporte RVV/XTheadVector. Antes de afirmar soporte vectorial inspeccione isa_probes.xtheadvector.ok y model_probe.ok; con FP16 revise también zfh.ok. Un fallo de ISA/modelo no debe reportarse como aceleración. El C906 ya había terminado previamente con Illegal instruction; no se presume que la prueba actual pase. La compilación y las mediciones en host no prueban captura USB, estabilidad, precisión, ISA RVV 0.7.1, aceleración vectorial ni consumo sostenido en la Lichee.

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
native/lib/c906-novec/linux_cam_daemon benchmark \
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

El resumen agrega mínimo, media, p95 y máximo para FPS, tiempo y latencia de inferencia, CPU de un núcleo, RSS, RAM disponible y temperatura. Describe únicamente esa ejecución y esa máquina; no se ha generado aquí una medición de Lichee.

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

INT8 queda como optimización secundaria. No hay artefacto calibrado del proyecto: el calibrador requiere al menos 30 imágenes representativas y recomienda 300 o más para estimar rangos de activación; las etiquetas no son necesarias para esa estimación. La evaluación etiquetada sí se necesita para medir calidad. Para calibrar localmente use ncnn_tools.py calibrate como se indica en ncnn_c906.md. No se creó ni se da por probado un modelo INT8.
