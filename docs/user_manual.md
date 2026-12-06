# Manual de usuario y desarrollo

> **Runtime actual:** para cámara USB, el servicio es `linux_cam_daemon` en C++ y usa `models/best_map_ncnn_320x256` como modelo inicial en una configuración nueva: export ncnn YOLOv8 con clases `knife` y `pistol`. En `/control`, el preset «YOLOv8 · cuchillos y pistolas · 320×256» selecciona estos pesos; `best.pt` es el checkpoint y el daemon no lo carga directamente. En modo manual, el modelo se ejecuta al pulsar «Detectar ahora». En `/control` puede elegir video continuo con seguimiento o solo fotogramas analizados, y activar u ocultar cajas; `--inference-only` ofrece la página mínima y respeta esas opciones guardadas. El runtime C++ no admite archivos de vídeo; FP16 depende del backend compilado y el runtime scalar actual rechaza FP16; INT8 requiere manifest de calibración válido, sin que el repositorio tenga un artefacto INT8 calibrado. La sección de preparación Python más abajo describe el pipeline anterior y herramientas offline; no inicia este daemon. Consulte [Runtime C++ nativo](native_runtime.md) para build, mediciones y límites.

## Inicio rápido (persona operadora)

Esta guía corresponde a los controles actuales de la pestaña Cámara y también aparece completa en Proyecto, antes de los CTX. La preparación técnica posterior es para quien instala o administra; no necesita ejecutarla para usar un servicio que ya responde.

1. **Abrir la aplicación.** Abra http://127.0.0.1:3001 en el navegador del mismo equipo y pulse la pestaña «Cámara». Si la página ya responde, no lance otra instancia. Si no abre, solicite al administrador comprobar el servicio. En una instalación con otro puerto use la dirección indicada por él.

2. **Abrir la selección de fuente.** Despliegue «Configuración y mantenimiento» y elija «Cámara USB». La opción de archivo de vídeo no está implementada en el daemon C++; al seleccionarla, el servidor devuelve HTTP 422. Si ya aparece «Procesando» y solo desea observar, puede ir directamente al paso 7.

3. **Elegir USB.** Conecte la cámara, pulse «Actualizar cámaras» y elija su nombre en «Cámaras USB enumeradas»; revise «Índice o ruta local». `/dev/videoN` puede cambiar al reconectar o reiniciar: actualice la lista y vuelva a identificar el dispositivo por su nombre. Enumerar cámaras consulta sysfs y no abre dispositivos.

4. **Probar la cámara sin guardar.** Pulse «Probar cámara sin guardar» y espere nombre, estado y resolución efectiva. La prueba pausa temporalmente el procesamiento e intenta restaurar la configuración anterior; no guarda la cámara elegida. Si falla, revise la solución de problemas antes de guardar.

5. **Confirmar modelo y opciones.** Para detectar ambas clases use el preset **YOLOv8 · cuchillos y pistolas · 320×256**: selecciona `models/best_map_ncnn_320x256`, un export ncnn FP32 con `model.ncnn.param`, `model.ncnn.bin` y manifest. No indique `best.pt` al daemon. FastestV2 COCO incluye knife, pero no pistol; lea la advertencia antes de seleccionarlo. En «Video mostrado», elija cámara continua con seguimiento o solo fotogramas analizados. «Dibujar cajas» controla la superposición y conserva detecciones, alertas e historial cuando se desactiva. Mantenga entrada 320 y tres hilos como punto de partida en Raspberry Pi 4; medir recursos y precisión antes de aumentar a 640. No hay un artefacto INT8 calibrado en el repositorio.

6. **Guardar y comenzar.** Pulse «Guardar e iniciar». Espere «Iniciando» y después «Procesando»; el guardado no garantiza que la cámara o el modelo hayan cargado. Si aparece «Error» o «Reconectando cámara», lea el mensaje y siga la solución de problemas.

7. **Comprobar que está funcionando.** Compruebe que el video y la hora de «Último fotograma» se actualizan. Los FPS de cámara, video e inferencia son métricas separadas. Con video continuo, la cámara avanza mientras YOLO procesa el frame más reciente; TRACK indica una caja estimada entre inferencias mediante clase, IoU y velocidad, que puede desviarse con movimiento brusco u oclusiones. Con solo fotogramas analizados, cada imagen corresponde al resultado de YOLO y la frecuencia depende del tiempo de inferencia. En el video continuo con seguimiento, el retardo inicial es 1.500 ms y se puede ajustar entre 0 y 3.000 ms; el buffer tiene un límite de 32 MiB, así que una fuente grande puede acortar el retardo efectivo. La salida del dashboard parte de un máximo de 15 FPS, independiente de captura e inferencia. `/status.stream` informa el modo y si se dibujan cajas; `metrics.video_encode_errors` cuenta fallos de codificación. «Sin detecciones» significa que el modelo no produjo cajas en ese resultado, no que haya fallado la cámara ni que se garantice ausencia de objetos.

8. **Activar o desactivar audio.** Espere que se habilite «Activar sonido» y púlselo expresamente. Revise volumen del equipo y permisos del sitio. «Desactivar sonido» lo silencia sin ocultar señales visuales. El tono puede sonar ante una detección actual reciente al activarlo; después se deduplican cambios de clase y hay un máximo de un tono cada 15 segundos. No se repite por cada fotograma ni se reproduce todo el historial.

9. **Cambiar de cámara.** Vuelva a «Configuración y mantenimiento», actualice la lista y pruebe la nueva cámara sin guardar. Pulse «Guardar e iniciar» para aplicar el cambio. La prueba sola no cambia la selección guardada; el procesamiento anterior se reemplaza al guardar.

10. **Volver a configuración inicial.** Pulse «Restablecer configuración» dentro de «Configuración y mantenimiento» y confirme el diálogo. Espere «Configuración inicial». Se detiene el procesamiento y se limpian configuración e historial; el modelo y los vídeos se conservan. Para volver a operar repita los pasos 2 a 8.

### Estados de la pantalla

| Estado | Qué significa y qué hacer |
|---|---|
| Configuración inicial | Falta guardar una fuente; siga los pasos 2 a 6. |
| Iniciando | El modelo y la fuente están preparando el procesamiento; espere o lea el error si aparece. |
| Procesando | La fuente entrega datos al worker. Confirme además hora y contador recientes. |
| Probando cámara | La prueba temporal tiene el acceso a cámara; espere el resultado y la reanudación. |
| Reconectando cámara | No llegan fotogramas; se reintenta automáticamente. Revise cable, dispositivo, permisos y otras aplicaciones. |
| Vídeo finalizado | El archivo llegó al final. Active repetición y guarde, o guarde de nuevo para iniciarlo otra vez. |
| Error | Lea el mensaje. Puede fallar fuente, modelo o procesamiento; corrija el dato y guarde de nuevo. |
| Detenido / Sin conexión | No hay actividad o el navegador no puede confirmar el estado. Actualice la página; si persiste solicite revisar el servicio. |

### Solución de problemas frecuentes

**No se pudo abrir la fuente.** Pulse «Actualizar cámaras», identifique de nuevo el nombre y seleccione su ruta actual: el número /dev/videoN puede haber cambiado. Cierre otras aplicaciones que usen esa cámara y compruebe conexión USB. Un mismo nombre puede tener varios nodos y alguno no entregar vídeo; pruebe otra entrada del mismo dispositivo. Si persiste, pida al administrador comprobar permisos. Use «Probar cámara sin guardar» y solo después «Guardar e iniciar»; no haga reset como primer diagnóstico.

**Vídeo ausente o desactualizado.** Revise estado y hora del último fotograma. Si la fuente es un archivo, confirme que existe en el equipo del servicio. Si finalizó, guarde de nuevo o habilite repetición. Para USB revise conexión, selección y prueba; si persiste copie el mensaje de error para el administrador.

**Modelo inexistente o error de carga.** Confirme con el administrador el archivo local del modelo, permisos y compatibilidad del entorno. No descargue ni sustituya pesos por un archivo desconocido.

**No suena.** Pulse «Activar sonido» después de abrir Cámara, compruebe volumen/permisos y el indicador del canal de alertas. El audio puede ser bloqueado o suspendido por el navegador; volver de Proyecto exige activarlo otra vez. El mismo conjunto de clases sostenido no produce otro tono por cada fotograma, y los tonos están separados por al menos 15 segundos.

**No hay cajas, o una caja parece incorrecta.** Observe imagen, confianza y escena; las predicciones pueden omitir objetos o confundirlos. No interprete la confianza como precisión validada ni reduzca umbrales al azar. El equipo debe evaluar con datos etiquetados; no se promete detección perfecta ni latencia cero.

**La prueba no restauró la imagen.** Compruebe el estado del worker: reanudar puede volver a cargar el modelo. Si el error dice que no se pudo detener la fuente, no abra otro proceso contra la misma cámara; solicite al administrador revisar el servicio. No se puede garantizar recuperación de un controlador nativo bloqueado.

En la aplicación, Proyecto ofrece «Leer manual completo (.md)» e «Índice de documentos». Son lecturas fijas de los archivos del repositorio; no permiten explorar otros archivos. Cambiar a Proyecto no detiene el procesamiento ni habilita controles de cámara allí.

## 1. Preparación local del pipeline Python anterior

Esta sección conserva instrucciones del pipeline Python/Flask anterior y sirve para reproducir herramientas y experimentos heredados. No ejecuta el daemon C++; no lanzar `python app.py` junto con `linux_cam_daemon` sobre la misma cámara.

Se necesita PC Linux, Python compatible con Flask/OpenCV/Ultralytics, un modelo local `.pt` confiable con etiquetas `knife` y `pistol`, y una cámara USB V4L2 o un archivo de vídeo local. No se descarga un modelo automáticamente. La compatibilidad del hardware y la calidad del modelo deben comprobarse por separado.

El entorno local utilizado es `.venv` con Python 3.12; no es una restricción a esa versión si otra combinación de Python y dependencias resulta compatible. Para PC Linux en CPU, desde el repositorio:

```bash
python3.12 -m venv .venv
source .venv/bin/activate
python -m pip install torch torchvision --index-url https://download.pytorch.org/whl/cpu
python -m pip install -r requirements.txt
python app.py
```

Instalar primero las variantes CPU evita descargar dependencias CUDA para este entorno. `requirements.txt` utiliza `opencv-python`, coincidiendo con la dependencia de Ultralytics; no combinarlo con `opencv-python-headless`, porque ambas distribuciones proporcionan `cv2`.

El archivo predeterminado de modelo está en `../best.pt`; no es necesario copiarlo. Las rutas relativas introducidas en configuración se resuelven desde esta carpeta de aplicación, independientemente del directorio de ejecución. Los pesos son artefactos de confianza: cargar `.pt` utiliza el mecanismo de deserialización del framework.

Variables de proceso:

| Variable | Valor predeterminado | Uso |
|---|---|---|
| `HOST` | `127.0.0.1` | Dirección de escucha. |
| `PORT` | `3001` | Puerto HTTP. |
| `MODEL_PATH` | `../best.pt` resuelto junto al contenedor | Modelo por defecto antes de configurar o al reset. No sobrescribe una configuración guardada. |
| `APP_STATE_DIR` | `.runtime/` junto a la aplicación | Carpeta local para `config.json`; escritura atómica con permisos privados. |
| `DASHBOARD_USERNAME`, `DASHBOARD_PASSWORD` | Sin valor | Ambas obligatorias al escuchar fuera de loopback; no se guardan ni se muestran. |

## 2. Bring-up: configuración inicial

1. Iniciar el proceso y abrir `http://127.0.0.1:3001` desde el mismo equipo. Debe mostrar «Configuración inicial» si nunca se configuró.
2. Abrir «Configuración y mantenimiento». Elegir cámara USB o archivo de vídeo local.
3. Para USB indicar índice `0` o dispositivo real como `/dev/video0`; confirmar permisos del usuario sobre el dispositivo. Para vídeo indicar la ruta al archivo existente.
   El selector «Cámaras USB enumeradas» muestra el nombre/dispositivo y permisos observados. Enumerar no abre cámaras; algunas entradas del mismo equipo pueden ser metadatos en lugar de vídeo. «Actualizar cámaras» refresca la lista sin guardar ni abrir la selección.
4. Confirmar ruta del modelo. Ajustar confianza, tamaño de inferencia, resolución solicitada y límite de procesamiento. Conservar inicialmente los valores predeterminados. La resolución solicitada no garantiza la que entregue la cámara.
5. Para vídeo, elegir si se repetirá. El límite FPS controla el procesamiento; no reproduce necesariamente los tiempos originales del archivo ni procesa audio.
6. Pulsar «Guardar e iniciar». El sistema guarda configuración e inicia el worker. Comprobar estado «Procesando», contador de fotogramas creciente y vídeo anotado. Si hay error de modelo o fuente, leerlo y corregir la configuración; guardar no garantiza que un runtime de terceros pueda cargar los artefactos.
7. Cerrar el navegador y volver a abrirlo: el contador debe haber avanzado si sigue disponible la fuente. Reiniciar el proceso: con configuración guardada, el procesamiento se inicia sin abrir la página.

Registrar plataforma, versiones, configuración, modelo, fuente y evidencia de estos pasos para acreditar la prueba real.

### Probar una cámara antes de guardar

Elegir «Cámara USB», un dispositivo enumerado o índice/ruta manual, y pulsar «Probar cámara sin guardar». Se aceptan índices 0–255 o rutas exactas `/dev/videoN`; no URLs ni otras rutas. La respuesta muestra nombre, dispositivo, estado, resolución efectiva y error, si existe.

La operación toma exclusión con configuración/reset, solicita detener el worker y liberar V4L2, abre la selección en un subproceso y espera un fotograma. El subproceso tiene timeout de cinco segundos; al terminar o fallar se solicita restaurar el runtime configurado previamente, con sus valores originales. No se modifica `config.json`; los contadores del nuevo worker comienzan otra vez y el vídeo se reconecta por su nuevo `runtime_id`. La restauración indicada significa inicio solicitado, no cámara/modelo ya listos: comprobar el estado posterior. No hay prueba paralela con otra operación y se exige una espera mínima de dos segundos entre pruebas.

Si una llamada nativa impide parar el worker en cinco segundos, se rechaza la prueba antes de abrir otra cámara. La interfaz informa el problema; diagnosticar el bloqueo y detener/reiniciar manualmente el servicio si procede. Ninguna API puede garantizar recuperación de un controlador nativo bloqueado. Un cierre de la aplicación durante la prueba impide reiniciar el worker. La vía de prueba está deshabilitada para escucha externa y requiere token local y JSON (`POST /camera-test`).

## 3. Operación

La navegación compartida presenta enlaces «Cámara» (`/`) y «Proyecto» (`/project`) e identifica la sección seleccionada. Cámara es la única página operativa: video, señal visual/sonora, detecciones, historial, métricas, selector/prueba de cámara, configuración y reset. En el daemon iniciado con `--inference-only`, `/` muestra solamente el video y `/control` conserva la configuración completa. El modo guardado `stream_mode` decide entre video continuo y fotogramas analizados; `draw_boxes` controla la superposición. La salida con seguimiento usa un búfer limitado por tiempo, 160 fotogramas y 32 MiB (retardo inicial 1.500 ms), configurable en `/control`; las configuraciones guardadas mantienen sus valores. El worker analiza el frame más reciente y dibuja cajas seleccionadas por timestamp sobre el video retrasado. El tracker confirma una caja tras dos inferencias asociadas, suaviza posición y mantiene la predicción hasta 1.200 ms de ausencia. `TRACK` es una estimación sin optical flow ni inferencia adicional. Esto reduce parpadeo visual, pero no prueba una reducción de falsos positivos/negativos; las alertas siguen las salidas originales de YOLO. `/status.stream` informa el modo y las cajas; las métricas incluyen errores de codificación. Si la telemetría demora, la interfaz conserva una conexión de imagen activa; un error real del stream dispara su reconexión.

Proyecto organiza instrucciones y 17 entradas CTX en objetivos/equipo, requisitos mínimos, entregables y excepción autorizada. Cada elemento despliega evidencia, siguiente paso y responsables. «Leído por mí» guarda una marca personal del navegador, sin completar requisitos ni cambiar archivos/configuración. El resumen fechado se mantiene en `project_catalog.py`. Esta página no ejecuta polling, vídeo ni audio. Cambiar de sección no detiene el worker autónomo; al volver a Cámara el sonido requiere activación explícita otra vez. Ninguna sección instala o reinicia servicios.

La revisión documental del proyecto incluye 17 entradas CTX: la adicional CTX-17 registra un antecedente de comunicación SBC–microcontrolador como **No aplica — excepción autorizada por el docente**, no como tarea pendiente. El desarrollo comenzó en Linux PC y el equipo confirma adaptación/comprobación y pruebas en caliente en PC y Lichee. Los detalles exactos de la placa (modelo, CPU, RAM, OS y características eléctricas) no están confirmados. Las pruebas históricas se describen en la matriz y no se repitieron en la etapa actual; ahora no hay hardware conectado.

El dashboard muestra último fotograma, hora y dimensiones observadas, clase/confianza y eventos recientes. En modo manual, la vista previa está limpia y el resultado de «Detectar ahora» se muestra aparte; en modo continuo se elige entre video con seguimiento y solo fotogramas analizados. La opción «Dibujar cajas» se aplica a ambos modos y al resultado de una captura manual. Cero cajas se presenta como «Sin detecciones». La confianza no es una medida validada de precisión. Los resultados sirven para demostración y requieren evaluación con escenas representativas.

Cámara muestra la señal de clases, hora y confianza al recibir SSE, independientemente de la actualización de métricas. El worker publica cambios del conjunto de clases, incluyendo paso a cero detecciones, justo después de inferencia/anotación y antes de JPEG. Mantener la misma clase en muchos fotogramas no genera señales repetidas. El historial queda separado de la señal actual.

El sonido está apagado inicialmente. «Activar sonido» crea/reanuda AudioContext con preferencia interactive; si existe una detección actual reciente puede programar un tono inmediatamente como consecuencia de ese clic. «Desactivar sonido» mantiene la señal visual. El tono breve/moderado no usa destellos y se programa en el tiempo actual del contexto. Deduplicación por ID y cooldown de 15 segundos evitan repeticiones: audio silenciado, replay, supresión o programación rechazada no consumen ni prolongan el cooldown. Con almacenamiento disponible se coordina también entre pestañas. Las políticas del navegador pueden bloquear/suspender audio; la percepción física no está validada.

`GET /events` usa text/event-stream, cursor y buffer de 100 entradas. Una suscripción nueva empieza en el cursor actual, sin tocar el historial; las señales creadas antes del primer envío pero después de suscribir no se pierden. Reconexión usa Last-Event-ID y marca los eventos recuperados como replay (sin tono); un cursor demasiado antiguo o de otro proceso resincroniza el estado. Hay keepalive cada 15 segundos y el cierre de la aplicación despierta a consumidores en espera. SSE requiere una conexión/hilo por cliente y no ejecuta Monitor ni captura. El indicador informa canal directo o respaldo por consulta; si SSE falla, EventSource reintenta y `/status` sirve de respaldo. No hay garantía de entrega ilimitada después de exceder el buffer ni de latencia cero de cámara/modelo/red/audio.

Los estados adicionales `testing_camera`, `worker_alive` y `source_status` distinguen la pausa de prueba, actividad del hilo y conexión/cierre de la fuente. La instrumentación expone `cpu_detail.cores` (uso de sistema por núcleo) y `cpu_detail.threads` (CPU por TID, normalizada a un núcleo), además del total del proceso. `last_cpu` solo indica el último núcleo observado, porque un hilo puede migrar. `metrics.camera_read_ms` incluye la espera/lectura V4L2; `metrics.video_encode_ms` mide la compresión JPEG aparte.

Estados: `needs_setup` espera configuración; `starting` inicia; `running` procesa; `reconnecting` reintenta USB con esperas crecientes de 0,25 a 5 segundos; `completed` indica fin de archivo sin repetición; `error` identifica fallo de modelo, vídeo o procesamiento; `stopped` confirma parada. Para repetir un archivo finalizado o reintentar un error, guardar de nuevo la configuración. Un vídeo vacío o ilegible produce error y no un ciclo infinito.

Los eventos permanecen en memoria hasta 100 entradas y las detecciones se registran por transición de clases. Reiniciar pierde el historial; reset lo limpia sin reutilizar IDs dentro del proceso. No se guarda vídeo ni fotografías. Al finalizar vídeo se muestra el estado final y no debe interpretarse una imagen retenida como captura actual.

## 4. Factory reset y retorno al bring-up

1. Desde el acceso local, abrir el panel de configuración y pulsar «Restablecer configuración».
2. Confirmar el diálogo. La operación HTTP es `POST /factory-reset` con confirmación explícita y token de sesión de la página; GET no ejecuta reset.
3. El sistema solicita detener el worker antes de modificar la configuración. Si la fuente no se detiene en cinco segundos, la operación devuelve error y no continúa con el reset; detener/reiniciar el servicio y diagnosticar el bloqueo.
4. Al completarse se restauran los valores por defecto y `configured=false`. Se vacía el historial temporal y se registra únicamente el evento de reset. Se conservan modelo, archivos de vídeo, código, credenciales ambientales y configuración del sistema operativo.
5. La interfaz muestra «Configuración inicial». Repetir los pasos del bring-up y confirmar operación. Reiniciar en este estado mantiene `needs_setup`.

Este es un reset de **configuración de aplicación**; no reinstala Linux ni restaura una imagen de disco. Si `config.json` está dañado, el arranque informa error en terminal: detener el proceso, respaldar ese archivo para diagnóstico y retirarlo manualmente de `APP_STATE_DIR` antes de un nuevo bring-up. No eliminar archivos de modelo o vídeo.

## 5. Instrumentación y diagnóstico

- CPU: porcentaje del proceso respecto a un núcleo entre consultas, puede superar 100% si usa varios hilos; primera consulta sin muestra previa devuelve `null`.
- Memoria: RSS del proceso y memoria disponible del sistema en bytes.
- Red: contadores acumulados RX/TX por interfaz del equipo, incluyen otros procesos; comparar muestras para obtener tráfico en un intervalo. No son bytes exclusivos de la aplicación.
- Puertos: sockets TCP/UDP encontrados por inode entre `/proc/self/fd` y tablas de red, con puerto local y estado hexadecimal.
- Periféricos: rutas `/dev/video*` y permisos observados, más descriptores de vídeo abiertos por este proceso. No comprueba todos los accesos del kernel.
- `unavailable` enumera categorías inaccesibles. Ausencia de información no equivale a cero uso.

Ante modelo inexistente revisar ruta; ante error de carga registrar Python/Ultralytics/PyTorch y arquitectura. Para USB revisar dispositivo/permisos y `last_error`. Cambiar fuente detiene el worker previo antes de crear otro. Los tiempos publicados incluyen inferencia/anotación y, para latencia, también JPEG; excluyen captura, transporte y renderizado del navegador.

Detener con `Ctrl+C`; el modo CLI maneja también SIGTERM y solicita liberar la fuente. Las llamadas nativas bloqueadas pueden exceder el tiempo de parada; no se abre una segunda fuente si la anterior no confirma cierre.

## 6. Servicio systemd del runtime C++ y registro histórico

La [plantilla de servicio](../deployment/linux-cam.service.example) corresponde al daemon C++/ncnn. Sustituya la ruta del repositorio, compile el target de la arquitectura y confirme el modelo antes de instalarla como servicio de usuario. `ExecStart` invoca `native/run_daemon.sh`; no requiere `.venv` ni ejecuta `app.py`. La unidad se enlaza a loopback y conserva su configuración en `APP_STATE_DIR`. La activación antes de iniciar sesión depende de la configuración local del gestor del usuario; no se modifica automáticamente. Consulte [Runtime C++ nativo](native_runtime.md) para sus credenciales y límites de acceso.

**Registro histórico, 2026-12-04:** en esa fecha se observó una unidad `linux-cam.service` en `~/.config/systemd/user`, activa en `127.0.0.1:3001`, que ejecutaba el pipeline Python/Flask y usaba `/dev/video0`; `.runtime/` local conservaba su configuración. Ese registro describe la instancia anterior, no la plantilla C++ actual. No se modificó ni reinició el servicio instalado al actualizar esta plantilla. Antes de operar una unidad existente, compruebe su `ExecStart` y no lance otro runtime contra la misma cámara.

Los siguientes comandos se registran como operaciones de la unidad observada históricamente; verifique primero qué ejecuta la unidad local:

```bash
systemctl --user status linux-cam.service
systemctl --user start linux-cam.service
systemctl --user stop linux-cam.service
journalctl --user -u linux-cam.service -f
```

El registro histórico indicaba que la unidad estaba habilitada con `enable` y vinculada al inicio de sesión del usuario; no verificó arranque después de reiniciar el equipo. Se observaron aproximadamente 6–7 minutos de prueba de humo continua, `running`, `configured=true`, 2763 fotogramas y 7,72 FPS; no equivale al ensayo de dos horas.

La instancia Python histórica utilizaba `app.run` con Flask/Werkzeug de desarrollo. El daemon C++ actual tiene un servidor HTTP propio y bloquea mutaciones en enlaces externos; HTTP Basic no cifra el tráfico. Ninguno de esos datos acredita despliegue de producto, TLS, estabilidad en placa o comportamiento de una unidad systemd C++ instalada.

## 7. Desarrollo y alcance SBC

### Historial de plataforma y entregables

La secuencia reportada por el equipo fue desarrollo inicial en Linux PC, integración del modelo de IA, arquitectura de procesamiento, interfaz, validación inicial, adaptación/comprobación en Lichee y pruebas en caliente en ambas plataformas. La carcasa fue diseñada y materializada físicamente por Sebastián Torres; Sergio Gil es verificador propuesto, sin inspección confirmada. Fotografías pendientes. No se conocen especificaciones exactas de Lichee ni se realizaron pruebas físicas ahora.

Bring-up y factory reset están implementados con pruebas unitarias/HTTP en PC y registros históricos; esto no significa que se ejecutaron hoy en hardware ni acredita reboot, corte de energía o prueba con usuario. El equipo reporta para pruebas iniciales PC 14–20 FPS (rango, no promedio), RSS 410,3 MB y 20 ms de inferencia+anotación (no extremo a extremo); condiciones, carga y duración no indicadas. No extrapolar a Lichee ni mezclar con los snapshots REAL de la matriz. El video permanece **En elaboración — pendiente de publicación e incorporación del enlace**.

Ejecutar `python -m unittest discover -s tests -v` desde el repositorio. Los adaptadores de pruebas sustituyen cámara/modelo y permiten validar lifecycle, EOF, reset y errores sin hardware. Los casos web requieren Flask. Validar aparte la combinación real con cámara, archivos, modelo y rendimiento sostenido; fijar umbrales antes del ensayo.

Para una SBC, confirmar arquitectura, sistema, disponibilidad de dependencias, carga del modelo y recursos antes de copiar o instalar. No se promete que el modelo PyTorch funcione en Lichee/RISC-V ni que alcance tiempo real. Se descargaron dependencias de PyTorch CPU y PyPI a `.venv` y se instaló el servicio local de usuario descrito arriba; no hubo Git remoto, transferencia del proyecto, operación de hardware remoto ni publicación.

El nuevo campo persistente `inference_threads` acepta 0 (automático, predeterminado para preservar PC) o 1–64 hilos. Si se fija un valor positivo, se aplica a PyTorch y OpenCV antes de procesar. Para un primer ensayo de menor carga se puede elegir 1 hilo, FPS 5, `image_size=320`, cámara 640×480 y JPEG 60. Medir antes de subir resolución/carga; un worker compartido y un solo proceso WSGI evitan multiplicar inferencia por cliente. No se convierten ni descargan modelos automáticamente. La prueba de estos valores en una SBC sigue pendiente.

## 8. Doctor de prerequisitos

```bash
source .venv/bin/activate
python doctor.py --json
```

Salida JSON con Python/arquitectura, versiones por metadata, presencia/hash del modelo, lectura de configuración, cámaras/permisos, estado de `linux-cam.service` y memoria. Código de salida 0 si no se detectan errores básicos, 1 si faltan dependencias/modelo o hay configuración dañada. No instala paquetes, cambia permisos, modifica servicios, inicia el runtime ni abre cámaras. La memoria corresponde al doctor, no al servicio. La prueba de captura se realiza explícitamente desde la interfaz local para coordinar exclusión.

## 9. Evaluación con dataset etiquetado

No existe un dataset etiquetado de referencia en el proyecto. El evaluador se preparó y se probó con dobles de la API; no se atribuyen métricas de detección reales sin ejecutar un conjunto válido.

Estructura local requerida (imágenes reales y anotaciones revisadas por el equipo):

```text
dataset/
  data.yaml
  images/train/...
  images/val/ejemplo.jpg
  images/test/...         # opcional, si se evalúa --split test
  labels/val/ejemplo.txt
  labels/test/...
```

`data.yaml`:

```yaml
path: .
train: images/train
val: images/val
test: images/test
names:
  0: knife
  1: pistol
```

Cada imagen del split evaluado debe tener un `.txt` con el mismo nombre/ruta relativa bajo `labels/`. Para un negativo, el archivo debe estar explícitamente vacío. Cada caja ocupa una línea `clase x_centro y_centro ancho alto`, coordenadas normalizadas a [0,1], ancho/alto positivos y caja dentro de la imagen. Clases: 0 cuchillo, 1 pistola. Las anotaciones son de detección rectangular, no segmentación. Se rechazan filas inválidas, imágenes sin etiqueta explícita, URLs, hooks `download` y splits sin ninguna caja de referencia. Se advierte si una clase no tiene ground truth o faltan negativos. No añadir imágenes del entrenamiento al conjunto de evaluación.

```bash
python evaluate.py --data /ruta/dataset/data.yaml --model ../best.pt \
  --output /ruta/nueva-evaluacion --split val --imgsz 416 --batch 1 --threads 2
```

La carpeta de salida debe ser nueva. El CLI bloquea conexiones de red, normaliza el YAML local y usa la API `YOLO.val(data=..., split=..., device='cpu', workers=0, plots=False)` instalada. No entrena ni sobrescribe el modelo. `PyYAML` debe estar disponible junto a Ultralytics; está declarado explícitamente en requirements. No instalar dependencias de otro Python en el entorno activo.

Exporta JSON con hashes de modelo/dataset, parámetros, advertencias, métricas agregadas oficiales y resumen por clase; CSV agregado y por clase. Se reportan precisión, recall y mAP según Ultralytics, no una cifra genérica de «accuracy». mAP50 usa IoU 0,50; mAP50–95 integra IoU 0,50 a 0,95 en pasos de 0,05. Precisión/recall corresponden al punto operativo seleccionado por el framework, no a una matriz de confusión a confianza fija 0,5. El umbral de validación `conf=0.001` permite construir las curvas; NMS usa IoU 0,7. No inferir conteos absolutos de falsos positivos a partir del promedio de precisión ni interpretar una clase ausente del ground truth como calidad cero o perfecta.

## Detección manual de una captura

En Configuración y mantenimiento puede elegir **Modo de detección → Manual** y guardar. La cámara muestra una vista previa sin análisis; **Detectar ahora** analiza una sola copia, que aparece en **Captura analizada** con fecha y duración. El primer análisis carga el modelo y puede tardar más; no se encolan solicitudes ni se dibujan esas cajas en el video actual. En continuo, **Límite de cámara** controla la captura, **Máximo de salida del dashboard** limita compresión/transferencia, y **FPS inferencia continua** limita el análisis sobre el frame más reciente. «Video mostrado» permite cámara continua con seguimiento o solo fotogramas analizados; «Dibujar cajas» controla la superposición. El tracker actualiza las cajas por clase, IoU y velocidad entre inferencias, sin correr YOLO en los frames intermedios. En la salida continua con seguimiento, «Retardo de la vista» controla un buffer acotado (1500 ms iniciales); no se aplica al modo solo-inferencia ni al manual. Las etiquetas `TRACK` son posiciones extrapoladas, no nuevas detecciones. Use el preset YOLOv8 de `/control` para `models/best_map_ncnn_320x256`; `.pt` no se carga directo. Para comandos de medición y target, consulte [Runtime C++ nativo](native_runtime.md).
