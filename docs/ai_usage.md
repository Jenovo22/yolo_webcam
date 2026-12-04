# Uso de inteligencia artificial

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

Los registros previos de uso de Codex se mantienen como historial, no como transcripciones completas: la documentación histórica identifica lectura local/CodeGraph; edición y unittest; dependencias CPU y ejecución de pruebas; OpenCV/Ultralytics, cliente HTTP local, SIGTERM y Monitor `/proc`; revisión de unidad de usuario; dobles controlados de cámara/runtime y métricas simuladas; y consultas a fuentes/docstrings instalados de Ultralytics. La [matriz](verification_matrix.md) conserva resultados, contexto y límites de esas actividades. No se atribuyen estas ejecuciones a una persona del equipo cuando el registro no la identifica.

| Integrante | Verificación humana propia | Revisión cruzada | Estado |
|---|---|---|---|
| Jerónimo Novoa | Modelo, arquitectura general, procesamiento/pipeline/detecciones e integración lógica | Revisará integración embebida y resultados de rendimiento de Sergio Gil | Propia: confirmada; cruce asignado, aún no realizado |
| Sergio Gil | Linux embebido/Lichee, dependencias, cámara/periféricos, despliegue, instrumentación, rendimiento y pruebas en caliente | Revisará arquitectura/procesamiento implementados por Jerónimo Novoa; puede revisar integración física/carcasa de Sebastián Torres | Propia: confirmada; cruces asignados, aún no realizados |
| Sebastián Torres | Diseño visual, presentación, interacción y carcasa | Revisará presentación/interacción de Jerónimo Novoa y Sergio Gil | Propia: confirmada; cruce asignado, aún no realizado |

La declaración de IA y la confirmación de revisión humana propia por área están completadas. Las exportaciones completas de chats/transcripciones y referencias enlazables siguen individualmente pendientes si están disponibles; no se inventan conversaciones, prompts, resultados ni correcciones. Las pruebas automatizadas, integraciones HTTP y observaciones instrumentales descritas en registros son métodos/resultados técnicos, no sustitutos de la confirmación humana.

El equipo confirma revisión humana de cada integrante en su propia área. Las responsabilidades están descritas en [contribuciones](team_contributions.md). No se dispone de una exportación completa de los chats o transcripciones; el entregable de declaración y revisión humana está completado, mientras las exportaciones/referencias reales siguen pendientes de adjuntar. No se fabrican chats ni correcciones.

## Evidencia y plataformas

El trabajo comenzó en PC Linux y luego se adaptó/comprobó en una plataforma Lichee; el equipo confirma pruebas en caliente en ambas. Los resultados cuantitativos PC que constan históricamente en la [matriz](verification_matrix.md) conservan su origen y contexto. Además, el equipo reporta pruebas iniciales en PC Linux con **14–20 FPS** (rango, no promedio estadístico), **RSS 410,3 MB** y **20 ms de inferencia más anotación** (no extremo a extremo). Ninguna cifra se proyecta a Lichee. No se conocen el modelo exacto, CPU, RAM, sistema operativo ni características eléctricas de la placa.

La matriz conserva registros automatizados/unitarios/de integración y observaciones instrumentales previas por separado de las confirmaciones del equipo y de la evidencia adjunta. En esta consolidación, `python3 -m unittest discover -s tests -p 'test_web.py' -v` terminó con 10 casos omitidos porque Flask no estaba disponible en el intérprete activo; no se instaló ningún paquete ni se declara un pase. La suite completa no se repitió. No se puede atribuir quién ejecutó cada caso cuando el registro no lo identifica. No hay hardware conectado en la etapa documental actual; no se realizaron nuevas pruebas físicas, inferencias ni benchmarks.

## Pendientes de evidencia

- Adjuntar exportaciones completas de chats existentes, si están disponibles, y vincularlas con actividades/resultados reales.
- Incorporar el enlace del video cuando se publique: **En elaboración — pendiente de publicación e incorporación del enlace**.
- Incorporar fotografías de la carcasa cuando sean suministradas; la falta actual de fotos no significa que no se haya construido.
