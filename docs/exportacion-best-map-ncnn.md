# Exportación y medición local de best_map

Se generaron dos modelos NCNN FP32, de 320 y 640 píxeles, a partir de `models/best_map.pt`. La comparación numérica con PyTorch pasó para un fotograma sintético; **no demuestra precisión de detección ni rendimiento en Lichee**. Los resultados completos y sus muestras están en `models/best_map_ncnn_measurements.json`.

## Artefactos y comprobaciones

| Entrada | Directorio | Grafo `.param` | Pesos `.bin` | Salida |
|---|---|---:|---:|---|
| 320 × 320 | `models/best_map_ncnn_320/` | 16.551 bytes | 12.049.608 bytes | 6 × 2.100 |
| 640 × 640 | `models/best_map_ncnn_640/` | 16.553 bytes | 12.125.208 bytes | 6 × 8.400 |

Los dos grafos se cargaron con NCNN y tienen una entrada `in0` y una salida `out0`. Cada directorio contiene `metadata.yaml` y `manifest.json`, con el tamaño, clases y hashes de los archivos. El origen es un modelo de detección con 3.011.238 parámetros, clases `{0: knife, 1: pistol}` y strides 8, 16 y 32. Su arquitectura utiliza bloques Conv, C2f, SPPF y una cabeza Detect; PNNX produjo grafos NCNN de 201 capas.

El checkpoint original almacena parámetros FP16. La exportación los convierte a FP32 sin modificar el archivo original; esto no recupera precisión que ya se hubiera perdido al guardar en FP16. Se solicitó `half=False` y PNNX registró `fp16 = 0` en ambas conversiones. El verificador recorrió los 64 bloques de convolución de cada archivo, comprobó sus etiquetas de pesos FP32 y contabilizó el archivo binario completo, incluidos los bloques `MemoryData`. NCNN también cargó ambos modelos con opciones FP16 deshabilitadas. SHA-256 inicial y final del checkpoint:

```text
1bd459304f6873b3e079035188f567d09798e0cc94cb5c8b178f3a5357255d2d
```

## Paridad y alcance

Se utilizó el mismo fotograma BGR sintético de 240 × 320, generado con NumPy y semilla 0, para los cuatro procesos. El preprocesado común aplica letterbox, RGB, formato CHW y normalización a `[0,1]`; el posprocesado común usa confianza 0,25 e IoU 0,7. La referencia PyTorch se carga en FP32 y se fusiona antes de inferir.

| Entrada | Tolerancia `rtol`/`atol` | `allclose` | Error absoluto máximo | Error absoluto medio | Detecciones |
|---|---|---|---:|---:|---|
| 320 | 0,001 / 0,001 | Sí | 0,00059509 | 0,00002057 | 0 en ambos |
| 640 | 0,001 / 0,001 | Sí | 0,00302124 | 0,00003938 | 0 en ambos |

El umbral de `allclose` combina la tolerancia absoluta con la relativa; por eso un error máximo superior a 0,001 puede pasar. La igualdad de listas vacías no valida cajas positivas ni exactitud de clases. No se encontró en el repositorio una imagen de escena local ni un dataset de validación etiquetado; la imagen disponible es un diagrama. No se calculó mAP. La ruta de entrenamiento en la metadata del checkpoint no demuestra disponibilidad local del dataset.

## Medición CPU

Host: Intel Core i5-10300H, x86_64, Linux 7.0.0-44, glibc 2.39; un hilo, tres iteraciones de calentamiento y diez medidas por configuración en **cuatro procesos separados**. Las condiciones y muestras exactas se registraron el 2026-12-05T00:26:26Z en el JSON. El pico `ru_maxrss` es el máximo del proceso en KiB en Linux, incluye importación y carga del modelo y no es memoria exclusiva de inferencia.

| Motor | Tamaño | Llamada al motor media / máxima (ms) | FPS de la llamada | Total medio / máximo (ms) | FPS total | Pico RSS (KiB) |
|---|---:|---:|---:|---:|---:|---:|
| PyTorch | 640 | 126,02 / 133,06 | 7,94 | 128,12 / 135,52 | 7,81 | 315.488 |
| NCNN | 640 | 116,70 / 124,31 | 8,57 | 118,80 / 126,18 | 8,42 | 174.456 |
| PyTorch | 320 | 36,84 / 40,03 | 27,15 | 37,45 / 40,60 | 26,70 | 283.568 |
| NCNN | 320 | 27,21 / 30,86 | 36,75 | 27,62 / 31,25 | 36,20 | 121.692 |

La columna de llamada al motor corresponde al campo histórico `inference` del JSON; **no mide únicamente la ejecución del grafo**. En PyTorch incluye la conversión de entrada de NumPy a tensor y la conversión de salida a NumPy; en NCNN incluye crear el extractor, preparar la entrada, extraer la salida y copiarla. También incluye el overhead de las respectivas llamadas.

«Total» incluye preprocesado, llamada al motor y ejecución del posprocesado; excluye carga inicial, cámara, anotación, codificación y servicio web. El posprocesado solo invoca NMS si hay candidatos que lleguen a esa etapa. La medición histórica no registró el número de candidatos ni si NMS se ejecutó: que las detecciones finales fueran vacías no permite determinarlo. FPS es `1000 / media_ms`, no una medición de una cámara. PNNX estimó 2,047 GFLOPs para 320 y 8,187 GFLOPs para 640: son **estimaciones del grafo**, no FLOPs medidos. Las mediciones son breves, de una sola ejecución y no predicen otras máquinas.

## Ejecución y seguridad

Entorno usado: `/tmp/opencode/ncnn-best-map-venv`; Python 3.12.3, torch 2.6.0+cpu, torchvision 0.21.0+cpu, Ultralytics 8.4.227, PNNX 20260526 y NCNN 1.0.20261020. El entorno es temporal. La versión de PNNX coincide con la requerida por el exportador instalado. No se usaron descargas de modelos ni servicios remotos durante la exportación.

El programa exige Linux con `libseccomp.so.2` y `/proc/self/fd`; falla si no puede instalar su filtro. Antes de importar Ultralytics cierra descriptores heredados no estándar, rechaza flujos estándar que sean sockets, establece `YOLO_OFFLINE=True` y `YOLO_AUTOINSTALL=False`, y bloquea syscalls de creación/conexión/envío de sockets e `io_uring_setup`. El filtro es heredado por el proceso PNNX. La prueba enfocada comprueba el bloqueo en un subproceso. El intento de usar `bwrap --unshare-net` falló por permisos; no se depende de él. La primera exportación exploratoria se repitió con el control adicional de descriptores. La exportación final usa además un directorio de trabajo temporal para evitar que archivos de depuración de terceros se creen o eliminen en el repositorio.

Cada proceso de medición ahora valida, antes de cargar el modelo, los hashes del `.param` y `.bin` frente al manifiesto, así como el tamaño y el hash del checkpoint de origen declarados. Esto detecta inconsistencias, pero no autentica un manifiesto y unos archivos modificados conjuntamente. El control se agregó **después** de la medición histórica; no se atribuye retroactivamente a esa ejecución. Una comprobación posterior sí confirmó que los hashes actuales coinciden tanto con sus manifiestos como con la procedencia registrada en el JSON histórico. No se regeneró ni modificó ese JSON.

Los siguientes comandos son los ejecutados; deben ejecutarse desde la raíz. Las exportaciones usan nombres de directorio fijos y **se niegan a reemplazarlos**; para repetirlas, primero es necesario preservar y retirar explícitamente los directorios generados. La medición acepta otro nombre de salida y también se niega a reemplazar un JSON existente. No modifique el checkpoint original. Redirigir las tres entradas/salidas a archivos o `/dev/null` es necesario si el ejecutor entrega streams de tipo socket.

```bash
env -i HOME=/tmp/opencode/ncnn-best-map-venv PATH=/tmp/opencode/ncnn-best-map-venv/bin:/usr/bin:/bin OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 PYTHONDONTWRITEBYTECODE=1 /tmp/opencode/ncnn-best-map-venv/bin/python tools/best_map_export.py export 320 </dev/null > /tmp/opencode/best_map_export_320.log 2>&1
env -i HOME=/tmp/opencode/ncnn-best-map-venv PATH=/tmp/opencode/ncnn-best-map-venv/bin:/usr/bin:/bin OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 PYTHONDONTWRITEBYTECODE=1 /tmp/opencode/ncnn-best-map-venv/bin/python tools/best_map_export.py export 640 </dev/null > /tmp/opencode/best_map_export_640.log 2>&1
env -i HOME=/tmp/opencode/ncnn-best-map-venv PATH=/tmp/opencode/ncnn-best-map-venv/bin:/usr/bin:/bin OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 PYTHONDONTWRITEBYTECODE=1 /tmp/opencode/ncnn-best-map-venv/bin/python tools/best_map_export.py measure models/best_map_ncnn_measurements.json --runs 10 --warmup 3 </dev/null > /tmp/opencode/best_map_measurement.log 2>&1
/tmp/opencode/ncnn-best-map-venv/bin/python -m unittest discover -s tests -p test_best_map_export.py -v
git diff --check
sha256sum models/best_map.pt
```

La prueba enfocada tuvo RED al faltar inicialmente el módulo y RED al faltar el verificador de pesos; una prueba adicional también falló por un error en su propio manejo de sockets y se corrigió. En la corrección posterior, la prueba de archivos alterados falló inicialmente: una subprueba llegó a intentar cargar NCNN y otra produjo un error de reimportación de NumPy al restaurar los módulos simulados. Después del cambio, **5 pruebas pasaron**, incluida la comprobación de `.param` y `.bin` alterados antes de cargar cualquiera de los dos motores. Los dos comandos históricos de exportación y el de medición terminaron con código 0; no se repitieron para esta corrección. Los logs temporales registraron `fp16 = 0` y las estimaciones anteriores. `git diff --check` no informa errores, pero no incluye archivos no rastreados. No se modificaron webcam, backend existente ni C++; no se realizaron commits.
