# Herramientas ncnn offline y antecedente C906

El nombre de este documento se conserva por referencias de exportación. La operación actual es **Raspberry Pi 4 / PC, C++17 y ncnn**. El servidor Flask y sus perfiles Python se eliminaron; los binarios RISC-V históricos dejaron de distribuirse. Los toolchains fuente siguen disponibles para reproducir builds explícitos; esos builds requieren verificación física propia y no reciben validación Pi por herencia.

## Dependencias activas

`tools/best_map_export.py` y `tools/export_rectangular_custom.py` importan de `ncnn_backend.py` las referencias de preprocesado/postprocesado. `ncnn_tools.py` ofrece exportación, probe aislado, comparación, benchmark, captura de imágenes y calibración. `native/bridge.cpp` expone una biblioteca C para esos experimentos offline; **el daemon no la carga**. Por eso se conserva aunque no forme parte del proceso de cámara.

```bash
python ncnn_tools.py --help
python ncnn_tools.py calibrate --help
python tools/export_rectangular_custom.py --help
```

Prepare un entorno PC con `requirements.txt`; no instalar esta pila para iniciar la cámara nativa. Los exports deben incluir clases, blobs, dimensiones, precisión y hashes coherentes. YOLOv8 usa RGB/letterbox114/1/255; no aplicar ese preprocesado a FastestV2.

## Calibración INT8

No existe un artefacto propio INT8 calibrado en el repositorio. El flujo exige un export FP32 y al menos 30 imágenes reales representativas; se recomiendan más escenas variadas, distancias e iluminación. Las etiquetas no estiman los rangos de activación, pero sí se necesitan para comparar precisión/recall después. No usar ruido ni imágenes sintéticas como sustituto de calibración real.

```bash
python ncnn_tools.py calibrate \
  --model-dir models/best_map_ncnn_320x256 \
  --images /ruta/imagenes_reales \
  --output /ruta/nuevo_modelo_int8 \
  --table-tool /ruta/ncnn2table \
  --int8-tool /ruta/ncnn2int8
```

El build destino debe soportar NCNN_INT8 y el manifest de calibración debe validarse. Una bandera de backend no convierte pesos FP32 a INT8. Compare latencia y calidad sobre escenas etiquetadas antes de cambiar el modelo operativo.

## Plataforma histórica

Lichee RV Dock D1/C906 carece de NPU y su RVV 0.7.1 depende del toolchain/motor exactos. Los intentos registrados incluyeron instrucciones ilegales y ejecución escalar lenta. No usar los FPS del PC o Pi para predecir esa plataforma. Los registros permanecen en [historia](history/README.md), [matriz](verification_matrix.md) y documentación de mediciones; el [runtime nativo](native_runtime.md) especifica qué capacidades declara cada build.
