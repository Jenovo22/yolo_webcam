# Registro de integrantes y contribuciones

Equipo confirmado: tres integrantes. Las responsabilidades y verificaciones personales por área fueron confirmadas por el equipo; las revisiones cruzadas siguientes son asignaciones y ninguna se declara ejecutada.

| Integrante | Rol | Responsabilidades | Actividades realizadas | Funciones / características | Pruebas | Documentación | Contribuciones técnicas | Evidencia |
|---|---|---|---|---|---|---|---|---|
| Jerónimo Novoa | Modelo de IA y arquitectura general de firmware/software | Modelo, arquitectura, procesamiento, pipeline, detecciones e integración lógica | Desarrollo inicial en PC Linux y adaptación del sistema | Origen histórico: `inference.py`, `pipeline.py` (retirados); implementación actual en `native/daemon/detector.cpp` y `runtime.cpp` | Verificación personal de su área confirmada por el equipo; resultados por caso no atribuidos | Sin fechas o commits atribuidos | Modelo y lógica de procesamiento | Confirmación del equipo; no se adjunta evidencia individual adicional |
| Sergio Gil | Linux embebido / plataforma | Compatibilidad Lichee, dependencias, cámara/periféricos, despliegue, instrumentación y rendimiento | Adaptación y comprobaciones en caliente en plataforma; pruebas en caliente también en PC | Plataforma, cámara, periféricos, despliegue e instrumentación | Verificación personal de su área confirmada por el equipo | Sin fechas o commits atribuidos | Integración y comprobaciones de plataforma | Confirmación del equipo; modelo exacto, OS y resultados por escenario desconocidos |
| Sebastián Torres | Interfaz y presentación del sistema | Diseño visual, interacción de usuario y carcasa | Diseño y materialización física de la carcasa | Interfaz web y carcasa | Verificación personal de su área confirmada por el equipo; verificador propuesto para carcasa: Sergio Gil | Sin fechas o commits atribuidos | Presentación e interacción; carcasa completada | Carcasa reportada completada; fotografías pendientes de incorporación |

## Seguimiento de actividades

| ID | Fecha / periodo | Integrante responsable | Actividad planificada o realizada | Entregable / función | Estado | Revisión / verificador | Evidencia |
|---|---|---|---|---|---|---|---|
| ACT-001 | No especificado | Equipo | Desarrollo inicial en PC Linux y adaptación/comprobación en Lichee; pruebas en caliente en ambas plataformas | Prototipo y adaptación | Realizado según confirmación del equipo; escenarios individuales no atribuidos | Verificación personal por área confirmada | Confirmación del equipo; no se agregan fechas ni commits |
| ACT-002 | No especificado | Sebastián Torres | Diseño y materialización física de la carcasa prototipo | Carcasa | Completado según confirmación | Sergio Gil propuesto; revisión aún no declarada ejecutada | Fotografías pendientes de suministro |

## Asignación de responsabilidades

| Área | Responsable | Estado / evidencia |
|---|---|---|
| Lógica, modelo, pipeline e integración | Jerónimo Novoa | Responsable confirmado; verificación personal de área confirmada |
| Linux embebido, Lichee, dependencias, cámara/periféricos, despliegue e instrumentación | Sergio Gil | Responsable confirmado; verificación personal de área confirmada |
| Interfaz, interacción, presentación y carcasa | Sebastián Torres | Responsable confirmado; verificación personal de área confirmada; carcasa completada |
| Bring-up/reset transversal | Jerónimo: lógica; Sergio: integración de plataforma; Sebastián: interfaz; integración general: equipo | Responsabilidades acordadas; no se atribuyen ejecuciones por caso |
| Revisiones cruzadas | Sergio Gil revisa arquitectura/procesamiento de Jerónimo Novoa; Jerónimo Novoa revisa integración embebida/resultados de rendimiento de Sergio Gil; Sebastián Torres revisa presentación/interacción de Jerónimo Novoa y Sergio Gil; Sergio Gil puede revisar integración física/carcasa de Sebastián Torres | Todas asignadas; ninguna revisión ejecutada ni aprobada |

## Verificación humana y revisión cruzada

| Integrante | Verificación de su propia área | Revisión cruzada |
|---|---|---|
| Jerónimo Novoa | Confirmada por el equipo en modelo, arquitectura general, lógica, pipeline, detecciones e integración; casos individuales no atribuidos | Debe revisar integración embebida y resultados de rendimiento de Sergio Gil; pendiente, no realizada |
| Sergio Gil | Confirmada por el equipo en plataforma Linux/Lichee, dependencias, cámara/periféricos, despliegue, instrumentación, rendimiento y pruebas en caliente; casos individuales no atribuidos | Debe revisar arquitectura/procesamiento implementados por Jerónimo Novoa; puede revisar integración física/carcasa de Sebastián Torres. Pendientes, no realizadas |
| Sebastián Torres | Confirmada por el equipo en interfaz, presentación, interacción y carcasa | Debe revisar presentación/interacción de Jerónimo Novoa y Sergio Gil; pendiente, no realizada |

La confirmación de verificación propia no documenta automáticamente fecha, material revisado, persona ejecutora de un caso ni aprobación cruzada. No se agregan fechas, commits o nombres de pruebas individuales ausentes.
