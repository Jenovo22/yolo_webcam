> Archivo histórico anterior al cierre actual. Se conserva el contenido y se adaptan los enlaces a esta ubicación; las atribuciones y pendientes vigentes están en los documentos principales.

# Uso de inteligencia artificial

## Estado vigente tras limpieza (2026-12-06)

El runtime operativo es C++/ncnn en Raspberry Pi 4/PC. Se retiraron Flask, sus módulos exclusivos y las pruebas del servidor histórico. Las herramientas offline que permanecen pasan **32/32 tests Python** y la política de audio **15 aserciones Node**; la suite nativa actual cuenta con **6 tests CTest** (resultado host del cambio documentado, sin cámara física). No confundir los conteos históricos de abajo con cobertura actual. Véase [registro de limpieza](../repository_cleanup.md), [arquitectura](../architecture.md) y [diagramas](../diagrams/README.md).

La asistencia Codex de esta actualización revisó imports y rutas CMake/HTTP, retiró código duplicado, reorganizó documentación y contrastó funcionamiento con fuentes. Las verificaciones automáticas no son revisión humana ni pruebas Pi 4. No se produjeron transcripciones completas ficticias ni se atribuyeron ejecuciones a integrantes sin evidencia. Precisión etiquetada, rendimiento sostenido, video y exportaciones completas de chats siguen pendientes.

## Registros históricos preservados

Las instrucciones y nombres de archivo que siguen documentan versiones anteriores; algunos ya se retiraron y no deben ejecutarse como guía actual.

Esta declaración distingue los registros disponibles, la confirmación del equipo y las verificaciones técnicas. La revisión humana por cada integrante de su propia área está confirmada por el equipo; no equivale a una aprobación cruzada ni atribuye correcciones individuales.

| Herramienta/modelo | Propósito conocido | Base de la afirmación | Verificación y límite |
|---|---|---|---|
| ChatGPT | Uso de asistencia de IA confirmado por el equipo; no se especifica una tarea individual adicional | Confirmación del equipo | Historial/exportación completa no disponible; no se inventa transcripción |
| GPT-6 Luna | Nombre de modelo confirmado por el equipo y modelo de esta sesión | Confirmación del equipo y registro de sesión actual | No se atribuyen características o versiones de producto no verificadas |
| GPT-6 Terra | Nombre de modelo confirmado por el equipo | Confirmación del equipo | No hay exportación completa adjunta |
| Codex y agentes | Asistencia de implementación, lectura, edición y verificaciones automatizadas en los registros de trabajo previos | Historial documental y registros locales existentes | Las pruebas registradas son evidencia técnica de su alcance, no revisión humana |

### Registro histórico de ejecuciones conocido

| Fase registrada | Mecanismo | Evidencia / límite |
|---|---|---|
| Contextualización e implementación previas | Codex: lectura local/CodeGraph; lectura/edición y unittest | Conserva entradas de actividad previas. En aquella ejecución la suite registró 11 OK y 3 HTTP omitidas por Flask; fuentes/modelos controlados no acreditan hardware o precisión |
| Verificación local histórica | Codex coordinador; unittest, OpenCV/Ultralytics, cliente HTTP local, SIGTERM y `/proc` | Los conteos y pruebas REAL-01..09 constan en matriz; sin atribución personal por caso ni evaluación de precisión |
| Servicio local histórico | Codex coordinador; systemd de usuario, `systemd-analyze verify`, HTTP y monitor | Servicio local en loopback y mediciones puntuales descritas en matriz; no benchmark ni reboot probado |
| Ampliación funcional histórica | Codex; dobles controlados para cámara/runtime, unittest/HTTP, Node y fuentes instaladas | Suite y aserciones conservadas por snapshot; no hardware físico en esa ampliación. La matriz detalla prueba, método y límites |
| Esta consolidación documental | GPT-6 Luna, asistente de esta sesión; lectura local y edición documental | No se ejecutaron pruebas físicas, inferencia, servicio o benchmark. Se ejecutó solamente el test dirigido documentado en ODD; todos los casos se omitieron por Flask ausente |

## Métodos registrados

Los registros previos de uso de Codex se mantienen como historial, no como transcripciones completas: la documentación histórica identifica lectura local/CodeGraph; edición y unittest; dependencias CPU y ejecución de pruebas; OpenCV/Ultralytics, cliente HTTP local, SIGTERM y Monitor `/proc`; revisión de unidad de usuario; dobles controlados de cámara/runtime y métricas simuladas; y consultas a fuentes/docstrings instalados de Ultralytics. La [matriz](../verification_matrix.md) conserva resultados, contexto y límites de esas actividades. No se atribuyen estas ejecuciones a una persona del equipo cuando el registro no la identifica.

### Resumen de conversaciones disponible (no es una transcripción)

El siguiente registro resume temas y resultados identificables en el historial disponible del proyecto. No reproduce todos los prompts/respuestas ni sustituye las exportaciones originales de chats.

| Tema solicitado en las conversaciones | Resultado o artefacto relacionado | Cómo se comprobó y qué falta |
|---|---|---|
| Contextualizar el producto y organizar requisitos/entregables para detección de cuchillos y pistolas | Documentación de requisitos, descripción, manual, roles, matriz de verificación y declaración de IA | Contraste con archivos del repositorio y registros de prueba; faltan exportaciones completas y referencias compartibles de las conversaciones originales |
| Operar cámara USB, alertas e historial desde un dashboard entendible para usuarios no expertos | Pestañas Cámara/Proyecto, selección y prueba de cámara, modos manual/continuo, alertas visuales con sonido opt-in, historial y métricas | Sintaxis, pruebas automatizadas y flujos HTTP constan en los registros históricos; el usuario reportó uso de cámara en la Lichee, pero esta actualización no repitió pruebas físicas de navegador/audio |
| Mejorar rendimiento y preparar la transición de inferencia a C++/ncnn para Lichee RV Dock | Daemon C++17, captura V4L2/MJPEG optimizada, perfiles scalar/C906, modelo ncnn FP32 320 y export experimental FP16 320 | Se compilaron targets host y RISC-V según la revisión; los resultados de FP16 (~2,6 % más lento que FP32 en una prueba sintética de PC) no prueban precisión ni rendimiento en Lichee. No hay INT8 calibrado |
| Entender, revisar y mantener el sistema | Mapa de código, revisión técnica, runtime documentado y diagramas de arquitectura/ciclo de vida | Inspección de código y checks documentales; los diagramas pasaron la revisión de navegador/visual descrita en el historial. La modularización futura y pruebas C++ directas de V4L2/configuración/concurrencia siguen pendientes |
| Actualizar el repositorio y orientar la instalación | Commit `6968e07` publicado en `main`, con código, binarios y documentación | El remoto confirmó `a65fbec..6968e07 main -> main`; el árbol local mantuvo fuera experimentos 160×128 y borradores. No se repitió suite al publicar |

Los fragmentos de consola aportados por el usuario se usan como contexto de diagnóstico, no como ejecución independiente de esta sesión. La salida compartida de `doctor.py` identificó `riscv64` y kernel `Linux-7.0.0-31-generic-riscv64`; el usuario identificó Ubuntu 24.04.5 Server y la Lichee RV Dock. La aclaración identifica el objetivo, pero no prueba los casos físicos aún pendientes.

| Integrante | Verificación humana propia | Revisión cruzada | Estado |
|---|---|---|---|
| Jerónimo Novoa | Modelo, arquitectura general, procesamiento/pipeline/detecciones e integración lógica | Revisará integración embebida y resultados de rendimiento de Sergio Gil | Propia: confirmada; cruce asignado, aún no realizado |
| Sergio Gil | Linux embebido/Lichee, dependencias, cámara/periféricos, despliegue, instrumentación, rendimiento y pruebas en caliente | Revisará arquitectura/procesamiento implementados por Jerónimo Novoa; puede revisar integración física/carcasa de Sebastián Torres | Propia: confirmada; cruces asignados, aún no realizados |
| Sebastián Torres | Diseño visual, presentación, interacción y carcasa | Revisará presentación/interacción de Jerónimo Novoa y Sergio Gil | Propia: confirmada; cruce asignado, aún no realizado |

La declaración de IA, el resumen no literal de conversaciones disponibles y la confirmación de revisión humana propia por área están documentados. Las exportaciones completas de chats/transcripciones y referencias enlazables siguen pendientes si están disponibles; no se inventan conversaciones, prompts, resultados ni correcciones. Las pruebas automatizadas, integraciones HTTP y observaciones instrumentales descritas en registros son métodos/resultados técnicos, no sustitutos de la confirmación humana.

El equipo confirma revisión humana de cada integrante en su propia área. Las responsabilidades están descritas en [contribuciones](../team_contributions.md). No se dispone de una exportación completa de los chats o transcripciones; el entregable de declaración y revisión humana está completado, mientras las exportaciones/referencias reales siguen pendientes de adjuntar. No se fabrican chats ni correcciones.

## Evidencia y plataformas

El trabajo comenzó en PC Linux y luego se adaptó/comprobó en una Lichee RV Dock; el equipo confirma pruebas en caliente en ambas. El usuario identificó Ubuntu 24.04.5 Server y la salida previa de `doctor.py` reportó arquitectura `riscv64` y kernel `Linux-7.0.0-31-generic-riscv64`. No se dispone aquí de revisión exacta, RAM total, condiciones térmicas ni resultados por escenario. Los resultados cuantitativos PC que constan históricamente en la [matriz](../verification_matrix.md) conservan su origen y contexto. Además, el equipo reporta pruebas iniciales en PC Linux con **14–20 FPS** (rango, no promedio estadístico), **RSS 410,3 MB** y **20 ms de inferencia más anotación** (no extremo a extremo). Ninguna cifra se proyecta a Lichee.

La matriz conserva registros automatizados/unitarios/de integración y observaciones instrumentales previas por separado de las confirmaciones del equipo y de la evidencia adjunta. En una consolidación previa documentada, `python3 -m unittest discover -s tests -p 'test_web.py' -v` terminó con 10 casos omitidos porque Flask no estaba disponible en el intérprete activo; no se instaló ningún paquete ni se declara un pase. La suite completa no se repitió. No se puede atribuir quién ejecutó cada caso cuando el registro no lo identifica. Durante esta edición no se ejecutaron pruebas ni se accedió al hardware, ni se realizaron nuevas pruebas físicas, inferencias o benchmarks.

## Estado de pasos y pendientes de evidencia

El equipo definió como **pendientes** las pruebas de ciclo de vida en Lichee RV Dock (desconexión/reconexión USB, factory reset → bring-up, persistencia tras reinicio y estabilidad prolongada) y la evaluación de detección con dataset positivo/negativo etiquetado. No se actualizan a aprobadas por la sola identificación del hardware.

El paso documental inmediato está adelantado con los materiales disponibles: roles y aportes constan en [contribuciones](../team_contributions.md); este archivo resume el historial de IA disponible; y el [guion de video](../video_script.md) deja preparadas narración y tomas. Estos documentos no equivalen a revisión cruzada, grabación real o validación de modelo.

- Adjuntar exportaciones completas de chats existentes, si están disponibles, y vincularlas con actividades/resultados reales.
- Grabar el video siguiendo [el guion](../video_script.md) e incorporar el enlace cuando se publique.
- Incorporar fotografías de la carcasa cuando sean suministradas y completar la inspección; la falta actual de fotos no significa que no se haya construido.
- Ejecutar las revisiones cruzadas asignadas entre integrantes y registrar quién revisó qué evidencia.
