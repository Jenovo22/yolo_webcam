# Revisión de código y decisiones de rendimiento

La referencia actual está en [arquitectura](architecture.md), [mapa de código](code_map.md) y [rendimiento propio](rpi4_custom_performance.md). La limpieza elimina el servidor Flask y sus módulos exclusivos; conserva la referencia Python/puente C utilizada por exportación y evaluación. Consulte el [registro de limpieza](repository_cleanup.md).

## Decisiones implementadas

- Separar captura e inferencia mediante una ranura del último frame.
- Perfil propio FP32 320×256 y pools ncnn reutilizados sin cambiar clases.
- MJPEG directo sin cajas; compresión solo con consumidores y límite de salida independiente.
- Buffer temporal acotado y tracker con timestamps, confirmación, suavizado y caducidad.
- Métricas separadas de espera de cámara, JPEG, CPU total, por núcleo del sistema y por hilo.
- Configuración atómica y unión de workers al cambiar/resetear, conservando el modelo.

## Límites pendientes

La inferencia sigue dependiendo principalmente de la red. Más hilos no siempre mejoran latencia por competencia con captura/JPEG; comparar en Pi. El buffer acotado puede no retener el horizonte solicitado a alta resolución, impidiendo salida retrasada; usar menor resolución o retardo cero. No hay optical flow ni suavizado que demuestre por sí solo precisión. Faltan clips etiquetados, carga prolongada, multicliente, temperatura y escenarios de recuperación físicos. INT8 requiere calibración real, no solo opciones de ncnn.
