# YOLO-FastestV2: detector alternativo y flujo offline

## Alcance real

El daemon C++ puede seleccionar el formato `yolofastestv2-ncnn` mediante el
manifest de un modelo, conservando la cámara V4L2, la reparación MJPEG, el
servidor y `--inference-only`. El modelo público incluido en
`models/yolofastestv2_coco_352/` procede de Qengineering y tiene 80 clases COCO:
**incluye knife (índice 43), pero NO pistol**. La advertencia de cobertura debe
permanecer visible mientras se use ese modelo. Ninguna etiqueta se transforma
artificialmente en pistol. El modelo personalizado YOLOv8 anterior sigue
disponible para ambas clases en `models/best_map_ncnn_320/`.

El modelo público almacena convoluciones en FP16 y se inicia con cálculo FP32.
Eso no es cuantización INT8 ni acredita que usar aritmética FP16 vaya a ser más
rápido en el C906. Un `.bin` pequeño tampoco demuestra precisión o consumo RAM.
Las mediciones de otros equipos y el mAP COCO publicado no son resultados de
este proyecto ni de detección específica de armas.

## Medición física en Lichee RV Dock

El 5 de diciembre de 2026 se compararon ambos modelos en la Lichee RV Dock
(Allwinner D1/C906, Ubuntu Server 24.04.5, `riscv64`), con el daemon anterior
detenido, backend `c906-xtheadc-novec`, un hilo, confianza 0,3 y **el mismo
fotograma JPEG 320×240 capturado por la cámara de la placa**. El modelo
YOLOv8 recibió entrada 320; YOLO-FastestV2 recibió entrada 352, según su
manifest. Son tiempos de inferencia aislada sobre una imagen, no FPS sostenidos
ni una medición de precisión.

| Modelo | Cálculo / almacenamiento | Muestras | Primera inferencia | Mediana | Media | RSS del proceso |
|---|---:|---:|---:|---:|---:|---:|
| YOLOv8 personalizado, 320 | FP32 / FP32 | 3 | 2889,01 ms | 2660,76 ms | 2657,65 ms | 55032 KiB (53,7 MiB) |
| YOLO-FastestV2 COCO80, 352 | FP32 / FP16 | 10 | 772,90 ms | 621,46 ms | 621,27 ms | 18224 KiB (17,8 MiB) |
| YOLO-FastestV2 COCO80, 352 | FP16 / FP16 | 10 | 855,97 ms | 753,45 ms | 758,63 ms | 13044 KiB (12,7 MiB) |

En esta prueba puntual, YOLO-FastestV2 con cálculo FP32 tuvo una mediana
aproximadamente **4,28 veces menor** y el proceso informó cerca de **67 % menos
RSS** que YOLOv8. El cálculo FP16 fue aproximadamente 21 % más lento que FP32;
por eso la configuración operativa usa cálculo FP32 y pesos almacenados en
FP16. La inversa de 621,46 ms equivale a 1,61 inferencias/s solo como
estimación de latencia aislada: no se debe presentar como FPS sostenido del
servicio.

Después se dejó en ejecución el modo `--inference-only` con cámara `/dev/video0`,
captura 320×240, modelo YOLO-FastestV2 y la advertencia de que faltan pistolas.
`/status` informó estado `running`, fuente `streaming`, backend cargado y
`last_error: null`. Se recibieron tres partes MJPEG completas cuyo JPEG tenía
marcadores SOI/EOI válidos. En las dos lecturas del estado, `frames_published`
y `jpeg_encodes` coincidían (381 y luego 384), y las inferencias completadas
pasaron de 382 a 385. Esta comprobación confirma que el stream anotado está
vivo; no mide su tasa sostenida ni valida cajas para una escena positiva.

El fotograma usado para la comparación y los JSON de benchmark y estado quedan
en `.runtime/diagnostics/yfast-measurements/` en la Lichee y no se publican en
Git porque incluyen evidencia de cámara local. La escena dio puntuación máxima
de knife 0,0102 y pistol 0; las salidas de benchmark no produjeron cajas a
confianza 0,3. Eso no permite concluir precisión o recall. Hace falta un
conjunto etiquetado e independiente para validar cobertura, falsos positivos y
objetos pequeños antes de tratar FastestV2 como sustituto funcional del modelo
personalizado. Los pesos públicos incluidos siguen detectando solo la clase
COCO `knife`, no `pistol`.

Fuentes fijadas:

- Runtime/modelo de referencia Qengineering:
  [18ffe3ad70ad45918722ec4ef9538ddb09f8e134](https://github.com/Qengineering/YoloFastestV2-ncnn-Raspberry-Pi-4/tree/18ffe3ad70ad45918722ec4ef9538ddb09f8e134).
- Arquitectura/entrenamiento original:
  [ac2a5e3060bff76dd1e45f9b921dd77bfbeb194d](https://github.com/dog-qiuqiu/Yolo-FastestV2/tree/ac2a5e3060bff76dd1e45f9b921dd77bfbeb194d).

## Ejecutar y comparar el modelo público

En la Lichee, con la aplicación anterior detenida y el repositorio actualizado:

```bash
cd ~/apps/yolo_webcam
native/lib/c906-novec/linux_cam_daemon probe \
  --model-dir "$PWD/models/yolofastestv2_coco_352"
native/run_daemon.sh --target c906-novec \
  --model-dir "$PWD/models/yolofastestv2_coco_352" -- \
  --state-dir "$PWD/.runtime/yfast-profile" \
  --host 127.0.0.1 --port 3001 --inference-only
```

En `/control`, seleccionar el directorio del modelo y el tamaño de entrada
de su manifest (352), modo continuo, confianza 0,3, cámara 320×240, límite de
captura 5 FPS, límite de inferencia 5 FPS y un hilo. La configuración guardada
puede prevalecer sobre los valores iniciales de arranque: comprobar el modelo
seleccionado en `/status` y guardar desde `/control` antes de atribuir una
medición al modelo nuevo. Consulte [runtime](native_runtime.md) para acceso
local/túnel SSH y comportamiento del perfil mínimo.

Una comparación útil utiliza exactamente el mismo JPEG en ambos equipos:

```bash
native/lib/c906-novec/linux_cam_daemon benchmark \
  --model-dir "$PWD/models/yolofastestv2_coco_352" \
  --image /ruta/escena.jpg --threads 1 --conf 0.3 --runs 10 --warmup 2
```

En PC, usar `.runtime/native-build/bridge-host/linux_cam_daemon` en ese mismo
comando. Detener inferencias simultáneas para medir latencia aislada; registrar
target, hashes, escena, parámetros, número de muestras y RAM. El benchmark
informa ejecución y puntuaciones; medir precisión/recall exige etiquetas de
referencia y escenas positivas/negativas independientes del entrenamiento.
Los scripts existentes `native/compare_models.py` y `evaluate.py` tienen
contratos YOLOv8 específicos: no atribuirles soporte YoloFastest por cambiar
la ruta del modelo.

## Preparar un dataset personalizado de dos clases

Herramienta implementada:
`python3 native/yolofastestv2/workflow.py prepare-training`.
No descarga datos, no entrena y no crea pesos. Usa PyYAML ya declarado por el
proyecto y el validador local de etiquetas. Se necesita esta estructura:

```text
dataset/
  data.yaml
  images/train/*.jpg
  images/val/*.jpg
  labels/train/*.txt
  labels/val/*.txt
```

`data.yaml` debe declarar `names: [knife, pistol]`, `train: images/train`,
`val: images/val` y `path` local. Las etiquetas siguen el formato YOLO
`clase x_centro y_centro ancho alto`, normalizado a [0,1]. Un negativo necesita
un `.txt` explícitamente vacío. Ambos splits deben tener referencias de las
dos clases. Se rechazan cajas inválidas, imágenes sin etiquetas, descargas
declaradas en YAML, enlaces fuera del dataset y contenido de imagen idéntico
entre train/val incluso si cambia el nombre. Esta validación estructural no
confirma que las anotaciones sean correctas ni sustituye la revisión humana.

```bash
python3 native/yolofastestv2/workflow.py prepare-training \
  --data /ruta/dataset/data.yaml \
  --output "$PWD/.runtime/training/yfast-two-class" \
  --input-size 352 --batch-size 8 --epochs 300 --materialize copy
```

La salida debe ser nueva y estar fuera del dataset. Se crean imágenes y
etiquetas juntas, `train.txt`, `val.txt`, `category.names`, `anchors6.txt`,
`knife_pistol.data` y `preparation.json` con hashes y estado
`prepared_only_not_trained`. El modo `copy` duplica los archivos. El modo
optativo `hardlink` ahorra almacenamiento para imágenes en el mismo sistema de
archivos, pero modificar una imagen enlazada también modificaría el origen;
usarlo solamente con imágenes tratadas como inmutables. Las etiquetas siempre
se copian independientemente. No se sobrescribe una salida existente.

Se admiten entradas 320 o 352. Los anchors predeterminados son los del modelo
público, **no ajustes calculados para los datos nuevos**. Se pueden suministrar
doce valores con `--anchors 'w1,h1,...,w6,h6'`; deben obtenerse usando solo train.
Mantener una prueba final separada de train/val y evitar imágenes contiguas de
un mismo video entre splits: la detección por hash solo encuentra duplicados
exactos, no todas las fugas visuales.

## Inicialización y entrenamiento upstream

Realizar estas operaciones en un checkout separado y en un entorno de
entrenamiento del PC. No reemplazar dependencias prioritarias del runtime ni
instalar paquetes en la Lichee para entrenar:

```bash
git clone https://github.com/dog-qiuqiu/Yolo-FastestV2.git /ruta/Yolo-FastestV2
git -C /ruta/Yolo-FastestV2 checkout ac2a5e3060bff76dd1e45f9b921dd77bfbeb194d
```

El código upstream tiene dependencias y API antiguas. Comprobar compatibilidad
en un entorno aislado antes de una ejecución larga; no se ha realizado aquí
un entrenamiento ni se promete compatibilidad automática con cualquier versión
de PyTorch. `train.py` usa `persistent_workers=True` y `drop_last=True`: preparar
batch al menos 2 y suficientes imágenes para un lote evita dos errores
conocidos, pero no prueba que la ejecución completa sea correcta.

Para transferir pesos de un checkpoint COCO confiable sin reutilizar su cabeza
de clasificación:

```bash
python3 native/yolofastestv2/workflow.py prepare-weights \
  --upstream /ruta/Yolo-FastestV2 \
  --checkpoint /ruta/coco2017-0.241078ap-model.pth \
  --output "$PWD/.runtime/training/yfast-init"
```

Esta operación carga únicamente un `state_dict` de tensores (`weights_only`),
instancia `Detector(2,3,load_param=True)`, transfiere claves y formas compatibles
y excluye **siempre** `output_cls_layers.*`, incluso si su forma coincide.
La clasificación knife/pistol queda inicializada desde cero y requiere
entrenamiento. Se guardan `initial-two-class.pth` y `transfer.json` con hashes,
claves transferidas/excluidas e inicializadas. Torch y `torchsummary` se importan
solo para esta operación; si faltan, la herramienta lo informa sin instalar.
No basta con cargar el checkpoint de 80 clases usando `strict=False`: PyTorch
puede rechazar tensores con formas incompatibles.

Editar `pre_weights` en `knife_pistol.data` para apuntar al checkpoint inicial
compatible. Desde el checkout upstream:

```bash
cd /ruta/Yolo-FastestV2
python3 genanchors.py --traintxt /ruta/yfast-two-class/train.txt
# Revisar anchors6.txt y actualizar anchors= en knife_pistol.data.
python3 train.py --data /ruta/yfast-two-class/knife_pistol.data
python3 evaluation.py --data /ruta/yfast-two-class/knife_pistol.data \
  --weights /ruta/checkpoint-entrenado.pth
```

`prepare-training` escribe los anchors suministrados; no los vuelve a calcular
después de ejecutar `genanchors.py`. Conservar entrenamiento, evaluación,
versiones y revisión de etiquetas como evidencias. Los datos y los pesos
entrenados no se incorporan automáticamente a Git.

## Exportar y empaquetar pesos personalizados

La herramienta implementada `export-torchscript` opera sobre un checkpoint
YOLO-FastestV2 existente, no sobre nuestro `best.pt` YOLOv8. Comprueba la
revisión upstream, evita reutilizar un módulo `model` de otro checkout,
carga el state_dict con coincidencia estricta y exporta las dos salidas NHWC
`[1,H/16,W/16,15+clases]` y `[1,H/32,W/32,15+clases]`. La traza verifica
formas y paridad con una entrada cero; esa entrada no se usa como dataset
ni calibración.

```bash
python3 native/yolofastestv2/workflow.py export-torchscript \
  --upstream /ruta/Yolo-FastestV2 \
  --checkpoint /ruta/checkpoint-entrenado.pth \
  --names /ruta/yfast-two-class/category.names \
  --input-size 352 --output /ruta/nueva-exportacion

/ruta/pnnx /ruta/nueva-exportacion/model.torchscript.pt \
  inputshape=[1,3,352,352]
```

La herramienta guarda `model.torchscript.pt`, `category.names` y `export.json`
con hashes, versión de Torch, revisión upstream, formas y argumentos para
pnnx. Ejecutar pnnx es una etapa explícita separada. Deben inspeccionarse los
nombres y formas del grafo convertido y comprobarse paridad antes de usarlo.
El host preparado de este proyecto tiene pnnx y ncnnoptimize; no se supone
que incluya el convertidor antiguo onnx2ncnn.

Como alternativa histórica, desde el checkout upstream:

```bash
python3 pytorch2onnx.py --data /ruta/yfast-two-class/knife_pistol.data \
  --weights /ruta/checkpoint-entrenado.pth --output /ruta/yfast.onnx
```

Ese procedimiento upstream utiliza simplificación ONNX, `onnx2ncnn` y
`ncnnoptimize`; necesita herramientas compatibles adicionales. Usar versiones fijadas,
sin alterar las bibliotecas del servicio. Revisar el `.param` exportado:
los blobs públicos `input.1`, `794`, `796` **no están garantizados** para un
export personalizado. La rama exportada de clases debe incluir softmax y
las dos salidas deben conservar el diseño reg/obj/cls y orden stride16/32.

```bash
python3 native/yolofastestv2/workflow.py package \
  --param /ruta/modelo.param --bin /ruta/modelo.bin \
  --names /ruta/yfast-two-class/category.names \
  --input-size 352 --input-blob NOMBRE_ENTRADA \
  --output-blobs SALIDA_STRIDE16 SALIDA_STRIDE32 \
  --anchors '12.64,19.39,37.88,51.48,55.71,138.31,126.91,78.23,131.57,214.55,279.92,258.87' \
  --source-repo https://github.com/dog-qiuqiu/Yolo-FastestV2 \
  --source-commit ac2a5e3060bff76dd1e45f9b921dd77bfbeb194d \
  --source-checkpoint /ruta/checkpoint-entrenado.pth \
  --output /ruta/nuevo-modelo-ncnn
```

Reemplazar los anchors del ejemplo por los usados al entrenar. `package`
comprueba topología terminal, canales de las cabezas, dos salidas, nombres,
almacenamiento real FP16/FP32, integridad del binario y hashes. No permite
renombrar una cabeza de 80 clases como dos clases ni etiquetar INT8 por una
opción de software. Genera un manifest con cálculo FP32, `weight_storage`
independiente y estado de probe/precisión **pendiente**. Algunos grafos con
capas ponderadas o un layout diferentes pueden requerir otro adaptador: un
empaquetado válido aún necesita probe, paridad y evaluación etiquetada.
El parámetro opcional `--nms-iou` debe reflejar la configuración de evaluación
del modelo: su valor predeterminado sigue siendo `0.25`; se aceptan valores
finitos en `(0, 1]`. El empaquetador convierte los anchors a float32 para
validar el intervalo nativo `(0, 16384]`, sin alterar los valores escritos.
También rechaza un IoU positivo que redondee a cero en
float32, como `1e-50`, porque el cargador nativo rechazaría ese valor. El
manifest conserva el valor original aceptado; los valores predeterminados y
`0.4` no cambian.

### Candidato personalizado de 352 × 352

`models/yolofastestv2_knife_pistol_352_candidate/` es un **candidato de
investigación, no validado para uso operativo**. Contiene el manifest y los
archivos NCNN FP32 generados a partir del TorchScript suministrado. Conserva
los anchors de `export.json` en el orden suministrado y usa `nms_iou=0.4`;
la correspondencia de cada grupo de anchors con su escala sigue pendiente de
comparación con el código upstream de la revisión declarada. El modelo por
defecto y el límite de inferencia existentes no se cambiaron.

El dashboard permite elegir este candidato en **Configuración y mantenimiento →
Detector nativo**. La selección carga la ruta del candidato y establece el
tamaño de entrada exigido por su manifest (352 × 352); ancho y alto de captura
siguen siendo ajustes independientes. El candidato de época 52 pasó el probe
nativo en CPU host y el de época 60 también pasó ese probe; ambos siguen sin
validación etiquetada ni prueba de runtime en Raspberry Pi. La selección no
equivale a validación de detecciones ni a aprobación para uso operativo.

**Semántica del decoder:** el decoder C++ actual elige una sola clase con el
mayor score por anchor y luego aplica umbral y NMS por clase. En cambio, el
NMS upstream de YOLO-FastestV2 usa modo multi-label para modelos con más de una
clase y puede emitir varias detecciones de clases distintas desde el mismo
anchor. La implementación C++ conserva deliberadamente la selección de una
clase por anchor para limitar candidatos y costo de postprocesamiento; por ello
no es semánticamente idéntica al pipeline upstream y puede cambiar resultados
en casos ambiguos cuchillo/pistola. Las métricas upstream o del checkpoint no
se deben atribuir al decoder C++ sin medir paridad y exactitud con datos
etiquetados representativos.

**Estado de verificación en PC (2026-12-09):** el daemon compila y ambos probes
nativos FP32 cargan y ejecutan una inferencia. El dashboard ofrece el preset
epoch60; el smoke MJPEG sintético previo usó el candidato de época 52. Se
ejecutaron CTest 6/6 y un benchmark del detector a 1, 2 y 4 hilos;
el flujo completo sintético se midió durante 60 segundos. La metodología,
comandos y resultados están en [benchmark PC personalizado](benchmarks/yolofastestv2-pc/summary.md).
Esto valida integración y rendimiento host, no exactitud. Siguen pendientes
la comparación numérica de decoder con upstream, las métricas con imágenes
etiquetadas, pruebas con la cámara USB real y benchmark nativo en Raspberry Pi.

En un entorno aislado local con Python 3.12.3, PyTorch 2.5.1+cpu, pnnx
20261020, ncnn 1.0.20261020, ONNX 1.17.0 y NumPy 1.26.4 se ejecutó sobre
una copia del TorchScript:

```bash
/tmp/opencode/yfv2-venv/bin/pnnx model.pt 'inputshape=[1,3,352,352]' fp16=0
```

La conversión identificó `in0`, `out0` y `out1`. En Python NCNN las salidas
fueron `[1,22,22,17]` y `[1,11,11,17]`, respectivamente; el almacenamiento de
pesos se inspeccionó como FP32. El paquete se creó con `workflow.py package`,
`--input-blob in0 --output-blobs out0 out1 --nms-iou 0.4`, los anchors y
clases de `export.json` y el SHA del checkpoint incluido en el manifest.
El código serializado aplica sigmoid a regresión y objetividad, softmax a
clases, concatena reg/obj/cls y permuta a NHWC.

En host x86_64, CPU Intel i5-10300H y un hilo, se compararon tres tensores
sintéticos NCHW 352: ceros, unos y uniforme con semilla 42. TorchScript y
Python NCNN coincidieron en ambas salidas con `rtol=1e-3`, `atol=1e-4`;
el máximo error absoluto fue `4.1425228e-6`. El TorchScript rechazó una
entrada 320 en esa prueba. El código de comprobación y los artefactos
intermedios de esta ejecución están en `/tmp/opencode/yfv2-verify.py` y
`/tmp/opencode/yfv2-convert/`; son temporales, no un recurso persistente.
El comando ejecutado fue `/tmp/opencode/yfv2-venv/bin/python /tmp/opencode/yfv2-verify.py`.

**Bloqueo ONNX:** el archivo intermedio `model.pnnx.onnx` tiene `ir_version=0`
y ningún opset; `onnx.checker.check_model(..., full_check=True)` falló con
`The model does not have an ir_version set properly.` No se incluye como ONNX
válido. NCNN se comprobó por separado; esto no demuestra compatibilidad del
detector C++ ni de la decodificación con el entrenamiento. No se encontró el
checkout upstream verificable ni se ejecutó comparación checkpoint/TorchScript.
Tampoco se probaron imágenes representativas, detecciones positivas, interfaz
o Raspberry Pi. Una medición auxiliar de 10 ejecuciones Python, tras 2 de
calentamiento, promedió 6.695 ms incluyendo copias de entrada y salida: **no
es un benchmark infer-only ni un resultado Raspberry Pi**. Las condiciones
actualizadas del benchmark se describen a continuación.

### Preparación del benchmark aislado

`native/yolofastestv2/benchmark_isolated.py` mide únicamente la extracción de
ambas cabezas NCNN en Python sobre un tensor sintético de ceros. Comprueba que
el manifest declare 352 × 352, cálculo y almacenamiento FP32, y que los hashes
coincidan; **no inspecciona la codificación real de los pesos**. La codificación
FP32 de este candidato se inspeccionó por separado durante el empaquetado. No
inicia la aplicación, no cambia su configuración ni utiliza
cámara o limitador de 5 FPS. Valida 1, 2 o 4 hilos, calentamiento mínimo de
15 s y medición mínima de 60 s; el valor predeterminado es tres repeticiones.
El reloj por muestra incluye llamadas de extracción de Python/NCNN; el FPS usa
el tiempo transcurrido completo del bucle de medición. `--output` es obligatorio,
debe estar fuera del repositorio y se crea sin sobrescribir archivos; contiene
las muestras crudas y percentiles por rango más cercano. Si una ejecución falla
tras crear el archivo, este puede quedar vacío y debe conservarse como evidencia
del fallo o retirarse manualmente antes de un nuevo intento con otro nombre. No es una medición de
preprocesado, decoder, interfaz ni sistema completo.

Con el entorno aislado y el candidato ya disponibles, los siguientes comandos
son ejemplos **locales**, no se ejecutaron como suite completa en esta sesión:

```bash
/tmp/opencode/yfv2-venv/bin/python native/yolofastestv2/benchmark_isolated.py --model models/yolofastestv2_knife_pistol_352_candidate --threads 1 --output /tmp/opencode/yfv2-t1.json
/tmp/opencode/yfv2-venv/bin/python native/yolofastestv2/benchmark_isolated.py --model models/yolofastestv2_knife_pistol_352_candidate --threads 2 --output /tmp/opencode/yfv2-t2.json
/tmp/opencode/yfv2-venv/bin/python native/yolofastestv2/benchmark_isolated.py --model models/yolofastestv2_knife_pistol_352_candidate --threads 4 --output /tmp/opencode/yfv2-t4.json
```

La suite requiere al menos 675 s, más la sobrecarga. El JSON informa CPU por
núcleo del **sistema completo**, no del proceso, y RSS máximo acumulado del
proceso en Linux. Temperatura, frecuencia, plazos y pérdidas figuran como
`null`: este instrumento no los mide. La prueba del sistema completo y las
mediciones en Raspberry Pi requieren otro entorno autorizado e instrumentado;
no se han efectuado.

Se ejecutó una única comprobación host en Intel i5-10300H x86_64, un hilo,
15 s de calentamiento y 60.0062 s de medición: 9188 extracciones, 153.117 FPS
por tiempo transcurrido; latencia media 6.511 ms, mediana 6.318 ms, p95
8.240 ms, p99 9.380 ms y máximo 11.691 ms. RSS máximo acumulado: 1 380 092 KiB.
CPU del sistema por núcleo, de `cpu0` a `cpu7`: 24.06, 23.84, 27.51, 18.64,
76.20, 23.39, 19.70 y 18.51 %. Es una sola repetición con entrada sintética,
no la suite de tres repeticiones ni un resultado Raspberry Pi. No se guardaron
las muestras crudas de esta ejecución; se descartaron al mostrar su resumen.

El checkpoint suministrado se inspeccionó con `torch.load(..., weights_only=True)`:
sus 444 tensores tienen las mismas claves, tipos, formas y valores que el
`state_dict` del TorchScript. Esto no ejecuta el checkpoint original ni valida
el decoder. El manifiesto original declara 60 épocas y mejor época 52; sus
métricas registradas en el split `test` incluyen mAP50 0.4225 y mAP50-95
0.2274. Son valores suministrados, no una evaluación reproducida aquí. No se
encontró el código upstream ni imágenes representativas en la carpeta de
resultados; el orden de anchors por escala continúa sin verificarse.

El [protocolo de sistema completo pendiente](benchmark-sistema-yolofastestv2.md)
describe pasos locales para un operador autorizado y señala las métricas que
las herramientas actuales no pueden demostrar.

### Segunda ejecución: candidato de época 60

`models/yolofastestv2_knife_pistol_352_candidate_epoch60/` es una **segunda
opción experimental**, separada del candidato anterior; no cambia el modelo
predeterminado. Está disponible como preset `candidato época 60` en el selector
del dashboard. El probe del daemon C++ pasó en el host CPU (FP32, primera
inferencia 8,22 ms, RSS 20.620 KiB); **la carga en Raspberry Pi y la precisión
etiquetada siguen pendientes**, por lo que no se considera validada para
operación. Mantiene clases `knife`,
`pistol`, entrada 352, los anchors declarados y NMS IoU 0,4. El orden de grupos
de anchors respecto de las cabezas sigue sin verificarse contra upstream.

#### Origen y comparación informada

La fuente local suministrada declara 60 épocas, mejor época 60 y revisión
`ac2a5e3060bff76dd1e45f9b921dd77bfbeb194d`. Esta revisión es **procedencia
declarada**, no un checkout verificado en esta comprobación. Sus cuatro archivos
de exportación coinciden con los SHA-256 declarados en `export.json`:

| Archivo | SHA-256 |
|---|---|
| `best.pth` | `f28dbd7a7b8c9628d75056ba6a560d6c623175046088a4f9c714440fdbd4f7d1` |
| `model.torchscript.pt` | `1774373140075149bf8e7f0c90c0108f557f532ab650de9ae2dc42041546ef9b` |
| `category.names` | `b60e67ce67ab81ac880b0ed670c63bc646557c6506c7df4b540392c8c92b22b9` |
| `metrics_final.json` | `5ffa69836d3aac6ce1c0c2026a09984828bfb97287d7fd52add12ab2840a9cdf` |

| Valor informado en `test` | Candidato anterior, mejor época 52 | Segunda ejecución, mejor época 60 |
|---|---:|---:|
| mAP50 | 0,4225325 | 0,4162433 |
| mAP50-95 | 0,2274378 | 0,2253484 |

La segunda fuente también informa precisión 0,7284595, recall 0,3857143 y
F1 0,5043688, con umbral operativo 0,35, umbral AP 0,01 y NMS IoU 0,4.
Estas cifras son **métricas suministradas**, no una evaluación independiente.
Se desconocen las condiciones completas de ambas pruebas: no se puede asumir
que usaron el mismo dataset ni concluir cuál modelo generaliza mejor.

#### Conversión y evidencia local

Se usó Python 3.12.3 en un entorno aislado con PyTorch 2.5.1+cpu, pnnx
20261020, ncnn 1.0.20261020, ONNX 1.17.0 y NumPy 1.26.4. Las descargas
se limitaron mediante comprobación de destino a los índices oficiales de
PyTorch CPU y PyPI y sus CDN; no se usaron instalaciones globales. La copia
temporal del TorchScript conservó el SHA indicado. La conversión ejecutada fue:

```bash
# En /tmp/opencode/yfv2-second-convert, con model.pt copiado de la fuente:
OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 \
  python3 /tmp/opencode/yfv2-offline.py \
  /tmp/opencode/yfv2-second-venv/bin/pnnx model.pt 'inputshape=[1,3,352,352]' fp16=0
```

El lanzador temporal aplicó seccomp antes de ejecutar el proceso: denegó sockets,
operaciones de red, `io_uring_setup`, `ptrace` y `bpf`; se comprobó que crear un
socket fallaba con `EPERM`. No es un aislamiento general del sistema de archivos.
`unshare --net` y `bwrap --unshare-net` no pudieron utilizarse por permisos.
Los scripts y el entorno en `/tmp/opencode/` son temporales, no herramientas
persistentes ni una garantía de reproducibilidad futura.

La topología generada tiene entrada `in0` y terminales `out0`, `out1`; el
inspector del empaquetador comprobó ramas y almacenamiento FP32 real. Se
empaquetó con `workflow.py package`, los blobs anteriores, `--nms-iou 0.4`,
`--anchors` con los doce valores de `export.json`, el checkpoint suministrado y
la revisión declarada. El manifest conserva `runtime_probe` y `labeled_accuracy`
como pendientes. Los archivos del paquete tienen estos SHA-256:

```bash
SOURCE='/home/jero/Documentos/Linux Embebidos/yolofastestv2_knife_pistol_resultados (2)/export'
python3 native/yolofastestv2/workflow.py package \
  --param /tmp/opencode/yfv2-second-convert/model.ncnn.param \
  --bin /tmp/opencode/yfv2-second-convert/model.ncnn.bin \
  --names "$SOURCE/category.names" --input-size 352 --input-blob in0 \
  --output-blobs out0 out1 \
  --anchors '18.205699920654297,31.453899383544922,43.299198150634766,50.79759979248047,74.34239959716797,112.88279724121094,161.9510955810547,148.99749755859375,212.5847930908203,245.2342071533203,343.20001220703125,340.2666931152344' \
  --nms-iou 0.4 --source-repo https://github.com/dog-qiuqiu/Yolo-FastestV2 \
  --source-commit ac2a5e3060bff76dd1e45f9b921dd77bfbeb194d \
  --source-checkpoint "$SOURCE/best.pth" \
  --output models/yolofastestv2_knife_pistol_352_candidate_epoch60
```

El empaquetador rechaza repetir el comando si la salida ya existe; no debe
eliminarse ni sobrescribirse un paquete existente para repetirlo.

| Archivo | SHA-256 |
|---|---|
| `manifest.json` | `e43dde61477abc343fafee3b33e4c5ea0b03b34d2c8abced1ea7d50f36d45967` |
| `model.ncnn.param` | `0cfcc43fccb8ffd782585dc8bba7f1ae15390c82e68987c71339b9e000bf46f1` |
| `model.ncnn.bin` | `894556139f7e8f1e17fd0b8982e8be6bc9b2783d8815d327b9a0e05ed5a31961` |

El grafo `param` tiene el mismo hash que el del candidato anterior, pero los
pesos `bin` son distintos. Tras la operación, el manifest y ambos archivos del
candidato anterior conservaron sus hashes iniciales.

Se compararon las dos cabezas con un hilo y los mismos tensores sintéticos
NCHW: ceros, unos y uniforme con semilla 42. La comprobación usó
`rtol=1e-3`, `atol=1e-4` y observó formas NHWC `[1,22,22,17]` y
`[1,11,11,17]` en TorchScript y Python NCNN. Resultados reales, error absoluto
máximo por cabeza:

Comando ejecutado (el script temporal también inspeccionó tensores y ONNX):

```bash
OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 \
  python3 /tmp/opencode/yfv2-offline.py \
  /tmp/opencode/yfv2-second-venv/bin/python /tmp/opencode/yfv2-second-verify.py
```

| Entrada | out0 | out1 |
|---|---:|---:|
| Ceros | 9,8347664e-7 | 1,3113022e-6 |
| Unos | 1,3113022e-6 | 1,1324883e-6 |
| Uniforme, semilla 42 | 1,3113022e-6 | 5,3644180e-7 |

Las seis comparaciones cumplieron la tolerancia. El `state_dict` cargado con
`weights_only=True` y el del TorchScript tienen 444 tensores con claves, tipos,
formas y valores idénticos. La inspección de `forward` muestra sigmoid para
regresión y objetividad, softmax para clases, concatenación y permutación NHWC.
Esto no ejecuta el checkpoint con la arquitectura upstream original: la igualdad
de tensores no demuestra que la traza conserve todas las rutas o entradas.

El intermedio ONNX generado tiene `ir_version=0`, sin opsets, y
`onnx.checker.check_model(..., full_check=True)` rechazó el archivo: `The model
does not have an ir_version set properly.` No se presenta como ONNX válido.
La paridad NCNN no acredita detecciones positivas, exactitud, correspondencia de
anchors, decoder C++, imágenes reales ni pruebas en Raspberry Pi; todo ello
continúa pendiente. No se ejecutó benchmark prolongado.

El preprocesado de este backend es resize BGR directo y /255; no usar el
letterbox RGB de YOLOv8. No cambiar el modelo operativo antes de comprobar
carga, detecciones y exactitud en datos representativos. Conservar la licencia
BSD y los avisos de los artefactos/copias de código según su procedencia.

## Verificación del flujo offline

```bash
python3 -m unittest discover -s tests -p 'test_yolofastestv2_workflow.py' -v
```

Los fixtures sintéticos son pruebas unitarias de validación/copia/manifest,
no imágenes de entrenamiento o calibración reales. Verifican leakage entre
splits, etiquetas obligatorias, clases y tamaños de head, almacenamiento,
rechazo de pesos truncados y exclusión de clasificación al transferir.
El empaquetador también se comprobó sobre el artefacto público real incluido.
También se ejecutó una prueba de humo real del flujo de transferencia y
exportación, con `torchsummary==1.5.1` instalado únicamente bajo
`.runtime/diagnostics/yolofastestv2/offline-deps`, sin cambiar los paquetes
prioritarios de `.venv`. Desde el checkout fijado se transfirieron 442 tensores
del checkpoint COCO y se excluyeron las dos variables de clasificación. La
traza con PyTorch `2.15.0+cpu` produjo cabezas `[1,22,22,17]` y `[1,11,11,17]`;
pnnx convirtió el grafo y el empaquetador aceptó sus blobs `in0/out0/out1`.
Los reportes y artefactos permanecen bajo
`.runtime/diagnostics/yolofastestv2/`, fuera de Git.

Esa cabeza de clasificación sigue inicializada y **no está entrenada**: los
pesos de humo no se deben desplegar ni presentar como detector de pistolas.
No se ejecutó entrenamiento ni se generaron pesos personalizados validados
de pistol. El test de traza es de formas y paridad numérica, no de precisión.
