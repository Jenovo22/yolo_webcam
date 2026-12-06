# Linux Cam — detección local de cuchillos y pistolas

Aplicación de detección local desarrollada inicialmente en PC Linux y adaptada a Lichee RV Dock. El runtime procesa cámara USB mediante ncnn/C++; ofrece detección bajo demanda o continua, y una vista con seguimiento que puede retrasarse hasta 1.500 ms para alinear las cajas con sus fotogramas. La salida del dashboard está limitada a 15 FPS por defecto; captura e inferencia conservan límites independientes. Entre inferencias, un tracker ligero extrapola las cajas sin volver a ejecutar YOLO. El runtime C++ aún no admite archivos de vídeo. Las ejecuciones, mediciones puntuales y límites se registran en [runtime nativo](docs/native_runtime.md); la precisión con un dataset etiquetado y el rendimiento sostenido siguen pendientes.

El equipo está integrado por Jerónimo Novoa (modelo y lógica/pipeline), Sergio Gil (plataforma Linux embebida e instrumentación) y Sebastián Torres (interfaz y carcasa). El equipo confirma que Sebastián diseñó y materializó físicamente la carcasa; las fotografías están pendientes de incorporación. El video permanece **En elaboración — pendiente de publicación e incorporación del enlace**.

Para una vista previa limpia con análisis únicamente al pulsar **Detectar ahora**, use el modo manual descrito en el [manual de usuario](docs/user_manual.md). El perfil `--inference-only` usa el export ncnn YOLOv8 de dos clases y dibuja resultados de detección/seguimiento sobre frames demorados; `DET` identifica una detección del modelo y `TRACK` una caja estimada, no una detección nueva.

## Runtime de cámara C++

El servicio web de cámara es `linux_cam_daemon` (C++17). El build de PC lo deja en `.runtime/native-build/bridge-host/`; los builds RISC-V preparados para distribución quedan en `native/lib/<target>/`. No hay un ejecutable dentro de `native/daemon/`, que contiene únicamente código fuente. El modelo para nuevas configuraciones es `models/best_map_ncnn_320x256` (`.param` + `.bin`, FP32, tensor 320 × 256). Las configuraciones guardadas conservan el modelo previamente elegido. El primer arranque queda en bring-up y no abre la cámara ni carga el modelo. Captura/preview e inferencia continua tienen límites separados. Consulte [runtime y comandos](docs/native_runtime.md).

```bash
cmake --build .runtime/native-build/bridge-host -j2
./.runtime/native-build/bridge-host/linux_cam_daemon serve \
  --root "$PWD" --model-dir "$PWD/models/best_map_ncnn_320x256" \
  --host 127.0.0.1 --port 3001
```

Abra `http://127.0.0.1:3001`, elija una cámara USB, use «Probar cámara sin guardar» y después «Guardar e iniciar». Para probar el contrato en PC sin webcam agregue `--synthetic`; eso no valida cámara física ni la placa.

En `/control`, el preset **YOLOv8 · cuchillos y pistolas · 320×320** selecciona `models/best_map_ncnn_320`, los pesos personalizados de dos clases exportados a ncnn. `best.pt` no se carga directamente en el daemon: requiere exportarse a `.param`/`.bin` con manifest. Las coordenadas `TRACK` usan confirmación temporal de dos inferencias, asociación por clase/IoU/distancia, suavizado de caja y extrapolación de velocidad; pueden desviarse ante oclusiones o movimientos bruscos. Las alertas siguen usando las detecciones originales de YOLO: el tracker no demuestra ni corrige falsos positivos o negativos.

## Detector alternativo YOLO-FastestV2

El runtime nativo también acepta `models/yolofastestv2_coco_352`, una red
ligera con entrada 352×352 y pesos públicos COCO80. **Detecta la clase knife,
pero esos pesos no incluyen pistol.** La cobertura limitada se declara en el
estado/interfaz; el modelo YOLOv8 personalizado de ambas clases se conserva.
Cambiar de arquitectura requiere su propio preprocesado y decodificador, no
renombrar ni convertir directamente nuestro `best.pt`.

La [guía YOLO-FastestV2](docs/yolofastestv2.md) incluye ejecución, comparación
con la misma escena y herramientas offline para preparar un dataset real,
transferir pesos con una cabeza nueva de dos clases, exportar TorchScript
para pnnx y empaquetar un manifest verificable. Preparar/exportar no equivale
a entrenar; no se atribuye precisión de armas a los pesos COCO ni se generan
datos o resultados de calibración ficticios. Las herramientas mantienen
separados almacenamiento FP16 y cálculo FP32 y preservan las bibliotecas
prioritarias del servicio.

## Pipeline Python anterior y herramientas offline

Las instrucciones siguientes describen el pipeline Python/Flask anterior y las herramientas que todavía usan Python para entrenamiento, exportación y evaluación. `python app.py` no inicia el nuevo runtime C++ y no debe ejecutarse a la vez que el daemon sobre la misma cámara.

El entorno local utilizado es `.venv` con Python 3.12; otras versiones pueden servir si son compatibles con las dependencias. Para PC Linux con inferencia en CPU, instalar primero PyTorch y Torchvision desde el índice oficial CPU y después el resto de dependencias:

```bash
python3.12 -m venv .venv
source .venv/bin/activate
python -m pip install torch torchvision --index-url https://download.pytorch.org/whl/cpu
python -m pip install -r requirements.txt
python app.py
```

Esta secuencia evita incorporar las dependencias CUDA de la distribución GPU en un entorno dedicado a CPU. Se utiliza una sola distribución de OpenCV: `opencv-python`, compartida con la dependencia de Ultralytics; no instalar también `opencv-python-headless` en el mismo entorno.

Para operar una instalación preparada, abrir `http://127.0.0.1:3001` y seguir [Inicio rápido](docs/user_manual.md#inicio-rápido-persona-operadora), también disponible al comienzo de Proyecto. En Cámara desplegar «Configuración y mantenimiento», elegir el preset YOLOv8 para cargar `models/best_map_ncnn_320x256` con clases `knife` y `pistol`, probar la fuente y pulsar «Guardar e iniciar». Si la aplicación ya funciona, no ejecutar otra instancia contra la cámara. El daemon C++ requiere modelos ncnn `.param`/`.bin` con manifest, no `best.pt`; `MODEL_PATH` aplica al pipeline Python histórico y no sustituye `model_path` en la configuración del daemon.

El primer arranque queda en `needs_setup`. Guardar una configuración válida inicia un worker; los fallos reales de modelo/fuente se muestran en el dashboard. El reset local devuelve a configuración inicial y conserva modelo y vídeos.

## Documentación

El [índice documental](docs/README.md) organiza manual, requisitos, evidencias y antecedentes. Proyecto ofrece enlaces de lectura a esos documentos mediante rutas fijas del servicio.

La navegación del daemon C++ conserva dos secciones: [Cámara](http://127.0.0.1:3001/) contiene operación, alertas, historial, métricas y configuración; [Proyecto](http://127.0.0.1:3001/project) enlaza el manual y documentos de entrega. La lista completa de requisitos CTX está en [Requisitos](docs/requirements.md). Las rutas de documentos son fijas y de solo lectura.

- [Manual: bring-up, operación y factory reset](docs/user_manual.md).
- [Descripción y límites](docs/system_description.md).
- [Arquitectura](docs/architecture.md).
- [Requisitos](docs/requirements.md).
- [Verificación y resultados](docs/verification_matrix.md).
- [Contribuciones del equipo](docs/team_contributions.md).
- [Declaración de uso de IA](docs/ai_usage.md).
- [Perfil CPU y mediciones para Lichee RV Dock D1](docs/lichee_optimization.md).
- [Runtime C++ nativo](docs/native_runtime.md).
- [Revisión de código y optimización](docs/code_review.md).
- [Mapa de código y diagramas](docs/code_map.md).

## Desarrollo y pruebas

```bash
python -m unittest discover -s tests -v
node tests/test_alerts.cjs
```

Las pruebas básicas no requieren cámara ni YOLO instalado: utilizan fuentes/adaptadores controlados. Los casos HTTP requieren Flask; se omiten explícitamente si falta. Los tests no acreditan precisión del modelo ni funcionamiento en hardware. No ejecutar varios procesos WSGI sobre la misma fuente: el runtime y el historial son de un proceso.

Para entender responsabilidades y recorridos, consulte la [revisión de código](docs/code_review.md), la [guía de desarrollo](docs/code_map.md) y los diagramas interactivos listados en el [índice documental](docs/README.md). En este repositorio hay dos implementaciones: el daemon C++/ncnn es la ruta principal de cámara; Python/Flask se conserva para compatibilidad, herramientas y operaciones offline. No ejecute ambos runtimes contra la misma cámara.

## Estructura del repositorio

```text
yolo_webcam/
├── app.py                       # Entrada Flask: python app.py
├── config.py                    # Configuración validada y persistente
├── pipeline.py                  # Worker, fuentes y bus de eventos
├── inference.py                 # Adaptador YOLO
├── cameras.py, camera_probe.py  # Enumeración y prueba temporal USB
├── monitoring.py                # Instrumentación Linux
├── project_catalog.py           # CTX y guía compartida del operador
├── doctor.py, evaluate.py       # Diagnóstico y evaluación offline
├── performance.py, ncnn_tools.py# Perfilado y herramientas de conversión ncnn
├── requirements.txt             # Entorno Python de tooling/runtime histórico
├── tools/                       # Exportadores y scripts auxiliares
├── native/
│   ├── daemon/                   # Runtime C++17, cámara V4L2, detector y HTTP
│   └── lib/<target>/             # Paquetes C906, C906 sin vector y scalar
├── models/                      # Exportaciones ncnn y manifests
├── templates/                   # base.html, index.html, project.html
├── static/                      # Estilos y JavaScript de ambas pestañas
├── tests/                       # Unitarias, HTTP, SSE y política de audio
├── deployment/                  # Ejemplo de servicio de usuario
└── docs/
    ├── README.md                # Índice documental
    ├── user_manual.md           # Guía, diagnóstico y procedimientos
    ├── requirements.md, verification_matrix.md
    ├── architecture.md, code_map.md, system_description.md
    ├── team_contributions.md, ai_usage.md
    ├── images/architecture.png
    └── history/                 # Antecedentes y registros de trabajo archivados
```

Los módulos Python se conservan en raíz para no romper imports ni los comandos existentes. `best.pt` es el checkpoint de entrenamiento; el daemon C++ usa el export ncnn bajo `models/`, mientras el Python histórico resuelve `../best.pt` por defecto y permite cambiarlo con `MODEL_PATH`. `.venv/` y `.runtime/` son locales e ignorados. Los antiguos registros de `odd/tasks/` quedaron organizados en `docs/history/task-logs/`; el índice de [antecedentes](docs/history/README.md) explica su procedencia.

## Cámaras, alertas y herramientas locales

En `/`, el selector enumera `/dev/video*` y nombres desde sysfs sin abrir cámaras; también acepta índice/ruta manual. «Probar cámara sin guardar» pausa el runtime, ejecuta una captura aislada con timeout de cinco segundos y solicita restaurar el runtime previo incluso si la prueba falla. La selección de prueba no se persiste; para cambiar la fuente usar «Guardar e iniciar». La prueba requiere el mismo token y acceso loopback que configuración/reset. No se abre una segunda fuente si el worker anterior no confirma cierre.

En Cámara, la señal visual y sonora recibe transiciones de clases mediante SSE (`/events`) al terminar inferencia/anotación, antes de codificar JPEG. No espera el polling de telemetría ni un muestreo de un segundo. El sonido requiere «Activar sonido»: tono breve, deduplicación y cooldown de 15 segundos que solo se consume al programar realmente un tono. No se reproduce historial al abrir; backfill de reconexión se identifica y permanece silencioso. Si SSE falla, se muestra el modo de respaldo y se usan las consultas de `/status`. La captura/inferencia y las políticas del navegador siguen condicionando la latencia; no se promete reacción física instantánea.

```bash
python doctor.py --json
python evaluate.py --data /ruta/dataset/data.yaml --output /ruta/resultados-evaluacion
```

Doctor solo inspecciona dependencias, modelo/configuración, permisos/cámaras, servicio de usuario y memoria; no abre hardware ni instala nada. Evaluación exige imágenes y etiquetas locales; usa `YOLO.val` y exporta `metrics.json`, `aggregate.csv` y `per_class.csv`. Rechaza conjuntos sin cajas de referencia y no inventa accuracy. Consulte [formato del dataset y portabilidad](docs/user_manual.md#9-evaluación-con-dataset-etiquetado).

Último snapshot de verificación completa registrado históricamente: **41/41 casos OK en `.venv`, sin omisiones**, y 15 aserciones Node de la política sonora. Incluye SSE/cursor/retención/cierre, señal antes de JPEG bloqueado, transición de clases, separación de páginas, coherencia de la guía y rutas documentales protegidas/limitadas. En esta consolidación, el comando dirigido `python3 -m unittest discover -s tests -p 'test_web.py' -v` omitió 10 casos por `Flask no instalado` en el intérprete activo; no es un pase, no se instaló nada y la suite completa no se repitió. Ver matriz para los snapshots previos y su contexto.

Para una SBC, iniciar con el perfil de dos clases 320×256, cámara 320×240, tres hilos de inferencia y salida máxima de 15 FPS; comparar 2/3/4 hilos y medir CPU por núcleo, temperatura y FPS sostenidos en la placa. El valor predeterminado `0` conserva la selección automática de hilos en PC. El equipo confirma adaptación/comprobación en caliente en Lichee, sin especificaciones o resultados por escenario disponibles. Los resultados iniciales PC reportados (14–20 FPS, RSS 410,3 MB y 20 ms inferencia+anotación) se detallan como dato declarado, no benchmark, en la matriz; no se extrapolan a Lichee. No se modificó configuración local ni reinició servicio.

El daemon C++/ncnn descrito arriba es el runtime principal para cámara. [C906 y RVV 0.7.1](docs/ncnn_c906.md) documenta sus targets y las herramientas offline de calibración INT8; FP32 sigue como default. El export FP16 320 comparte hash de origen y se puede comparar desde PC, pero su benchmark sintético fue 2,6 % más lento y falta evaluación etiquetada y prueba en Lichee.

## Estado y alcance

Registro histórico de ejecución local del **2026-12-04** (no repetido durante esta actualización documental): **14/14 tests OK, sin omisiones** en `.venv` Python 3.12, PyTorch `2.15.0+cpu` (CUDA deshabilitado), Flask `3.1.3`, OpenCV `4.14.0` y Ultralytics `8.4.226`. Se cargó `../best.pt`; una prueba de humo procesó cámara USB real `/dev/video0` a 640 × 480, otra completó un vídeo temporal de tres fotogramas, y el proceso real sirvió dashboard/MJPEG, completó configuración y reset y terminó mediante SIGTERM con código 0. Este es un registro previo, no una ejecución actual. Los detalles y límites están en la [matriz de verificación](docs/verification_matrix.md). El comando dirigido de esta consolidación omitió 10/10 casos por falta de Flask; se registra como no disponible, no como aprobación de tests.

Registros históricos previos: el servicio de usuario `linux-cam.service` estaba instalado en `~/.config/systemd/user`, enabled y active en `127.0.0.1:3001`, configurado para `/dev/video0`, con `.runtime/` local ignorado por Git. Un checkpoint tras aproximadamente 6–7 minutos de prueba de humo registró 2763 fotogramas, 7,72 FPS, `running`, `configured=true` y `last_error=null`. Otro checkpoint posterior registró 4564 fotogramas, 18,56 FPS, procesamiento 51,88 ms, latencia de procesamiento/JPEG 53,11 ms, CPU 427,94% de un núcleo y RSS 481.370.112 bytes, conservando `running`, `configured=true` y ausencia de error. FPS se calcula entre fotogramas completados: tasa y CPU fluctúan; estas son muestras puntuales, no un promedio ni benchmark ni ensayo de dos horas. No se verificó persistencia tras reboot. La plantilla del repositorio sigue siendo un ejemplo separado de la unidad instalada. Estos datos no se repitieron en esta tarea. El equipo reporta por separado 14–20 FPS, RSS 410,3 MB y 20 ms de inferencia+anotación como resultados iniciales PC sin duración/carga especificadas; ver matriz.

`app.run` utiliza el servidor de desarrollo Flask/Werkzeug y muestra su aviso: este servicio en loopback es para el prototipo. Antes de un despliegue de producto o escucha externa se debe sustituir por un servidor WSGI de producción con un solo worker, además de revisar exposición y transporte. No se instaló otro servidor WSGI en esta etapa.

Los registros previos de imagen negra/cámara no produjeron detecciones; una consulta histórica posterior devolvió `knife` con confianza 0,5115 en una escena sin ground truth, por lo que no se cuenta como acierto. No hay imágenes o vídeos de referencia de cuchillos/pistolas en el proyecto: precisión, recall y falsos positivos con escenas reales etiquetadas siguen sin evaluar. El equipo confirma pruebas en caliente históricas en PC Linux y Lichee, sin métricas ni escenarios Lichee detallados; esta etapa no las repitió y hoy no hay hardware conectado. No se afirma desconexión/reconexión física USB, dos horas de estabilidad, rendimiento sostenido ni pruebas con usuarios. Sebastián Torres diseñó y materializó la carcasa; Sergio Gil está propuesto como verificador, las fotografías están pendientes y no se afirma inspección. Los roles y la verificación personal por área están documentados; revisión cruzada aún no ejecutada. El repositorio GitHub/main existe según antecedente. Las únicas entregas señaladas como pendientes aquí son exportaciones/referencias de chats, fotografías de carcasa, y publicación/enlace de video; el video está en elaboración. `../yolo_webcam_old/` no se modificó.
