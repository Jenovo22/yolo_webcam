# Revisión de código y optimización

## Alcance

Se revisó el flujo principal de operación C++/ncnn, la captura V4L2, el dashboard HTTP, el procesamiento del modelo, la organización del repositorio y la convivencia con el pipeline Python anterior. La revisión describe el árbol de trabajo del 5 de diciembre de 2026. `native/daemon/` todavía es código local sin commit y no corresponde al `HEAD` publicado en GitHub.

## Cambios aplicados en esta revisión

| Área | Cambio | Efecto esperado |
|---|---|---|
| Captura MJPEG | Mantener el fotograma comprimido de V4L2 y decodificarlo bajo demanda para inferencia | Evita decodificar cada fotograma solo para volverlo a codificar para el preview |
| Preview | Enviar el JPEG original cuando el origen ya es MJPEG; codificar fuentes BGR únicamente con clientes conectados | Menos CPU y copias en el camino de visualización |
| Inferencia continua | Usar una ranura del fotograma más reciente y un worker separado del loop de captura | Descarta trabajo vencido en vez de acumular latencia en una cola |
| Captura manual | Copiar una instantánea al aceptar la solicitud y decodificarla en el worker | La inferencia analiza el fotograma seleccionado y no bloquea la petición web |
| Organización documental | Mover bitácoras antiguas a `docs/history/task-logs/`, añadir mapa de código y separar guía vigente de antecedentes | Reduce ambigüedad al navegar y operar el repo |

El cambio de MJPEG conserva los valores de confianza, tamaño de entrada y umbral NMS. Por tanto, no se pretende cambiar el criterio de detección para ganar velocidad. El tiempo de procesamiento reportado en modo continuo incluye la decodificación del fotograma seleccionado y la inferencia ncnn.

## Hallazgos y decisiones

### Prioridad alta — `runtime.cpp` concentra demasiadas responsabilidades

El controlador combina parseo/persistencia JSON, autorización HTTP, bring-up/reset, configuración, coordinación de hilos, cámara, detección, estado, eventos, documentos e instrumentación en un archivo de alrededor de 1.800 líneas. Esto dificulta cambios localizados y revisión de concurrencia.

**Decisión:** no dividirlo mecánicamente junto con la optimización del camino caliente. Una extracción segura puede separar primero configuración y persistencia, luego estado/telemetría, y finalmente endpoints/operaciones, manteniendo una API del controlador pequeña. Cada paso debe preservar locking y ciclo de vida de los workers.

### Prioridad alta — falta validar el rendimiento en la placa objetivo

La compilación cruzada en el PC no prueba que el target C906 use instrucciones compatibles ni que la ruta vectorial funcione. El registro del proyecto incluye un fallo anterior por instrucción ilegal en C906. Tampoco se midieron aquí CPU, RSS, temperatura, FPS sostenido, latencia o precisión en Lichee.

**Decisión:** mantener fallback scalar y no afirmar aceleración RVV hasta correr localmente en la placa el probe aislado y una medición sostenida con cámara real. No se ejecutó acceso remoto ni de hardware.

### Prioridad alta — optimización de NMS condicionada a datos

La supresión no máxima ordena candidatos y compara cajas por clase; el coste puede crecer con la cantidad de propuestas que superan confianza. Añadir un límite previo podría reducir cálculo, pero cambiar el recall.

**Decisión:** no recortar candidatos ni cambiar umbrales sin imágenes y etiquetas representativas. El conjunto actual del repo no acredita evaluación de precisión suficiente para hacerlo con seguridad.

### Prioridad media — dos implementaciones del runtime

Python/Flask y C++/ncnn tienen caminos de cámara, estado y API parcialmente solapados. Los módulos Python también siguen siendo requeridos por importaciones y comandos de entrenamiento, exportación y evaluación.

**Decisión:** documentar cuál es el runtime de cámara principal y mantener compatibilidad Python. No mover los módulos de raíz hasta tener una estrategia de paquetes y revisar todas sus entradas.

### Prioridad media — cobertura nativa incompleta

El repo incluye pruebas de configuración, rutas web, eventos, frontend e integración sintética, pero no se identificó cobertura unitaria directa para V4L2, parser/configuración C++ y sincronización de los workers nativos. La cámara física y la inferencia sostenida dependen de hardware.

**Decisión:** no se ejecutaron pruebas en esta revisión. Como tarea siguiente, diseñar pruebas nativas con interfaces sustituibles para decodificación, selección de frame y gestión de configuración, y reservar la placa para bring-up y validación final.

## Verificación realizada

- Se inspeccionaron las rutas de captura, inferencia, manual job, servidor MJPEG/SSE, detector y punto de entrada.
- Compilaron los targets host, C906 con XTheadVector, C906 sin vector y RISC-V scalar. Los tres binarios RISC-V empaquetados coinciden con los SHA-256 y tamaños registrados en sus `build-info.json`. La compilación cruzada no sustituye ejecución en la Lichee.
- `git diff --check` pasó sin errores de whitespace.
- Los diagramas de arquitectura y ciclo de vida pasaron `finalize`, browser-check y visual-check en Chrome; se inspeccionaron capturas claras a 1440×900. No se ejecutaron suites de pruebas en esta revisión.

Para navegar responsabilidades y rutas de lectura, consulte el [mapa de código](code_map.md) y la [arquitectura](architecture.md).
