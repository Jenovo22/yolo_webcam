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
