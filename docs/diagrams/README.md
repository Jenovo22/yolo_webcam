# Diagramas interactivos del flujo actual

Los HTML incluyen SVG, estilos y visor y se pueden abrir sin conexión. GitHub muestra su fuente: descargue el HTML y ábralo en un navegador, o use los enlaces de Proyecto del daemon.

| Diagrama | Contenido | Especificación |
|---|---|---|
| [Usuario–programa](user-interaction.html) | Acciones del operador, respuestas, modos, recuperación y reset | [JSON](user-interaction.json) |
| [Interacción interna](interaction.html) | Dashboard, controlador, persistencia, cámara, YOLO, tracker y HTTP | [JSON](interaction.json) |
| [Funcional](functional.html) | Arranque, bring-up/prueba USB, manual/continuo, selección de salida, eventos, métricas y reset | [JSON](functional.json) |
| [Grafo del código](code-graph.html) | Archivos/clases, llamadas, transporte HTTP y dependencias de persistencia/modelo | [JSON](code-graph.json) |
| [Software](software.html) | Componentes, control y propiedad de estado | [JSON](software.json) |
| [Visión](vision.html) | Píxeles, tensor, ncnn, NMS y coordenadas de cajas propias | [JSON](vision.json) |
| [Video](video.html) | Captura, ranura reciente, inferencia, buffer temporal y tracker | [JSON](video.json) |
| [Optimizaciones](optimizations.html) | Trabajo evitado, memoria reutilizada y observación de recursos | [JSON](optimizations.json) |

## Contrato de cada bloque

La segunda línea del bloque muestra su **carpeta propietaria**. Componentes externos y carpetas generadas se identifican explícitamente. Las fichas bajo el gráfico tienen exactamente el mismo título y su ID técnico; cada ficha explica **carpeta, función, entradas y salidas**. Esto permite consultar detalles sin llenar las cajas de párrafos pequeños.

Seleccione el bloque o su marca `SRC` para explorar conexiones y fuentes. Cada fuente conserva archivo y rango de líneas. El visor ofrece búsqueda, zoom, foco, tema y exportación. Las fichas de contratos están debajo del lienzo: desplácese por la página para leerlas. La interfaz fija del visor conserva el fallback inglés de Archify; los contratos y diagramas del proyecto están en español.

El grafo de código distingue llamadas de clases de transporte HTTP/SSE. Sus notas describen también includes y enlaces CMake; no se presenta como un grafo exhaustivo generado automáticamente de todos los símbolos. El funcional agrupa funciones de bring-up y prueba temporal en un mismo bloque, con sus condiciones en la ficha y fuentes separadas. Las salidas de eventos, métricas, imagen manual y video son rutas distintas: los eventos no pasan por la compresión JPEG.

## Evidencia y límites

La revisión fijada es `caed00c9da5d1d945d90e32a808d0de61dcff25d`, repositorio `https://github.com/Jenovo22/yolo_webcam`, con enlaces `local-only`. La evidencia se verificó contra esa revisión comprometida, no contra líneas desplazadas por comentarios del árbol de trabajo. El comportamiento representado corresponde al flujo nativo que ya existía en esa revisión; las rutas para servir esta documentación se añadieron después.

El retardo, FPS y tamaños son ajustes solicitados, no rendimiento garantizado. Las alertas conservan resultados originales de YOLO; la confirmación del tracker afecta a la vista y no acredita reducción de falsos positivos. CPU por núcleo describe el sistema; TID describe hilos del proceso. `/proc/net/dev` informa tráfico agregado de interfaces y no atribuye todos esos bytes al daemon. El buffer puede no alcanzar el horizonte solicitado con fuentes grandes.

## Validación vigente

Los seis artefactos actuales pasaron `validate`, `deliver`, `check` estricto con procedencia y `browser-check` en Chrome. Los recibos corresponden al HTML exacto por SHA-256:

- [Funcional](checks/contracts-visible-functional/functional.finalize-summary.json).
- [Grafo de código](checks/contracts-visible-code-graph/code-graph.finalize-summary.json).
- [Software](checks/contracts-visible-software/software.finalize-summary.json).
- [Visión](checks/contracts-visible-vision/vision.finalize-summary.json).
- [Video](checks/contracts-visible-video/video.finalize-summary.json).
- [Optimizaciones](checks/contracts-visible-optimizations/optimizations.finalize-summary.json).

Se generaron capturas de temas claro/oscuro y se inspeccionaron visualmente las de **funcional y código a 1440×900 claro**: carpetas visibles, bloques legibles y rutas sin solapamientos de texto. En el funcional, la unión de dos rutas de arranque a captura muestra un puente de cruce; no representa una dependencia adicional. Los demás diagramas actuales tienen validación automática, sin nueva inspección visual individual.

[Capturas funcionales](checks/contracts-visible-functional/visual/functional.visual-check.html) · [Capturas del código](checks/contracts-visible-code-graph/visual/code-graph.visual-check.html).

Los recibos de otras carpetas `checks/` pertenecen a versiones previas y no sustituyen los enlaces vigentes anteriores. Los recibos contienen rutas absolutas del entorno de validación; el HTML y los enlaces de este índice son portables.

## Regeneración

`generate.py` regenera los seis JSON, no los HTML ni sus recibos. Después de cambiar el código, revise las fuentes y el commit antes de reutilizar evidencia. Con Archify instalado, desde la raíz:

```bash
python3 docs/diagrams/generate.py
ARCHIFY_CHROME=/usr/bin/google-chrome node /ruta/a/archify/bin/archify.mjs \
  finalize architecture docs/diagrams/functional.json docs/diagrams/functional.html \
  --repo-root "$PWD" --quality showcase \
  --out-dir docs/diagrams/checks/nueva-revision-functional --json
```

Los seis utilizan bloques de arquitectura; el nombre «funcional» indica su alcance de operación y decisiones. Repita el comando cambiando el nombre para cada JSON, en secuencia: la entrega bloquea el directorio mientras publica. Archify no es dependencia del daemon ni del navegador que abre los HTML.

## Interacción del usuario y del sistema (2026-12-09)

Los dos diagramas de interacción se reorganizaron como recorridos horizontales
con Archify 3.3.5. Sus fuentes están fijadas en
`08dce5379841ab9b723088aa75fdd807684e4742`. Sus bloques referencian archivos del
repositorio; las fichas ofrecen detalles al seleccionarlos. Las rutas del servidor y los enlaces documentales ya forman parte de ese corte.

- [Usuario–programa](user-interaction.html): preparación, guardado, captura manual,
  continuo con seguimiento, consulta de alertas/métricas y reset.
- [Interacción interna](interaction.html): responsables de cada intercambio HTTP,
  configuración, inferencia, seguimiento y publicación de video.
- [Guía de interacción](../user_interaction.md): tabla de acciones/respuestas y
  manejo de errores para operar el dashboard.

Ambos HTML pasaron validación, procedencia y comprobación automatizada en Chrome.
La revisión de la disposición y sus capturas queda registrada en las carpetas de
verificación de cada diagrama. Los archivos publicados son copias idénticas
por SHA-256 de los artefactos comprobados: [recibo usuario](checks/user-interaction/user-interaction.finalize-summary.json)
y [recibo interno](checks/interaction/interaction.finalize-summary.json).
Las especificaciones conservan el destino original `.archify/`; para regenerar,
use el JSON y ese destino desde la raíz y publique una copia solo tras un finalize
correcto. Los seis diagramas anteriores conservan sus recibos y corte de fuentes;
no fueron regenerados ni constituyen pruebas nuevas de los modos corregidos.

### Disposición horizontal

Cada fila es un recorrido de izquierda a derecha. Los rótulos de bloque resumen
la acción y su respuesta; los detalles y enlaces al código se consultan al
seleccionar el bloque. Manual, seguimiento y solo analizados son alternativas.
Se mantiene el tamaño de lectura; si una ventana es baja, el contenido puede
requerir scroll. Use los controles de zoom o pantalla completa del visor.

[Revisión visual del usuario](checks/user-interaction/layout-review.md) ·
[Capturas del usuario](checks/user-interaction/visual-horizontal/user-interaction.visual-check.html).

Archify está actualizado a 3.3.5 en el entorno de autoría; doctor correcto. La
versión anterior 3.0.1 se conservó como copia de respaldo fuera del repositorio.
El visor entregado sigue siendo HTML autónomo y no instala Archify en la Raspberry.

[Revisión visual interna](checks/interaction/layout-review.md) ·
[Capturas internas](checks/interaction/visual-horizontal/interaction.visual-check.html).
Los dos diagramas caben en cuatro recorridos horizontales; las explicaciones
extensas se mantienen en el panel del bloque para no reducir los rótulos.
