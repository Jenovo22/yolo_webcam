# Rendimiento con los pesos personalizados de cuchillo y pistola

El modelo operativo sigue siendo YOLOv8 con clases `knife` y `pistol`, exportado
como ncnn desde `best.pt`. Los directorios `best_map_ncnn_320`, `best_map_ncnn_320x256` y
`ncnn160-fp32` declaran el mismo `source_pt_sha256`:
`1bd459304f6873b3e079035188f567d09798e0cc94cb5c8b178f3a5357255d2d`.
Se conservan esos archivos, sus hashes y el cálculo FP32. El perfil 160 es una
conversión existente del mismo checkpoint, no un modelo público alternativo ni
un entrenamiento nuevo.

## Qué se aplica de la referencia FastestV2

La referencia [Qengineering, código fijado](https://github.com/Qengineering/YoloFastestV2-ncnn-Raspberry-Pi-4/tree/18ffe3ad70ad45918722ec4ef9538ddb09f8e134)
usa inferencia ncnn en C++, una red pequeña y entrada reducida. Nuestro runtime
ya era C++/ncnn con NEON/OpenMP en Raspberry Pi 4. Sus redes son diferentes:
los pesos entrenados YOLOv8 no se pueden cargar en YOLO-FastestV2 cambiando el
nombre o sus blobs. Los pesos COCO públicos de FastestV2 no incluyen pistolas.
La [referencia](https://github.com/Qengineering/YoloFastestV2-ncnn-Raspberry-Pi-4)
publica FPS de inferencia que excluyen captura, postprocesado y dibujo.

Se aplicaron cambios al runtime manteniendo el modelo:

- Pools ncnn de blobs y workspace reutilizados entre inferencias. Se reciclan
  también las asignaciones de resize y letterbox. Las llamadas sobre un mismo
  Detector se serializan; los allocators se destruyen después de la red y se
  limpian al recargar un modelo. Los pools son sincronizados para operaciones
  internas de ncnn con varios hilos.
- RGB, letterbox, normalización, umbral, NMS y orden de clases permanecen iguales.
  No se usa el resize BGR directo de FastestV2 sobre nuestros pesos.
- `benchmark` informa mediana/media de `preprocess`, `network` y `postprocess`
  dentro de `stages_ms`. `network` incluye extracción, desempaquetado y cast del
  resultado. La medida total sigue incluyendo todo `infer_bgr`, y excluye
  captura/JPEG/dibujo/transporte. Las medianas de etapas no se suman exactamente
  para producir la mediana total.
- El dashboard ofrece 160 como opción rápida explícita, 320×256 para reducir
  relleno de imágenes 4:3 y mantiene 320×320 como opción equilibrada. No cambia automáticamente el modelo guardado. Al usar
  160 muestra una advertencia persistente de posible pérdida de objetos pequeños.

Winograd/SGEMM/packing ya son opciones predeterminadas de ncnn; activarlas otra
vez no explica una mejora adicional. No se cambió a INT8 ni a aritmética FP16:
la primera necesita calibración real y la segunda exige medir soporte/beneficio
sobre el hardware. Tampoco se sustituyeron las bibliotecas prioritarias.

## Medición local del cambio de runtime

Mismo JPEG real 320×240, host x86_64, un hilo, confianza 0,3, 10 calentamientos
más la primera inferencia y 50 muestras. Referencia de código `9440dc1` frente
al cambio actual. Datos: [resumen JSON](benchmarks/custom-runtime-host/summary.json).

| Modelo | Mediana antes | Mediana con pools | RSS antes | RSS con pools |
|---|---:|---:|---:|---:|
| Personalizado 320 FP32 | 22,269 ms | 22,279 ms | 68908 KiB | 66568 KiB |
| Personalizado 160 FP32 | 7,013 ms | 7,036 ms | 50116 KiB | 49800 KiB |

No se observó una mejora de velocidad por los pools en esta muestra; se redujo
algo la memoria RSS y se evitó recrear asignaciones. No se promete multiplicar
los FPS con este cambio. En el perfil 320 la red tomó una mediana de 21,957 ms,
frente a 0,298 ms de preprocesado y 0,012 ms de postprocesado; la red domina el
costo. Ambos perfiles dieron cero cajas a confianza 0,3 en esta escena, por lo
que esto no mide precisión. Una prueba adicional con confianza cero forzó el
camino positivo: 300 cajas en 320 y 197 en 160, exactamente iguales antes y
después (valores publicados de clase, confianza, coordenadas y diagnósticos).
Ese umbral es exclusivamente una prueba técnica, no una configuración operativa.

La prueba nativa adicional comprueba alternar resoluciones de cámara, recargar
modelos, repetir inferencias y usar dos llamantes concurrentes sobre el mismo
Detector. Los datos del host no son FPS de Raspberry Pi ni video sostenido.

## Perfil rectangular 320×256 con los mismos pesos

Se exportó realmente el checkpoint original para entrada `[1,3,256,320]`, con
salida `[6,1680]`, FP32 y clases `knife`/`pistol`. No es un manifest editado sobre
el grafo cuadrado. Además del hash de origen compartido, los 64 bloques de
pesos convolucionales y bias son byte a byte iguales entre 320 cuadrado,
320×256 y 160 (fingerprint concatenado:
`be60ee1d9f945e1bb60d442220a9b361856583357d3a4c1faea594ab14efa438`).
Las constantes de la grilla espacial cambian con el tamaño de entrada.

Para cámara 320×240, ambos perfiles de ancho 320 conservan la imagen escalada
a 320×240; el rectangular reduce el relleno vertical de 80 a 16 filas. Procesa
81920 píxeles en vez de 102400 (20 % menos). No equivale a eliminar relleno
sin efecto numérico: cambian las posiciones respecto a los bordes de la red,
por lo que se deben evaluar las detecciones y no asumir precisión idéntica.

El [informe de exportación](../models/best_map_ncnn_320x256/export-validation.json)
compara ncnn con PyTorch **para el mismo perfil rectangular**, sobre dos JPEG
reales y un gradiente sintético. Se verificaron 1680 anchors y el argmax de
clase en todos ellos; el error absoluto máximo de coordenadas fue menor de
0,000748 y el de scores menor de 0,000000336. Esa paridad numérica no valida
recall, falsos positivos ni exactitud de las etiquetas.

Una comparación final aislada en el host, mismo JPEG 320×240, un hilo,
confianza 0,3, 50 muestras y 10 calentamientos, dio:

| Perfil propio FP32 | Mediana host | RSS del proceso |
|---|---:|---:|
| 320×320 | 22,940 ms | 66812 KiB |
| 320×256 | 18,032 ms | 62980 KiB |
| 160×160 | 7,227 ms | 49824 KiB |

El rectangular redujo aproximadamente 21 % la latencia frente al cuadrado en
esta muestra; esto no es una predicción de FPS para la Raspberry. Todos dieron
cero cajas a confianza 0,3 en esa escena. Datos y hashes:
[comparación de perfiles](benchmarks/custom-runtime-host/spatial-profiles.json).
No comparar estos tiempos como una continuación exacta de los anteriores:
son ejecuciones separadas y el host puede variar de carga.

Elegir **YOLOv8 · cuchillos y pistolas · 320×256 · menos relleno** en `/control`
selecciona `models/best_map_ncnn_320x256`; `image_size` sigue siendo 320 y el
manifest declara ancho 320, alto 256. La API valida esas dimensiones. Mantener
el preset cuadrado 320 como referencia para comparar escenas, especialmente
objetos próximos a los bordes; 160 ofrece más velocidad a costa de detalle.

## Configurar y medir en la Raspberry Pi 4

1. Recompilar el daemon ARM64 después de actualizar la rama:

   ```bash
   cmake --build .runtime/native-build/bridge-rpi4 --target linux_cam_daemon -j3
   ```

2. En `/control`, elegir el preset **YOLOv8 · cuchillos y pistolas · 160×160 · rápido**,
   confianza `0.3`, modo continuo y video continuo con cajas según necesidad.
   Para conservar detalle elegir 320×320 o probar 320×256 en cámara 4:3. El selector cambia solo modelo y tamaño:
   **ajustar también el límite de cámara a 15 o 30 FPS y el límite de inferencia
   a 15 o 30 FPS**. Un límite guardado de 5 FPS impide superar 5 aunque el modelo
   pueda procesar más. `FPS inferencia real` mide resultados completados;
   el FPS del video puede ser mayor gracias al seguimiento y no es FPS de YOLO.
   Comenzar con tres hilos para dejar margen a captura/JPEG y comparar cuatro.

3. Detener el servicio para medir modelos aislados con exactamente la misma imagen:

   ```bash
   python3 native/benchmark_rpi4.py \
     --daemon .runtime/native-build/bridge-rpi4/linux_cam_daemon \
     --models models/best_map_ncnn_320,models/best_map_ncnn_320x256,models/ncnn160-fp32 \
     --threads 1,2,3,4 --runs 50 --warmup 10 --confidence 0.3 \
     --image /ruta/escena.jpg --output-dir .runtime/measurements/custom-weights
   ```

   El CSV añade medianas de cada etapa y el umbral usado. Si se usa un daemon
   anterior sin etapas, esos campos permanecen vacíos. El benchmark no está
   limitado por los FPS de configuración del servicio. Usar más de una escena,
   incluyendo positivos, objetos pequeños y negativos.

El registro histórico [inicial de Raspberry Pi](benchmarks/rpi4-initial/summary.md)
midió 64,38 ms (15,53 inferencias/s aisladas) con 160 y cuatro hilos, sobre
entrada sintética. Esa observación justifica ofrecer el perfil rápido pero no
acredita detección correcta ni garantiza esos FPS en streaming actual. Antes de
sustituir 320 por 160, medir recall y falsos positivos con etiquetas del escenario
real; conservar 320 como retorno si se pierden objetos pequeños o lejanos.
