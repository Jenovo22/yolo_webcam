# Arquitectura del runtime C++

El servidor de operación es `native/daemon/linux_cam_daemon` (C++17). El navegador continúa usando los archivos HTML/CSS/JavaScript existentes; el proceso de cámara, control HTTP, persistencia y carga ncnn ya no dependen de Flask, PyTorch o Ultralytics. Las herramientas offline de entrenamiento/exportación/evaluación Python y el pipeline Flask anterior se conservan como herramientas históricas.

| Módulo | Responsabilidad |
|---|---|
| `native/daemon/main.cpp` | CLI, inicialización de bring-up, señales y ciclo de vida del daemon. |
| `native/daemon/runtime.cpp` | Configuración JSON atómica, autenticación, bring-up/reset, captura, worker de inferencia latest-frame, eventos, status, documentos e instrumentación. |
| `native/daemon/http_server.cpp` | HTTP, MJPEG, SSE con cursor y límites de solicitudes. |
| `native/daemon/v4l2_camera.cpp` | Enumeración/lectura V4L2 USB, decodificación a BGR y fuente sintética para smoke. |
| `native/daemon/detector.cpp` | Carga ncnn directa de `.param/.bin`, inferencia y anotación. |
| `templates/` y `static/` | Dashboard, instrucciones y comportamiento visual del navegador. |
| `docs/` | Manual, requisitos, matriz y límites de la implementación. |
| Python de raíz | Pipeline anterior y herramientas offline de entrenamiento, conversión y evaluación. |

Flujo: bring-up (`configured=false`) → el usuario elige USB y guarda → prueba de apertura/captura → configuración atómica → hilo V4L2 que entrega preview JPEG limpio → en modo continuo, worker independiente que procesa una ranura del último frame. Una inferencia lenta descarta frames reemplazados y no dibuja cajas antiguas en el preview. En modo manual, `POST /detect` captura el fotograma más reciente y carga el modelo bajo demanda; el JPEG anotado queda ligado al ID actual y los IDs obsoletos dan 404. El modelo default es `models/best_map_ncnn_320`, 320 × 320 FP32, un hilo.

`fps` regula captura/preview e `inference_fps` limita la inferencia continua. El status conserva `metrics.fps` por compatibilidad y expone `preview_fps`, `captured_fps` e `inference_fps` por separado. Los manifests FP16 se aceptan solo con soporte del build; los INT8 exigen NCNN_INT8 y metadata coherente de calibración. FP32 sigue por defecto.

`/cameras` consulta sysfs y no abre nodos de vídeo. La prueba temporal pausa al worker, captura y trata de restaurar la configuración. `POST /configure` valida modelo y fuente, libera el worker anterior, valida USB, persiste y arranca; ante error restaura la configuración previa. Factory reset detiene el worker, guarda defaults con `configured=false`, reinicia IDs/telemetría/eventos y conserva el modelo/medios. El runtime no admite fuente `video`; devuelve HTTP 422.

El status incluye estado del worker, fuente, detecciones, solicitud manual, eventos, RSS/CPU/memoria, tráfico agregado de red, sockets del proceso y descriptores V4L2. `/events` usa época/secuencia, replay marcado y resincronización si el cursor queda fuera del buffer. El dashboard reproduce el historial sin sonido; el sonido se gestiona desde el JS existente y requiere opt-in.

Para recorrer los componentes con más detalle, abra el [mapa de código](code_map.md), la [revisión de rendimiento](code_review.md) o los [diagramas interactivos](code_map.md#diagrama-y-documentos-relacionados).

La escucha predeterminada es loopback; mutaciones requieren token aleatorio de la página y peer loopback. Una escucha externa exige credenciales HTTP Basic desde variables de entorno y bloquea las mutaciones. HTTP Basic no cifra el tráfico. El detalle de comandos y límites está en [Runtime C++ nativo](native_runtime.md).

Los resultados históricos del pipeline Python descritos en la matriz no son resultados de este daemon. El build host y el build RISC-V scalar se compilaron en el PC durante esta implementación; no se probó binario en Lichee, cámara USB física, precisión del modelo ni estabilidad sostenida. El diagrama de imagen preexistente se conserva como antecedente, no como arquitectura de esta versión.

## Cronología y plataformas confirmadas

El equipo describe la secuencia de trabajo como: desarrollo en Linux PC → selección e integración del modelo de IA → arquitectura de procesamiento/pipeline → interfaz → validación inicial en PC → adaptación/comprobación en Lichee → pruebas en caliente en PC y Lichee → diseño y materialización física de carcasa. La confirmación es histórica; no proporciona fechas ni resultados por escenario Lichee. No se conoce modelo exacto de placa, CPU, RAM, sistema operativo o características eléctricas, y durante esta actualización no hay hardware conectado.

Bring-up/reset corresponden a la lógica de configuración y controller, integración de plataforma y controles de interfaz según sus responsables de área; existen pruebas unitarias/HTTP y registros en PC, sin afirmar repetición física actual. Sebastián Torres diseñó y materializó la carcasa; Sergio Gil está propuesto para verificarla, pero no consta inspección. Fotos pendientes. La comunicación SBC–microcontrolador queda como antecedente con excepción docente: **No aplica — excepción autorizada por el docente**; no hay componente o flujo de comunicación contemplado.

Las cifras de inicio PC reportadas por el equipo (14–20 FPS como rango, RSS 410,3 MB y 20 ms de inferencia+anotación) se mantienen separadas de las observaciones históricas REAL-08 y posteriores de PC. No describen latencia end-to-end ni plataforma Lichee. El video está en elaboración, pendiente de publicación y enlace. La matriz registra procedencia y límites.
