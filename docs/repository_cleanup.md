# Limpieza y alcance del repositorio

Fecha: 2026-12-06. Se conserva una única ruta de operación: daemon C++17/ncnn para cámara USB en Raspberry Pi 4/PC. La limpieza retira implementaciones duplicadas y distribuciones históricas; no cambia el checkpoint ni inventa una verificación física.

## Archivos retirados

| Grupo | Archivos/rutas | Motivo comprobado |
|---|---|---|
| Servidor Python anterior | `app.py`, `pipeline.py`, `manual_pipeline.py` | El servidor activo es `native/daemon`; estos módulos formaban un runtime independiente Flask |
| Dependencias exclusivas de ese servidor | `config.py`, `camera_probe.py`, `cameras.py`, `inference.py`, `monitoring.py`, `doctor.py`, `performance.py` | Sus consumidores operativos eran el servidor retirado y sus pruebas; el daemon implementa esas funciones en C++ |
| Proyecto web histórico | `project_catalog.py`, `templates/project.html`, `static/project.js` | El daemon sirve Proyecto desde su propio renderer; no consume el catálogo Flask |
| Pruebas exclusivas históricas | `test_camera_workflow.py`, `test_events.py`, `test_manual.py`, `test_performance.py`, `test_product.py`, `test_web.py` | Verificaban el runtime eliminado. Sus resultados previos permanecen como historia, sin contarlos como cobertura vigente |
| Adaptador Python de detección | `ncnn_backend.NativeDetector` y dos tests de integración exclusivos Flask | El bridge/referencia numérica permanecen para exportación; este adaptador solo conectaba al servidor retirado |
| Binarios RISC-V antiguos | `native/lib/{c906,c906-novec,riscv64-scalar}/` | No son el destino actual y sus bytes no incorporaban las últimas funciones. Se distribuyen fuentes y builds reproducibles |
| Instrucciones/imagen obsoletas | `docs/manual_detection.md`, `docs/lichee_optimization.md`, `docs/images/architecture.png` | Describían perfiles/servidor retirado. Manual/arquitectura actuales y diagramas interactivos son los puntos de entrada |
| Diagramas anteriores versionados | Cuatro JSON/HTML de `.archify/architecture-yolo-webcam-20261205-112813/` | Sustituidos por el índice `docs/diagrams/`; se conservaron artefactos locales no versionados |
| Servicio genérico duplicado | `deployment/linux-cam.service.example` | Se conserva la plantilla explícita Raspberry Pi 4 con rutas y permisos documentados |

## Dependencias conservadas deliberadamente

- `best.pt`: origen de pesos propios y evaluación; no es un binario del servicio.
- Presets visibles del dashboard: 160, 320 cuadrado, 320×256, 640 y FastestV2 público; eliminarlos rompería selección/configuración guardada.
- Variantes FP16 y manifests: entradas de comparación A/B offline; no son el default ni se declaran más rápidas.
- `ncnn_backend.py`, `ncnn_tools.py` y `native/bridge.cpp`: exportación rectangular y validación numérica importan estas funciones; CMake sigue generando la biblioteca del puente.
- Herramientas `tools/`, `evaluate.py`, `native/*.py` y flujo FastestV2: exportación, evaluación y benchmark forman parte de reproducir/medir el modelo actual.
- Toolchains/build targets históricos: permiten reconstruir de forma explícita, sin afirmar que haya un ejecutable distribuido compatible.
- Licencias, hashes, benchmarks y entregables académicos: documentan procedencia y resultados, aunque no se ejecuten dentro del bucle de cámara.
- `.runtime/`, experimentos/modelos no versionados y artefactos locales previos: no se borraron como parte de esta limpieza de fuentes versionadas.

`requirements.txt` ahora declara únicamente herramientas Python offline: NumPy/OpenCV/Ultralytics/PyYAML. Flask dejó de ser dependencia. No se movieron módulos offline que conservan imports y comandos existentes, evitando introducir rutas duplicadas.

## Verificación realizada

La suite Python que permanece tiene **32 tests, 32 correctos**, centrados en exportación, evaluación, referencia ncnn y flujo FastestV2. El benchmark Python del puente ahora mide preproceso/inferencia/NMS; se retiró la anotación que importaba el servidor antiguo, por lo que sus tiempos no son directamente comparables con esa medición histórica. La política de audio Node mantiene **15 aserciones correctas**. El runtime dispone de seis tests CTest. Los conteos antiguos de 89/41/30/14 tests documentados en historia describen otras versiones; no son cobertura de este árbol después de retirar módulos.

No se probó cámara física, Raspberry Pi, precisión etiquetada ni rendimiento sostenido durante esta limpieza. El buffer limitado de vista puede no alcanzar el horizonte solicitado con fuentes grandes y no publicar frames retrasados; usar resolución/retardo menores o retardo cero para diagnosticar.
