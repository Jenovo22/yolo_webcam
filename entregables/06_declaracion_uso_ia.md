# Declaración de uso de inteligencia artificial

## Declaración del equipo y alcance

Durante el desarrollo de Linux Cam se utilizó asistencia de **ChatGPT/Codex**
para analizar requisitos, proponer y editar código, diagnosticar errores,
preparar exportaciones y mediciones, redactar documentación y generar diagramas.
La IA intervino mediante conversaciones, prompts de trabajo, lectura del
repositorio, ejecución de comandos y pruebas autorizadas y herramientas de
visualización. La selección de requisitos, la integración y la entrega del
sistema corresponden al equipo.

Este documento consolida el uso conocido desde la contextualización del PC y
Lichee hasta el runtime C++/ncnn y su integración actual en Raspberry Pi 4.
**La implementación Raspberry+cámara+detección en tiempo real está confirmada
por el usuario/equipo.** Esta edición documental no repite una sesión física ni
atribuye a esa confirmación ensayos de reset, reboot o exactitud no registrados.
El video está excluido del alcance solicitado para esta consolidación.

Los nombres de variantes de modelos de IA mencionados en notas históricas se
conservan en el archivo anterior como contexto. No se asigna un modelo o versión
exacta a sesiones cuyos metadatos originales no están disponibles.

## Momentos, mecanismos y propósitos

| Etapa | Uso de IA y mecanismo | Propósito | Resultado conservado |
|---|---|---|---|
| Contextualización y requisitos | Conversación y contraste del enunciado con archivos locales | Organizar alcance, requisitos y entregables | Descripción, requisitos, manual y matriz inicial |
| Diseño de arquitectura y flujos | Análisis de código, CodeGraph cuando respondió y lecturas dirigidas cuando no | Explicar responsabilidades, concurrencia y recorridos de usuario/verificación | Arquitectura, mapa, catálogo funcional y diagramas con referencias |
| Implementación e integración | Sugerencias y edición de C++/JavaScript/HTML, revisión de CMake y V4L2 | Integrar cámara, detector, HTTP, UI y métricas con consumo acotado | Daemon nativo, dashboard, workers separados y configuración persistente |
| Modelo y exportaciones | Asistencia para preparar herramientas, manifiestos y comprobar conversiones | Conservar las clases knife/pistol y ejecutar pesos personalizados con ncnn | Exports YOLOv8 y candidatos FastestV2 épocas 52/60; no se atribuye a la IA todo el entrenamiento |
| Optimización | Lectura de código, análisis de mediciones y generación de protocolos | Reducir carga, reutilizar memoria, seleccionar hilos, entrada y límites de FPS | Perfiles, pools, buffer de video, mediciones host/Pi con sus alcances |
| Diagnóstico de fallos | Análisis de errores aportados, cambios y pruebas de regresión | Corregir guardados, cambio de modelo, captura manual y preview/seguimiento | Manifest automático, FIFO, modos configurables y suscripción de video corregidos |
| Documentación y presentación | Redacción asistida y Archify 3.3.5 | Hacer entendible el producto y permitir trazabilidad al código | Manual, guías y diagramas horizontales, con validación y capturas |
| Cierre de entrega | Consolidación de documentos y confirmaciones actuales | Redactar aportes individuales y separar implementación, pruebas y evidencia | Matriz, reporte de equipo y esta declaración con anexos |

## Resultados de los chats y material adjunto

Los [anexos de IA](anexos/ia/README.md) reúnen los materiales disponibles:

1. [Prompts y resultados](anexos/ia/results-and-prompts.md): extractos reales de solicitudes
   de esta conversación, artefactos obtenidos y comprobaciones asociadas.
2. Copias íntegras de los dos Markdown aportados en la carpeta de trabajo:
   [contexto inicial](anexos/ia/sources/contexto-y-requisitos-original.txt) y
   [guía para el agente de Raspberry](anexos/ia/sources/guia-agente-raspberry-original.txt).
3. [Inventario SHA-256](anexos/ia/sources/inventory.json) que identifica las copias.
4. Bitácoras de exportación y empaquetado y registros de pruebas/benchmark
   enlazados desde el índice de anexos.

**Naturaleza del material:** las guías son prompts; las bitácoras son resultados
narrativos y técnicos; los extractos son partes de la conversación disponible.
No existe en los archivos revisados una exportación completa de todas las
sesiones. Este límite se declara expresamente; no se inventan respuestas,
conversaciones completas, adjuntos o aprobaciones. Los resultados disponibles
quedan incluidos y trazados sin presentarlos como una transcripción íntegra.

## Cómo se verificaron información y código asistidos por IA

| Método | Aplicación y evidencia | Qué permite afirmar |
|---|---|---|
| Contraste con fuentes del proyecto | Código y llamadas, CMake, manifests, rutas HTTP y enlaces documentales | Que los documentos y propuestas corresponden a la implementación inspeccionada |
| Hashes y paridad de exportación | Bitácoras de export; nombres/clases/dimensiones; SHA-256 de param/bin y comparación de tensores/cabezas | Integridad y concordancia de conversión en entradas registradas, no precisión estadística |
| Pruebas unitarias C++ | CTest: MJPEG/DHT, decoder FastestV2, reutilización de detector, tracker y CPU | Contratos sintéticos de las unidades; suite registrada6/6 |
| Integración de runtime | `test_inference_only.cpp`: configuración, tamaño heredado, manual/continuo, JPEG y reset | Comportamiento del servicio con fixtures/fuente sintética; incluye bring-up/reset de software |
| Pruebas JavaScript | `tests/test_mutation_queue.cjs`, `tests/test_alerts.cjs` | FIFO, recuperación y política de audio; no latencia audible física |
| Navegador y HTTP reales en PC | `tests/test_dashboard_browser.cjs`, smokes de rutas y recibos Archify | Controles/guardados, captura puntual, preview, seguimiento configurado y documentos servidos |
| Mediciones instrumentadas | JSON/CSV de benchmarks y lectura de `/proc`/telemetría | Rendimiento de cada ensayo con su modelo/plataforma; no extrapolación de PC a Pi |
| Contraste por el equipo | Responsabilidades y confirmación de operación Raspberry/cámara aportadas por el usuario | Integración física reportada por el equipo; no identifica quién ejecutó cada test automatizado |

Las fuentes y los límites están en la [matriz](03_matriz_verificacion.md) y el
[registro de verificación](anexos/verificacion/README.md). En el cierre se reejecutaron CTest 6/6, Node FIFO/audio y Chrome con resultado
correcto; el [resumen de ejecución](anexos/verificacion/delivery-close-host.json)
identifica plataforma y alcance. Los benchmarks y probes históricos citados
no se volvieron a ejecutar ni se cuentan como mediciones nuevas. Los casos omitidos por dependencias en sesiones anteriores
no se presentan como aprobados; esos antecedentes conservan su contexto.

## Responsabilidad del equipo

| Integrante | Responsabilidad vinculada al uso y revisión de resultados |
|---|---|
| Sergio Alejandro Gil Rios | Integrar detección en tiempo real, cámara USB y ejecución Raspberry; contrastar el funcionamiento conjunto y los parámetros de operación |
| Jeronimo Novoa Giralda | Crear, ajustar y optimizar el modelo de aprendizaje automático; revisar clases, preparación de pesos y resultados de las herramientas de evaluación/exportación |
| Sebastion Torres Gamboa | Diseñar la arquitectura general y los flujos de código, operación y verificación; contrastar claridad, correspondencia documental y organización de las pruebas |

Estas responsabilidades provienen de la asignación explícita del equipo y no
constituyen autoría individual de cada línea generada con IA. Un responsable de
área tampoco se identifica automáticamente como ejecutor de una prueba: cuando
no hay registro personal, la matriz lo indica. Las herramientas automatizadas y
los agentes no se presentan como verificadores humanos ni como aprobación docente.

## Límites del alcance declarado

- Que el sistema funcione en Raspberry no prueba por sí solo todos los escenarios
  físicos de bring-up, factory reset, reinicio y recuperación USB.
- Las métricas de entrenamiento suministradas en registros de los candidatos no
  se declaran reproducidas por el asistente. La precisión/recall con escenas
  etiquetadas y la comparación de decoders mantienen su evidencia específica.
- La IA no certifica ausencia de errores, calidad del modelo ni aceptación
  académica. Los resultados se sostienen en las comprobaciones enumeradas.
- El [documento anterior](../docs/history/ai-usage-before-final-declaration-2026-12-09.md)
  queda como antecedente; reparto antiguo de roles, comandos históricos y tareas
  excluidas no sustituyen esta declaración vigente.
