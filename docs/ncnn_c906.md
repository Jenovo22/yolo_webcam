# Backend nativo opcional para C906 / RVV 0.7.1

Este modo conserva Flask, OpenCV, PyTorch y Ultralytics instalados y no modifica `requirements.txt` ni `best.pt`. Usa una biblioteca adicional **ncnn en C++** para ejecutar la red, una ABI C pequeña y ctypes; en este modo el proceso de inferencia no importa torch ni Ultralytics. OpenCV/NumPy realizan preprocesado y postprocesado. El modo original se recupera omitiendo las variables `LINUX_CAM_BACKEND`, `NCNN_MODEL_DIR`, `NCNN_LIBRARY`.

La Lichee RV Dock original tiene Allwinner D1/C906 y extensión **XTheadVector/RVV 0.7.1**, sin NPU. No confundir con RVV 1.0 ni con la LicheeRV Nano. El código nativo se compila explícitamente para C906. La ejecución y los FPS en la placa deben medirse allí; una compilación correcta no garantiza que su firmware/kernel permita instrucciones vectoriales.

## Estado de los artefactos y cuantización

Exportar FP32 a ncnn **no es cuantizar**. FP16 reduce almacenamiento y permite aritmética FP16 en el backend, pero no equivale a INT8. `ncnn_tools.py calibrate` sí produce convoluciones INT8 mediante `ncnn2table` y `ncnn2int8`, comprueba las marcas de cuantización y registra cuántas se convirtieron. No afirma que todo el grafo sea INT8 ni que mejore latencia/precisión.

La cuantización necesita imágenes **reales y representativas**, mínimo operativo de 30 y preferiblemente 300 o más variadas. Tener 30 archivos no acredita diversidad. No se usan imágenes negras, aleatorias o descargadas automáticamente como sustituto de escenas de operación. Para aceptar el resultado también se requiere evaluación con etiquetas de referencia y prueba física en la placa. Las pruebas sintéticas solo sirven para comprobar compatibilidad y paridad numérica.

## Inicio con los artefactos incluidos

El modelo recomendado para iniciar la operación es **`models/best_map_ncnn_320`**:
entrada cuadrada 320×320, salida `[6,2100]`, FP32. Procede del mismo hash de
`best.pt`; no fue reentrenado ni está cuantizado. La cámara se conserva en
320×240 y el runtime aplica letterbox al tensor de entrada. El export 640 queda
como comparación de mayor detalle/coste; 160 y 160×128 se mantienen como
experimentos de menor cómputo que pueden perder objetos pequeños. Ningún tiempo
medido en PC acredita rendimiento o precisión en Lichee.
Los binarios adicionales para la placa (tanto la biblioteca compartida
`liblinux_cam_ncnn.so` como el daemon puro C++ `linux_cam_daemon`) se distribuyen
en tres niveles en `native/lib/`:
- `native/lib/c906/`: `rv64gc_zfh_xtheadvector_xtheadc` (`XTheadVector` + `Zfh`, runtimes estáticos).
- `native/lib/c906-novec/`: `rv64gc_zfh_xtheadc` (`Zfh` + `XTheadC` sin vectores, para kernels con Ghostwrite o RVV bloqueado).
- `native/lib/riscv64-scalar/`: `rv64gc` escalar puro (máxima compatibilidad).
Su procedencia y hashes están en el `build-info.json` de cada subdirectorio.
Los artefactos no acreditan ejecución en la placa hasta completar la prueba
siguiente.

En la Lichee, detener primero la aplicación con **Ctrl+C**. Si está como servicio,
usar `systemctl --user stop linux-cam.service`. Después:

```bash
cd ~/apps/yolo_webcam
git pull --ff-only origin main
source .venv/bin/activate
python performance.py manual-profile --model "$PWD/best.pt" --apply --app-stopped
python ncnn_tools.py probe \
  --model-dir "$PWD/models/best_map_ncnn_320" \
  --library "$PWD/native/lib/riscv64-scalar/liblinux_cam_ncnn.so"
```

Continuar si la prueba muestra `"ok": true`. Si termina con `Illegal instruction`,
error de biblioteca o error de carga, conservar la salida y no tratarlo como una
prueba aprobada. El comando de prueba se ejecuta en su propio proceso; Flask
además repite una prueba en un proceso hijo antes de habilitar este backend.
No se cambian mitigaciones ni kernel para forzar su ejecución.

El probe parte de la variante escalar porque ya se reportó `SIGILL` con la
variante C906 en esta placa. Si pasa, inicia el dashboard en modo manual con el
mismo manifest de 320:

```bash
OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 \
LINUX_CAM_PROFILE=lichee-d1 LINUX_CAM_BACKEND=ncnn \
NCNN_MODEL_DIR="$PWD/models/best_map_ncnn_320" \
NCNN_LIBRARY="$PWD/native/lib/riscv64-scalar/liblinux_cam_ncnn.so" \
MODEL_PATH="$PWD/best.pt" python app.py
```

El preset fija inferencia 320, cámara 320×240, 5 FPS de vista previa y un hilo;
el modelo solo se carga al solicitar una detección. Abrir el dashboard por el
método local configurado y comprobar `Motor: ncnn fp32`. Comparar latencias con
escenas equivalentes y registrar calidad contra etiquetas. Para medir sin abrir
la cámara, detener la aplicación y ejecutar:

```bash
python ncnn_tools.py benchmark \
  --model-dir "$PWD/models/best_map_ncnn_320" \
  --library "$PWD/native/lib/riscv64-scalar/liblinux_cam_ncnn.so" --runs 5 --warmup 1
```

Para comparar el export FP32 640, cambiar solo `--model-dir` a
`"$PWD/models/best_map_ncnn_640"`. Una reducción de tiempo no basta para aceptar
una variante de menor tamaño: verificar detecciones con escenas reales etiquetadas.
Ver [procedencia y diferencias de los modelos](../models/README.md).

## Preparación en el PC Linux

Compilar y exportar en el PC, no en la placa de 512 MB. Instalar las herramientas de compilación si faltan:

```bash
sudo apt install -y build-essential cmake git
cd /home/sergiog/Documentos/Linux/linux-cam/yolo_webcam
mkdir -p .runtime/native-build
git clone https://github.com/Tencent/ncnn.git .runtime/native-build/ncnn
git -C .runtime/native-build/ncnn checkout b764ebb660a108562bd2754911c0b76a607ac91b
bash native/build.sh host .runtime/native-build/ncnn .runtime/native-build
```

Se fija el commit de ncnn para reproducibilidad. Las librerías se instalan en `.runtime`, no en `/usr`. El script no modifica paquetes Python. Para exportar se necesitan los **extras ncnn y pnnx==20260526** en un entorno de herramientas separado con acceso al PyTorch/Ultralytics del PC. Por ejemplo, con la misma versión Python que `.venv`:

```bash
.venv/bin/python -m venv .runtime/native-build/export-env
# Este .pth permite reutilizar las librerías existentes sin reinstalarlas ni cambiarlas.
.venv/bin/python - <<'PY'
from pathlib import Path
import site
sites = next(Path('.runtime/native-build/export-env/lib').glob('python*/site-packages'))
(sites / 'linux-cam-base.pth').write_text('\n'.join(site.getsitepackages())+'\n')
PY
.runtime/native-build/export-env/bin/python -m pip install --no-deps ncnn pnnx==20260526
.runtime/native-build/export-env/bin/python ncnn_tools.py export \
  --model best.pt --output .runtime/native-build/model320 --size 320 --precision fp32
```

El exportador rechaza instalar extras automáticamente y trabaja sobre una copia del `.pt`. El directorio nuevo incluye `model.ncnn.param`, `model.ncnn.bin`, `manifest.json` con hashes, clases, tamaño fijo y procedencia. Los directorios de salida deben ser nuevos. La salida está completamente decodificada `[6,N]`: `cx,cy,w,h,score_knife,score_pistol`; DFL y sigmoides forman parte del grafo. El postprocesado aplica NMS por clase y devuelve coordenadas en el fotograma original.

Probar paridad FP32 en el PC:

```bash
.venv/bin/python ncnn_tools.py compare --model best.pt \
  --model-dir .runtime/native-build/model320 \
  --library .runtime/native-build/bridge-host/liblinux_cam_ncnn.so
```

Sin `--image /ruta/escena.jpg` usa entrada aleatoria reproducible y lo declara. Una comparación FP32 fuera de tolerancia devuelve salida 1. FP16/INT8 registran diferencia contra FP32; requieren evaluar precisión por separado.

## Compilar para la Lichee

Usar un compilador **Xuantie Linux glibc** que admita `xtheadvector`, no un compilador genérico RVV 1.0. Referencia upstream: [C906 build de ncnn](https://github.com/Tencent/ncnn/blob/b764ebb660a108562bd2754911c0b76a607ac91b/docs/how-to-build/how-to-build.md), [toolchain upstream](https://github.com/Tencent/ncnn/blob/b764ebb660a108562bd2754911c0b76a607ac91b/toolchains/c906-v310.toolchain.cmake). Descargar la herramienta desde el centro del fabricante y extraerla en una carpeta propia. Indicar esa ruta:

```bash
export RISCV_ROOT_PATH=/ruta/Xuantie-900-gcc-linux-glibc
bash native/build.sh c906 .runtime/native-build/ncnn .runtime/native-build
file .runtime/native-build/bridge-c906/liblinux_cam_ncnn.so
```

La configuración usa `NCNN_RVV=OFF`, `NCNN_XTHEADVECTOR=ON`, FP16/ZFH, un hilo y `-march=rv64gc_zfh_xtheadvector_xtheadc -mtune=c906`. `RVV=OFF` aquí desactiva la ruta estándar 1.0; **XTHEADVECTOR=ON activa la del C906**. El script falla si el compilador no consigue habilitarla. La ABI propia produce `.so` PIC en lugar del ejecutable estático de la receta upstream; enlaza libstdc++/libgcc estáticamente y conserva la libc de Linux. Comprobar que los símbolos GLIBC requeridos sean compatibles con la glibc 2.39 de la placa.

### Compilador usado para reproducir los artefactos

La compilación C906 de esta entrega utiliza **Xuantie V3.2.0 B20250627**;
`g++ --version` identifica GCC **14.1.1 20240710**. Archivo original:
`Xuantie-900-gcc-linux-6.6.0-glibc-x86_64-V3.2.0-20250627.tar.gz`.

- [Archivo en el servidor del fabricante](https://occ-oss-prod.oss-cn-hangzhou.aliyuncs.com/resource//1755679709552/Xuantie-900-gcc-linux-6.6.0-glibc-x86_64-V3.2.0-20250627.tar.gz).
- SHA-256 verificado: `a5a6a5e517a738baffed091efce984ffa215f78bb11e296d6175bf5896778fdd`.

Tras descargarlo por el método elegido, comprobar el hash antes de extraer:

```bash
sha256sum Xuantie-900-gcc-linux-6.6.0-glibc-x86_64-V3.2.0-20250627.tar.gz
```

El script de compilación exige tanto `NCNN_XTHEADVECTOR=ON` como el resultado
positivo del test real del compilador
`NCNN_COMPILER_SUPPORT_RISCV_XTHEADVECTOR=1`. Forzar solamente el primer flag no
prueba soporte del ISA. No se sustituye el compilador del sistema ni se modifica
el entorno Python. Las licencias completas de los runtimes GCC enlazados están en
[native/THIRD_PARTY.md](../native/THIRD_PARTY.md).

El kernel puede desactivar XTheadVector por la mitigación Ghostwrite. Consultar en la Lichee:

```bash
grep -iE 'isa|xtheadvector' /proc/cpuinfo
cat /sys/devices/system/cpu/vulnerabilities/ghostwrite
```

No se cambia el kernel ni se desactiva la mitigación. La primera carga del backend prueba el modelo en un proceso hijo: un `SIGILL` devuelve error visible y no habilita la inferencia. No hay sustitución silenciosa por PyTorch ni una afirmación falsa de aceleración. Esta prueba comprueba una ejecución; no certifica estabilidad de firmware/kernel bajo todas las cargas.

## Activar en la Lichee

Usar la biblioteca de arquitectura correcta, los archivos del modelo 320 y el
manifest. En esta Lichee, probar primero la variante escalar y continuar solo si
el probe ejecutado en la placa devuelve `ok: true`; esa prueba física todavía
está pendiente. No copiar la biblioteca host x86. El daemon `detect-once` también
debe haberse compilado desde el código actual para que incluya ese subcomando.

Con la aplicación detenida y desde `~/apps/yolo_webcam`:

```bash
source .venv/bin/activate
python performance.py manual-profile --model "$PWD/best.pt" --apply --app-stopped
python ncnn_tools.py probe --model-dir "$PWD/models/best_map_ncnn_320" \
  --library "$PWD/native/lib/riscv64-scalar/liblinux_cam_ncnn.so"

OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 \
LINUX_CAM_PROFILE=lichee-d1 LINUX_CAM_BACKEND=ncnn \
NCNN_MODEL_DIR="$PWD/models/best_map_ncnn_320" \
NCNN_LIBRARY="$PWD/native/lib/riscv64-scalar/liblinux_cam_ncnn.so" \
MODEL_PATH="$PWD/best.pt" python app.py
```

Para medir el backend sin PyTorch, con la aplicación detenida:

```bash
python ncnn_tools.py benchmark --model-dir "$PWD/models/best_map_ncnn_320" \
  --library "$PWD/native/lib/riscv64-scalar/liblinux_cam_ncnn.so" --runs 5 --warmup 1
```

Añadir `--image /ruta/escena.jpg` para una escena real. Sin ella el resultado declara imagen negra sintética; mide cómputo, no precisión. Incluye preprocesado, inferencia, NMS y anotación, sin JPEG/cámara/HTTP.

El tamaño de inferencia guardado debe coincidir con `input_size` del manifest; el perfil de Lichee queda en 320. `doctor.py` y `performance.py benchmark` comprueban la instalación base de PyTorch; para el runtime nativo usar `ncnn_tools.py probe` y `ncnn_tools.py benchmark`. La cámara sigue siendo la guardada en el dashboard. El estado identifica `Motor: ncnn fp32`. El `.pt` configurado se conserva para volver al modo original; ncnn carga el directorio `.param/.bin` indicado.

## Si la variante C906 termina con SIGILL

Se han reportado dos terminaciones `SIGILL` al probar la biblioteca C906 en la
Lichee. Eso confirma que el binario no ejecutó la prueba completa en esa
instalación; **no identifica por sí solo la causa**. Puede depender del ISA
realmente habilitado, de una instrucción emitida por el compilador o de otra
biblioteca. No se presenta la variante vectorial como validada en esa placa.

El comando público `probe` ahora ejecuta el trabajo nativo en un hijo con core
dumps desactivados y devuelve JSON, por ejemplo `signal: "SIGILL"`. Su
`stderr_tail` distingue la última etapa: `numpy-import`,
`native-library-and-model` o `native-inference`. Así también se puede localizar
un fallo en NumPy antes de cargar el backend. Flask usa el mismo mecanismo y no
habilita una prueba fallida.

Recopilar diagnóstico sin cambiar librerías ni kernel:

```bash
python ncnn_tools.py diagnose \
  --model-dir "$PWD/models/best_map_ncnn_320" \
  --library "$PWD/native/lib/c906/liblinux_cam_ncnn.so"
```

Este comando lee CPU, device tree, configuración y mitigación Ghostwrite e
importa NumPy/OpenCV en procesos separados. Las importaciones y el resultado
nativo se muestran por separado; no se deduce un bloqueo de RVV únicamente a
partir de la señal.

### Alternativa escalar RV64GC

La biblioteca adicional `native/lib/riscv64-scalar/liblinux_cam_ncnn.so` está
compilada para **RV64GC**, sin RVV, XTheadVector, ZFH ni instrucciones BF16. Usa
libstdc++ y libgcc dinámicas de la placa en lugar de incrustar sus archivos
precompilados del SDK. Su objetivo es comprobar compatibilidad de la ruta ncnn
sin exigir las extensiones vectoriales; **no promete superar los FPS de
PyTorch ni confirma por sí sola la causa del fallo de la variante C906**.

Con la aplicación detenida y el perfil320 aplicado:

```bash
python ncnn_tools.py probe \
  --model-dir "$PWD/models/best_map_ncnn_320" \
  --library "$PWD/native/lib/riscv64-scalar/liblinux_cam_ncnn.so"
```

Continuar solo si `ok` es `true`. Para usarla con la misma cámara y modelo FP32:

```bash
OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 \
LINUX_CAM_PROFILE=lichee-d1 LINUX_CAM_BACKEND=ncnn \
NCNN_MODEL_DIR="$PWD/models/best_map_ncnn_320" \
NCNN_LIBRARY="$PWD/native/lib/riscv64-scalar/liblinux_cam_ncnn.so" \
MODEL_PATH="$PWD/best.pt" python app.py
```

El estado del backend identifica `target: "riscv64-scalar"`. Mantener FP32 como
referencia inicial; no confundir esta alternativa con INT8 ni con aceleración
vectorial. Medir con la aplicación detenida:

```bash
python ncnn_tools.py benchmark \
  --model-dir "$PWD/models/best_map_ncnn_320" \
  --library "$PWD/native/lib/riscv64-scalar/liblinux_cam_ncnn.so" --runs 5 --warmup 1
```

Para reproducir la compilación en el PC con el mismo SDK:

```bash
bash native/build.sh c906-novec .runtime/native-build/ncnn .runtime/native-build
bash native/build.sh riscv64-scalar .runtime/native-build/ncnn .runtime/native-build
```

La variante intermedia `c906-novec` usa `native/c906-novec.toolchain.cmake`
(`-march=rv64gc_zfh_xtheadc -mtune=c906`, `NCNN_ZFH=ON`, sin `XTheadVector`,
`RVV` ni `ZVFH`, y con `libstdc++`/`libgcc` dinámicas). La variante `riscv64-scalar`
exige desactivar `NCNN_RUNTIME_CPU`, `RVV`, `XTHEADVECTOR`, `ZFH`,
`ZVFH`, `BF16`, `ZVFBFMIN` y `ZVFBFWMA`; no usa `-mtune=c906` ni flags de
extensiones T-Head. La compilación y los requisitos dinámicos de cada variante
se registran en su `build-info.json`. Si falla tanto escalar como vectorial,
conservar ambos diagnósticos antes de atribuirlo a una extensión concreta.

## Daemon puro C++ (`linux_cam_daemon`)

Para eliminar por completo la huella de RAM de Python, Flask, PyTorch y OpenCV
en los 512 MB de la Lichee RV Dock, cada target compila también el ejecutable
autónomo `linux_cam_daemon` enlazado directamente con `libncnn.a` (`simpleocv`
+ `stb_image_write`), captura V4L2 directa (`MJPG` con paso directo cuando no
hay detecciones y fallback a `YUYV`), preprocesado C++ sin copias
(`ncnn::Mat::from_pixels_resize`), *motion gating* opcional y codificación JPEG
perezosa (0% CPU de compresión JPEG cuando hay 0 clientes en `/video_feed`).

El lanzador `native/run_daemon.sh` usa por defecto `models/best_map_ncnn_320` y
mantiene el fallback automático `c906` → `c906-novec` → `riscv64-scalar`.
Puede solicitar un binario con `--target c906|c906-novec|scalar`; si falta o
falla su probe, aborta sin escoger otro:

```bash
bash native/run_daemon.sh --device /dev/video0 --width 320 --height 240 \
  --fps 5 --motion-threshold 4.0 --heartbeat-sec 5 --jpeg-quality 55 --port 3001
```

La opción `--target` no acredita por sí sola las instrucciones de la placa. Use
el binario del target para `probe-isa` y revise `isa_probes.xtheadvector.ok`
(y `zfh.ok` para FP16), además de `model_probe.ok`. El C906 había terminado
previamente con `Illegal instruction`; no afirme aceleración vectorial si la
prueba de la instrucción o la carga/inferencia aislada falla.

Subcomandos disponibles en `linux_cam_daemon`:
- `probe-isa [--model-dir ...]`: ejecuta micro-pruebas aisladas por `fork()` para
  `baseline`, `zfh`, `xtheadc`, `xtheadvector` y carga opcional de modelo, además
  de leer `/proc/cpuinfo`, device tree y estado de `ghostwrite`.
- `probe --model-dir ...`: prueba aislada de carga e inferencia sintética.
- `benchmark --model-dir ... [--image ...] [--runs 10 --warmup 2]`: mide
  `load_ms`, `median_ms` y `rss_kb` sin Python.
- `detect-once --model-dir models/best_map_ncnn_320 --device /dev/video0`: abre
  una cámara, captura un solo fotograma, carga directamente el `.param/.bin`
  desde C++ y emite JSON con target, formato, captura, carga, inferencia y
  detecciones. Este comando exige manifest 320×320 FP32; `--synthetic` permite
  comprobar la ruta sin dispositivo. Es una herramienta de diagnóstico para
  una captura y no reemplaza el dashboard ni el flujo manual de Flask.
- `capture --device /dev/video0 --output /ruta/calibracion --count 100 --interval 1.0`:
  captura fotogramas JPEG reales desde V4L2 listos para `ncnn_tools.py calibrate`.
- `serve`: sirve `/`, `/health`, `/status`, `/video_feed` (MJPEG) y `/events` (SSE).

Para depurar una captura real sin importar Python/PyTorch, desde la raíz del
repo ejecuta (el daemon debe estar compilado desde este código):

```bash
bash native/run_detect_once.sh --device /dev/video0 --width 320 --height 240 \
  --fps 5 --threads 1 --conf 0.5
```

El launcher omite binarios antiguos que no implementan `detect-once`, prueba
candidatos en un proceso aislado y solo entonces usa cámara/inferencia. Si
ninguna variante pasa, no inicia detección. Conserva el JSON completo para
reportar problemas. En la Lichee, el resultado depende del ISA que pase el probe
y no demuestra precisión del detector.

## Capturar y cuantizar INT8

Si faltan imágenes, detener la aplicación antes de capturar; el comando abre la cámara **solo al invocarlo explícitamente**:

```bash
python ncnn_tools.py capture --source /dev/video0 --output /ruta/calibracion-real \
  --count 100 --interval 1
```

Variar iluminación, fondos, distancia y escenas positivas/negativas. Evitar 100 copias de una escena fija. Se puede capturar en la Lichee y copiar las imágenes al PC; la calibración se ejecuta en el PC. Con imágenes existentes, omitir la captura.

```bash
.venv/bin/python ncnn_tools.py calibrate \
  --model-dir models/best_map_ncnn_320 \
  --images /ruta/calibracion-real --output .runtime/native-build/model320-int8 \
  --table-tool .runtime/native-build/ncnn-host/tools/quantize/ncnn2table \
  --int8-tool .runtime/native-build/ncnn-host/tools/quantize/ncnn2int8
```

La herramienta guarda el preprocesado exacto del runtime en NPY `float32 RGB CHW`
(cuadrado o rectangular `shape=[w,h,3]` según el `manifest.json`), usa `type=1`
de `ncnn2table` y registra hashes de imágenes, tabla, logs y cantidad de
convoluciones convertidas. Esto evita calibrar con un resize deformado cuando el
runtime usa letterbox. Rechaza imágenes ilegibles y directorios insuficientes; un
fallo no genera un manifest etiquetado INT8.

Después cargar el modelo INT8 en host, comparar salidas FP32/INT8 con escenas reales y medir en la Lichee. La presencia de un `.bin` más pequeño no acredita menor latencia ni exactitud. El daemon C++ acepta INT8 solo con NCNN_INT8 en el build y manifest de calibración coherente: al menos 30 hashes de imágenes, método KL/preprocesado y dimensiones esperados, y cantidades de convoluciones que coincidan con las marcas 8-bit reales en el param. El build host y el scalar local tienen NCNN_INT8 activado, pero en este repo no existe un artefacto INT8 calibrado. No cambie NCNN_MODEL_DIR hasta que exista y pase pruebas de precisión.

Para comparar el FP32 320 con un candidato FP16/INT8 que comparte pesos de origen,
use `native/compare_models.py`. Exige source_pt_sha256 coincidente y tamaño
320×320; con `--images` y `--labels` calcula precisión/recall/F1 a umbral fijo
e IoU 0,50. Sin etiquetas solo informa latencia/RSS y acuerdo entre modelos.
La comparación registrada para `best_map_ncnn_320_fp16` es sintética del host,
no valida accuracy ni ejecución en Lichee.

La calibración y pruebas son tareas locales; los scripts no abren sesiones SSH, no transfieren archivos a la placa y no cambian servicios del usuario.

## Evidencia local en PC (2026-12-04)

Estas comprobaciones se ejecutaron en el **PC x86_64**, con ncnn del commit fijado. No son resultados de la Lichee ni acreditan aceleración RVV o precisión de detección.

| Comprobación | Resultado y alcance |
|---|---|
| Comparación FP32 ncnn/PyTorch | Entrada aleatoria reproducible, seed 0, salida `[6,525]`; pasó `rtol=1e-3, atol=1e-3`. Error absoluto máximo 0.0003509521, medio 0.000013414. Es paridad numérica en esa entrada, sin ground truth. |
| Comparación FP16 ncnn/PyTorch FP32 | Misma entrada; error absoluto máximo 0.5078773, medio 0.0268645. No pasó la tolerancia estricta FP32. **FP16 es experimental y no está aceptado por precisión**; necesita escenas reales etiquetadas. |
| Comparación FP32 ncnn/PyTorch (`160×128`) | Entrada aleatoria reproducible, seed 0, salida `[6,420]`; pasó `rtol=1e-3, atol=1e-3`. Error absoluto máximo 0.0002136230, medio 0.0000133245. Es paridad numérica en esa entrada, sin ground truth. |
| Comparación FP16 ncnn/PyTorch FP32 (`160×128`) | Misma entrada; error absoluto máximo 0.4970855713, medio 0.0388445705. No pasó la tolerancia estricta FP32. **FP16 es experimental y no está aceptado por precisión**. |
| Benchmark daemon C++ (`160×160` vs `160×128` FP32 en PC) | Imagen sintética `320×240`, 1 hilo: `160×160` mediana 5.54 ms (180.48 FPS, RSS 49,472 kB); `160×128` mediana 4.47 ms (223.76 FPS, RSS 48,844 kB, ~19.3% más rápido y ~48 MB RSS total frente a >410 MB con Python). |
| Benchmark daemon C++ (320/640/160 FP32) | Imagen negra sintética `320×240`, 1 hilo, 2 calentamientos y 10 mediciones: 320 mediana 23.7455 ms/RSS 68,624 KiB; 640 92.4982 ms/132,036 KiB; 160 12.2286 ms/49,460 KiB. Compara el daemon en el PC; no incluye captura/JPEG/HTTP ni mide Lichee o precisión. |
| Integración del Pipeline nativo | Vídeo AVI local de 3 fotogramas sintéticos 320×240; procesó 3, codificó JPEG y terminó `completed` sin error. Se comprobó que `torch` y `ultralytics` no se importaron en el proceso. No comprueba cámara física. |
| Benchmark nativo FP32 | Mediana aproximada 5.48 ms en imagen negra sintética320×240 del PC; incluye preprocesado, inferencia, NMS y anotación. No incluye cámara/JPEG/HTTP y no se extrapola a la placa. |
| A/B C++ FP32 vs FP16 320 (PC, 2026-12-05) | Ambos manifests conservan source_pt_sha256 1bd459…; un hilo, frame negro 320×240, 5 warmups y 40 muestras. FP32 mediana 18.1004 ms, media 18.2926 ms, RSS 68.496 kB; FP16 mediana 18.5699 ms, media 18.8593 ms, RSS 67.044 kB. FP16 fue ~2,6 % más lento y su bin bajó de 12.049.608 a 6.048.328 bytes. Ambos dieron cero detecciones en el frame; no es accuracy ni resultado Lichee. |
| Pruebas de código | Suite completa final: **58/58 pruebas pasaron**, incluida la regresión que impide usar el benchmark PyTorch con el backend ncnn. Shell, JavaScript y diff sin errores. |

Los reportes completos de comparación y benchmark generados durante la implementación están en `.runtime/native-build/` del PC y no forman parte del estado del dispositivo. No hay dataset de calibración/evaluación confirmado: **no se produjo un modelo INT8 calibrado ni se validó rendimiento en la Lichee** en estas comprobaciones.
