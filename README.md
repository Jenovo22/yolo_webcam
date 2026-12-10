# Linux Cam — visión local de cuchillos y pistolas

Linux Cam captura una cámara USB en Linux y ejecuta pesos personalizados YOLOv8 o YOLO-FastestV2 con **ncnn/C++17**. La plataforma actual es Raspberry Pi 4 ARM64; el PC Linux permite desarrollar, exportar y comprobar el mismo flujo. El navegador muestra video, cajas, alertas e instrumentación. El modelo inicial es **320×256 FP32** (`knife`, `pistol`); `best.pt` se conserva como checkpoint de origen y el servicio carga los exports `.param`/`.bin` con manifest.

[Manual de usuario](docs/user_manual.md) · [Interacción del usuario](docs/user_interaction.md) · [Diagramas interactivos](docs/diagrams/README.md) · [Arquitectura](docs/architecture.md) · [Mapa de código](docs/code_map.md) · [Índice documental](docs/README.md) · [Catálogo funcional](docs/functional_catalog.md) · [Origen de métricas](docs/dashboard_metrics.md) · [Matriz visual](docs/verification/index.html)

## Entrega consolidada

La carpeta [entregables/](entregables/README.md) reúne copias de los seis entregables
solicitados, matriz visual y anexos de IA/pruebas. El video está fuera de ese cierre.

## Arranque

Con ncnn ya instalado y el árbol host configurado:

```bash
cmake --build .runtime/native-build/bridge-host --target linux_cam_daemon -j2
native/run_daemon.sh --target auto -- --host 127.0.0.1 --port 3001
```

Abra `http://127.0.0.1:3001`, pruebe la USB y guarde la configuración. `/control` contiene el dashboard completo; `--inference-only` ofrece una vista mínima en `/` para continuo y conserva `/control`; en manual, `/` muestra los controles de captura. El modo guardado prevalece sobre los valores iniciales de ese parámetro. Para compilar desde cero en Raspberry Pi 4 consulte [migración y despliegue](docs/rpi4_migration.md) y [runtime nativo](docs/native_runtime.md). El único servicio distribuido es [la plantilla Pi 4](deployment/linux-cam-rpi4.service.example).

## Funcionamiento

- **Captura:** V4L2 conserva MJPEG comprimido o convierte YUYV a BGR. Entrega una copia propia antes de devolver el buffer al driver.
- **Inferencia:** un worker analiza la ranura del último frame; las capturas nuevas reemplazan las pendientes. No acumula una cola de análisis.
- **Video continuo:** un buffer temporal acotado permite consultar las cajas en el instante del frame mostrado. La salida y la inferencia tienen límites independientes.
- **Tracking:** asociación por clase, IoU, distancia y tamaño; confirmación tras dos resultados, suavizado y extrapolación. `TRACK` es una estimación y puede desviarse.
- **Control:** guardados en cola FIFO por navegador, configuración atómica y tamaño de entrada automático desde el manifest, bring-up, prueba de cámara y factory reset. El reset conserva pesos y devuelve al estado inicial.
- **Métricas:** FPS de captura/vista/inferencia separados, lectura V4L2, JPEG, CPU total del proceso, sistema por núcleo e hilos del proceso, RSS y red.

El bring-up nuevo solicita captura a 30 FPS, salida a 15 FPS, inferencia a 5 FPS y retardo de vista de 1500 ms. Los valores son límites configurables, no rendimiento garantizado. El perfil Pi 4 usa cuatro hilos en configuraciones nuevas; el host usa uno. Una configuración persistente conserva modelo y parámetros previos: guarde `inference_threads=4` si el perfil anterior usaba otro valor. Para aplicar el perfil actual a una instalación existente, elija **YOLOv8 320×256**, modo continuo, salida continua, cajas activas y el retardo deseado en `/control`.

La cámara y el servicio autónomo funcionan sin navegador; la codificación de la vista se evita sin clientes. Sin cajas, el MJPEG se reenvía directamente. El retardo se aplica a video continuo con seguimiento, no al modo manual ni a solo fotogramas analizados. Las alertas reflejan detecciones originales de YOLO y no la confirmación del tracker.

## Organización

| Ruta | Contenido |
|---|---|
| `native/daemon/` | Runtime C++: captura, detector, tracker, HTTP y control |
| `native/tests/` | Pruebas nativas de captura/decodificación, control, modelos, CPU y tracking |
| `native/CMakeLists.txt`, `native/build.sh` | Compilación del daemon y puente de herramientas offline |
| `models/`, `best.pt` | Exports verificados y checkpoint de origen |
| `templates/`, `static/` | Dashboard compartido con el servidor nativo |
| `tools/`, `evaluate.py`, `ncnn_tools.py`, `ncnn_backend.py` | Exportación, evaluación y referencias numéricas offline en PC |
| `native/*.py` | Medición de servicio, benchmark y comparación A/B |
| `docs/` | Operación, diseño, evidencia, diagramas y entregables académicos |
| `.runtime/` | Estado y compilaciones locales generados; no fuente distribuida |

Se retiró el servidor Python/Flask y sus módulos/pruebas exclusivos. Python permanece para herramientas offline; `requirements.txt` no es requisito del servicio de cámara. Consulte el [registro de limpieza](docs/repository_cleanup.md) para dependencias conservadas y archivos retirados.

## Evidencia y límites

Los pesos propios cubren cuchillo y pistola. Los candidatos personalizados YOLO-FastestV2 épocas 52 y 60 cubren las clases `knife` y `pistol`, con entrada 352×352 FP32; su precisión etiquetada sigue pendiente. El preset público YOLO-FastestV2 COCO solo cubre cuchillo; se mantiene para comparación y requiere otro preprocesado/decoder. [Rendimiento propio](docs/rpi4_custom_performance.md) distingue mediciones host, registros Pi y calidad pendiente. No hay artefacto INT8 calibrado ni evaluación etiquetada suficiente para afirmar precisión, recall o mejora de falsos positivos/negativos. La Lichee RV Dock es una plataforma histórica; sus binarios antiguos ya no se distribuyen.

La descripción, requisitos, matriz, roles y declaración de IA están en [docs](docs/README.md).
**Sergio Alejandro Gil Rios** integra detección en tiempo real, Raspberry y cámara;
**Jeronimo Novoa Giralda** desarrolla y optimiza el modelo; **Sebastion Torres Gamboa**
diseña la arquitectura y los flujos de código, operación y verificación.
La implementación Raspberry+cámara está confirmada por el equipo y aparece como
integración realizada en la matriz. La [declaración de IA](docs/ai_usage.md) incluye
[anexos de prompts y resultados](docs/ai/README.md). El video está excluido del
cierre solicitado. Las pruebas físicas sin registro individual conservan ese
límite; no se convierten en aprobadas por una confirmación general.
