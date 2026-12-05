# Guion del video explicativo

- **Duración objetivo:** 3 minutos 10 segundos (3:10).
- **Estado:** guion listo para grabar; el video no se ha grabado ni publicado.
- **Plataforma objetivo informada:** Lichee RV Dock con Ubuntu 24.04.5 Server y cámara USB.
- **Criterio de evidencia:** mostrar tomas reales del prototipo y marcar claramente los resultados pendientes. No fabricar detecciones, métricas, pruebas o capturas de la placa.

Este guion complementa el [manual de usuario](user_manual.md), la [descripción del sistema](system_description.md) y la [matriz de verificación](verification_matrix.md). Las tomas marcadas **PENDIENTE** deben grabarse en el equipo real antes de presentarlas como demostración.

## Storyboard

| Tiempo | Imagen y acción | Narración propuesta | Evidencia / estado |
|---|---|---|---|
| 0:00–0:15 | Título «Linux Cam» y toma general del prototipo con la cámara USB. | «Linux Cam es un prototipo de monitoreo visual que procesa imágenes localmente y busca objetos de las clases cuchillo y pistola.» | **PENDIENTE:** toma real de la cámara, la placa y la carcasa. No usar un render como si fuera el dispositivo. |
| 0:15–0:35 | Diagrama de bloques: cámara USB → Lichee RV Dock → daemon C++/ncnn → dashboard local. | «La cámara entrega los fotogramas al runtime nativo en C++. El motor ncnn ejecuta el modelo y el dashboard presenta la vista previa, el estado y los eventos.» | Se puede usar el diagrama de arquitectura del repositorio. **PENDIENTE:** toma del montaje real en la Lichee. |
| 0:35–0:55 | Primer plano de la placa y cableado; mostrar en pantalla la versión del sistema sin credenciales. | «La plataforma objetivo es una Lichee RV Dock con Ubuntu Server 24.04.5. La cámara se conecta por USB. La configuración predeterminada permite acceso local; el acceso por red requiere habilitarse explícitamente.» | **PENDIENTE:** grabar la placa real. La versión fue informada por el usuario; no presentar esta toma como prueba de rendimiento. |
| 0:55–1:20 | Abrir la pestaña Cámara. Mostrar selección de dispositivo, prueba de cámara y vista previa en vivo. | «En la pestaña Cámara, la persona operadora selecciona una fuente, puede comprobarla antes de guardarla y observa el video en directo. El sistema también permite elegir el modo manual o continuo.» | **PENDIENTE:** captura de pantalla real conectada a la Lichee. Evitar overlays o video simulado. |
| 1:20–1:45 | Mostrar una detección únicamente si ocurre con una escena de demostración real preparada por el equipo. Enfocar alerta e historial. | «Cuando el modelo produce una detección, el dashboard muestra la clase, la confianza y el momento del evento. La señal sonora es opcional y el historial permite revisar los eventos recientes.» | **PENDIENTE:** grabar una detección reproducible y conservar la escena usada. No editar cajas sobre el video ni llamar a esta toma una validación estadística. |
| 1:45–2:05 | Mostrar controles de captura manual/continua y tarjetas de rendimiento. | «En modo manual se analiza una captura cuando la persona lo solicita. En modo continuo, el runtime analiza fotogramas recientes y muestra métricas de operación, como FPS y latencia.» | **PENDIENTE:** grabar los valores reales, con modo, modelo, duración y dispositivo visibles o anotados. No reutilizar mediciones de PC como cifras de Lichee. |
| 2:05–2:25 | Abrir la pestaña Proyecto y mostrar manual, requerimientos y arquitectura. | «La pestaña Proyecto reúne instrucciones para el usuario y documentación técnica, incluidos requisitos, arquitectura y pruebas registradas.» | La documentación existe en el repositorio. **PENDIENTE:** toma real del dashboard con sus rutas de documentos disponibles. |
| 2:25–2:45 | Mostrar el procedimiento de bring-up y factory reset en la interfaz o mediante una secuencia de capturas reales. | «En el primer arranque, el usuario completa el bring-up. El factory reset devuelve el dispositivo al estado de configuración inicial para repetir ese proceso.» | **PENDIENTE:** ejecutar y grabar en la Lichee el ciclo reset → bring-up, incluida la persistencia que corresponda. Las pruebas HTTP históricas en PC no sustituyen esta evidencia. |
| 2:45–3:00 | Mostrar el estado del modelo y cerrar con la placa/prototipo. | «El modelo operativo de referencia es ncnn FP32 a 320 por 320. FP16 sigue en evaluación y todavía no hay un artefacto INT8 calibrado ni métricas de precisión con un conjunto etiquetado.» | Puede narrarse con la documentación actual. La prueba de calidad del modelo y la evaluación en Lichee están pendientes. |
| 3:00–3:10 | Pantalla final: nombre del proyecto, integrantes y enlace al repositorio. | «Linux Cam es un prototipo en validación. El video completo se acompañará de sus condiciones de prueba y de los resultados medidos.» | **PENDIENTE:** agregar integrantes, enlace definitivo y fecha de grabación/publicación. |

## Texto continuo para locución

> Linux Cam es un prototipo de monitoreo visual que procesa imágenes localmente y busca objetos de las clases cuchillo y pistola.
>
> La cámara entrega los fotogramas al runtime nativo en C++. El motor ncnn ejecuta el modelo y el dashboard presenta la vista previa, el estado y los eventos. La plataforma objetivo es una Lichee RV Dock con Ubuntu Server 24.04.5 y una cámara USB.
>
> En la pestaña Cámara, la persona operadora selecciona una fuente y puede comprobarla antes de guardarla. Puede usar detección manual o continua. Cuando el modelo produce una detección, el dashboard presenta la clase, la confianza y el momento del evento. La alerta sonora es opcional y el historial conserva los eventos recientes.
>
> El dashboard también ofrece métricas de operación y una pestaña Proyecto con el manual de usuario, los requisitos y la arquitectura. El bring-up configura el dispositivo por primera vez; el factory reset devuelve el sistema a ese estado inicial.
>
> El modelo de referencia actual es ncnn FP32 a 320 por 320. FP16 continúa en evaluación; todavía no hay un modelo INT8 calibrado ni una evaluación de precisión con un conjunto etiquetado. Las pruebas de ciclo de vida y la medición de calidad en la Lichee RV Dock siguen pendientes. Los resultados que se presenten deben indicar plataforma, configuración y condiciones de la prueba.
>
> Linux Cam es un prototipo en validación. Este video mostrará su funcionamiento observado y diferenciará las demostraciones de las pruebas de rendimiento y precisión.

## Lista de grabación y publicación

- Grabar la placa Lichee RV Dock, la cámara, la carcasa existente y el dashboard real; confirmar con el equipo qué detalles pueden mostrarse.
- Mostrar en terminal solo información no sensible. Ocultar contraseñas, tokens, datos personales y direcciones públicas que no deban difundirse.
- Registrar por separado modo de detección, modelo, resolución, duración y métricas mostradas. Identificar si la captura se tomó en PC o en Lichee.
- Para una detección de demostración, conservar la escena y etiquetarla como demostración funcional. No usarla como medida de precisión/recall; esas métricas requieren dataset etiquetado.
- Cuando se ejecuten, grabar las pruebas de desconexión/reconexión USB, factory reset seguido de bring-up, persistencia tras reinicio y estabilidad prolongada. Hasta entonces, mantenerlas narradas como pendientes.
- Incorporar fotografías de la carcasa y completar la inspección por el integrante asignado; la construcción fue reportada por el equipo, pero las fotos y la inspección siguen pendientes.
- Añadir créditos de Jerónimo Novoa, Sergio Gil y Sebastián Torres según sus aportes documentados; obtener la revisión cruzada antes de presentar el video como entrega final.
- Añadir subtítulos en español, fecha de grabación, enlace al repositorio y enlace final del video en el README/entrega.
