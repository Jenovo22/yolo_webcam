# Migración y optimización en Raspberry Pi 4 (ARM64)

> Este documento conserva mediciones originales de la migración. El estado actual reinstala tracking temporal, usa 320×256 por defecto en bring-up nuevo, salida 15 FPS, retardo 1500 ms y cuatro hilos en configuraciones nuevas de Pi. El selector incluye los candidatos FastestV2 personalizados épocas 52/60; ambos necesitan validación de precisión. Consulte [arquitectura vigente](architecture.md) y [manual](user_manual.md); las cifras siguientes pertenecen a las versiones indicadas, no son un rerun actual.

Registro de la migración del runtime nativo `linux_cam_daemon` (C++17 / ncnn) desde Lichee RV Dock (RISC-V) hacia Raspberry Pi 4 Model B con Ubuntu 24.04.5 LTS ARM64.

## 1. Auditoría real de hardware y plataforma

- **Placa:** Raspberry Pi 4 Model B Rev 1.4 (`4` núcleos ARM Cortex-A72, `1400000` kHz medidos en `scaling_cur_freq`)
- **Arquitectura:** `aarch64` (64 bits)
- **Sistema operativo:** Ubuntu 24.04.5 LTS (Noble Numbat), kernel `6.8.0-1064-raspi`
- **Memoria:** `7.6 GiB` RAM (`7.1 GiB` disponibles en reposo, sin swap)
- **Almacenamiento:** `59 GB` en `/` (`52 GB` libres)
- **Cámara física detectada:** `UVC Camera (046d:0809)` en `/dev/video0` y `/dev/video1` (`MJPG`)
- **Permisos:** se incorporó el usuario `linux-cam` al grupo `video` para acceso sin privilegios de `root` a `/dev/video0`.

## 2. Optimizaciones y cambios aplicados

1. **Target `rpi4` (`rpi4-arm64-neon-omp`):**
   - [native/build.sh](../native/build.sh) y [native/CMakeLists.txt](../native/CMakeLists.txt) agregan el target `rpi4` con `-O3 -mcpu=cortex-a72 -mtune=cortex-a72`, `NCNN_OPENMP=ON` (OpenMP 4.5), `NCNN_THREADS=ON` y `NCNN_RUNTIME_CPU=ON`, manteniendo intactos los targets RISC-V (`c906`, `c906-novec`, `riscv64-scalar`) y `host`.
   - `ncnn` (commit fijado `b764ebb660a108562bd2754911c0b76a607ac91b`) y `linux_cam_daemon` se compilaron de forma nativa en la Raspberry Pi 4 con GCC `13.3.0`.
2. **Soporte multi-hilo y tamaños flexibles:**
   - [native/daemon/runtime.cpp](../native/daemon/runtime.cpp), [native/daemon/main.cpp](../native/daemon/main.cpp), [templates/index.html](../templates/index.html) y [static/operation.js](../static/operation.js) habilitan `inference_threads` en rango `1–64` (con `--threads N` en `serve`), permiten cargar modelos YOLOv8 de dimensiones declaradas en `manifest.json` distintas de `320×320` (por ejemplo `640×640`) y exponen `p95_ms` en `benchmark`.
   - [native/run_daemon.sh](../native/run_daemon.sh) detecta `aarch64` automáticamente y soporta `--target rpi4`.
3. **Eliminación del tracker con retardo:**
   - Se revirtieron el tracker de cajas (`tracker.hpp` / `tracker.cpp`) y el buffer de retardo de un segundo introducidos en `d36fb5d`, conservando únicamente inferencia y detecciones directas de YOLO.

## 3. Resultados de verificación en ARM64

- **Tests nativos (`ctest --test-dir .runtime/native-build/test-rpi4`):** **3/3 OK** (`mjpeg_dht`, `inference_only`, `yolofastestv2`).
- **Probe del modelo:** `linux_cam_daemon probe --model-dir models/best_map_ncnn_320 --threads 3` -> `"ok":true`, `"target":"rpi4-arm64-neon-omp"`, `first_inference_ms: 243.765`, `rss_kb: 68280`.
- **Captura real de cámara USB (`detect-once` sobre `/dev/video0`, `320×240`, `MJPG`, `--threads 4`):**
  - `ok: true`, `target: "rpi4-arm64-neon-omp"`, `camera_open_ms: 579.14`, `decode_ms: 5.91`, `model_load_ms: 570.12`, `inference_ms: 210.53`, `rss_kb: 71088`.
- **Smoke HTTP (`native/run_daemon.sh --target rpi4 --host 127.0.0.1 --port 3001 --threads 4`):**
  - `GET /status` devolvió HTTP 200 con `"target":"rpi4-arm64-neon-omp"`, clases `["knife","pistol"]` y `inference_threads: 4`.
  - `GET /cameras` devolvió HTTP 200 listando `/dev/video0` (`UVC Camera (046d:0809)`) con `readable: true, writable: true`.

## 4. Benchmarks reales en Raspberry Pi 4

Mediciones ejecutadas en la placa con [native/benchmark_rpi4.py](../native/benchmark_rpi4.py) (`20` iteraciones medidas, `5` de calentamiento, entrada sintética `320×240`). Los datos completos en CSV están en [docs/benchmarks/rpi4-initial/benchmark.csv](benchmarks/rpi4-initial/benchmark.csv) y el resumen en [docs/benchmarks/rpi4-initial/summary.md](benchmarks/rpi4-initial/summary.md).

| Modelo | Hilos | Precisión | Entrada | Mediana (ms) | p95 (ms) | FPS (mediana) | RSS (MB) | Temp antes/después (°C) |
|---|---:|---|---|---:|---:|---:|---:|---|
| `models/best_map_ncnn_320` | 1 | fp32 | 320x320 | 430.42 | 431.27 | 2.32 | 74.1 | 59.4 -> 59.4 |
| `models/best_map_ncnn_320` | 2 | fp32 | 320x320 | 248.89 | 249.25 | 4.02 | 74.3 | 58.9 -> 59.9 |
| `models/best_map_ncnn_320` | 3 | fp32 | 320x320 | 216.01 | 216.59 | 4.63 | 74.1 | 60.4 -> 60.4 |
| `models/best_map_ncnn_320` | 4 | fp32 | 320x320 | **178.03** | **179.07** | **5.62** | 76.8 | 60.9 -> 61.8 |
| `models/best_map_ncnn_640` | 1 | fp32 | 640x640 | 724.93 | 1671.29 | 1.38 | 133.5 | 61.8 -> 60.4 |
| `models/best_map_ncnn_640` | 2 | fp32 | 640x640 | 931.28 | 940.72 | 1.07 | 133.7 | 60.4 -> 61.3 |
| `models/best_map_ncnn_640` | 3 | fp32 | 640x640 | 807.18 | 809.19 | 1.24 | 133.5 | 60.4 -> 61.8 |
| `models/best_map_ncnn_640` | 4 | fp32 | 640x640 | 645.66 | 649.56 | 1.55 | 145.4 | 61.8 -> 63.3 |
| `models/ncnn160-fp32` | 1 | fp32 | 160x160 | 125.18 | 125.52 | 7.99 | 59.0 | 63.3 -> 60.9 |
| `models/ncnn160-fp32` | 2 | fp32 | 160x160 | 79.80 | 80.28 | 12.53 | 58.9 | 60.9 -> 61.8 |
| `models/ncnn160-fp32` | 3 | fp32 | 160x160 | 73.43 | 73.88 | 13.62 | 59.8 | 61.8 -> 60.9 |
| `models/ncnn160-fp32` | 4 | fp32 | 160x160 | **64.38** | **64.87** | **15.53** | 59.5 | 60.9 -> 61.3 |
| `models/yolofastestv2_coco_352` | 1 | fp32 | 352x352 | 56.01 | 109.69 | 17.85 | 17.4 | 61.3 -> 62.3 |
| `models/yolofastestv2_coco_352` | 4 | fp32 | 352x352 | 68.50 | 68.77 | 14.60 | 17.5 | 61.3 -> 62.3 |

- **Configuración recomendada para YOLOv8 completo (`knife` + `pistol`):** `models/best_map_ncnn_320` con `4` hilos (`5.62 FPS`, `178.03 ms`) o `3` hilos (`4.63 FPS`) si se prioriza margen de CPU para captura/streaming simultáneo; `models/ncnn160-fp32` alcanza `15.53 FPS` (`64.38 ms`) como alternativa rápida de menor resolución (requiere evaluación con dataset etiquetado).
- `yolofastestv2_coco_352` es únicamente de referencia (COCO80 incluye `knife`, pero **no** incluye `pistol`).

## 5. Operación, servicio y rollback

### Arranque manual en la Raspberry Pi 4

```bash
cd ~/yolo_webcam
./native/run_daemon.sh --target rpi4 --host 127.0.0.1 --port 3001 --threads 4
```

### Servicio systemd (no habilitado automáticamente)

La plantilla [deployment/linux-cam-rpi4.service.example](../deployment/linux-cam-rpi4.service.example) puede instalarse como servicio de usuario o del sistema sin habilitarse de oficio:

```bash
mkdir -p ~/.config/systemd/user
cp ~/yolo_webcam/deployment/linux-cam-rpi4.service.example ~/.config/systemd/user/linux-cam.service
systemctl --user daemon-reload
systemctl --user enable --now linux-cam.service
```

Si se expone fuera de `127.0.0.1` (`--host 0.0.0.0`), configurar `DASHBOARD_USERNAME` y `DASHBOARD_PASSWORD` (HTTP Basic no cifra el tráfico).

### Rollback

- Este registro procede de `perf/rpi4-vision`; el flujo vigente está integrado en `main`. Para rollback seleccione una revisión conocida compatible y recompile; cambiar de rama por sí solo no restaura el binario ni su configuración.
- Para cambiar de modelo o hilos sin recompilar: ajustar `model_path` e `inference_threads` (el tamaño se obtiene del manifest) desde la interfaz `/control` o en `.runtime/config.json`.
- El runtime Python histórico se retiró. Para rollback use una revisión Git compatible con su configuración y recompile el daemon.


## Controles de video y correcciones de continuidad

En `/control` (o la página principal si se inicia sin `--inference-only`),
**Video mostrado** permite elegir `continuous` (cámara completa con cajas
estimadas entre resultados) o `inference` (solo el fotograma realmente
analizado). **Dibujar cajas** controla la superposición y se guarda como
`draw_boxes`; ocultarlas mantiene detecciones, alertas e historial. Ambos
campos persisten tras reiniciar. El modo manual conserva vista previa limpia
y resultado separado. `--inference-only` define valores iniciales continuos, pero respeta el modo
guardado: en manual `/` muestra el dashboard para permitir la captura puntual;
en continuo mantiene la vista mínima. `/control` siempre ofrece todos los controles.

El video continuo usa el último fotograma disponible, sin cola de imágenes.
El tracker C++ asocia clase/IoU/distancia y extrapola velocidad, con un máximo
de 64 pistas y caducidad de 1200 ms sin coincidencia; `TRACK` es una estimación y puede
desviarse con movimiento brusco u oclusiones. No ejecuta YOLO sobre cada frame.
Sin cajas activas o con `draw_boxes=false`, MJPEG pasa directamente al cliente
sin decodificar/recodificar. Un único JPEG de salida se comparte entre clientes.
Sin suscriptores se evita codificar la salida. El perfil actual comienza con
cuatro hilos y entrada 320; compare 2/3/4 hilos en la placa y 640 solo
con escenas representativas y medición de recursos. No se cambiaron librerías.

Un fallo al codificar JPEG ya no termina la captura ni se transforma en un
fallo definitivo de inferencia. `metrics.video_encode_errors` cuenta esos
fallos. El dashboard conserva el stream activo si demora `/status`; reintenta
cuando la imagen reporta un error real. Esto corrige rutas observadas en el
código que podían congelar u ocultar video; no identifica por sí solo la causa
de una caída física en Raspberry Pi sin sus logs.

La comprobación local usa cámara sintética y confianza cero para forzar el
camino de detección positiva, verifica que captura/publicación siguen avanzando
y comprueba cambio, persistencia y validación de estos controles. Ese umbral
pertenece solo al test y no valida precisión. La prueba física del cambio en
la Raspberry Pi y la medición sostenida continúan pendientes.

## Rendimiento conservando los pesos personalizados

El [procedimiento actualizado](rpi4_custom_performance.md) compara los perfiles
propios 320×320, 320×256 y 160×160, documenta los pools reutilizables y las nuevas etapas del
benchmark. El perfil 160 conserva cuchillo/pistola y el checkpoint de origen,
pero reduce detalle. Ajustar también los límites de captura e inferencia para
no conservar un tope heredado de 5 FPS; la selección del modelo no los cambia.

## Operación vigente y documentación

Los comandos y cifras de las secciones 1–4 describen la migración original.
Para actualizar el flujo actual, detenga la instancia identificada, actualice
`main`, recompile `bridge-rpi4` y reinicie. Recargue `/control`; una configuración
persistida conserva sus pesos y número de hilos. Seleccione y guarde explícitamente
el preset deseado y cuatro hilos si corresponde. No transfiera rutas absolutas del
PC: use una ruta de `models/` del clone de la Raspberry.

Consulte [manual](user_manual.md), [guía de interacción](user_interaction.md) y
[diagrama del usuario](diagrams/user-interaction.html). La configuración se guarda
en cola por navegador, el tamaño se normaliza desde el manifest y los modos manual
y seguimiento pueden cambiarse durante la operación. Los resultados host recientes
no sustituyen repetir captura real, temperatura, FPS sostenidos y precisión en Pi.
