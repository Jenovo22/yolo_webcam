# Modelos locales exportados para ncnn

Los directorios YOLOv8 de la tabla siguiente proceden del mismo `best.pt` del repositorio, con SHA-256
`1bd459304f6873b3e079035188f567d09798e0cc94cb5c8b178f3a5357255d2d`.
Conservan las clases `0: knife`, `1: pistol` y la salida YOLOv8 completamente
decodificada. Los exports `best_map_ncnn_*` usan el mismo hash de pesos que
`best.pt`: son conversiones de formato y tamaño de entrada, no un entrenamiento
nuevo. No sustituyen ni modifican el `.pt`.

El detector alternativo [yolofastestv2_coco_352](yolofastestv2_coco_352/) tiene
otra arquitectura y otros pesos: **COCO80 incluye knife, pero NO pistol**.
Su entrada es 352×352, con resize BGR directo; no usar el letterbox RGB del
modelo YOLOv8. Almacena pesos FP16 (~0,5 MB) y se configura inicialmente para
cálculo FP32. El tamaño menor no demuestra una velocidad o precisión concreta.
La procedencia y los hashes están en su manifest; no se lo presenta como un
modelo personalizado entrenado con las dos clases. El flujo de preparación,
exportación y empaquetado para futuros pesos de ambas clases está documentado
en [YOLO-FastestV2](../docs/yolofastestv2.md).

| Directorio | Entrada | Salida | Precisión | Evidencia y uso |
|---|---|---|---|---|
| [best_map_ncnn_320](best_map_ncnn_320/) | 320×320 | `[6,2100]` | FP32 | **Recomendado como perfil operativo inicial**: conserva más detalle que 160 y limita el coste frente a 640. Para la cámara 320×240, se aplica letterbox. |
| [best_map_ncnn_320_fp16](best_map_ncnn_320_fp16/) | 320×320 | `[6,2100]` | FP16 | Conversión de pesos desde best_map_ncnn_320 con ncnnoptimize, input 320 y source_pt_sha256 coincidente. En A/B host sintético: mediana 18,57 ms vs FP32 18,10 ms; RSS 67.044 vs 68.496 kB; .bin ~49,8 % menor. Sin exactitud etiquetada ni validación Lichee; backend scalar actual no tiene NCNN_ZFH. |
| [best_map_ncnn_640](best_map_ncnn_640/) | 640×640 | `[6,8400]` | FP32 | Comparación de mayor detalle y mayor cómputo/memoria. No es el perfil inicial de la Lichee. |
| [ncnn160-fp32](ncnn160-fp32/) | 160×160 | `[6,525]` | FP32 | Variante cuadrada inicial. Pasó comparación numérica contra PyTorch en entrada sintética reproducible del PC; sin evaluación etiquetada ni validación en Lichee. |
| [ncnn160-fp16](ncnn160-fp16/) | 160×160 | `[6,525]` | FP16 | Variante cuadrada experimental de menor almacenamiento. No pasó la tolerancia estricta FP32 en esa misma entrada. |
| [ncnn160x128-fp32](ncnn160x128-fp32/) | 160×128 | `[6,420]` | FP32 | Variante rectangular experimental de menor cómputo, verificada numéricamente en PC (`verification.host.json`); sin ground truth ni validación Lichee. |
| [ncnn160x128-fp16](ncnn160x128-fp16/) | 160×128 | `[6,420]` | FP16 | Variante rectangular experimental en media precisión (`6.0 MB`). Requiere evaluación etiquetada antes de operar. |

**Ninguna variante está cuantizada a INT8.** Aún falta un dataset real de
calibración y una evaluación etiquetada. FP16 no equivale a INT8.
El flujo de cuantización está implementado en `ncnn_tools.py calibrate` (soporta
entrada cuadrada o rectangular `shape=[w,h,3]`); necesita imágenes reales y
herramientas host `ncnn2table`/`ncnn2int8`.

Cada directorio contiene:

- `model.ncnn.param`: grafo de la red.
- `model.ncnn.bin`: pesos exportados.
- `manifest.json`: hashes de ambos archivos, hash del `.pt`, clases, precisión,
  tamaño fijo, blobs y versiones de exportación. El backend Python comprueba esos
  hashes; el daemon C++ valida el manifest, las dimensiones y la carga de ncnn,
  pero no calcula SHA-256 por sí mismo.
- `verification.host.json`, cuando existe: comparación real hecha en PC x86_64,
  con alcance, error numérico y pendientes. No acredita precisión con escenas
  etiquetadas ni funcionamiento en Lichee.

La exportación utilizó `pnnx==20260526` y el paquete Python ncnn `1.0.20261020`,
según los manifests. La biblioteca nativa del proyecto se compila contra ncnn
`b764ebb660a108562bd2754911c0b76a607ac91b`; esa compilación y la procedencia del
binario C906 se documentan junto a `native/lib/c906/`. No se extrapolan los tiempos
del host a la placa, ni se atribuyen esas mediciones a RVV.

El benchmark C++ local en PC x86_64 usó imagen negra sintética 320×240, un hilo,
2 calentamientos y 10 mediciones: 320×320 dio mediana 23.7455 ms y RSS 68,624
KiB; 640×640 dio 92.4982 ms y RSS 132,036 KiB; 160×160 dio 12.2286 ms y RSS
49,460 KiB. Esto compara el coste de inferencia del daemon en ese PC; no mide
precisión, cámara/JPEG/HTTP ni rendimiento de la Lichee. Se fija 320 como
balance inicial de detalle y coste, no como promesa de FPS en la placa.

Para ejecutar las variantes se necesita el puente nativo de la arquitectura
correcta. Una biblioteca x86 del PC no funciona en la Lichee. Instrucciones de
arranque, medición, compilación y calibración:
[backend C906 y RVV0.7.1](../docs/ncnn_c906.md).

Los pesos conservan las condiciones de licencia del modelo original; convertirlos
a ncnn no cambia esas condiciones. Las licencias del backend adicional están en
[native/THIRD_PARTY.md](../native/THIRD_PARTY.md).
