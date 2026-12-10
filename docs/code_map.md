# Mapa de código y guía de lectura

## Organización

```text
yolo_webcam/
├── native/daemon/       # Runtime C++17 de operación
├── native/tests/        # Regresiones del runtime y detector
├── native/CMakeLists.txt# Daemon + puente C offline + tests opcionales
├── native/build.sh      # Builds reproducibles host/Pi y targets históricos
├── native/*.py          # Medición, benchmark y comparación A/B
├── native/yolofastestv2/ # Preparación/exportación del detector alternativo
├── templates/           # Dashboard/base usados por el renderer nativo
├── static/              # Video, alertas y estilos de operación
├── models/              # Exports ncnn con manifest y hashes
├── best.pt              # Checkpoint de origen: no se carga en el daemon
├── tools/               # Exportación y validación numérica offline
├── ncnn_backend.py      # Referencia Python de pre/postproceso y puente ncnn
├── ncnn_tools.py        # Probes, benchmark/calibración offline
├── evaluate.py          # Evaluación etiquetada del checkpoint
├── tests/               # Herramientas offline y regresiones de frontend
├── deployment/          # Servicio Raspberry Pi 4
├── docs/                # Manuales, diagramas, evidencia y entregables
└── .runtime/            # Builds/estado local generado e ignorado
```

## Recorrido recomendado

| Pregunta | Punto de entrada | Continuación |
|---|---|---|
| ¿Cómo arranca? | `main.cpp::cmd_serve` | `RuntimeController::initialize`, `HttpServer` |
| ¿Cómo se captura? | `Camera::open_device`, `Camera::read` | `RuntimeController::capture_loop` |
| ¿Cómo se selecciona un frame? | `capture_loop` | `latest_frame_` → `inference_loop` |
| ¿Cómo entra a YOLO? | `Detector::load`, `infer_bgr` | Manifest → letterbox → ncnn → NMS → restauración de coordenadas |
| ¿Cómo se alinean las cajas? | `BoxTracker::update`, `boxes_at` | Historial con timestamp → frame retrasado |
| ¿Cómo se analiza a petición? | `RuntimeController::detect` | `start_manual_job`, `manual_job`, `detection_result` |
| ¿Cómo se guardan varios cambios? | `static/operation.js::mutate` | `ConfigMutationQueue` en `static/mutation_queue.js` → `POST /configure` → `operation_mutex_` |
| ¿Cómo se configura/restablece? | `RuntimeController::handle` | `configure`, `save_config`, `factory_reset` |
| ¿Cómo llega a navegador? | `HttpServer::handle_mjpeg`, `handle_sse` | `static/operation.js`, `static/alerts.js` |
| ¿Cómo se mide? | `status_json`, `instrumentation_json` | `CpuMonitor`, `native/measure_runtime.py` |
| ¿Cómo se exporta? | `tools/export_rectangular_custom.py` | `tools/best_map_export.py`, `ncnn_backend.py` |
| ¿Cómo comparar? | `native/benchmark_rpi4.py`, `native/compare_models.py` | Mismo modelo/escenas, etapas y límites de evidencia |

## Contratos que deben preservarse al modificar

1. V4L2 devuelve frames propios: no mantener punteros a mmap después de reencolarlo.
2. La inferencia selecciona la ranura más reciente; no crear una cola acumulativa de frames pendientes.
3. Las cajas pertenecen al timestamp de origen; nunca aplicar una detección futura a un frame anterior.
4. El preview limpio, el stream analizado y la captura manual tienen propietarios/rutas distintos.
5. Cambiar preset necesita manifest, dimensiones, preprocesado y mapping de clases compatibles. `configure` normaliza el tamaño desde el manifest antes de validar el perfil.
6. Reconfigurar/reset requiere detener workers y descartar trabajos de generación anterior.
7. Las alertas siguen detecciones reales de YOLO; una estimación `TRACK` no es evidencia adicional.

## Regresiones de interacción

`native/tests/test_inference_only.cpp` comprueba tamaño heredado, selección de
pesos, captura manual con `--inference-only`, JPEG puntual, continuidad de preview
y cambios de modo. `tests/test_mutation_queue.cjs` verifica la cola de envíos.
`tests/test_dashboard_browser.cjs` recorre los controles reales en Chrome con
fuente sintética; sus requisitos y límites están en [verificación](verification/README.md).
Estas pruebas no certifican precisión ni captura USB física sostenida.

[Interacción del usuario](user_interaction.md) · [Diagramas interactivos](diagrams/README.md) · [Arquitectura](architecture.md) · [Runtime](native_runtime.md) · [Registro de limpieza](repository_cleanup.md)
