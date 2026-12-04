# Matriz de verificación y resultados

Última actualización: **2026-12-04, America/Bogota**. Entorno instalado localmente en `.venv` (ignorado por Git): Python 3.12, PyTorch `2.15.0+cpu`, CUDA `False`, Flask `3.1.3`, OpenCV `4.14.0` y Ultralytics `8.4.226`. Se eligió el índice CPU de PyTorch durante los reintentos de instalación para evitar dependencias CUDA; OpenCV utiliza una sola distribución `opencv-python`.

Línea base previa: `python -m unittest discover -s tests -v` terminó **14/14 OK, cero omisiones**. Antecedente del 2026-12-03: 11 OK y tres HTTP omitidos antes de instalar Flask. Los tests usan `unittest`, directorios temporales y fuentes/modelos controlados. Las pruebas reales históricas se detallan por separado; las realizó el agente coordinador y no se atribuyen a un verificador humano.

## Ampliación: cámaras, alertas, doctor y evaluación

### Rediseño posterior: SSE y separación Cámara/Proyecto

Última organización documental: `.venv/bin/python -m unittest discover -s tests -v` dio **41/41 OK**, sin skips. Tres casos añadidos verifican guía completa/coherente antes de CTX, nueve rutas fijas de Markdown (autenticación heredada, sin query/ruta arbitraria) y rechazo de enlaces simbólicos fuera del directorio permitido. Node mantiene 15 aserciones OK y los tres checks de sintaxis; compileall y diff-check limpios. Comprobación documental: 58 enlaces locales válidos, cero rotos. No se usó hardware, servicio ni remoto. El registro inicial se trasladó de odd/tasks a docs/history y después recibió una corrección de redacción; no se afirma identidad binaria con el original; el contexto externo solo ajustó su enlace al nuevo destino.

- `.venv/bin/python -m unittest discover -s tests -v`: **38/38 OK, sin omisiones**. Casos nuevos: alta sin replay ni pérdida entre suscripción/primer yield, backfill ordenado etiquetado, wakeup/cierre concurrente, retención/época/reset, keepalive, señal emitida mientras JPEG simulado está bloqueado, transiciones de clase y endpoint SSE protegido. Se comprueba que Proyecto no incluye vídeo/audio y que ambas rutas seleccionan sus enlaces accesibles.
- `node tests/test_alerts.cjs`: **15 aserciones OK**. Audio silenciado no reserva cooldown; elegibilidad no equivale a tono; fallo/supresión/replay no cambian lastSound; ID deduplicado y reloj/edad inválida rechazados. Es prueba de política, sin altavoces reales.
- `node --check static/alerts.js`, `static/operation.js`, `static/project.js`: sin errores; `.venv/bin/python -m compileall -q app.py pipeline.py tests` y `git diff --check` limpios.
- No se abrió hardware ni se reinició systemd. Latencia audible física, comportamiento real de autoplay/suspensión, carga multicliente, dataset, SBC y revisión humana siguen pendientes. El cooldown se cuenta al programar el tono, sin prometer que el altavoz realmente lo haya reproducido.

Los resultados de 30 casos y seis aserciones siguientes son la línea base anterior, conservada como antecedente:

Resultados actuales tras instalar en `.venv` la dependencia declarada PyYAML 6.0.4 y repetir la verificación. No se reinició el servicio ni se abrieron cámaras físicas para estas comprobaciones. La instalación y los resultados siguientes fueron registrados por el agente coordinador; no constituyen revisión humana:

| Comando / comprobación | Resultado exacto | Alcance y límite |
|---|---|---|
| `.venv/bin/python -m unittest discover -s tests -v` | **30/30 OK, cero omisiones** | HTTP, ciclo bring-up/reset, exclusión de prueba, fallo/timeout, restauración, cierre concurrente, persistencia, worker/fuentes simuladas y evaluador con API simulada |
| `python3 -m unittest discover -s tests -p test_evaluation.py -v` | Antecedente: 4/4 OK en Python del sistema 3.14.4; ahora también incluidos en los 30/30 del entorno del proyecto | Validación de anotaciones y exports de métricas simuladas; no inferencia real ni accuracy |
| `node tests/test_alerts.cjs` | 6 aserciones OK | Deduplicación, cooldown y rechazo de eventos viejos/futuros; no audio físico |
| `node --check static/alerts.js` y `node --check static/operation.js` | Salida 0, sin errores | Sintaxis JavaScript |
| Render Flask local con ConfigStore temporal sin configurar, GET `/` y `/project`, y `node --check` de scripts inline renderizados | HTTP 200 y sintaxis OK en ambas páginas | Ningún worker/cámara real iniciado |
| `.venv/bin/python -m compileall -q app.py config.py cameras.py camera_probe.py doctor.py evaluate.py inference.py monitoring.py pipeline.py project_catalog.py tests` | Salida 0, sin errores | Compilación/sintaxis Python; ruff no instalado, no se añadió linter |
| Diagnóstico `.venv/bin/python -c 'from doctor import diagnose; ...'`; CLI equivalente `.venv/bin/python doctor.py --json` | `ok=true`, `errors=[]`, `warnings=[]`; CLI con salida 0 en este entorno. Dependencias, modelo/hash y configuración disponibles; servicio active/running/enabled | Cuatro nodos de vídeo enumerados sin abrirlos. Memoria del propio doctor. No corrige el sistema ni implica captura física validada |

PyYAML 6.0.4, declarada en requirements, quedó instalada en `.venv`: la suite completa de 30 casos pasó allí sin omisiones. Esto resuelve el bloqueo de dependencia anterior. El evaluador real sigue pendiente de un dataset etiquetado válido; los tests no generan métricas de detección del modelo real. También permanecen pendientes la prueba física nueva de cámara/audio, SBC y validación humana. Los checks Node, compileall y `git diff --check` se repitieron sin errores.

| Funcionalidad nueva | Implementador | Verificador humano | Prueba física restante |
|---|---|---|---|
| RF-008: selección, prueba exclusiva, timeout y restauración de cámara | Pendiente de asignar (asistencia Codex) | Pendiente de asignar | Seleccionar USB real y verificar captura/restauración ante fallos |
| RF-009: señal visual y sonido explícito | Pendiente de asignar (asistencia Codex) | Pendiente de asignar | Navegador, activación/desactivación de sonido y comportamiento auditivo |
| RD-003: doctor e hilos opcionales | Pendiente de asignar (asistencia Codex) | Pendiente de asignar | Perfil de carga en hardware destino; ninguna SBC validada |
| RV-003: evaluación con JSON/CSV | Pendiente de asignar (asistencia Codex) | Pendiente de asignar | Dataset real independiente, anotaciones y métricas de detección |

La prueba de cámara restaurará un nuevo runtime y pedirá que cargue el modelo; no garantiza que esté listo al devolver la respuesta. Si el controlador nativo bloquea la parada, se rechaza abrir otra cámara; podría requerir intervención manual del servicio. La operación tiene timeout de captura y cooldown. La implementación nueva no se cargó mediante un reinicio del servicio en esta ampliación.

| Requisitos | Caso / herramienta | Resultado esperado | Resultado registrado | Implementador | Verificador humano |
|---|---|---|---|---|---|
| RF-001, RF-005, RF-006 | ProductTests: persistencia/reset, JSON dañado y validación de entradas | Defaults, persistencia y conservación de assets; rechazar NaN y fuentes remotas | OK en pruebas controladas | Asistencia Codex; integrante pendiente | Pendiente |
| RF-002 | Adapter con modelo/cajas controlados | Clase/confianza/caja correctas, filtrar ajenas o débiles, cero detecciones si no hay cajas | OK | Asistencia Codex; integrante pendiente | Pendiente |
| RF-003, RF-004 | Worker sin HTTP y consumidores compartidos | Avance de contador, una sola apertura y cierre de fuente | OK con fuente simulada | Asistencia Codex; integrante pendiente | Pendiente |
| RF-005, RF-006 | Controller: configuración → parada/reinicio → reset → configuración | Reinicio autónomo, historial limpio y retorno al bring-up | OK con runtime simulado | Asistencia Codex; integrante pendiente | Pendiente |
| RF-007 | EOF de vídeo, vídeo vacío y recuperación USB | Terminar archivo, evitar bucle vacío, recuperar y cancelar backoff | OK con fuente simulada | Asistencia Codex; integrante pendiente | Pendiente |
| RF-002 | Fallo inicialización detector | Error explícito, ningún JPEG fabricado | OK con fallo inyectado | Asistencia Codex; integrante pendiente | Pendiente |
| RI-001, RI-002, RNF-001 | Monitor sin /proc e historial limitado | Null/unavailable explícitos y retención acotada | OK | Asistencia Codex; integrante pendiente | Pendiente |
| RF-004–RF-006, RNF-002 | WebTests: Flask test client, setup/reset/MJPEG, host/origen y autenticación | Formatos correctos, mutaciones protegidas y retorno a setup | 3/3 OK con Flask instalado | Asistencia Codex; integrante pendiente | Pendiente |

## Pruebas reales registradas el 2026-12-04

Fuente de evidencia: resultados de herramientas locales registrados por el agente coordinador en esta sesión; esta tabla los resume, sin fabricar archivos de captura, video o revisión humana. Modelo `../best.pt`, SHA-256 `1bd459304f6873b3e079035188f567d09798e0cc94cb5c8b178f3a5357255d2d`.

| ID | Requisitos | Procedimiento / herramienta | Resultado observado | Límite |
|---|---|---|---|---|
| REAL-01 | RF-002 | Detector y Ultralytics/PyTorch CPU cargan el archivo local; inferencia de imagen sintética negra | Etiquetas `{0: knife, 1: pistol}`; detecciones `[]` | No mide precisión ni detección de positivos. |
| REAL-02 | RF-001–RF-003, RF-007 | Pipeline real con `/dev/video0`, cámara USB, modelo y codificador JPEG | Un fotograma 640 × 480; JPEG 39.184 bytes; `inference_ms=1139.6`; sin detecciones; `last_error=None`; `running`; `stop=True` | Prueba de humo puntual, sin reconexión física ni benchmark sostenido. |
| REAL-03 | RF-001, RF-002, RF-007 | Vídeo temporal MJPG, tres fotogramas 320 × 240, mismo modelo | `completed`, tres fotogramas procesados, sin error | Vídeo sintético; no es material positivo etiquetado. |
| REAL-04 | RF-003, RF-004 | Proceso `app.py`, HTTP en `localhost:3017` y terminación SIGTERM | Dashboard 200; `running`, un fotograma; `/video_feed` 200, `multipart/x-mixed-replace`, boundary `--frame`; salida 0 | Acceso local; no valida red remota ni estabilidad. |
| REAL-05 | RF-005, RF-006 | Proceso en `localhost:3018`; POST configuración y POST reset con cámara/modelo reales | `/configure` 200, `running`, dos fotogramas; `/factory-reset` 200, `needs_setup`, `configured=false`; proceso terminó 0 | Bring-up/reset por HTTP; no prueba con usuario no experto ni ciclo físico de alimentación. |
| REAL-06 | RI-001, RI-002 | Muestra Monitor local de `/proc`, intervalo CPU 0,2 segundos, fuera del servicio y sin carga de inferencia | CPU 0,0% de un núcleo; RSS 12.632.064 bytes; disponible 6.952.591.360 bytes; `/dev/video0` y `/dev/video1` legibles/escribibles; interfaces listadas; `unavailable=[]` | Puertos y descriptores de vídeo vacíos porque no era el proceso del servicio. No es medición de consumo bajo carga ni prueba de tráfico del servicio. |
| REAL-07 | RF-003, RF-005, RI-001, RI-002 | Unidad `linux-cam.service` en `~/.config/systemd/user`; enabled/active en 127.0.0.1:3001; `systemd-analyze verify` y HTTP local | Unidad sin errores propios (avisos de otras unidades del sistema); inicialmente `/status` 200, needs_setup, RSS 35.065.856 B, TCP 3001 listening/conexión, dispositivos vídeo accesibles. POST configure 200 → running/un frame, processing_ms 1100,45, source /dev/video0, last_error null | Servicio real quedó activo/configurado, `.runtime/` ignorado; plantilla del repo continúa como ejemplo. No valida arranque físico ni estabilidad prolongada. |
| REAL-08 | RF-002, RF-003, RI-001, RI-002 | Consulta posterior a `/status` del servicio activo | 143 frames, 7,83 FPS; processing_ms 22,13; latency_ms 23,04; CPU 184,93% de un núcleo; RSS 484.065.280 B; disponible 6.967.472.128 B; /dev/video0 abierto; TCP 3001 listening/conexión; unavailable vacío; knife confianza 0,5115 | Sesión corta, no benchmark. Escena sin ground truth: la detección no cuenta como acierto ni permite medir precisión. |
| REAL-09 | RF-002, RF-003, RF-007 | Consulta al cierre del servicio en 127.0.0.1:3001, aproximadamente 6–7 minutos de prueba de humo continua | `running`, `configured=true`, 2763 fotogramas, 7,72 FPS, `last_error=null`; últimas detecciones `[]` | No es ensayo de dos horas ni benchmark; el evento anterior knife 0,5115 carece de ground truth. Persistencia tras reboot no probada. |

Implementación asistida y ejecución automatizada: Codex. Integrantes implementador y verificador humano continúan pendientes de asignar. Una escena sin detecciones y una imagen negra no prueban precisión, recall ni falsos positivos en escenas positivas/negativas reales. La búsqueda local `rg --files` solo encontró imágenes de arquitectura; no hay material de referencia de cuchillo/pistola en el proyecto.

## Verificación real pendiente

| Prueba | Requisitos | Herramientas candidatas y evidencia necesaria | Implementador | Verificador | Estado |
|---|---|---|---|---|---|
| Desconexión/reconexión USB física | RF-001, RF-003, RF-007 | OpenCV/V4L2 y evidencia de corte/retorno | Pendiente | Pendiente | No ejecutada; captura USB y EOF de vídeo sí comprobados en REAL-02/03 |
| Evaluación del modelo con positivos/negativos reales etiquetados | RF-002 | Dataset de referencia y métricas de precisión/recall/falsos positivos | Pendiente | Pendiente | No ejecutada; carga e inferencia de humo sí registradas en REAL-01/02 |
| Usuario no experto completa bring-up/reset/bring-up | RF-005, RF-006 | Manual, guion y registro de pasos, incluyendo persistencia al reiniciar | Pendiente | Pendiente | No ejecutada con usuario; ciclo HTTP con cámara/modelo sí en REAL-05 |
| CPU/memoria/puertos/tráfico/periféricos bajo carga | RI-001, RI-002, RNF-001 | Comparar /proc con ps/top/ss e ip -s link; SystemTap/Valgrind si compatibles con tarea/plataforma | Pendiente | Pendiente | No ejecutada; fijar carga/duración/umbrales antes |
| Estabilidad de dos horas y encendido físico con servicio de usuario | RF-003, RF-007 | systemd --user y journal local, ensayo sostenido con condiciones acordadas | Pendiente | Pendiente | Servicio enabled/active y verificado en REAL-07/08; dos horas y encendido físico sin probar. SIGTERM del proceso sí en REAL-04 |
| SBC Raspberry Pi / Lichee | RF-001–RF-007, RI-001, RI-002 | Validación específica de plataforma y mediciones | Pendiente | Pendiente | No ejecutada |
| Carcasa y revisión de entregables | RH-001, RD-002 | Inspección, video, roles y exportación de chats | Pendiente | Pendiente | No ejecutada |

Agregar resultados posteriores con fecha, comando, plataforma, versión de dependencias/modelo, evidencia y persona que verifica. La revisión humana permanece sin atribuir. Receipt-driven development: **disabled/unmanaged**, no se fabrica aprobación.

Al registrar los resultados, `git diff --check` estaba limpio. Se descargaron dependencias del índice PyTorch CPU y PyPI y se instalaron en `.venv`. Se instaló una unidad de usuario para el prototipo; queda activa y configurada en loopback. No hubo Git remoto, transferencia del proyecto, operación de hardware remoto, publicación ni cambios en `yolo_webcam_old`. Werkzeug muestra el aviso de servidor de desarrollo; antes de producto o escucha externa debe emplearse WSGI de producción con un solo worker. El usuario aún debe completar la prueba física y de operación/configuración; no se atribuye aceptación humana.
