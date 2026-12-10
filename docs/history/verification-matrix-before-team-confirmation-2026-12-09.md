> Archivo histórico anterior al cierre actual. Se conserva el contenido y se adaptan los enlaces a esta ubicación; las atribuciones y pendientes vigentes están en los documentos principales.

# Matriz anterior a la confirmación de implementación y roles

Este archivo preserva el registro anterior. Las atribuciones personales,
pendientes de publicación, plataforma de destino y referencias al video pueden
estar superados. El estado vigente está en [matriz](../verification_matrix.md).
No se interpreta este historial como nuevas pruebas ni como asignación actual.

# Matriz de verificación y resultados

## Matriz visual vigente

Abra la [matriz interactiva](../verification/index.html): 28 escenarios filtrables por requisito, estado y tipo. Cada fila muestra entrada/acción, resultado esperado/observado, herramienta, fuente, responsabilidad de implementación y verificación, fecha, plataforma y evidencia pendiente. Permite expandir, imprimir como PDF y descargar la [evidencia JSON](../verification/data.json). El [generador y alcance](../verification/README.md) explican mantenimiento.

**Ejecución host actualizada el 2026-12-09:** probe C++ del candidato FastestV2 época 60 FP32 352×352 correcto: primera inferencia 8,23 ms y RSS 20.620 KiB (≈20 MiB). CTest **6/6** y `node tests/test_mutation_queue.cjs` pasaron; el test comprueba FIFO, ejecución única, error visible y recuperación. También pasaron `node --check` y `git diff --check`. Se conserva como antecedente el benchmark detector/servicio del 2026-12-08. No hubo cámara física ni Raspberry Pi; la precisión etiquetada y la validación de placa siguen pendientes. Resultados automatizados, sin verificación humana.

### Cobertura y criterios de cierre

| Área | Evidencia vigente | Límite que sigue abierto |
|---|---|---|
| Modelo/decodificación/geométrica | CTest `mjpeg_dht`, `yolofastestv2`, `detector_reuse`; Python offline | No son accuracy/recall con objetos etiquetados |
| Configuración, reset y video | CTest `inference_only`, fixtures y fuente sintética | Bring-up no experto, reset→bring-up, USB y reboot físicos Pi pendientes |
| Tracking/CPU | CTest `tracker`, `cpu_monitor` | No validan optical flow, reducción estadística de errores ni exactitud numérica completa de todas las métricas |
| Audio | 15 aserciones Node de política | No miden altavoz, latencia audible ni autoplay físico |
| Manual/diagramas/roles | Documentos disponibles | Revisión humana y ejecución individual/cross-review pendientes |
| Carcasa | Construcción reportada por equipo | Fotos, inspección y aprobación de montaje pendientes |
| IA/video/repositorio | Declaración, guion y fuentes locales | Chats completos, grabación/enlace y publicación de revisión actual pendientes |

**Requisito SBC–microcontrolador:** la matriz histórica registra una excepción docente reportada, pero no se adjunta aquí aprobación docente verificable. Se marca como *excepción reportada*, no como implementación ni exención probada. Confirme también la aceptación académica del sensado visual y de la alternativa web sin LEDs.

### Lista concreta de entrega pendiente

1. Registrar pruebas físicas Pi con fuente/modelo/confianza/tamaño/hilos, fecha, procedimiento, resultado y responsable/verificador humano; incluir desconexión USB, reboot, bring-up y reset.
2. Adjuntar respaldo de excepción MCU y confirmación del criterio de interfaz/sensado del enunciado original.
3. Incorporar fotos/inspección de carcasa y completar reporte de actividades y revisiones cruzadas.
4. Adjuntar chats reales completos de IA y el video del funcionamiento actual; publicar SHA/rama de la revisión demostrada.
5. Si se afirma calidad del detector, ejecutar evaluación etiquetada independiente y medir falsos positivos/negativos; usar ensayos sostenidos para afirmar rendimiento Pi.

Los estados completos por escenario están en [data.json](../verification/data.json). Sus rutas de código y pruebas son referencias del árbol local; los resultados históricos de abajo permanecen identificados como anteriores.


## Actualización de FastestV2 en PC (2026-12-09)

El dashboard ofrece los candidatos personalizados de época 52 y 60. El probe del daemon C++ para época 60 pasó en PC con FP32, entrada 352×352, 8,23 ms en la primera inferencia y RSS de 20.620 KiB (≈20 MiB). CTest pasó 6/6 y `node tests/test_mutation_queue.cjs` confirmó la cola FIFO de envíos. La matriz visual refleja estos resultados en FUN-15; FUN-003/FUN-014 y el catálogo funcional identifican el nuevo preset.

Esta evidencia no cierra precisión: faltan dataset etiquetado, comparación numérica contra decoder upstream, cámara física y Raspberry Pi 4. Los resultados previos de benchmark del detector y servicio sintético, junto con la suite Python, se detallan arriba y en [resumen benchmark PC](../benchmarks/yolofastestv2-pc/summary.md).

## Corte documental de limpieza (2026-12-06; histórico)

En ese corte, el runtime operativo era C++/ncnn en Raspberry Pi 4/PC y se retiraron Flask, sus módulos exclusivos y las pruebas del servidor histórico. Las herramientas offline pasaron entonces **32/32 tests Python** y la política de audio **15 aserciones Node**; la suite nativa tenía **6 tests CTest** (resultado host, sin cámara física). Los resultados vigentes del 2026-12-08 están al inicio de este documento. Véase [registro de limpieza](../repository_cleanup.md), [arquitectura](../architecture.md) y [diagramas](../diagrams/README.md).

La asistencia Codex de esta actualización revisó imports y rutas CMake/HTTP, retiró código duplicado, reorganizó documentación y contrastó funcionamiento con fuentes. Las verificaciones automáticas no son revisión humana ni pruebas Pi 4. No se produjeron transcripciones completas ficticias ni se atribuyeron ejecuciones a integrantes sin evidencia. Precisión etiquetada, rendimiento sostenido, video y exportaciones completas de chats siguen pendientes.

## Registros históricos preservados

Las instrucciones y nombres de archivo que siguen documentan versiones anteriores; algunos ya se retiraron y no deben ejecutarse como guía actual.

Última actualización de los registros históricos: **2026-12-04, America/Bogota**. Entorno PC usado en esas ejecuciones previas: `.venv` (ignorado por Git), Python 3.12, PyTorch `2.15.0+cpu`, CUDA `False`, Flask `3.1.3`, OpenCV `4.14.0` y Ultralytics `8.4.226`. Se eligió entonces el índice CPU de PyTorch para evitar dependencias CUDA; OpenCV utilizó una sola distribución `opencv-python`. Este entorno no describe la sesión documental actual ni el estado de hardware, que está desconectado.

Línea base previa: `python -m unittest discover -s tests -v` terminó **14/14 OK, cero omisiones**. Antecedente del 2026-12-03: 11 OK y tres HTTP omitidos antes de instalar Flask. Los tests usan `unittest`, directorios temporales y fuentes/modelos controlados. Las pruebas reales históricas se detallan por separado; las realizó el agente coordinador y no se atribuyen a un verificador humano.

## Ampliación: cámaras, alertas, doctor y evaluación

### Rediseño posterior: SSE y separación Cámara/Proyecto

Última organización documental: `.venv/bin/python -m unittest discover -s tests -v` dio **41/41 OK**, sin skips. Tres casos añadidos verifican guía completa/coherente antes de CTX, nueve rutas fijas de Markdown (autenticación heredada, sin query/ruta arbitraria) y rechazo de enlaces simbólicos fuera del directorio permitido. Node mantiene 15 aserciones OK y los tres checks de sintaxis; compileall y diff-check limpios. Comprobación documental: 58 enlaces locales válidos, cero rotos. No se usó hardware, servicio ni remoto. El registro inicial se trasladó de odd/tasks a docs/history y después recibió una corrección de redacción; no se afirma identidad binaria con el original; el contexto externo solo ajustó su enlace al nuevo destino.

- `.venv/bin/python -m unittest discover -s tests -v`: **38/38 OK, sin omisiones**. Casos nuevos: alta sin replay ni pérdida entre suscripción/primer yield, backfill ordenado etiquetado, wakeup/cierre concurrente, retención/época/reset, keepalive, señal emitida mientras JPEG simulado está bloqueado, transiciones de clase y endpoint SSE protegido. Se comprueba que Proyecto no incluye vídeo/audio y que ambas rutas seleccionan sus enlaces accesibles.
- `node tests/test_alerts.cjs`: **15 aserciones OK**. Audio silenciado no reserva cooldown; elegibilidad no equivale a tono; fallo/supresión/replay no cambian lastSound; ID deduplicado y reloj/edad inválida rechazados. Es prueba de política, sin altavoces reales.
- `node --check static/alerts.js`, `static/operation.js`, `static/project.js`: sin errores; `.venv/bin/python -m compileall -q app.py pipeline.py tests` y `git diff --check` limpios.
- En esa ampliación no se abrió hardware ni se reinició systemd. Latencia audible física, comportamiento real de autoplay/suspensión, carga multicliente y dataset seguían pendientes en ese corte. El equipo confirma en un registro posterior pruebas en caliente en PC y Lichee; esta nota histórica no documentó escenarios o mediciones SBC. La revisión personal por área está confirmada por el equipo; cross-review no ejecutado. El cooldown se cuenta al programar el tono, sin prometer que el altavoz realmente lo haya reproducido.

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

PyYAML 6.0.4, declarada en requirements, quedó instalada en `.venv`: la suite completa de 30 casos pasó allí sin omisiones. Esto resuelve el bloqueo de dependencia anterior. El evaluador real sigue pendiente de un dataset etiquetado válido; los tests no generan métricas de detección del modelo real. En ese corte quedaron pendientes nuevas pruebas físicas de cámara/audio y resultados detallados por caso en SBC; la confirmación posterior del equipo sobre pruebas en caliente PC/Lichee se registra separadamente en TEAM-01. La verificación humana por área está confirmada por el equipo; no equivale a aprobación cruzada. Los checks Node, compileall y `git diff --check` se repitieron sin errores.

| Funcionalidad nueva | Implementador / área | Verificación asignada por área | Ejecución/evidencia restante |
|---|---|---|---|
| RF-008: selección, prueba exclusiva, timeout y restauración de cámara | Sergio Gil (cámara/periféricos y plataforma) | Sergio Gil: revisión propia de área confirmada por el equipo; no consta ejecución individual de este caso. Revisión cruzada no realizada | Registros de pruebas simuladas/HTTP anteriores se mantienen; captura/restauración física adicional y evidencia específica siguen pendientes |
| RF-009: señal visual y sonido explícito | Sebastián Torres (interfaz e interacción) | Sebastián Torres: revisión propia de área confirmada por el equipo; no consta ejecución individual de este caso. Revisión cruzada no realizada | Política Node histórica; validación física de navegador/audio y evidencia específica pendientes |
| RD-003: doctor e hilos opcionales | Sergio Gil (plataforma/diagnóstico) | Sergio Gil: revisión propia de área confirmada por el equipo; no consta ejecución individual de este caso. Revisión cruzada no realizada | Doctor y ajustes implementados; resultados detallados de carga en hardware destino siguen pendientes. El equipo confirma pruebas en caliente PC/Lichee, sin escenarios atribuidos |
| RV-003: evaluación con JSON/CSV | Jerónimo Novoa (modelo/evaluación) | Jerónimo Novoa: revisión propia de área confirmada por el equipo; no consta ejecución individual de este caso. Revisión cruzada no realizada | API probada históricamente con dobles; dataset etiquetado y métricas reales siguen pendientes |

La confirmación de revisión personal por área es una declaración del equipo, no una aprobación ni un resultado de prueba para cada fila. Los campos de implementación/área identifican responsabilidad funcional; no atribuyen quién ejecutó los casos históricos.

## Verificación de esta consolidación documental

| Comando | Resultado | Alcance |
|---|---|---|
| `python3 -m unittest discover -s tests -p 'test_web.py' -v` | **10 omitidos**: `Flask no instalado` en el intérprete activo | No hubo tests aprobados en esta ejecución. No se instaló ningún paquete; no se ejecutó la suite completa. |

Este resultado dirigido no reemplaza los snapshots históricos 14/14, 30/30, 38/38, 41/41 ni las 15 aserciones Node, que no se repitieron durante esta consolidación.

La prueba de cámara restaurará un nuevo runtime y pedirá que cargue el modelo; no garantiza que esté listo al devolver la respuesta. Si el controlador nativo bloquea la parada, se rechaza abrir otra cámara; podría requerir intervención manual del servicio. La operación tiene timeout de captura y cooldown. La implementación nueva no se cargó mediante un reinicio del servicio en esta ampliación.

| Requisitos | Caso / herramienta | Resultado esperado | Resultado registrado | Implementador | Verificador humano |
|---|---|---|---|---|---|
| RF-001, RF-005, RF-006 | ProductTests: persistencia/reset, JSON dañado y validación de entradas | Defaults, persistencia y conservación de assets; rechazar NaN y fuentes remotas | OK en pruebas controladas | Jerónimo Novoa (lógica); equipo de plataforma/UI por área | Verificación personal de área confirmada; no atribuir aprobación de esta ejecución |
| RF-002 | Adapter con modelo/cajas controlados | Clase/confianza/caja correctas, filtrar ajenas o débiles, cero detecciones si no hay cajas | OK | Jerónimo Novoa (modelo/detecciones) | Verificación personal de área confirmada; ejecución individual no atribuida |
| RF-003, RF-004 | Worker sin HTTP y consumidores compartidos | Avance de contador, una sola apertura y cierre de fuente | OK con fuente simulada | Jerónimo Novoa (pipeline); Sergio Gil (integración plataforma) | Verificación personal de área confirmada; ejecución individual no atribuida |
| RF-005, RF-006 | Controller: configuración → parada/reinicio → reset → configuración | Reinicio autónomo, historial limpio y retorno al bring-up | OK con runtime simulado | Jerónimo Novoa (lógica), Sergio Gil (plataforma), Sebastián Torres (interfaz) | Área propia confirmada; test con usuario/reboot físico pendientes |
| RF-007 | EOF de vídeo, vídeo vacío y recuperación USB | Terminar archivo, evitar bucle vacío, recuperar y cancelar backoff | OK con fuente simulada | Jerónimo Novoa (pipeline); Sergio Gil (cámara/plataforma) | Verificación personal de área confirmada; reconexión real pendiente |
| RF-002 | Fallo inicialización detector | Error explícito, ningún JPEG fabricado | OK con fallo inyectado | Jerónimo Novoa (modelo/pipeline) | Verificación personal de área confirmada; ejecución individual no atribuida |
| RI-001, RI-002, RNF-001 | Monitor sin /proc e historial limitado | Null/unavailable explícitos y retención acotada | OK | Sergio Gil (instrumentación); Jerónimo Novoa (integración lógica) | Verificación personal de área confirmada; cobertura extendida pendiente |
| RF-004–RF-006, RNF-002 | WebTests: Flask test client, setup/reset/MJPEG, host/origen y autenticación | Formatos correctos, mutaciones protegidas y retorno a setup | 3/3 OK con Flask instalado en ejecución histórica | Jerónimo Novoa (lógica), Sebastián Torres (UI) | Verificación personal de área confirmada; no se atribuye ejecución histórica a integrante |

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

Implementación asistida y ejecución automatizada histórica: Codex. El equipo confirma actualmente la verificación humana de cada integrante en su propia área; no se pueden atribuir las ejecuciones históricas a una persona concreta y las revisiones cruzadas están asignadas, no ejecutadas. Una escena sin detecciones y una imagen negra no prueban precisión, recall ni falsos positivos en escenas positivas/negativas reales. La búsqueda local previa encontró imágenes de arquitectura, no material de referencia de cuchillo/pistola en el proyecto.

## Verificación real pendiente

| Prueba | Requisitos | Herramientas candidatas y evidencia necesaria | Implementador | Verificador | Estado |
|---|---|---|---|---|---|
| Desconexión/reconexión USB física | RF-001, RF-003, RF-007 | OpenCV/V4L2 y evidencia de corte/retorno | Pendiente | Pendiente | No ejecutada; captura USB y EOF de vídeo sí comprobados en REAL-02/03 |
| Evaluación del modelo con positivos/negativos reales etiquetados | RF-002 | Dataset de referencia y métricas de precisión/recall/falsos positivos | Pendiente | Pendiente | No ejecutada; carga e inferencia de humo sí registradas en REAL-01/02 |
| Usuario no experto completa bring-up/reset/bring-up | RF-005, RF-006 | Manual, guion y registro de pasos, incluyendo persistencia al reiniciar | Pendiente | Pendiente | No ejecutada con usuario; ciclo HTTP con cámara/modelo sí en REAL-05 |
| CPU/memoria/puertos/tráfico/periféricos bajo carga | RI-001, RI-002, RNF-001 | Comparar /proc con ps/top/ss e ip -s link; SystemTap/Valgrind si compatibles con tarea/plataforma | Pendiente | Pendiente | No ejecutada; fijar carga/duración/umbrales antes |
| Estabilidad de dos horas y encendido físico con servicio de usuario | RF-003, RF-007 | systemd --user y journal local, ensayo sostenido con condiciones acordadas | Pendiente | Pendiente | Servicio enabled/active y verificado en REAL-07/08; dos horas y encendido físico sin probar. SIGTERM del proceso sí en REAL-04 |
| Lichee: escenarios individuales y mediciones | RF-001–RF-007, RI-001, RI-002 | Equipo confirma pruebas en caliente en Lichee; resultados por caso, modelo exacto y características de plataforma | Jerónimo: lógica/modelo; Sergio: plataforma; Sebastián: UI (por área) | Verificación propia por área confirmada; ejecución por caso no atribuida | Pruebas históricas confirmadas; evidencia detallada/mediciones específicas no disponibles. No es «ninguna prueba ejecutada» |
| Carcasa y revisión de entregables | RH-001, RD-002 | Diseño/materialización confirmados; inspección, fotos, video y exportaciones de chat | Sebastián Torres (carcasa); equipo (entregables) | Sergio Gil propuesto para carcasa; revisión cruzada no ejecutada | Carcasa completada según equipo; fotos pendientes, no se afirma inspección |

Agregar resultados posteriores con fecha, comando, plataforma, versión de dependencias/modelo, evidencia y persona que verifica. La revisión personal por área está confirmada por el equipo, pero no hay persona atribuida por ejecución individual y las revisiones cruzadas asignadas no se han realizado. No se atribuye aprobación por falta de recibo o por una asignación pendiente.

En el registro histórico, `git diff --check` estaba limpio. Se descargaron dependencias del índice PyTorch CPU y PyPI y se instalaron en `.venv`; también se instaló una unidad de usuario para el prototipo, configurada en loopback. No hubo Git remoto, transferencia del proyecto, operación de hardware remoto, publicación ni cambios en `yolo_webcam_old`. Werkzeug muestra el aviso de servidor de desarrollo; antes de producto o escucha externa debe emplearse WSGI de producción con un solo worker. Siguen pendientes las verificaciones específicas enumeradas en esta matriz (por ejemplo reconexión USB, evaluación etiquetada, usuario representativo y estabilidad prolongada); el equipo confirma verificación personal por área, sin que esto implique aceptación global ni revisión cruzada.

## Registros añadidos por confirmación del equipo (consolidación documental)

Estos son datos declarativos nuevos provistos por el equipo/usuario. No sustituyen los resultados REAL-01 a REAL-09 ni sus mediciones, y no implican que la actividad se haya repetido ahora. En esta actualización no hay hardware conectado y no se realizaron pruebas físicas, inferencias, benchmarks ni inicio de servicios.

| ID | Plataforma/área | Procedimiento o fuente | Estado y resultado | Implementador/área | Verificador | Evidencia adjunta / límite |
|---|---|---|---|---|---|---|
| TEAM-01 | PC Linux y Lichee | Confirmación explícita del equipo de pruebas en caliente en ambas plataformas, después del desarrollo inicial en PC Linux y adaptación a Lichee | Histórico confirmado por el equipo; escenarios, fechas, condiciones y resultados individuales no especificados | Jerónimo Novoa: lógica/modelo/pipeline; Sergio Gil: plataforma/cámara/periféricos; Sebastián Torres: interfaz | Verificación personal por área confirmada por cada integrante; ejecución por caso no atribuida | Confirmación del equipo; no se adjuntan registros de escenario Lichee ni se conocen modelo/CPU/RAM/OS/electricidad de Lichee |
| TEAM-02 | PC Linux, mediciones iniciales | Dato reportado/confirmación del equipo | 14–20 FPS (rango, no promedio estadístico); RSS 410,3 MB (se conserva MB, sin conversión); 20 ms inferencia+anotación, no extremo a extremo | Equipo; área modelo/procesamiento: Jerónimo Novoa | Revisión personal de área confirmada; persona de ejecución no atribuida | Sin duración, carga, configuración, método ni raw output aportados. No es benchmark ni resultado de Lichee |
| TEAM-03 | Carcasa física | Confirmación explícita del equipo | Diseño y materialización completados por Sebastián Torres; inspección/verificación no confirmada | Sebastián Torres | Sergio Gil propuesto, revisión pendiente | Fotografías pendientes de suministro; falta de fotos no significa que no esté construida. Materiales/dimensiones no declarados |
| TEAM-04 | Bring-up y factory reset, software/HTTP | Registros históricos REAL-05 y REAL-07 y pruebas unitarias/HTTP descritas arriba | Implementados; HTTP/unit tests y registros previos en PC. No son ejecución física actual ni validación de usuario | Jerónimo: lógica; Sergio: integración plataforma; Sebastián: UI | Verificación propia por área confirmada; ejecución individual por caso no atribuida | Mantener los resultados históricos y sus límites; reset y bring-up no equivalen a reboot/power-cycle |

### Responsables por área y revisión humana

| Área funcional | Responsable/implementador | Verificación personal | Revisión cruzada |
|---|---|---|---|
| Modelo, arquitectura general de firmware/software, procesamiento, pipeline, detecciones e integración lógica | Jerónimo Novoa | Confirmada por el equipo para su área; no se atribuye ejecución por caso | Sergio Gil revisa arquitectura/procesamiento de Jerónimo; pendiente, no realizado |
| Linux embebido/Lichee, dependencias, cámara/periféricos, despliegue, instrumentación, rendimiento y pruebas en caliente | Sergio Gil | Confirmada por el equipo para su área; no se atribuye ejecución por caso | Jerónimo revisa integración embebida/resultados de rendimiento de Sergio; pendiente, no realizado. Sergio puede revisar integración física/carcasa de Sebastián; pendiente |
| Diseño visual, presentación, interacción y carcasa | Sebastián Torres | Confirmada por el equipo para su área; no se atribuye ejecución por caso | Sebastián revisa presentación/interacción de Jerónimo y Sergio; pendiente, no realizado |

Las asignaciones transversales de bring-up/reset son: Jerónimo para lógica interna, Sergio para integración de plataforma, Sebastián para interfaz y equipo para integración general. Las asignaciones cruzadas confirmadas son: Sergio Gil revisa arquitectura/procesamiento implementados por Jerónimo Novoa; Jerónimo Novoa revisa integración embebida y resultados de rendimiento de Sergio Gil; Sebastián Torres revisa presentación/interacción desarrolladas por sus compañeros; Sergio Gil puede revisar integración física/carcasa de Sebastián Torres. Todas están pendientes de ejecución. No se dispone de identidad de quien ejecutó cada caso individual; la revisión propia por área está confirmada sin invalidar ese límite.

Los conteos históricos de suites y aserciones arriba son snapshots de ejecuciones anteriores (14/14, 30/30, 38/38, 41/41 y 15 aserciones Node, con sus respectivos contextos). No se repitió la suite completa para esta consolidación. Los valores REAL-08 (7,83 FPS, 22,13 ms processing, 23,04 ms latency, CPU 184,93%, RSS 484.065.280 B) y la observación posterior del README (18,56 FPS, 51,88 ms processing, 53,11 ms processing/JPEG, CPU 427,94%, RSS 481.370.112 B) siguen siendo observaciones PC separadas y no deben mezclarse con TEAM-02.

## Aclaración del objetivo y estado actual (2026-12-05)

El usuario identificó la plataforma objetivo como **Lichee RV Dock** con **Ubuntu 24.04.5 Server**. En una salida previa de `doctor.py` compartida en la conversación aparecieron arquitectura `riscv64` y plataforma `Linux-7.0.0-31-generic-riscv64-with-glibc2.39`. Estos datos se registran como información aportada por el usuario/contexto; no son una nueva prueba del daemon C++ ni una medición. No constan aquí la revisión exacta de la placa, RAM total, estado térmico ni condiciones eléctricas.

| Paso | Alcance | Estado confirmado por el equipo | Evidencia necesaria para cerrar |
|---|---|---|---|
| 1. Plataforma objetivo | Preparar ejecución para Lichee RV Dock | Plataforma y OS identificados; compilaciones cruzadas están documentadas en `code_review.md`. Esta actualización no ejecutó binarios ni accedió a la placa | Probe del binario elegido en la placa, captura USB, carga del modelo ncnn y métricas bajo condiciones registradas |
| 2. Ciclo de vida | Desconectar/reconectar USB; factory reset → nuevo bring-up; persistencia tras reinicio; estabilidad prolongada | **Pendiente**, confirmado por el usuario | Salida/registro fechado por caso, configuración antes/después, logs del servicio, duración y verificador humano |
| 3. Calidad de detección | Dataset de escenas positivas y negativas etiquetadas; métricas por clase; comparación del modelo | **Pendiente**, confirmado por el usuario | Dataset revisado y versionado por hash, protocolo, métricas, versión/modelo, configuración e informe. No hay dataset etiquetado ni INT8 calibrado registrados en el repositorio |
| 4. Entregables documentales | Uso de IA, roles, video, carcasa y revisión cruzada | Roles/contribuciones ya documentados; se añadió resumen no literal del historial disponible y un guion de video | Exportaciones originales de chats, grabación y enlace, fotos/inspección de carcasa y revisiones cruzadas reales siguen pendientes |

La confirmación de plataforma y el resumen del historial no cambian el resultado de las filas de verificación pendientes ni se presentan como pruebas. La matriz mantiene separados los reportes del equipo, los registros históricos y las ejecuciones futuras.
