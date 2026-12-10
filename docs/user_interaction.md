# Interacción del usuario con Linux Cam

El operador utiliza el navegador en `/control`. El procesamiento y los archivos
permanecen en el equipo que ejecuta `linux_cam_daemon`; el navegador presenta la
imagen y envía decisiones. Con acceso por túnel SSH, `/control` se abre en el PC
sobre la escucha local reenviada. Consulte el [manual](user_manual.md).

[Diagrama usuario–programa](diagrams/user-interaction.html) ·
[Intercambios internos](diagrams/interaction.html)

## Cómo leer el diagrama

Cada fila se recorre de izquierda a derecha: preparación, una captura manual,
continuo y consulta/recuperación. Manual y continuo son alternativas; dentro de
continuo se elige video con seguimiento o solo fotogramas YOLO. Seleccione un bloque para ampliar sus detalles y fuentes.
El visor ofrece zoom y pantalla completa; conserva legibilidad con scroll cuando
la ventana es baja.

## Acciones y respuestas

| Acción del usuario | Respuesta del programa | Qué comprobar |
|---|---|---|
| Abrir `/control` | Presenta video, estado, controles e historial | Estado de fuente y errores; la cámara requiere permisos |
| Seleccionar cámara y Probar cámara | Prueba temporal y restauración del perfil anterior | Resolución y resultado; no guarda la fuente seleccionada |
| Elegir pesos | Completa ruta y entrada sugerida | Candidato época60: cuchillo/pistola352×352; YOLOv8 rectangular:320×256 |
| Guardar e iniciar | Encola la solicitud, valida, ajusta entrada desde manifest y guarda | Estado e historial de la operación; después consultar estado del runtime |
| Elegir Manual y guardar | Mantiene preview sin inferencia autónoma | Botón Detectar ahora disponible cuando está listo |
| Pulsar Detectar ahora | Analiza una copia del frame vigente y entrega resultado por ID | Imagen separada, hora y clases; no hay obligación de encontrar objetos |
| Elegir Continuo, Video continuo y cajas; guardar | Analiza al ritmo configurado y muestra estimaciones del tracker | Retardo1000–1500ms como inicio; las pistas requieren detecciones asociadas |
| Elegir Solo analizados y guardar | Publica cada frame al terminar la inferencia | Menor fluidez si YOLO es lento; sin interpolación entre resultados |
| Activar sonido y consultar alertas | Presenta avisos según eventos YOLO y política de audio | Un evento histórico no es una detección actual |
| Consultar rendimiento | Actualiza captura/vista/inferencia, CPU por núcleo y RSS | [Origen de métricas](dashboard_metrics.md); no confundir FPS distintos |
| Confirmar Restablecer configuración | Detiene workers y vuelve al bring-up | Conserva archivos de pesos y medios; hay que configurar de nuevo |

## Guardado y recuperación

Cada envío conserva una copia de los valores del formulario. El dashboard los
procesa en orden y muestra completado o fallo; el servidor serializa guardado,
prueba de cámara y reset. El tamaño de entrada se obtiene del manifest, tanto al
cambiar pesos como al recuperar perfiles anteriores. Una edición no se aplica
hasta pulsar Guardar e iniciar.

Los pesos deben ser un export ncnn compatible con manifest y archivos param/bin;
no se puede ejecutar un `.pt` directamente. Si un modelo es inválido, la
configuración se rechaza antes de reemplazar el perfil activo. Si falla la cámara,
revise el error y el estado de restauración. La vista previa se conecta cuando
hay captura activa; no necesita un JPEG previamente publicado.

`--inference-only` elige la presentación mínima para continuo y sus valores
iniciales; respeta la configuración guardada y permite cambiar a manual.
`/control` siempre da acceso al dashboard completo. En manual, `/` también
muestra los controles para solicitar una captura.

## Alcance y evidencia

El diagrama describe las interacciones verificadas contra `main` en `b0787c5`.
Las pruebas C++ y Chrome con fuente sintética cubren cambios de modo, publicación
de preview y resultado manual. No acreditan precisión de cuchillos/pistolas ni
calidad del seguimiento con objetos reales. Consulte la [matriz](verification/index.html)
y la [documentación de pruebas](verification/README.md).
