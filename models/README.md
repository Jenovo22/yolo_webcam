# Modelos locales exportados para ncnn

Estos dos directorios proceden del mismo `best.pt` del repositorio, con SHA-256
`1bd459304f6873b3e079035188f567d09798e0cc94cb5c8b178f3a5357255d2d`.
Conservan las clases `0: knife`, `1: pistol`, una entrada fija RGB de 160×160 y la
salida YOLOv8 completamente decodificada `[6,525]`. No sustituyen ni modifican el `.pt`.

| Directorio | Precisión | Evidencia y uso |
|---|---|---|
| [ncnn160-fp32](ncnn160-fp32/) | FP32 | Variante inicial recomendada para probar el backend. Pasó comparación numérica contra PyTorch en una entrada sintética reproducible del PC; no hay evaluación de detección con etiquetas ni validación en Lichee. |
| [ncnn160-fp16](ncnn160-fp16/) | FP16 | Variante experimental de menor almacenamiento. No pasó la tolerancia estricta FP32 en esa misma entrada. No está aceptada por precisión; medir y evaluar antes de usar. |

**Ninguna variante está cuantizada a INT8.** `calibration: null` en ambos manifests
registra que aún falta el dataset real de calibración. FP16 no equivale a INT8.
El flujo de cuantización está implementado en `ncnn_tools.py calibrate`; necesita
imágenes representativas y herramientas host ncnn2table/ncnn2int8.

Cada directorio contiene:

- `model.ncnn.param`: grafo de la red.
- `model.ncnn.bin`: pesos exportados.
- `manifest.json`: hashes de ambos archivos, hash del `.pt`, clases, precisión,
  tamaño fijo, blobs y versiones de exportación. El runtime comprueba los hashes.
- `verification.host.json`: comparación real hecha en PC x86_64, con alcance,
  errores numéricos y pendientes expresos. El campo `validation` del manifest
  conserva la anotación inicial del exportador; las comprobaciones posteriores
  se registran en este archivo separado.

La exportación utilizó `pnnx==20260526` y el paquete Python ncnn `1.0.20261020`,
según los manifests. La biblioteca nativa del proyecto se compila contra ncnn
`b764ebb660a108562bd2754911c0b76a607ac91b`; esa compilación y la procedencia del
binario C906 se documentan junto a `native/lib/c906/`. No se extrapolan los tiempos
del host a la placa, ni se atribuyen esas mediciones a RVV.

Para ejecutar las variantes se necesita el puente nativo de la arquitectura
correcta. Una biblioteca x86 del PC no funciona en la Lichee. Instrucciones de
arranque, medición, compilación y calibración:
[backend C906 y RVV0.7.1](../docs/ncnn_c906.md).

Los pesos conservan las condiciones de licencia del modelo original; convertirlos
a ncnn no cambia esas condiciones. Las licencias del backend adicional están en
[native/THIRD_PARTY.md](../native/THIRD_PARTY.md).
