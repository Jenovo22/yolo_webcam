# Mapa de código y guía de lectura

Esta guía describe el árbol de trabajo local revisado el 5 de diciembre de 2026. El runtime nativo de cámara está en desarrollo local y aún no forma parte del commit actual de `main`; por eso, los diagramas enlazados aquí explican el estado de trabajo y no se deben interpretar como una versión ya publicada.

## Por dónde empezar

| Quiero entender… | Empiezo en… | Después sigo por… |
|---|---|---|
| Cómo arranca el proceso C++ | `native/daemon/main.cpp` | `native/daemon/runtime.cpp` → `native/daemon/http_server.cpp` |
| Cómo se abre y lee una USB | `native/daemon/v4l2_camera.cpp` | `RuntimeController::capture_loop` en `native/daemon/runtime.cpp` |
| Cómo llega el modelo a la inferencia | `native/daemon/detector.cpp` | `RuntimeController::inference_loop` o `manual_job` en `native/daemon/runtime.cpp` |
| Qué envía el dashboard | `static/operation.js`, `static/alerts.js` | `native/daemon/http_server.cpp` y `RuntimeController::handle` |
| Cómo funcionan bring-up y factory reset | `native/daemon/runtime.cpp` | `templates/index.html` y [manual de usuario](user_manual.md) |
| Cómo se compila para host y RISC-V | `native/CMakeLists.txt`, `native/build.sh` | [Runtime C++ nativo](native_runtime.md) |
| Cómo funciona el pipeline anterior de Python | `app.py` | `pipeline.py`, `manual_pipeline.py`, `inference.py` |
| Cómo exportar y comparar modelos | `ncnn_tools.py`, `native/compare_models.py` | [NCNN/C906](ncnn_c906.md) y [modelos](../models/README.md) |

## Organización del repositorio

```text
yolo_webcam/
├── native/
│   ├── daemon/        # Runtime principal de cámara: V4L2, ncnn, HTTP y control
│   ├── lib/           # Bibliotecas y binarios precompilados por target
│   ├── CMakeLists.txt # Targets de compilación
│   ├── build.sh       # Builds de host y targets RISC-V
│   └── *.py, *.sh     # Comparación, medición, probes y lanzadores
├── models/            # Exports ncnn y manifests; no mezclar con best.pt
├── templates/         # HTML del dashboard y la pestaña Proyecto
├── static/            # JavaScript y CSS compartidos por las interfaces
├── docs/              # Manuales, requisitos, evidencia y notas de arquitectura
│   └── history/       # Material histórico separado de instrucciones vigentes
├── deployment/        # Ejemplos de unidad/servicio del sistema
├── tests/             # Pruebas existentes de Python, web y frontend
├── app.py, pipeline.py,
│   inference.py, ...  # Pipeline Python anterior y herramientas offline
├── best.pt            # Checkpoint YOLO para exportación / pipeline histórico
└── .runtime/          # Builds y estado local generados; no es código fuente
```

Los módulos Python de la raíz se mantienen allí porque los scripts y herramientas existentes los importan por sus rutas actuales. El daemon C++/ncnn es la ruta de operación principal documentada para cámara. No iniciar el servidor Python y el daemon a la vez con la misma webcam: ambos intentarían controlar el mismo dispositivo. `templates/` y `static/` son recursos del dashboard y no pertenecen a un solo lenguaje de backend.

## Ciclo de vida del runtime C++

`main.cpp` resuelve el subcomando (`serve`, `capture`, `detect-once`, `benchmark` o `probe`), instala el manejo de señales y construye el controlador/servidor necesarios. `RuntimeController::initialize` carga la configuración persistente. Si `configured` está en falso, el proceso queda en bring-up sin abrir la cámara ni cargar el modelo. Las acciones HTTP del dashboard se validan en el controlador; el servidor transmite MJPEG y SSE y enruta las demás solicitudes.

Al guardar una configuración, el controlador valida modelo y fuente, detiene y une los workers existentes, comprueba la cámara, persiste `config.json` de forma atómica y arranca los workers. Si hay error al configurar, intenta restaurar el estado previo. Factory reset detiene los workers, borra los datos de uso y deja `configured=false`, para volver al bring-up; conserva el modelo y los medios.

## Camino de un fotograma

1. `Camera::read` obtiene una copia propia de un buffer V4L2 antes de reencolarlo. Para MJPEG conserva los bytes comprimidos; YUYV se convierte a BGR. La fuente sintética también produce BGR.
2. `capture_loop` publica una sola ranura con el último fotograma y aumenta su secuencia. Si el dashboard pidió preview, reenvía el JPEG MJPEG de la cámara; si la fuente es BGR, lo codifica a JPEG solo cuando hay clientes de preview. Sin clientes, omite la codificación del preview.
3. En modo continuo, `inference_loop` espera la secuencia más reciente, con una ranura de capacidad uno. Mientras la inferencia trabaja, las capturas nuevas reemplazan la pendiente; no se forma una cola atrasada. MJPEG se decodifica a BGR una vez que se selecciona el fotograma para analizar.
4. `Detector::infer_bgr` prepara el tensor de entrada y llama a ncnn. El runtime publica detecciones/eventos y sus métricas. En modo manual, el botón toma una copia de la captura más reciente y el worker la decodifica y analiza sin bloquear la petición HTTP.

Esta separación protege la fluidez del preview del coste de inferencia. No garantiza una tasa de detección ni precisión concreta: ambas dependen del equipo, cámara, modelo y configuración.

## Diagrama y documentos relacionados

- [Arquitectura de componentes](../.archify/architecture-yolo-webcam-20261205-112813/yolo-webcam-architecture.html)
- [Ciclo de bring-up, operación y factory reset](../.archify/architecture-yolo-webcam-20261205-112813/yolo-webcam-lifecycle.html)
- [Arquitectura detallada en texto](architecture.md)
- [Runtime y comandos](native_runtime.md)
- [Manual de usuario](user_manual.md)

Los HTML son diagramas interactivos autocontenidos generados desde el árbol de trabajo local. Sus fuentes C++ todavía no están fijadas a una revisión de Git; las rutas de código indicadas en esta página son la guía para cotejarlos con el checkout local. El recorrido detallado de MJPEG/BGR, preview, captura manual e inferencia se explica en “Camino de un fotograma”. No se publica un tercer diagrama de flujo porque las dos composiciones automáticas evaluadas conservaron cruces entre rutas.
