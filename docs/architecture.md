# Arquitectura implementada

| Módulo | Responsabilidad |
|---|---|
| `app.py` | Fábrica Flask, endpoints, autenticación, controller y reemplazo ordenado del runtime. |
| `config.py` | Validación de valores, resolución de rutas, escritura JSON atómica y defaults/reset. |
| `pipeline.py` | Worker único, fuentes USB/archivo, reconexión, EOF, JPEG compartido y eventos acotados. |
| `inference.py` | Carga local YOLO, verificación de etiquetas y extracción de cajas/clase/confianza. |
| `monitoring.py` | CPU, RSS, interfaces, puertos y accesos de vídeo mediante `/proc`. |
| `templates/index.html` | Configuración local, seguimiento, reset y presentación de errores. |
| `project_catalog.py` / `templates/project.html` | Snapshot documental y presentación de requisitos, procedencia, responsables y estados; no inicia operaciones. |

Flujo: configuración guardada → controller inicia worker → fuente local → YOLO → anotación/JPEG → último fotograma compartido → consumidores MJPEG. `/status` consulta métricas, configuración y eventos; no inicia la captura. Sin configuración el worker no abre hardware. No se importa OpenCV ni Ultralytics hasta utilizar los adaptadores.

La señal por transición de clases se publica al terminar predict (inferencia y anotación), antes de JPEG. Events utiliza Condition, IDs con época/secuencia y deque acotada. `/events` suscribe SSE con cursor antes de generar la primera respuesta, sin mantener locks durante envíos ni consultar instrumentación. Apertura no reproduce historial; backfill de reconexión se etiqueta, retención insuficiente resincroniza y cierre despierta esperas. Cámara consume SSE y polling separado para telemetría; Proyecto solo contiene documentación/marcas personales, con base y navegación compartidas. Audio únicamente en Cámara, opt-in y con cooldown confirmado tras programar tono.

`POST /configure` valida entrada, confirma archivos locales, detiene worker, persiste y crea otro. `POST /factory-reset` detiene, restaura defaults, marca `configured=false` y limpia eventos. Cada runtime es de un solo uso. Un bloqueo nativo que impide cierre impide reemplazarlo por otro; se informa error. El CLI solicita cierre al recibir SIGTERM o interrupción.

El servidor de un solo proceso escucha loopback por defecto; requiere credenciales ambientales para otro enlace. Mutaciones requieren loopback, token de la página, JSON y confirmación para reset; no están disponibles en escucha externa. Host local también se valida. No se permite configuración de URLs de red como fuente ni modelo.

Este prototipo utiliza servidor de desarrollo Flask/Werkzeug local y memoria por proceso; no soporta varios workers WSGI compartiendo la fuente. La instancia `linux-cam.service` del usuario está instalada en `~/.config/systemd/user`, enabled y active en `127.0.0.1:3001`, configurada para `/dev/video0` y observada en `running` el 2026-12-04. La plantilla del repositorio sigue siendo un ejemplo separado de esa instancia local. Esto no certifica un servicio de producto ni prueba reinicio tras reboot; antes de producto o exposición externa se requiere WSGI de producción con un solo worker y revisar autenticación/transporte. El equipo confirma pruebas en caliente en PC y Lichee; faltan condiciones y resultados por caso de Lichee, no la existencia de toda prueba en esa plataforma. La [matriz](verification_matrix.md) preserva observaciones y límites. El diagrama de imagen preexistente se conserva como antecedente, no como arquitectura de esta versión.

## Cronología y plataformas confirmadas

El equipo describe la secuencia de trabajo como: desarrollo en Linux PC → selección e integración del modelo de IA → arquitectura de procesamiento/pipeline → interfaz → validación inicial en PC → adaptación/comprobación en Lichee → pruebas en caliente en PC y Lichee → diseño y materialización física de carcasa. La confirmación es histórica; no proporciona fechas ni resultados por escenario Lichee. No se conoce modelo exacto de placa, CPU, RAM, sistema operativo o características eléctricas, y durante esta actualización no hay hardware conectado.

Bring-up/reset corresponden a la lógica de configuración y controller, integración de plataforma y controles de interfaz según sus responsables de área; existen pruebas unitarias/HTTP y registros en PC, sin afirmar repetición física actual. Sebastián Torres diseñó y materializó la carcasa; Sergio Gil está propuesto para verificarla, pero no consta inspección. Fotos pendientes. La comunicación SBC–microcontrolador queda como antecedente con excepción docente: **No aplica — excepción autorizada por el docente**; no hay componente o flujo de comunicación contemplado.

Las cifras de inicio PC reportadas por el equipo (14–20 FPS como rango, RSS 410,3 MB y 20 ms de inferencia+anotación) se mantienen separadas de las observaciones históricas REAL-08 y posteriores de PC. No describen latencia end-to-end ni plataforma Lichee. El video está en elaboración, pendiente de publicación y enlace. La matriz registra procedencia y límites.
