# Arquitectura de Linux Cam

El proceso operativo es `linux_cam_daemon`, C++17 enlazado con ncnn. Raspberry Pi 4 ARM64 y PC comparten código de cámara, inferencia y servidor HTTP. [Los diagramas interactivos](diagrams/README.md) permiten explorar los mismos componentes y flujos descritos aquí.

## Componentes y propiedad de los datos

| Componente | Código | Responsabilidad y propiedad |
|---|---|---|
| CLI | `native/daemon/main.cpp` | Comandos, señales y creación del controlador/servidor |
| Controlador | `runtime.cpp/.hpp` | Configuración, validaciones, ciclo de vida y workers |
| Captura | `v4l2_camera.cpp/.hpp` | Dispositivo V4L2 y copia propia de cada frame antes de devolver el mmap al driver |
| Modelo | `detector.cpp/.hpp` | Manifest/integridad, ncnn, pools de memoria, preprocesado, NMS, anotación y JPEG |
| Decoder alternativo | `yolofastestv2.cpp` | Preprocesado/heads específicos de FastestV2; no reutiliza la cabeza YOLOv8 |
| Tracker | `tracker.cpp/.hpp` | Pistas y snapshots temporales asociados a secuencia/timestamp de captura |
| Telemetría | `cpu_monitor.cpp/.hpp` | Deltas por CPU de sistema y por hilo del proceso en `/proc` |
| Transporte | `http_server.cpp/.hpp` | Peticiones HTTP, stream multipart MJPEG y eventos SSE |
| Interfaz | `templates/index.html`, `static/operation.js`, `static/mutation_queue.js`, `static/alerts.js` | Configuración, estado, cámara, historial y aviso sonoro autorizado por el usuario |

El [diagrama de interacción del usuario](diagrams/user-interaction.html) presenta estos mecanismos desde las acciones de la persona operadora; la [guía de interacción](user_interaction.md) detalla sus entradas, respuestas y errores.

## Tres recorridos de operación

**Manual:** la captura entrega preview limpio. `POST /detect` copia el frame más reciente y devuelve un ID; un trabajo independiente carga/ejecuta el modelo y publica el JPEG anotado de esa captura. Solo existe una solicitud activa. Un resultado anterior no se dibuja sobre la cámara en vivo.

**Continuo con seguimiento:** captura y análisis trabajan por separado. La captura actualiza una ranura de capacidad uno para YOLO y, con clientes, conserva frames para una vista retrasada. La inferencia consume el último disponible, actualiza detecciones/eventos originales y snapshots del tracker. Al publicar un frame retrasado, el tracker consulta el snapshot a su timestamp o anterior. Se confirma una pista tras dos inferencias asociadas, se suaviza la caja y se estima velocidad entre resultados; no hay optical flow ni nueva inferencia en esos frames.

**Solo analizados:** el stream publica cada frame procesado con sus detecciones. Su cadencia corresponde a la inferencia real y no al FPS de cámara; el retardo de vista no se aplica.

## Límites y sincronización

La ranura de inferencia evita una cola creciente. El buffer de vista tiene límites de 32 MiB y 160 frames, y retardo configurable de 0–3000 ms (1500 por defecto). El tracker conserva historia hasta seis segundos/512 snapshots y hasta 64 pistas; las confirmadas expiran tras 1200 ms sin coincidencia. El límite de memoria puede impedir acumular el retardo solicitado con fuentes grandes; no debe considerarse una garantía de retardo efectivo.

Los mutex de frame, detector, tracker y estado protegen sus datos; el detector serializa el uso de pools compartidos. Las condiciones despiertan consumidores al llegar frames/eventos. La reconfiguración y el reset detienen y unen los workers antes de sustituir ajustes o liberar recursos. Las respuestas tardías se descartan usando la generación del runtime.

## Modelo y geometría

El perfil nuevo usa `models/best_map_ncnn_320x256`, tensor 1×3×256×320, FP32 y clases originales knife/pistol. YOLOv8 recibe RGB, letterbox 114 y normalización 1/255; el postprocesado resta padding/escala, aplica umbral y NMS por clase y devuelve coordenadas a la imagen fuente. MJPEG UVC sin DHT se completa antes de decodificar, preservando los bytes originales de preview.

Los manifests fijan dimensiones, blobs, clases y hashes. Al cargar, guardar y restablecer, el controlador normaliza `image_size` desde el manifest: el valor anterior de otro preset no impide cambiar pesos compatibles. Los candidatos FastestV2 propios épocas 52/60 son 352×352 FP32 y declaran knife/pistol, con precisión etiquetada pendiente. Cambiar resolución requiere un export compatible, no editar solo un campo de UI. FastestV2 usa su propia preparación BGR y decoder; los pesos COCO públicos no contienen pistol. FP16 requiere soporte del build e INT8 un modelo realmente calibrado; activar una opción no cuantiza pesos.

## Salida, eventos y métricas

Una salida JPEG se comparte entre clientes. Sin cajas se reenvía MJPEG comprimido; con cajas se decodifica/anota/codifica el frame seleccionado. Sin clientes se evita codificar preview. Por eso el dashboard conecta `/video_feed` cuando la captura está activa, sin esperar que exista un JPEG publicado: esperar ambas condiciones produciría un bloqueo de inicio. `output_fps` limita publicación, `fps` la captura e `inference_fps` los inicios de análisis. Una lectura V4L2 puede esperar al dispositivo: `camera_read_ms` no equivale a CPU consumida. `video_encode_ms` mide JPEG separado. CPU por núcleo describe el sistema; CPU por TID describe el proceso y no se atribuye al último núcleo observado porque el scheduler puede migrarlo.

Las alertas e historial reflejan detecciones originales de YOLO. El filtro temporal mejora estabilidad visual; no acredita reducción de falsos positivos/negativos. SSE mantiene un buffer de eventos acotado con replay marcado, sin sonido para historial reproducido.

## Configuración, seguridad y persistencia

Sin configuración se permanece en `needs_setup` sin abrir cámara/modelo. La configuración validada se guarda atómicamente en `.runtime/config.json`; un archivo existente conserva valores previos. El frontend conserva un snapshot por envío y procesa las mutaciones mediante `ConfigMutationQueue`; el controlador serializa guardar/reset/probar con `operation_mutex_`. La prueba de cámara coordina exclusión con los workers. Factory reset conserva pesos y vuelve a bring-up.

Loopback es el acceso inicial; las mutaciones requieren token de página y peer local. Un bind externo exige credenciales HTTP Basic y bloquea mutaciones remotas. Para operar desde un PC se recomienda un túnel SSH a loopback; HTTP Basic por sí solo no cifra tráfico.

`--inference-only` solo elige valores iniciales y la presentación mínima para
continuo. Respeta el modo persistido; en manual la ruta `/` presenta el dashboard
para que sean accesibles el botón y el resultado de captura. `/control` permanece
completo en ambos modos. Los campos de seguimiento se muestran según la selección
que el usuario está editando; `/status` describe la configuración activa, sin
revertir esa edición en cada consulta.

Las decisiones anteriores se implementan en [runtime.cpp](../native/daemon/runtime.cpp)
(`load_config`, `configure`, `handle`, `capture_loop`) y
[operation.js](../static/operation.js) (`updateModeControls`, `update`, `mutate`);
la cola del navegador está en [mutation_queue.js](../static/mutation_queue.js).

## Evidencia y lectura adicional

[Runtime y comandos](native_runtime.md), [mapa de código](code_map.md), [optimización](rpi4_custom_performance.md), [limpieza](repository_cleanup.md) y [matriz](verification_matrix.md) distinguen implementación, pruebas host y observaciones físicas. Los registros Lichee y del pipeline Python son históricos; no describen automáticamente el rendimiento Pi 4.
