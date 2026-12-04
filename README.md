# Linux Cam — detección local de cuchillos y pistolas

Aplicación de detección local desarrollada inicialmente en PC Linux y posteriormente adaptada/comprobada en caliente en una plataforma Lichee, según confirmación del equipo. Procesa cámara USB o archivo de vídeo con un modelo YOLO local y presenta vídeo anotado, detecciones, eventos y métricas. No se conocen aquí el modelo exacto, CPU, RAM, sistema operativo ni características eléctricas de Lichee; no hay hardware conectado durante esta actualización documental.

El equipo está integrado por Jerónimo Novoa (modelo y lógica/pipeline), Sergio Gil (plataforma Linux embebida e instrumentación) y Sebastián Torres (interfaz y carcasa). El equipo confirma que Sebastián diseñó y materializó físicamente la carcasa; las fotografías están pendientes de incorporación. El video permanece **En elaboración — pendiente de publicación e incorporación del enlace**.

Para vista previa con análisis únicamente al pulsar **Detectar ahora**, ver [detección manual de capturas](docs/manual_detection.md). Este modo carga YOLO al solicitarlo y separa el resultado del vídeo en vivo.

## Preparación y ejecución

El entorno local utilizado es `.venv` con Python 3.12; otras versiones pueden servir si son compatibles con las dependencias. Para PC Linux con inferencia en CPU, instalar primero PyTorch y Torchvision desde el índice oficial CPU y después el resto de dependencias:

```bash
python3.12 -m venv .venv
source .venv/bin/activate
python -m pip install torch torchvision --index-url https://download.pytorch.org/whl/cpu
python -m pip install -r requirements.txt
python app.py
```

Esta secuencia evita incorporar las dependencias CUDA de la distribución GPU en un entorno dedicado a CPU. Se utiliza una sola distribución de OpenCV: `opencv-python`, compartida con la dependencia de Ultralytics; no instalar también `opencv-python-headless` en el mismo entorno.

Para operar una instalación preparada, abrir `http://127.0.0.1:3001` y seguir [Inicio rápido](docs/user_manual.md#inicio-rápido-persona-operadora), también disponible al comienzo de Proyecto. En Cámara desplegar «Configuración y mantenimiento», elegir/probar la fuente y pulsar «Guardar e iniciar». Si la aplicación ya está funcionando, no ejecutar otra instancia contra la cámara. Se espera un modelo con clases `knife` y `pistol`; por defecto se referencia `../best.pt` sin duplicarlo. `MODEL_PATH=/ruta/modelo.pt` define otro valor inicial antes de configurar o después del reset; lo guardado prevalece hasta reconfigurar/restablecer.

El primer arranque queda en `needs_setup`. Guardar una configuración válida inicia un worker; los fallos reales de modelo/fuente se muestran en el dashboard. El reset local devuelve a configuración inicial y conserva modelo y vídeos.

## Documentación

El [índice documental](docs/README.md) organiza manual, requisitos, evidencias y antecedentes. Proyecto ofrece enlaces de lectura a esos documentos mediante rutas fijas del servicio.

La navegación compartida tiene dos secciones: [Cámara](http://127.0.0.1:3001/) concentra vídeo anotado, alertas, historial, métricas y todos los controles; [Proyecto](http://127.0.0.1:3001/project) reúne 17 CTX agrupados en objetivos/equipo, mínimos, entregables y excepción autorizada. La comunicación SBC–microcontrolador se marca «No aplica — excepción autorizada por el docente». Proyecto no abre vídeo, audio ni conexiones de supervisión. Sus marcas «Leído por mí» son personales del navegador y no cambian evidencia. El catálogo fechado se mantiene en `project_catalog.py`. En otra dirección/puerto, conservar las rutas `/` y `/project`.

- [Manual: bring-up, operación y factory reset](docs/user_manual.md).
- [Descripción y límites](docs/system_description.md).
- [Arquitectura](docs/architecture.md).
- [Requisitos](docs/requirements.md).
- [Verificación y resultados](docs/verification_matrix.md).
- [Contribuciones del equipo](docs/team_contributions.md).
- [Declaración de uso de IA](docs/ai_usage.md).
- [Perfil CPU y mediciones para Lichee RV Dock D1](docs/lichee_optimization.md).

## Desarrollo y pruebas

```bash
python -m unittest discover -s tests -v
node tests/test_alerts.cjs
```

Las pruebas básicas no requieren cámara ni YOLO instalado: utilizan fuentes/adaptadores controlados. Los casos HTTP requieren Flask; se omiten explícitamente si falta. Los tests no acreditan precisión del modelo ni funcionamiento en hardware. No ejecutar varios procesos WSGI sobre la misma fuente: el runtime y el historial son de un proceso.

Archivos principales: `app.py` compone HTTP y ciclo de vida; `config.py` valida/persiste; `pipeline.py` captura/procesa; `inference.py` adapta YOLO; `monitoring.py` inspecciona `/proc`; `templates/index.html` presenta la interfaz.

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
├── doctor.py, evaluate.py       # Herramientas CLI
├── requirements.txt
├── templates/                   # base.html, index.html, project.html
├── static/                      # Estilos y JavaScript de ambas pestañas
├── tests/                       # Unitarias, HTTP, SSE y política de audio
├── deployment/                  # Ejemplo de servicio de usuario
└── docs/
    ├── README.md                # Índice documental
    ├── user_manual.md           # Guía, diagnóstico y procedimientos
    ├── requirements.md, verification_matrix.md
    ├── architecture.md, system_description.md
    ├── team_contributions.md, ai_usage.md
    ├── images/architecture.png
    └── history/                 # Registro inicial preservado e índice
```

Los módulos Python se conservan en raíz para no romper imports. `.venv/` y `.runtime/` son locales e ignorados; el modelo permanece fuera del repositorio de aplicación en su ubicación actual. El antecedente `odd/tasks/documentacion-inicial.md` se trasladó sin alterar contenido a [docs/history/](docs/history/README.md).

## Cámaras, alertas y herramientas locales

En `/`, el selector enumera `/dev/video*` y nombres desde sysfs sin abrir cámaras; también acepta índice/ruta manual. «Probar cámara sin guardar» pausa el runtime, ejecuta una captura aislada con timeout de cinco segundos y solicita restaurar el runtime previo incluso si la prueba falla. La selección de prueba no se persiste; para cambiar la fuente usar «Guardar e iniciar». La prueba requiere el mismo token y acceso loopback que configuración/reset. No se abre una segunda fuente si el worker anterior no confirma cierre.

En Cámara, la señal visual y sonora recibe transiciones de clases mediante SSE (`/events`) al terminar inferencia/anotación, antes de codificar JPEG. No espera el polling de telemetría ni un muestreo de un segundo. El sonido requiere «Activar sonido»: tono breve, deduplicación y cooldown de 15 segundos que solo se consume al programar realmente un tono. No se reproduce historial al abrir; backfill de reconexión se identifica y permanece silencioso. Si SSE falla, se muestra el modo de respaldo y se usan las consultas de `/status`. La captura/inferencia y las políticas del navegador siguen condicionando la latencia; no se promete reacción física instantánea.

```bash
python doctor.py --json
python evaluate.py --data /ruta/dataset/data.yaml --output /ruta/resultados-evaluacion
```

Doctor solo inspecciona dependencias, modelo/configuración, permisos/cámaras, servicio de usuario y memoria; no abre hardware ni instala nada. Evaluación exige imágenes y etiquetas locales; usa `YOLO.val` y exporta `metrics.json`, `aggregate.csv` y `per_class.csv`. Rechaza conjuntos sin cajas de referencia y no inventa accuracy. Consulte [formato del dataset y portabilidad](docs/user_manual.md#9-evaluación-con-dataset-etiquetado).

Último snapshot de verificación completa registrado históricamente: **41/41 casos OK en `.venv`, sin omisiones**, y 15 aserciones Node de la política sonora. Incluye SSE/cursor/retención/cierre, señal antes de JPEG bloqueado, transición de clases, separación de páginas, coherencia de la guía y rutas documentales protegidas/limitadas. En esta consolidación, el comando dirigido `python3 -m unittest discover -s tests -p 'test_web.py' -v` omitió 10 casos por `Flask no instalado` en el intérprete activo; no es un pase, no se instaló nada y la suite completa no se repitió. Ver matriz para los snapshots previos y su contexto.

Para una SBC, comenzar con un perfil medido de menor carga: FPS 5, imagen de inferencia 320, cámara 640×480 y `inference_threads=1`. El valor predeterminado `0` conserva la selección automática de hilos en PC. El equipo confirma adaptación/comprobación en caliente en Lichee, sin especificaciones o resultados por escenario disponibles. Los resultados iniciales PC reportados (14–20 FPS, RSS 410,3 MB y 20 ms inferencia+anotación) se detallan como dato declarado, no benchmark, en la matriz; no se extrapolan a Lichee. No se modificó configuración local ni reinició servicio.

Para el backend opcional nativo C++/ncnn y el flujo de calibración INT8, ver [C906 y RVV 0.7.1](docs/ncnn_c906.md). La exportación FP32 no implica cuantización.

## Estado y alcance

Registro histórico de ejecución local del **2026-12-04** (no repetido durante esta actualización documental): **14/14 tests OK, sin omisiones** en `.venv` Python 3.12, PyTorch `2.15.0+cpu` (CUDA deshabilitado), Flask `3.1.3`, OpenCV `4.14.0` y Ultralytics `8.4.226`. Se cargó `../best.pt`; una prueba de humo procesó cámara USB real `/dev/video0` a 640 × 480, otra completó un vídeo temporal de tres fotogramas, y el proceso real sirvió dashboard/MJPEG, completó configuración y reset y terminó mediante SIGTERM con código 0. Este es un registro previo, no una ejecución actual. Los detalles y límites están en la [matriz de verificación](docs/verification_matrix.md). El comando dirigido de esta consolidación omitió 10/10 casos por falta de Flask; se registra como no disponible, no como aprobación de tests.

Registros históricos previos: el servicio de usuario `linux-cam.service` estaba instalado en `~/.config/systemd/user`, enabled y active en `127.0.0.1:3001`, configurado para `/dev/video0`, con `.runtime/` local ignorado por Git. Un checkpoint tras aproximadamente 6–7 minutos de prueba de humo registró 2763 fotogramas, 7,72 FPS, `running`, `configured=true` y `last_error=null`. Otro checkpoint posterior registró 4564 fotogramas, 18,56 FPS, procesamiento 51,88 ms, latencia de procesamiento/JPEG 53,11 ms, CPU 427,94% de un núcleo y RSS 481.370.112 bytes, conservando `running`, `configured=true` y ausencia de error. FPS se calcula entre fotogramas completados: tasa y CPU fluctúan; estas son muestras puntuales, no un promedio ni benchmark ni ensayo de dos horas. No se verificó persistencia tras reboot. La plantilla del repositorio sigue siendo un ejemplo separado de la unidad instalada. Estos datos no se repitieron en esta tarea. El equipo reporta por separado 14–20 FPS, RSS 410,3 MB y 20 ms de inferencia+anotación como resultados iniciales PC sin duración/carga especificadas; ver matriz.

`app.run` utiliza el servidor de desarrollo Flask/Werkzeug y muestra su aviso: este servicio en loopback es para el prototipo. Antes de un despliegue de producto o escucha externa se debe sustituir por un servidor WSGI de producción con un solo worker, además de revisar exposición y transporte. No se instaló otro servidor WSGI en esta etapa.

Los registros previos de imagen negra/cámara no produjeron detecciones; una consulta histórica posterior devolvió `knife` con confianza 0,5115 en una escena sin ground truth, por lo que no se cuenta como acierto. No hay imágenes o vídeos de referencia de cuchillos/pistolas en el proyecto: precisión, recall y falsos positivos con escenas reales etiquetadas siguen sin evaluar. El equipo confirma pruebas en caliente históricas en PC Linux y Lichee, sin métricas ni escenarios Lichee detallados; esta etapa no las repitió y hoy no hay hardware conectado. No se afirma desconexión/reconexión física USB, dos horas de estabilidad, rendimiento sostenido ni pruebas con usuarios. Sebastián Torres diseñó y materializó la carcasa; Sergio Gil está propuesto como verificador, las fotografías están pendientes y no se afirma inspección. Los roles y la verificación personal por área están documentados; revisión cruzada aún no ejecutada. El repositorio GitHub/main existe según antecedente. Las únicas entregas señaladas como pendientes aquí son exportaciones/referencias de chats, fotografías de carcasa, y publicación/enlace de video; el video está en elaboración. `../yolo_webcam_old/` no se modificó.
