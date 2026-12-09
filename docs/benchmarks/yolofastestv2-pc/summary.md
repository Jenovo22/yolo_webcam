# YOLO-FastestV2 personalizado: pruebas en PC

Fecha de ejecución: 2026-12-08. Base de código: `main` en `33a041a49d08a0d65187bd0340e8c01645106eed`, más los cambios locales de integración del dashboard. Equipo: Linux x86_64, Intel Core i5-1135G7, 8 CPU lógicas. Modelo: `models/yolofastestv2_knife_pistol_352_candidate`, FP32, entrada 352 × 352, clases `knife` y `pistol`.

## Build y carga nativa

Se compiló `linux_cam_daemon` con el ncnn host instalado. El comando `probe` terminó con `ok: true`, objetivo `host-cpu`, entrada 352 × 352 y primera inferencia de 7.98 ms. El RSS durante esa prueba fue 19.5 MiB.

## Inferencia C++ por hilos

Cada repetición ejecutó 5 inferencias de calentamiento y 100 mediciones con buffer BGR negro sintético de 320 × 240, confianza 0.35. El tiempo incluye resize/preprocesamiento, red ncnn y decoder/NMS; no incluye captura de cámara, JPEG, HTTP ni UI. La tabla reporta la mediana de las tres repeticiones por ajuste.

| Hilos | Latencia mediana | p95 mediano | FPS derivados de la mediana | RSS observado |
|---:|---:|---:|---:|---:|
| 1 | 4.691 ms | 5.263 ms | 213.2 | 28.0 MiB |
| 2 | 4.632 ms | 4.888 ms | 215.9 | 28.1 MiB |
| 4 | 4.801 ms | 5.414 ms | 208.3 | 28.1 MiB |

En este PC no se observa una mejora útil al usar cuatro hilos; para el runtime del host, uno o dos hilos son el punto inicial razonable. Estos FPS son inferencia aislada del detector, no FPS de cámara ni rendimiento esperado en Raspberry Pi.

## Dashboard y servicio completo sintético

El dashboard permitió elegir el preset **YOLO-FastestV2 personalizado · cuchillo y pistola · 352×352**; se mantuvieron independientes los campos de ancho y alto de captura. Con el servicio C++ en modo sintético, `/status` reportó modelo cargado, arquitectura FastestV2, ambos nombres de clase e inferencia activa. `/video_feed` entregó un fotograma JPEG analizado.

Se midieron 60.19 s después de 5 s de calentamiento, con fuente sintética 320 × 240, solicitud de captura/salida/inferencia de 60 FPS, un hilo, cajas habilitadas y un consumidor MJPEG conectado. El runtime se mantuvo `running` y `streaming` durante las 60 muestras:

- Contadores: 3,577 inferencias y 2,376 fotogramas publicados; tasa por contadores de 59.4 y 39.5 FPS, respectivamente.
- FPS de inferencia muestreados por `/status`: media 60.7, mediana 60.1. FPS de vista publicados: media 39.1, mediana 31.3.
- Latencia de inferencia reportada por el runtime: mediana de muestras 14.83 ms, p95 muestral 23.30 ms. No es una distribución de latencia por cuadro.
- Codificación JPEG reportada: mediana muestral 0.48 ms, p95 0.99 ms.
- CPU del proceso: mediana 50.8% de un núcleo. RSS mediano 29.6 MiB.
- El consumidor recibió 4,849,664 bytes MJPEG sin error.

La fuente de esta prueba fue sintética; no se abrió la cámara USB. Tampoco hay evaluación de exactitud con imágenes etiquetadas. Por ello esta evidencia verifica build, carga, integración y rendimiento del flujo sintético en el PC, pero no certifica detección correcta ni anticipa el rendimiento de la Raspberry Pi.

## Evidencia reproducible

- `host-detector-benchmark.json`: nueve ejecuciones completas, comandos, muestras, hashes del modelo y datos del host.
- `full-system-synthetic.json`: 60 muestras del servicio, métricas por núcleo, CPU/RSS, contadores y consumo MJPEG.

Comandos base utilizados:

```bash
cmake --build .runtime/native-build/bridge-host --target linux_cam_daemon -j2
.runtime/native-build/bridge-host/linux_cam_daemon probe \
  --model-dir "$PWD/models/yolofastestv2_knife_pistol_352_candidate" --threads 1
.runtime/native-build/bridge-host/linux_cam_daemon benchmark \
  --model-dir "$PWD/models/yolofastestv2_knife_pistol_352_candidate" \
  --runs 100 --warmup 5 --threads 1 --conf 0.35
```

## Pendiente para declarar el modelo validado

La diferencia del decoder está documentada en `docs/yolofastestv2.md`: el C++ selecciona una clase argmax por anchor y el NMS upstream puede emitir varias clases por anchor. Falta comparar salidas contra una referencia upstream y medir precisión/recall con imágenes representativas etiquetadas de cuchillos, pistolas y negativos. También falta repetir en Raspberry Pi 4 con su compilación nativa y cámara real; los resultados de este PC no sustituyen esa prueba.
