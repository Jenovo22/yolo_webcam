# Manual de usuario — Linux Cam

El programa actual es `linux_cam_daemon` (C++/ncnn), para cámara USB en Raspberry Pi 4 o PC Linux. El modelo propio contiene cuchillo y pistola. No se inicia con Python ni carga `best.pt` directamente; usa un export ncnn con manifest.

Puede seguir el [diagrama de interacción del usuario](diagrams/user-interaction.html) o su [guía paso a paso](user_interaction.md) para relacionar cada acción con la respuesta del programa.

## Inicio rápido (persona operadora)

1. Abra `http://127.0.0.1:3001/control` en el equipo que ejecuta el servicio. Si usa un túnel SSH, abra esa misma dirección en el PC. Si ya responde, no abra otra instancia sobre la webcam.
2. Despliegue **Configuración y mantenimiento**, seleccione **Cámara USB** y el dispositivo. Elija el nodo de captura, normalmente `/dev/video0`; otro nodo de la misma USB puede contener solo metadatos.
3. Pulse **Probar cámara sin guardar**. La prueba coordina la pausa del runtime y procura restaurarlo. Compruebe la respuesta antes de guardar; una enumeración de dispositivo no prueba captura.
4. Elija el detector, por ejemplo **YOLO-FastestV2 personalizado · candidato época 60** (cuchillo/pistola,352×352) o **YOLOv8 · 320×256**. El tamaño de entrada se ajusta automáticamente desde el manifest. El preset público FastestV2 no detecta pistolas.
5. Elija **Manual** para analizar solo con **Detectar ahora**, o **Continuo** para analizar autónomamente. En continuo, **Video mostrado** permite cámara con seguimiento o solo fotogramas analizados. Active **Dibujar cajas** si desea superposición.
6. Para comenzar en Pi 4: fuente 320×240, captura 30 FPS, salida 15 FPS, inferencia máxima 5 FPS, JPEG 55, cuatro hilos y retardo 1500 ms. Ajuste confianza según evaluación de su escena; un score alto no acredita precisión. Pulse **Guardar e iniciar**.
7. Verifique estado, imagen, inferencias completadas y errores. En manual el resultado aparece aparte, con su ID y hora; no se dibuja en la cámara actual. En continuo, `TRACK` identifica una caja estimada entre resultados de YOLO.
8. Active el audio mediante el control del navegador y pruebe el sonido. El historial reproducido no debe sonar. Las alertas corresponden a YOLO, no a la confirmación geométrica del tracker.
9. Para recuperar el estado inicial, use **Factory reset** y confirme. Se detienen workers y se conserva el modelo. Vuelva a elegir fuente/opciones. Para detener solo la aplicación en terminal use `Ctrl+C`.

## Qué ocurre al guardar

**Guardar e iniciar** captura los valores del formulario en ese momento. Cada
navegador procesa sus envíos en cola y muestra **en cola**, **en curso**,
**completada** o **falló** en el historial de operaciones. Espere la finalización antes de enviar otra configuración; si ya envió varias,
se procesan en orden y cada una conserva sus valores. El cambio puede pausar el video al detener
y reiniciar los workers. Revise el estado y los contadores al terminar: completar
el guardado no demuestra detección correcta de un objeto.

El tamaño de entrada se obtiene automáticamente del manifest de los pesos. Para
cambiar de 320 a 352 no lo corrija a mano. Una ruta inexistente o un modelo no
compatible produce un error antes de sustituir el perfil activo. El servidor no
convierte `.pt` durante la operación.

## Captura manual y seguimiento

Para una captura puntual, seleccione **Manual**, pulse **Guardar e iniciar** y
espere el estado **Procesando**. Pulse **Detectar ahora**: se analiza una captura
y aparece un resultado separado con hora e ID; el video mantiene su vista previa.
No hay inferencia autónoma mientras no pulse el botón. La primera solicitud puede
tardar más por la carga del modelo.

Para seguimiento, seleccione **Continuo**, **Video continuo: cámara y seguimiento**
y **Dibujar cajas**. El retardo aparece al elegir esas opciones; comience con
1000–1500 ms y pulse **Guardar e iniciar**. El tracker necesita detecciones
asociadas para confirmar una pista; sin objetos aceptados por YOLO no habrá cajas.
**Solo fotogramas analizados** muestra resultados de YOLO sin interpolación entre
inferencias. La selección de modo funciona también al iniciar con `--inference-only`;
use `/control` para acceder siempre a todos los controles.

## Qué significa cada opción

| Opción | Efecto |
|---|---|
| Captura FPS | Límite solicitado al dispositivo y cadencia del worker de captura |
| Salida FPS | Límite de publicación/compresión del dashboard; no acelera la red neuronal |
| Inferencia FPS | Máximo de inicios de análisis; no garantiza esa velocidad |
| Video continuo | Cámara con cajas extrapoladas entre inferencias, usando un buffer temporal |
| Solo analizados | Publica al terminar cada inferencia; puede verse menos fluido |
| Retardo de vista | 0–3000 ms, solo continuo con seguimiento; da tiempo a disponer del resultado correspondiente |
| Dibujar cajas | Controla la superposición; detecciones, alertas e historial continúan |
| Hilos | Paralelismo ncnn; comparar en la placa porque más hilos también compiten con captura/JPEG |
| Tamaño de entrada | Se ajusta automáticamente al manifest; es de solo lectura en ncnn |

El buffer tiene límites de 32 MiB y 160 frames. Fuentes grandes pueden impedir retener el intervalo solicitado y con la política actual incluso impedir publicar frames retrasados; reduzca resolución/retardo o use retardo cero si no hay salida. No se garantiza un desfase exacto. Las configuraciones guardadas conservan ajustes anteriores: actualizar Git no cambia por sí solo el preset seleccionado.

## Interpretación de métricas

- **FPS cámara/vista/inferencia:** velocidades distintas; mirar inferencias completadas para confirmar actividad del modelo.
- **Lectura de cámara:** incluye la espera V4L2, no CPU pura.
- **JPEG:** tiempo de compresión de preview; con MJPEG limpio puede omitirse.
- **CPU proceso:** porcentaje relativo a un núcleo; 291% equivale aproximadamente a 2,91 núcleos ocupados.
- **Carga por núcleo:** uso total del sistema. Los hilos muestran CPU del proceso y último núcleo observado; el scheduler puede migrarlos.
- **RSS:** RAM residente del proceso; no incluye automáticamente todos los costes del sistema/driver.

## Instalación y actualización en Raspberry Pi 4

Consulte [migración Pi 4](rpi4_migration.md) para hardware, build ARM64 y registros originales. Con el repositorio clonado y ncnn instalado:

```bash
cd ~/yolo_webcam
cmake --build .runtime/native-build/bridge-rpi4 --target linux_cam_daemon -j3
native/run_daemon.sh --target rpi4 -- \
  --host 127.0.0.1 --port 3001 --threads 4
```

Antes de actualizar, detenga la instancia anterior con `Ctrl+C` (o su servicio identificado), ejecute `git pull --ff-only origin main`, recompile y reinicie. Recargue `/control` con `Ctrl+Shift+R`.

Use su ruta real si el checkout se llama `yolo_webcam-actualizado`. El daemon conserva la configuración de ese checkout en `.runtime/config.json`. La [plantilla systemd](../deployment/linux-cam-rpi4.service.example) debe ajustarse a usuario/rutas y al binario compilado; no se instala automáticamente.

Para acceder desde el PC, en una terminal del PC:

```bash
ssh -L 3001:127.0.0.1:3001 linux-cam@IP_DE_LA_RASPBERRY
```

Abra `http://127.0.0.1:3001/control`. El puerto local debe estar libre. Para exponer directamente fuera de loopback el daemon exige credenciales; HTTP Basic no cifra tráfico y la configuración remota está bloqueada.

## Recuperación

| Síntoma | Acción |
|---|---|
| Puerto ocupado | Inspeccione `ss -ltnp 'sport = :3001'` y detenga la instancia identificada |
| Permission denied en USB | Compruebe `id -nG` y permisos de `/dev/video*`; incorpore al grupo video y vuelva a iniciar sesión si corresponde |
| Nodo encontrado pero no captura | Pruebe `/dev/video0`; el nodo adicional puede ser metadatos; cierre aplicaciones que usan la USB |
| Preview bien pero inferencia gris | La corrección DHT UVC ya existe; confirme que ejecuta el binario reconstruido y revise `last_error` |
| Sin cajas | Mire contador/estado de inferencia, preset/clases, confianza y dos resultados necesarios para confirmar tracking |
| Manual no analiza | Guarde el modo Manual, espere Procesando y pulse Detectar ahora; el resultado aparece aparte. Actualice y recompile si un binario antiguo fuerza continuo |
| Opciones de seguimiento no aparecen | Elija Continuo y Video continuo; confirme Dibujar cajas y guarde. Recargue el dashboard tras actualizar |
| Sin video retrasado | Baje resolución/retardo; pruebe retardo 0 para descartar falta de capacidad del buffer |
| Inferencia lenta | Compare tamaño e hilos con benchmark de la misma placa; mire CPU y temperatura. Los FPS host no predicen Pi |
| Configuración inicial otra vez | Compruebe ruta/state-dir y usuario de servicio; no sobrescriba la configuración sin revisar |

`GET /status` informa estado y errores; `/cameras` solo enumera. `GET /documents/manual` sirve este texto. El runtime no admite archivos de video: esa selección devuelve HTTP 422.

## Desarrollo y herramientas offline

La cámara no necesita Flask, PyTorch, Ultralytics u OpenCV Python. `requirements.txt` es para el PC que exporta/evalúa. `tools/export_rectangular_custom.py` deriva el export de `best.pt`; `ncnn_backend.py` aporta una referencia numérica y puente C para comprobar paridad. `native/compare_models.py` compara modelos con las mismas imágenes, y `evaluate.py` requiere dataset etiquetado real. Para calibración INT8 consulte [herramientas ncnn](ncnn_c906.md). No se distribuye un INT8 calibrado.

[Arquitectura](architecture.md) · [Diagramas interactivos](diagrams/README.md) · [Runtime completo](native_runtime.md) · [Matriz de verificación](verification_matrix.md)
