# De dónde salen las métricas del dashboard

Este documento describe el código C++ y JavaScript presente en el árbol de trabajo del 6 de diciembre de 2026. Los números son observaciones del proceso y del kernel en la máquina donde corre el daemon. Los límites configurados no son mediciones. No se usa PyTorch Profiler, Valgrind ni SystemTap para producir las tarjetas del dashboard.

## Recorrido de una medida

```mermaid
flowchart LR
    CAM["V4L2 y reloj monotónico"] --> WORK["Workers de captura e inferencia"]
    WORK --> STATE["SharedState: últimos tiempos y contadores"]
    PROC["Kernel: /proc y /sys"] --> MON["instrumentation_json y CpuMonitor"]
    STATE --> STATUS["GET /status: JSON"]
    MON --> STATUS
    STATUS --> JS["static/operation.js: update"]
    JS --> UI["Tarjetas, barras, hilos y detalle JSON"]
```

1. Los workers miden intervalos con `std::chrono::steady_clock`, que no depende de cambios en la hora del sistema. Guardan el último valor y los contadores en `SharedState`, bajo mutex.
2. Al solicitar `/status`, `RuntimeController::status_json` obtiene la instrumentación y serializa esos valores. La telemetría de CPU y red toma una nueva muestra en esa llamada; no tiene un worker periódico propio ni una caché de un segundo.
3. `static/operation.js::update` hace `fetch('/status')`, actualiza la interfaz y programa otra consulta **2500 ms después de terminar**. El intervalo real incluye tiempo de red/procesamiento y puede ser mayor; hay timeout de 15 segundos. Varios clientes o scripts consultando `/status` alteran el intervalo compartido de muestreo CPU/red.
4. El video llega por otra conexión, `/video_feed`, y las alertas por `/events`. Una consulta de métricas no mide el tiempo de transporte/renderizado del video en el navegador.

Fuentes: [estado compartido](../native/daemon/http_server.hpp), [productores y serialización](../native/daemon/runtime.cpp), [monitor CPU](../native/daemon/cpu_monitor.cpp), [consumidor del dashboard](../static/operation.js). En el árbol revisado, `capture_loop` empieza aproximadamente en runtime.cpp:835, `inference_loop` en :1077, `manual_job` en :1712, `instrumentation_json` en :1909 y `status_json` en :2002. Los símbolos son la referencia estable si cambian las líneas.

## De la tarjeta visible a la clave JSON

Los rótulos dinámicos siguientes son los que deja `showManual` después de recibir estado; el HTML inicial contiene etiquetas de espera que pueden diferir antes de esa primera actualización.

| Tarjeta / panel visible | Dato que toma `operation.js` |
|---|---|
| FPS vista publicada | `metrics.preview_fps` y fallback documentado abajo |
| FPS inferencia real | `metrics.inference_fps`; «—» en manual |
| Procesamiento del análisis | `metrics.processing_ms`; en manual «Análisis de captura» usa `manual.inference_ms` |
| Ciclo de captura y salida | `metrics.latency_ms`; en manual «Total de la solicitud» usa `manual.total_ms` |
| Lectura de cámara | `metrics.camera_read_ms` |
| Codificación JPEG · vista previa | `metrics.video_encode_ms` |
| Inferencias completadas / Fotogramas de vista previa | `metrics.frames_processed`, con significado dependiente del modo |
| CPU del proceso | `instrumentation.process_cpu_percent_one_core` |
| Memoria RSS | `instrumentation.process_rss_bytes / 1048576` |
| Carga por núcleo | `instrumentation.cpu_detail.cores[].system_usage_percent` |
| Uso por hilo | `instrumentation.cpu_detail.threads[]`, ordenados por uso CPU |
| Detalle de instrumentación | Objeto `instrumentation` completo, formateado como JSON |
| Estado de fuente/modelo, dimensiones y antigüedad | `state`, `source_status`, `backend`, `dimensions`, marcas de captura e inferencia |

## FPS y contadores

Las fórmulas usan segundos para FPS y milisegundos para tiempos. Son valores del último intervalo, sin promedio móvil ni cálculo de p95 en el servicio.

| Clave JSON de `/status` | Productor y cálculo | Qué muestra / límites |
|---|---|---|
| `metrics.captured_fps` y alias `metrics.fps` | `capture_loop`: `1 / (fin_ciclo_actual − fin_ciclo_anterior)` | Cadencia instantánea del worker de captura. Incluye en el intervalo el descanso de regulación del ciclo anterior y el trabajo de captura/publicación. No cuenta paquetes USB ni frames internos descartados por el driver. |
| `metrics.preview_fps` | En continuo/manual: `1 / (captura_actual_al_publicar − captura_en_publicación_anterior)`; primer valor 0. En solo analizados: adopta el FPS de inferencias completadas cuando publica JPEG | Cadencia del productor de imágenes compartidas, no frames realmente pintados por el navegador. Puede conservar el último valor durante ausencia de clientes en preview continuo. |
| `metrics.inference_fps` | `inference_loop`: `1 / (fin_inferencia_actual − fin_inferencia_anterior)`; primera finalización 0 | Ritmo de resultados completados, incluye separación configurada entre análisis; no es simplemente `1000 / processing_ms`. En manual la tarjeta muestra «—». |
| `metrics.frames_captured` | Se incrementa una vez por lectura exitosa en `capture_loop` | Capturas entregadas al proceso; no equivale a inferencias ni a frames enviados a todos los clientes. |
| `metrics.frames_inferred` | Se incrementa después de una inferencia continua exitosa | No incluye el resultado manual en la implementación actual. |
| `metrics.frames_processed` | En continuo aumenta tras cada inferencia exitosa; en manual aumenta con cada captura de preview | La tarjeta cambia de significado según modo: «Inferencias completadas» o «Fotogramas de vista previa». No usarla para contar solicitudes manuales. |
| `metrics.frames_published` | Aumenta cuando se reemplaza el JPEG compartido con una nueva salida | Una publicación puede llegar a varios clientes; no cuenta transmisiones por cliente. |
| `metrics.jpeg_encodes` | Aumenta al publicar una salida codificada por el daemon | MJPEG limpio reenviado no requiere codificación adicional. Es contador de publicaciones codificadas; no es un contador exhaustivo de todos los intentos ni del JPEG manual. |
| `metrics.video_encode_errors` | Aumenta ante fallos de codificación de preview o del stream solo analizado | No acredita recuperación de fallos fatales ni cuenta errores de todas las herramientas offline. |
| `metrics.mjpeg_clients` | `HttpServer::handle_mjpeg` incrementa al entrar y un guard decrementa al salir | Suscriptores del proceso, no personas distintas. Cero clientes permite evitar trabajo de preview. |

**Lectura de la tarjeta FPS:** `operation.js::update` toma primero `preview_fps`, luego `captured_fps` y luego `fps` solo si falta el anterior. Un cero válido no activa el fallback. La tarjeta se rotula «FPS vista publicada». Para separar captura y publicación, consultar las dos claves del JSON.

**Límites configurados:** `settings.fps` regula cámara/captura; `settings.output_fps` limita preview continuo/manual; `settings.inference_fps` separa inicios de análisis continuo. No son FPS alcanzados. El modo solo analizado publica al completar inferencia y no pasa por el regulador de `output_fps` del worker de preview.

## Tiempos y latencias

| Clave | Inicio → fin, productor | Incluye / excluye |
|---|---|---|
| `metrics.camera_read_ms` | Antes → después de `Camera::read`, `capture_loop` | Incluye bloqueo `poll`, dequeue/copia y, en YUYV, conversión BGR dentro de read. No representa CPU pura ni solo exposición de cámara. Un MJPEG puede permanecer comprimido. |
| `metrics.video_encode_ms` | Suma de intervalos que rodean llamadas `encode_bgr_jpeg` durante ese ciclo de preview | Solo compresión JPEG de ese worker; excluye decode/anotación, kernel/red/navegador. Se guarda 0 si ese ciclo no codificó: MJPEG passthrough, salida no vencida, sin clientes o perfil solo analizado. No mide el JPEG realizado en `inference_loop` ni en `manual_job`. |
| `metrics.latency_ms` | Antes de `camera.read` → fin del trabajo del ciclo de captura | Incluye espera V4L2 y trabajo de preview que efectivamente se realizó; excluye el `sleep_until` posterior, inferencia concurrente, tiempo acumulado del buffer y red/renderizado. No es latencia extremo a extremo. |
| `metrics.processing_ms` | `processing_start` tras seleccionar una captura → `completed`, `inference_loop` | Incluye materializar BGR desde MJPEG, esperar/usar mutex de detector, preprocesar, ejecutar ncnn y postprocesar. En solo analizados con clientes incluye además anotación/JPEG. Excluye carga inicial de modelo, espera de límite FPS, actualización de tracker y emisión de eventos posteriores a `completed`. |
| `metrics.inference_latency_ms` | Timestamp monotónico de captura seleccionada → mismo `completed` | Añade edad de la captura a procesamiento; no incluye retardo de presentación ni transporte. En error de decode el código guarda el tiempo de procesamiento de ese error, por lo que se debe mirar `inference.state`/`last_error`. |
| `manual.inference_ms` | Justo antes → después de `Detector::infer_bgr`, `manual_job` | Incluye preproceso/ncnn/postproceso del detector; excluye decode previo, carga del modelo y anotación/JPEG posterior. No es idéntico al alcance de `metrics.processing_ms` continuo. |
| `manual.model_load_ms` | Alrededor de `Detector::load` solo si no había modelo cargado | Carga inicial; 0 para modelo reutilizado. Publicado por `manual_json` al completar. |
| `manual.total_ms` | Entrada al worker manual → JPEG listo | Incluye decode, posibles esperas/carga, inferencia, anotación/JPEG. Excluye tiempo desde clic hasta arrancar el worker, envío HTTP y renderizado del navegador. |

En modo manual, `showManual` reemplaza las tarjetas de procesamiento y total con `manual.inference_ms` y `manual.total_ms`. Antes de un resultado completo muestran «—». En continuo, la tarjeta «Ciclo de captura y salida» muestra `metrics.latency_ms`, cuyo alcance exacto es el de esta tabla; el rótulo no implica que todo el intervalo sea CPU de JPEG.

`Detector::infer_bgr` puede aportar `InferenceDiagnostics` con `preprocess_ms`, `network_ms` y `postprocess_ms` en benchmarks de CLI. **Esas etapas no se exponen como tarjetas del dashboard actual**. El benchmark aislado y el servicio con cámara son mediciones diferentes.

## CPU: tres ámbitos distintos

| Clave bajo `instrumentation` | Fuente y fórmula | Unidades y límites |
|---|---|---|
| `process_cpu_percent_one_core` | `runtime.cpp::read_proc_ticks` lee `/proc/self/stat`, campos utime+stime. `instrumentation_json`: `100 × Δticks / sysconf(_SC_CLK_TCK) / Δsteady_seconds` | % de un núcleo para todo el proceso; puede exceder 100. 291% equivale a 2,91 núcleos ocupados en promedio durante ese intervalo, no identifica cuáles. Primera muestra 0. |
| `cpu_interval_seconds` | Diferencia entre dos llamadas a `instrumentation_json` | Segundos del intervalo del total del proceso; no periodo fijo ni edad de video. |
| `cpu_detail.cores[].system_usage_percent` | `CpuMonitor::read_system` lee filas `cpuN` de `/proc/stat`; total=user+nice+system+idle+iowait+irq+softirq+steal. `100 × (Δtotal−Δidle−Δiowait) / Δtotal` | 0–100% por CPU lógico de todo el sistema. Incluye otros procesos; guest ya está contado en user/nice. Primera muestra o contador reiniciado: null. |
| `cpu_detail.cores[].iowait_percent` | `100 × Δiowait / Δtotal` | % por CPU lógico; se reporta aparte y se excluye de busy. Está en el JSON; la barra principal muestra busy. |
| `cpu_detail.threads[].cpu_percent_one_core` | `/proc/self/task/<TID>/stat`, utime+stime; misma conversión ticks/Hz/tiempo. El código limita salida a 100 por hilo | % de un núcleo por hilo del proceso. TID nuevo: null hasta siguiente muestra. Los hilos que finalizan pueden desaparecer entre lecturas. |
| `cpu_detail.threads[].last_cpu` | Campo processor (39) de stat de ese hilo | Índice del último CPU observado. **No atribuye su porcentaje total a ese núcleo**, pues el scheduler puede migrar el hilo. |
| `cpu_detail.sample_interval_seconds` | Diferencia de `steady_clock` entre llamadas a `CpuMonitor::snapshot_json` | Intervalo del monitor por núcleo/hilo, muy próximo pero no idéntico al del total de proceso. |

La etiqueta visual «promedio del último intervalo» describe el cálculo entre consultas: el código no conserva una ventana de varios intervalos. El muestreo es serializado por `instrumentation_mutex_`; la carga de las propias peticiones HTTP y del monitor contribuye al consumo del proceso. No se atribuye CPU exacta del proceso por núcleo mediante estos contadores.

Fuente: [cpu_monitor.cpp](../native/daemon/cpu_monitor.cpp), en particular `read_system`, `parse_thread`, `read_threads`, `snapshot_json`. El muestreo actual no tiene cache: llamadas muy cercanas pueden producir intervalos pequeños y valores ruidosos.

## RAM, red, puertos y periféricos

| Clave bajo `instrumentation` | Fuente/productor | Interpretación |
|---|---|---|
| `process_rss_bytes` | `read_rss_kb` en [isa_probe.cpp](../native/daemon/isa_probe.cpp) lee `VmRSS` en `/proc/self/status`; multiplica por 1024 | RAM residente del daemon. UI divide por 1048576 para MiB. No es RAM total usada por Linux, pico de memoria ni suma explícita de buffers del driver. Si no se lee devuelve 0. |
| `system_available_bytes` | `/proc/meminfo`, `MemAvailable` ×1024 | RAM estimada disponible del sistema; cero si no se obtuvo. Se ve en detalle JSON, no en la tarjeta RSS. |
| `network.rx_bytes_total`, `tx_bytes_total` | `network_bytes` suma columnas RX/TX de **todas** las interfaces de `/proc/net/dev`, incluido loopback | Contadores acumulados de interfaces visibles en el namespace, no bytes exclusivos del daemon. No se publican por interfaz; un flujo puede aparecer en varios puntos virtuales. |
| `network.rx_bytes_interval`, `tx_bytes_interval` | Diferencia no negativa respecto a muestra anterior; primera muestra 0 | Bytes por intervalo compartido, no bytes/s. Para tasa aproximada dividir por intervalo válido y conservar mismo entorno. Reinicio/cambio de interfaces puede alterar la base. |
| `process_ports[]` | Inodes socket de enlaces `/proc/self/fd` cruzados con `/proc/self/net/tcp` y `tcp6` | Solo conexiones TCP asociadas al proceso; no tabla de todos los puertos del equipo ni UDP. Direcciones/estado conservan codificación hexadecimal del kernel; puertos se convierten a decimal. |
| `video_devices[]` | `cameras()` enumera `/sys/class/video4linux`, comprueba `/dev/videoN`, lee nombre y `access(R_OK/W_OK)` | Descubrimiento sin abrir cámaras; permisos y existencia no prueban que ese nodo capture frames. |
| `open_video_descriptors` | Cuenta enlaces `/proc/self/fd/*` cuyo destino empieza por `/dev/video` | Número de descriptores de video abiertos por este proceso; no uso completo del bus USB ni actividad de todos los periféricos. |
| `sampled_at_unix` | `std::time(nullptr)` | Hora UTC Unix, resolución de segundos, para identificar muestra; no reloj usado en las fórmulas de rendimiento. |
| `unavailable` | El serializador emite actualmente `[]` | No debe interpretarse como prueba de que todos los archivos del kernel se leyeron bien. Algunos fallos producen 0 o listas vacías. |

`metrics.rss_kb` es otra lectura guardada por captura y puede tener distinta edad de `instrumentation.process_rss_bytes`, que se obtiene al consultar estado. No sumar ambas. La temperatura, frecuencia y throttling pueden registrarse con `native/measure_runtime.py`/`benchmark_rpi4.py`, pero **no son mediciones de las tarjetas actuales**.

## Identidad temporal y diagnóstico

- `last_frame_at`: hora UTC de la última captura. `stream.captured_at`: hora de la captura actualmente publicada. `inference.captured_at` y `inference.frame_sequence`: identidad de la captura que produjo el último resultado. No usar la hora de finalización como identidad del frame.
- `inference.fresh` significa igualdad de secuencia de resultado y stream, no «detección reciente» ni precisión. En video retrasado puede ser false aunque ambos workers funcionen correctamente.
- El texto de desfase del navegador resta `last_frame_at − stream.captured_at` con `Date.parse`. Es aproximación por marcas UTC; no mide entrega al monitor y hereda la resolución de esas marcas. El tracker y la selección del buffer usan reloj monotónico interno.
- `detections[].confidence` es score del modelo, no porcentaje de acierto medido. `backend.input_width/height`, precisión y target describen el export/backend seleccionado, no FPS esperados.
- Errores y reinicios pueden dejar algunos últimos valores hasta su sustitución. Un número sin `state`, `worker_alive`, estado de inferencia y contadores que avancen no demuestra procesamiento activo.

## Cómo explicar una captura de rendimiento

Registre versión, placa, modelo/manifest, resolución USB, modo, hilos, límites, retardo, cantidad de clientes y duración. Obtenga varias muestras y un contador inicial/final para calcular una tasa sostenida: `(frames_inferred_final−inicial)/segundos`. El benchmark separado permite comparar red neuronal con el mismo input; el servicio mide competencia con cámara, JPEG y HTTP. No extrapole cifras del PC a la Pi.

Para exponer el origen de cada medida use este documento junto al [catálogo funcional](functional_catalog.md), el [diagrama funcional](diagrams/functional.html), el [grafo del código](diagrams/code-graph.html) y la [matriz de verificación](verification_matrix.md). Los scripts de medición leen la implementación; no reemplazan una prueba etiquetada de precisión ni una ejecución sostenida en hardware.
