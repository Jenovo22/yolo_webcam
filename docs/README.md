# Documentación de Linux Cam

La ruta vigente es **cámara USB → V4L2 → ncnn/C++ → tracking/video HTTP → navegador**, con Raspberry Pi 4 como destino actual. El servidor Flask anterior se retiró; Python se utiliza para exportar y evaluar en PC.

## Lectura recomendada

| Necesidad | Documento |
|---|---|
| Operar, probar la USB y recuperar la configuración | [Manual de usuario](user_manual.md) |
| Entender las acciones del usuario y las respuestas del programa | [Guía de interacción](user_interaction.md) y [diagrama del usuario](diagrams/user-interaction.html) |
| Seguir mensajes internos entre dashboard, servidor, cámara y modelo | [Interacción técnica horizontal](diagrams/interaction.html) |
| Entender componentes, concurrencia y responsabilidades | [Arquitectura](architecture.md) |
| Explorar diagramas interactivos de software, visión, video y optimización | [Diagramas](diagrams/README.md) |
| Encontrar funciones, archivos y puntos de extensión | [Mapa de código](code_map.md) |
| Consultar entradas, salidas y referencias de cada función | [Catálogo funcional](functional_catalog.md) |
| Explicar de dónde salen las cifras del dashboard | [Origen de métricas](dashboard_metrics.md) |
| Presentar las pruebas, evidencia y pendientes con filtros | [Matriz visual](verification/index.html) |
| Seguir decisiones y modos de operación | [Diagrama funcional](diagrams/functional.html) |
| Explorar relaciones entre archivos y módulos | [Grafo del código](diagrams/code-graph.html) |
| Compilar, ejecutar y consultar el contrato HTTP | [Runtime C++](native_runtime.md) |
| Instalar en la placa actual | [Raspberry Pi 4](rpi4_migration.md) |
| Comprender perfiles propios y mediciones | [Rendimiento de pesos personalizados](rpi4_custom_performance.md) |
| Comprender la exportación desde best.pt | [Exportación ncnn](exportacion-best-map-ncnn.md) |
| Revisar YOLO-FastestV2, el candidato personalizado y sus pruebas en PC | [YOLO-FastestV2](yolofastestv2.md) y [benchmark PC](benchmarks/yolofastestv2-pc/summary.md) |
| Revisar qué se retiró y qué dependencias siguen activas | [Limpieza del repositorio](repository_cleanup.md) |
| Conocer propósito y límites | [Descripción del sistema](system_description.md) |

## Entrega académica y evidencia

[Carpeta consolidada de entregables](../entregables/README.md): copias de los seis
entregables solicitados, con anexos de pruebas e IA; video excluido.

- [Requisitos](requirements.md) y [matriz de verificación](verification_matrix.md).
- [Roles y aportes](team_contributions.md), [declaración de IA](ai_usage.md) y [anexos de prompts/resultados](ai/README.md). El video se excluye de este cierre.
- [Revisión de código](code_review.md), [historia documental](history/README.md) y [registros originales](history/task-logs/).

Los registros históricos conservan nombres de módulos eliminados y mediciones de Python/Lichee: son antecedentes, no comandos vigentes ni validación del runtime Pi 4. Los resultados físicos y la precisión etiquetada deben documentarse por plataforma, duración y escena. La excepción SBC–microcontrolador permanece documentada; no se implementa un subsistema nuevo.

El dashboard sirve un conjunto cerrado de Markdown por `/documents/*`; `/documents/manual` ofrece el manual y `/documents/index` este índice. Los enlaces relativos se consultan en el repositorio. Los HTML interactivos se abren desde su índice local o desde Proyecto: `/diagrams/*` sirve los diagramas permitidos y `/verification.html` la matriz visual. `/documents/functions` y `/documents/metrics` exponen los catálogos como texto. Estas rutas de lectura no ejecutan inferencia.

## Estado operativo vigente

El selector incluye YOLOv8 rectangular 320×256 y los candidatos FastestV2 épocas 52/60.
El servidor obtiene el tamaño de entrada del manifest al cargar, guardar y resetear;
el ancho/alto USB son independientes. Los cambios se guardan en orden desde cada
navegador y muestran su estado; una operación completada debe contrastarse con el
estado de captura e inferencia. Los modos manual, continuo con seguimiento y solo
analizados se eligen en `/control`, incluso con un arranque `--inference-only`.
El perfil nuevo de Pi 4 usa cuatro hilos; las configuraciones persistidas conservan
su ajuste hasta volver a guardarlo. La matriz distingue las regresiones de PC con
fuente sintética de la validación física y de precisión pendiente.

## Cierre de entregables

La implementación Raspberry con cámara y detección en tiempo real está
confirmada por el equipo. La [matriz vigente](verification_matrix.md) contiene
29 escenarios, resultados y límites; el [reporte individual](team_contributions.md)
recoge la distribución actual de Sergio Alejandro Gil Rios, Jeronimo Novoa
Giralda y Sebastion Torres Gamboa. La [declaración de IA](ai_usage.md) reúne momentos,
mecanismos, propósitos, resultados y comprobaciones; los [anexos](ai/README.md)
conservan el material aportado y su procedencia. Los estados históricos no
sustituyen este cierre. La matriz separa confirmación del equipo de cada ensayo
registrado y no afirma la ejecución de casos físicos sin acta.
