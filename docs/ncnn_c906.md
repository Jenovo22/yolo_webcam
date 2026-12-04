# Backend nativo opcional para C906 / RVV 0.7.1

Este modo conserva Flask, OpenCV, PyTorch y Ultralytics instalados y no modifica `requirements.txt` ni `best.pt`. Usa una biblioteca adicional **ncnn en C++** para ejecutar la red, una ABI C pequeña y ctypes; en este modo el proceso de inferencia no importa torch ni Ultralytics. OpenCV/NumPy realizan preprocesado y postprocesado. El modo original se recupera omitiendo las variables `LINUX_CAM_BACKEND`, `NCNN_MODEL_DIR`, `NCNN_LIBRARY`.

La Lichee RV Dock original tiene Allwinner D1/C906 y extensión **XTheadVector/RVV 0.7.1**, sin NPU. No confundir con RVV 1.0 ni con la LicheeRV Nano. El código nativo se compila explícitamente para C906. La ejecución y los FPS en la placa deben medirse allí; una compilación correcta no garantiza que su firmware/kernel permita instrucciones vectoriales.

## Estado de los artefactos y cuantización

Exportar FP32 a ncnn **no es cuantizar**. FP16 reduce almacenamiento y permite aritmética FP16 en el backend, pero no equivale a INT8. `ncnn_tools.py calibrate` sí produce convoluciones INT8 mediante `ncnn2table` y `ncnn2int8`, comprueba las marcas de cuantización y registra cuántas se convirtieron. No afirma que todo el grafo sea INT8 ni que mejore latencia/precisión.

La cuantización necesita imágenes **reales y representativas**, mínimo operativo de 30 y preferiblemente 300 o más variadas. Tener 30 archivos no acredita diversidad. No se usan imágenes negras, aleatorias o descargadas automáticamente como sustituto de escenas de operación. Para aceptar el resultado también se requiere evaluación con etiquetas de referencia y prueba física en la placa. Las pruebas sintéticas solo sirven para comprobar compatibilidad y paridad numérica.

## Inicio con los artefactos incluidos

El repositorio incluye dos exportaciones locales en `models/ncnn160-fp32` y
`models/ncnn160-fp16`, con manifiestos y comprobaciones realizadas en el PC.
La variante inicial es **FP32** porque pasó la comparación numérica documentada;
FP16 queda como alternativa experimental. Ninguna es INT8.
La biblioteca adicional para la placa se distribuye en
`native/lib/c906/liblinux_cam_ncnn.so`; su procedencia y hashes están en
`native/lib/c906/build-info.json`. Los artefactos no acreditan ejecución en la
placa hasta completar la prueba siguiente.

En la Lichee, detener primero la aplicación con **Ctrl+C**. Si está como servicio,
usar `systemctl --user stop linux-cam.service`. Después:

```bash
cd ~/apps/yolo_webcam
git pull --ff-only origin main
source .venv/bin/activate
python performance.py profile --model "$PWD/best.pt" --apply --app-stopped
python ncnn_tools.py probe \
  --model-dir "$PWD/models/ncnn160-fp32" \
  --library "$PWD/native/lib/c906/liblinux_cam_ncnn.so"
```

Continuar si la prueba muestra `"ok": true`. Si termina con `Illegal instruction`,
error de biblioteca o error de carga, conservar la salida y no tratarlo como una
prueba aprobada. El comando de prueba se ejecuta en su propio proceso; Flask
además repite una prueba en un proceso hijo antes de habilitar este backend.
No se cambian mitigaciones ni kernel para forzar su ejecución.

```bash
OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 \
LINUX_CAM_PROFILE=lichee-d1 LINUX_CAM_BACKEND=ncnn \
NCNN_MODEL_DIR="$PWD/models/ncnn160-fp32" \
NCNN_LIBRARY="$PWD/native/lib/c906/liblinux_cam_ncnn.so" \
MODEL_PATH="$PWD/best.pt" python app.py
```

Abrir el dashboard por el túnel SSH habitual y comprobar `Motor: ncnn fp32`.
Comparar los FPS y milisegundos con una escena equivalente. El perfil160 puede
perder objetos pequeños y requiere evaluar esa pérdida. Para medir sin abrir la
cámara, detener la aplicación y ejecutar:

```bash
python ncnn_tools.py benchmark \
  --model-dir "$PWD/models/ncnn160-fp32" \
  --library "$PWD/native/lib/c906/liblinux_cam_ncnn.so" --runs 5 --warmup 1
```

Para comparar **FP16 experimental**, cambiar solo `--model-dir` a
`"$PWD/models/ncnn160-fp16"` en la prueba y el benchmark. Una reducción de tiempo
no basta para aceptar FP16: verificar detecciones con escenas reales etiquetadas.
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
  --model best.pt --output .runtime/native-build/model160 --size 160 --precision fp32
```

El exportador rechaza instalar extras automáticamente y trabaja sobre una copia del `.pt`. El directorio nuevo incluye `model.ncnn.param`, `model.ncnn.bin`, `manifest.json` con hashes, clases, tamaño fijo y procedencia. Los directorios de salida deben ser nuevos. La salida está completamente decodificada `[6,N]`: `cx,cy,w,h,score_knife,score_pistol`; DFL y sigmoides forman parte del grafo. El postprocesado aplica NMS por clase y devuelve coordenadas en el fotograma original.

Probar paridad FP32 en el PC:

```bash
.venv/bin/python ncnn_tools.py compare --model best.pt \
  --model-dir .runtime/native-build/model160 \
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

Copiar la biblioteca **c906**, los dos archivos del modelo y el manifest a la placa por el método de transferencia que se use. No copiar la biblioteca host x86. Para una distribución publicada por GitHub se pueden guardar esos artefactos en una carpeta local del repo y descargarlos con `git pull`; solo deben publicarse los artefactos comprobados y su procedencia, no el entorno de compilación.

Con la aplicación detenida y desde `~/apps/yolo_webcam`:

```bash
source .venv/bin/activate
python performance.py profile --model "$PWD/best.pt" --apply --app-stopped
python ncnn_tools.py probe --model-dir /ruta/model160 \
  --library /ruta/liblinux_cam_ncnn.so

OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 \
LINUX_CAM_PROFILE=lichee-d1 LINUX_CAM_BACKEND=ncnn \
NCNN_MODEL_DIR=/ruta/model160 NCNN_LIBRARY=/ruta/liblinux_cam_ncnn.so \
MODEL_PATH="$PWD/best.pt" python app.py
```

Para medir el backend sin PyTorch, con la aplicación detenida:

```bash
python ncnn_tools.py benchmark --model-dir /ruta/model160 \
  --library /ruta/liblinux_cam_ncnn.so --runs 5 --warmup 1
```

Añadir `--image /ruta/escena.jpg` para una escena real. Sin ella el resultado declara imagen negra sintética; mide cómputo, no precisión. Incluye preprocesado, inferencia, NMS y anotación, sin JPEG/cámara/HTTP.

El tamaño de inferencia guardado debe coincidir con `input_size` del manifest, por defecto 160. Para exportar otro tamaño hay que aplicar ese mismo valor a la configuración. `doctor.py` y `performance.py benchmark` comprueban la instalación base de PyTorch; para el runtime nativo usar `ncnn_tools.py probe` y `ncnn_tools.py benchmark`. La cámara sigue siendo la guardada en el dashboard. El estado y la línea de operación muestran `Motor: ncnn fp32/fp16/int8`. El `.pt` configurado se conserva como ruta de respaldo para el modo original, pero el modo ncnn usa exclusivamente el directorio indicado y sus hashes.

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
  --model-dir "$PWD/models/ncnn160-fp32" \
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

Con la aplicación detenida y el perfil160 aplicado:

```bash
python ncnn_tools.py probe \
  --model-dir "$PWD/models/ncnn160-fp32" \
  --library "$PWD/native/lib/riscv64-scalar/liblinux_cam_ncnn.so"
```

Continuar solo si `ok` es `true`. Para usarla con la misma cámara y modelo FP32:

```bash
OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 \
LINUX_CAM_PROFILE=lichee-d1 LINUX_CAM_BACKEND=ncnn \
NCNN_MODEL_DIR="$PWD/models/ncnn160-fp32" \
NCNN_LIBRARY="$PWD/native/lib/riscv64-scalar/liblinux_cam_ncnn.so" \
MODEL_PATH="$PWD/best.pt" python app.py
```

El estado del backend identifica `target: "riscv64-scalar"`. Mantener FP32 como
referencia inicial; no confundir esta alternativa con INT8 ni con aceleración
vectorial. Medir con la aplicación detenida:

```bash
python ncnn_tools.py benchmark \
  --model-dir "$PWD/models/ncnn160-fp32" \
  --library "$PWD/native/lib/riscv64-scalar/liblinux_cam_ncnn.so" --runs 5 --warmup 1
```

Para reproducir la compilación en el PC con el mismo SDK:

```bash
bash native/build.sh riscv64-scalar .runtime/native-build/ncnn .runtime/native-build
```

El script exige desactivar `NCNN_RUNTIME_CPU`, `RVV`, `XTHEADVECTOR`, `ZFH`,
`ZVFH`, `BF16`, `ZVFBFMIN` y `ZVFBFWMA`; no usa `-mtune=c906` ni flags de
extensiones T-Head. La compilación y los requisitos dinámicos de la biblioteca
se registran en su `build-info.json`. Si falla tanto escalar como vectorial,
conservar ambos diagnósticos antes de atribuirlo a una extensión concreta.

## Capturar y cuantizar INT8

Si faltan imágenes, detener la aplicación antes de capturar; el comando abre la cámara **solo al invocarlo explícitamente**:

```bash
python ncnn_tools.py capture --source /dev/video0 --output /ruta/calibracion-real \
  --count 100 --interval 1
```

Variar iluminación, fondos, distancia y escenas positivas/negativas. Evitar 100 copias de una escena fija. Se puede capturar en la Lichee y copiar las imágenes al PC; la calibración se ejecuta en el PC. Con imágenes existentes, omitir la captura.

```bash
.venv/bin/python ncnn_tools.py calibrate \
  --model-dir .runtime/native-build/model160 \
  --images /ruta/calibracion-real --output .runtime/native-build/model160-int8 \
  --table-tool .runtime/native-build/ncnn-host/tools/quantize/ncnn2table \
  --int8-tool .runtime/native-build/ncnn-host/tools/quantize/ncnn2int8
```

La herramienta guarda el preprocesado exacto del runtime en NPY `float32 RGB CHW`, usa `type=1` de ncnn2table y registra hashes de imágenes, tabla, logs y cantidad de convoluciones convertidas. Esto evita calibrar con un resize deformado cuando el runtime usa letterbox. Rechaza imágenes ilegibles y directorios insuficientes; un fallo no genera un manifest etiquetado INT8.

Después cargar el modelo INT8 en host, comparar salidas FP32/INT8 con escenas reales y medir en la Lichee. La presencia de un `.bin` más pequeño no acredita menor latencia ni exactitud. Para usar INT8 basta cambiar `NCNN_MODEL_DIR` al directorio cuantizado validado, sin sustituir `best.pt` ni reinstalar las librerías originales.

La calibración y pruebas son tareas locales; los scripts no abren sesiones SSH, no transfieren archivos a la placa y no cambian servicios del usuario.

## Evidencia local en PC (2026-12-04)

Estas comprobaciones se ejecutaron en el **PC x86_64**, con ncnn del commit fijado y el modelo `best.pt` exportado a entrada fija 160. No son resultados de la Lichee ni acreditan aceleración RVV o precisión de detección.

| Comprobación | Resultado y alcance |
|---|---|
| Comparación FP32 ncnn/PyTorch | Entrada aleatoria reproducible, seed 0, salida `[6,525]`; pasó `rtol=1e-3, atol=1e-3`. Error absoluto máximo 0.0003509521, medio 0.000013414. Es paridad numérica en esa entrada, sin ground truth. |
| Comparación FP16 ncnn/PyTorch FP32 | Misma entrada; error absoluto máximo 0.5078773, medio 0.0268645. No pasó la tolerancia estricta FP32. **FP16 es experimental y no está aceptado por precisión**; necesita escenas reales etiquetadas. |
| Integración del Pipeline nativo | Vídeo AVI local de 3 fotogramas sintéticos 320×240; procesó 3, codificó JPEG y terminó `completed` sin error. Se comprobó que `torch` y `ultralytics` no se importaron en el proceso. No comprueba cámara física. |
| Benchmark nativo FP32 | Mediana aproximada 5.48 ms en imagen negra sintética320×240 del PC; incluye preprocesado, inferencia, NMS y anotación. No incluye cámara/JPEG/HTTP y no se extrapola a la placa. |
| Pruebas de código | Suite completa final: **58/58 pruebas pasaron**, incluida la regresión que impide usar el benchmark PyTorch con el backend ncnn. Shell, JavaScript y diff sin errores. |

Los reportes completos de comparación y benchmark generados durante la implementación están en `.runtime/native-build/` del PC y no forman parte del estado del dispositivo. No hay dataset de calibración/evaluación confirmado: **no se produjo un modelo INT8 calibrado ni se validó rendimiento en la Lichee** en estas comprobaciones.
