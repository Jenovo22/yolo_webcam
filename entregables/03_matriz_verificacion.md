# Matriz de verificación y resultados

## Alcance del cierre documental

La **implementación en Raspberry Pi con cámara USB y detección en tiempo real
está realizada**, según confirmación expresa del usuario. Esta matriz incorpora
esa confirmación y las pruebas automatizadas registradas, con las
responsabilidades vigentes del equipo. El video se excluye de este cierre por
solicitud del usuario; no se afirma una exención académica del entregable.

La matriz está organizada para presentar qué se verifica, cómo, quién es
responsable y qué resultado existe. **Terminar la matriz no significa marcar
como ejecutado un ensayo que no tiene registro.** Se separan:

- **Prueba host OK:** ejecución automatizada documentada en PC, con su alcance.
- **Implementación confirmada por equipo:** Raspberry operativa según el usuario.
- **Documento disponible:** entregable redactado o fuente publicada.
- **Parcial/pendiente:** función presente cuyo escenario específico no tiene acta.
- **Fuera del alcance solicitado:** video excluido de este trabajo.

La [matriz visual](03_matriz_verificacion.html) permite filtrar los 29 escenarios,
expandir entrada/esperado/observado/herramientas/responsables y exportar el
[JSON de evidencia](anexos/verificacion/data.json). El [reporte de aportes](05_roles_actividades_aportes.md)
contiene nombres completos y actividades. No se asignan fechas, métricas ni
firmas humanas ausentes.

## Registro de ejecuciones y confirmaciones

| Registro | Resultado disponible | Plataforma y límite |
|---|---|---|
| CTest nativo | 6/6 correcto en el registro del 2026-12-09 | PC Linux, fixtures/fuente sintética; no es un nuevo ensayo físico de la placa |
| Dashboard real en Chrome/CDP | Selección epoch60, guardados FIFO, continuo→manual→captura JPEG→seguimiento y reset correctos | PC con estado aislado; sin excepciones JS en ese recorrido |
| Cola de configuración y audio | `test_mutation_queue.cjs` correcto; política de audio con 15 aserciones | Node; no mide altavoz físico |
| Integración Raspberry | Placa, cámara y detección en tiempo real integradas y operativas | Confirmación explícita del usuario; acta individual/fecha de instalación no adjuntas |
| Diagramas y documentación | Ambos diagramas de interacción comprobados con Archify 3.3.5 y capturas revisadas | Validación de artefactos y HTTP local, no precisión del detector |
| Benchmark Pi histórico | YOLOv8 FP32 320×320,4hilos: mediana178,03ms,5,62FPS derivados,RSS76,8MB | Pi4BRev1.4,Ubuntu24.04.5/aarch64;2026-12-06UTC; commit unknown. No es epoch60 ni sesión actual |
| Publicación | GitHub/main publicado en `cc5a094` antes de este cierre | SHA instalado en Raspberry no adjunto; publicación del repo no actualiza la placa automáticamente |

Durante este cierre se repitieron CTest **6/6**, Node FIFO, las **15 aserciones**
de política de audio y el recorrido Chrome de modos, guardados y reset. Todos
pasaron en PC con fuente sintética; [resumen de ejecución](anexos/verificacion/delivery-close-host.json).
Los probes y benchmarks anteriores no se repitieron. La evidencia original está en [verificación](anexos/verificacion/README.md), [benchmarks PC](../docs/benchmarks/yolofastestv2-pc/summary.md)
y recibos de [diagramas](../docs/diagrams/README.md).

## Pruebas de bring-up y factory reset

| Caso | Tipo | Entrada y procedimiento | Resultado esperado | Resultado observado | Herramienta / evidencia |
|---|---|---|---|---|---|
| BU-01 | Integración host | Iniciar estado limpio y consultar controlador | `needs_setup`, sin abrir cámara/modelo antes de guardar; valores iniciales coherentes | Caso `test_clean_bringup_defaults` aprobado en CTest registrado | CTest `inference_only`; `native/tests/test_inference_only.cpp` |
| BU-02 | Integración host | Guardar configuración y cambiar modelo con tamaño anterior | Entrada tomada del manifest, perfil persistido y fuente iniciada | `test_multithread_and_models` y Chrome completaron guardado/cambios de preset | CTest + `tests/test_dashboard_browser.cjs` |
| FR-01 | Integración host | Configurar, cambiar modelo y enviar reset confirmado | Workers detenidos; archivos de pesos conservados; vuelta a bring-up | `test_model_capabilities` y Chrome completaron reset y comprobaron estado/capacidades | CTest `inference_only`; Chrome/CDP |
| FR-02 | Integración física específica | En Raspberry: reset→seleccionar USB/modelo→guardar→ver funcionamiento | Nueva configuración usable después del reset | **No registrado por caso**; implementación Raspberry global sí confirmada | Manual y acta de ensayo físico; no se inventa una ejecución |
| BU-03 | Integración con usuario no experto | Seguir manual desde equipo sin configurar | Completar configuración e interpretar estado/errores | **No registrado por caso**; manual disponible | Manual + registro del operador y verificador |

Responsable de integración: **Sergio Alejandro Gil Rios**. Responsable de modelo:
**Jeronimo Novoa Giralda**. Responsable de arquitectura y flujos de verificación:
**Sebastion Torres Gamboa**. Los tests host fueron ejecutados con asistencia
Codex según los registros; verificador humano individual de cada caso: **No
registrado**. Las responsabilidades no sustituyen la identidad del ejecutor.

## Matriz consolidada por escenario

| ID | Escenario | Tipo | Estado y evidencia | Responsabilidad de implementación | Verificación |
|---|---|---|---|---|---|
| ACA-01 | Equipo de máximo cuatro personas | Documento | Documento disponible; docs/team_contributions.md | Sergio Alejandro Gil Rios (integración); Jeronimo Novoa Giralda (modelo); Sebastion Torres Gamboa (arquitectura y flujos) | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| ACA-02 | Comunicación SBC–microcontrolador | Documento | Excepción reportada; docs/requirements.md: CTX-17 | Sergio Alejandro Gil Rios (integración); Jeronimo Novoa Giralda (modelo); Sebastion Torres Gamboa (arquitectura y flujos) | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| ACA-03 | Sensado de variable física mediante cámara USB | Hardware | Implementación confirmada por equipo; Confirmación del usuario en esta conversación; native/daemon/v4l2_camera.cpp; docs/team_contributions.md | Sergio Alejandro Gil Rios — integración de detección, cámara y Raspberry | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| ACA-04 | Bring-up con manual para usuario no experto | Integración | Parcial / falta evidencia; native/tests/test_inference_only.cpp::test_clean_bringup_defaults | Sergio Alejandro Gil Rios (integración); Jeronimo Novoa Giralda (modelo); Sebastion Torres Gamboa (arquitectura y flujos) | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| ACA-05 | Factory reset y retorno al bring-up | Integración | Parcial / falta evidencia; native/tests/test_inference_only.cpp::test_model_capabilities | Sergio Alejandro Gil Rios (integración); Jeronimo Novoa Giralda (modelo); Sebastion Torres Gamboa (arquitectura y flujos) | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| ACA-06 | Interfaz de usuario y seguimiento web | Integración | Parcial / falta evidencia; docs/benchmarks/yolofastestv2-pc/summary.md; templates/index.html; static/operation.js | Sergio Alejandro Gil Rios (integración); Jeronimo Novoa Giralda (modelo); Sebastion Torres Gamboa (arquitectura y flujos) | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| ACA-07 | Carcasa prototipo | Hardware | Parcial / falta evidencia; docs/history/verification-matrix-before-team-confirmation-2026-12-09.md: TEAM-03 | Construcción reportada en historial; responsable físico no actualizado en esta confirmación | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| ACA-08 | Instrumentación soft de recursos/periféricos/red | Integración | Parcial / falta evidencia; native/daemon/cpu_monitor.cpp + runtime.cpp::instrumentation_json | Sergio Alejandro Gil Rios — integración de detección, cámara y Raspberry | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| ENT-01 | Descripción y análisis de requerimientos | Documento | Documento disponible; docs/system_description.md y docs/requirements.md | Sebastion Torres Gamboa — arquitectura y flujos funcionales/de verificación | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| ENT-02 | Repositorio GitHub y fuentes reproducibles | Documento | Documento disponible; Historial Git/publicación main cc5a094; README.md; docs/rpi4_migration.md | Sergio Alejandro Gil Rios (integración); Jeronimo Novoa Giralda (modelo); Sebastion Torres Gamboa (arquitectura y flujos) | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| ENT-03 | Roles, actividades y aportes individuales | Documento | Documento disponible; docs/team_contributions.md | Sebastion Torres Gamboa — arquitectura y flujos funcionales/de verificación | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| ENT-04 | Declaración IA, chats y verificación | Documento | Documento disponible; docs/ai_usage.md | Sergio Alejandro Gil Rios (integración); Jeronimo Novoa Giralda (modelo); Sebastion Torres Gamboa (arquitectura y flujos) | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| ENT-05 | Video explicativo del sistema | Documento | Fuera del alcance solicitado; docs/video_script.md | Fuera del alcance solicitado | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| FUN-01 | Carga/integridad/clases y geometría del modelo | Integración | Prueba host OK; native/tests/test_yolofastestv2.cpp; native/tests/test_detector_reuse.cpp; models/yolofastestv2_knife_pistol_352_candidate/manifest.json | Jeronimo Novoa Giralda — modelo y aprendizaje automático | Codex — ejecución automatizada host registrada. Verificador humano de este caso: No registrado. |
| FUN-02 | Decodificación MJPEG UVC sin tablas DHT | Unitaria | Prueba host OK; native/tests/test_mjpeg_dht.cpp | Sergio Alejandro Gil Rios — integración de detección, cámara y Raspberry | Codex — ejecución automatizada host registrada. Verificador humano de este caso: No registrado. |
| FUN-03 | Inferencia autónoma y salida solo analizados | Integración | Prueba host OK; native/tests/test_inference_only.cpp::test_profile | Sergio Alejandro Gil Rios — integración de detección, cámara y Raspberry | Codex — ejecución automatizada host registrada. Verificador humano de este caso: No registrado. |
| FUN-04 | Cajas visibles, video continuo y retardo | Integración | Prueba host OK; native/tests/test_inference_only.cpp | Sergio Alejandro Gil Rios (integración); Jeronimo Novoa Giralda (modelo); Sebastion Torres Gamboa (arquitectura y flujos) | Codex — ejecución automatizada host registrada. Verificador humano de este caso: No registrado. |
| FUN-05 | Tracking confirmado y alineación temporal | Unitaria | Prueba host OK; native/tests/test_tracker.cpp | Sergio Alejandro Gil Rios (integración); Jeronimo Novoa Giralda (modelo); Sebastion Torres Gamboa (arquitectura y flujos) | Codex — ejecución automatizada host registrada. Verificador humano de este caso: No registrado. |
| FUN-06 | Detección manual a petición | Integración | Prueba host OK; native/tests/test_inference_only.cpp::test_manual_mode_switch; tests/test_dashboard_browser.cjs | Sergio Alejandro Gil Rios — integración de detección, cámara y Raspberry | Codex — ejecución automatizada host registrada. Verificador humano de este caso: No registrado. |
| FUN-07 | Enumeración y prueba exclusiva de USB | Hardware | Parcial / falta evidencia; native/daemon/runtime.cpp::cameras, camera_test | Sergio Alejandro Gil Rios — integración de detección, cámara y Raspberry | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| FUN-08 | Audio, deduplicación y cooldown | Unitaria | Prueba host OK; tests/test_alerts.cjs | Sergio Alejandro Gil Rios (integración); Jeronimo Novoa Giralda (modelo); Sebastion Torres Gamboa (arquitectura y flujos) | Codex — ejecución automatizada host registrada. Verificador humano de este caso: No registrado. |
| FUN-09 | Telemetría CPU por núcleo y por hilo | Unitaria | Prueba host OK; native/tests/test_cpu_monitor.cpp | Sergio Alejandro Gil Rios — integración de detección, cámara y Raspberry | Codex — ejecución automatizada host registrada. Verificador humano de este caso: No registrado. |
| FUN-10 | Documentación/diagramas con rutas acotadas | Integración | Prueba host OK; native/tests/test_inference_only.cpp::test_diagram_routes; docs/diagrams/checks/; docs/verification/README.md | Sebastion Torres Gamboa — arquitectura y flujos funcionales/de verificación | Codex — ejecución automatizada host registrada. Verificador humano de este caso: No registrado. |
| FUN-11 | Protección local y autenticación externa | Integración | Parcial / falta evidencia; native/daemon/runtime.cpp::authorize | Sergio Alejandro Gil Rios (integración); Jeronimo Novoa Giralda (modelo); Sebastion Torres Gamboa (arquitectura y flujos) | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| FUN-12 | Exportación/evaluación offline reproducible | Unitaria | Prueba host OK; tests/test_best_map_export.py; test_evaluation.py; test_ncnn.py; test_yolofastestv2_workflow.py | Jeronimo Novoa Giralda — modelo y aprendizaje automático | Codex — ejecución automatizada host registrada. Verificador humano de este caso: No registrado. |
| FUN-13 | Rendimiento sostenido y eficiencia en Pi | Hardware | Parcial / falta evidencia; docs/benchmarks/rpi4-initial/summary.md y benchmark.csv; docs/benchmarks/yolofastestv2-pc/summary.md | Sergio Alejandro Gil Rios — integración de detección, cámara y Raspberry | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| FUN-14 | Recuperación USB y persistencia al reinicio | Hardware | Parcial / falta evidencia; native/daemon/runtime.cpp | Sergio Alejandro Gil Rios — integración de detección, cámara y Raspberry | Verificador humano de este caso: No registrado. Confirmación del equipo y fuentes documentales identificadas en resultado. |
| FUN-15 | Presets e inferencia FastestV2 personalizados en dashboard | Integración | Prueba host OK; docs/benchmarks/yolofastestv2-pc/summary.md; models/yolofastestv2_knife_pistol_352_candidate_epoch60/manifest.json; static/operation.js; tests/test_mutation_queue.cjs | Sergio Alejandro Gil Rios (integración); Jeronimo Novoa Giralda (modelo); Sebastion Torres Gamboa (arquitectura y flujos) | Codex — ejecución automatizada host registrada. Verificador humano de este caso: No registrado. |
| INT-PI-01 | Integración operativa Raspberry Pi + cámara + detección en tiempo real | Confirmación del equipo | Implementación confirmada por equipo; Confirmación del usuario; docs/team_contributions.md; historial de integración del proyecto | Sergio Alejandro Gil Rios — integración en tiempo real y ejecución conjunta Raspberry/cámara; Jeronimo Novoa Giralda — modelo; Sebastion Torres Gamboa — arquitectura y flujos | Confirmación del equipo vía usuario. Identidad del verificador humano y acta por escenario: No registrados. |

La presentación HTML y el JSON añaden por fila los campos **entrada/acción,
resultado esperado, observado, herramienta, plataforma, fecha y límite**. Los
nombres de responsables se actualizaron según la distribución más reciente del
usuario; no representan autoría de cada línea ni aprobación individual de tests.

## Límites que permanecen identificados

La confirmación de la implementación Raspberry cierra su estado de integración
pendiente. No crea resultados de precisión/recall ni una medición sostenida por
modelo. Tampoco documenta por sí sola reinicio, desconexión/reconexión USB o reset
con operador no experto. Esos casos quedan claramente delimitados en sus filas,
con el resultado existente y la evidencia necesaria si se desea acreditarlos.

La excepción SBC–microcontrolador sigue reportada, sin nueva aprobación docente
adjunta en estos documentos. La carcasa tiene construcción reportada en el
historial; fotos e inspección se distinguen de esa confirmación. El video está
fuera del alcance solicitado y no se enumera como tarea de este cierre.

La [declaración de IA](06_declaracion_uso_ia.md) y su inventario explican el material disponible
sin presentar síntesis como conversaciones originales completas. El reporte de
[roles y aportes](05_roles_actividades_aportes.md) está redactado con las responsabilidades
confirmadas. El SHA exacto instalado en la placa solo debe completarse a partir
de la Raspberry.

## Trazabilidad histórica

Los registros anteriores se conservan en la [matriz histórica](../docs/history/verification-matrix-before-team-confirmation-2026-12-09.md).
Incluyen versiones Python/Lichee, mediciones previas y atribuciones personales
superadas; no son comandos vigentes ni nuevas ejecuciones. El estado de este
cierre es el de las tablas y [datos actuales](anexos/verificacion/data.json).
