# Vista previa con detección manual de una captura

> **Guía histórica del backend Python.** El runtime principal ahora es el daemon C++/ncnn. Para usar el dashboard vigente, configuración, límites de FPS separado, soporte de modelos y verificación consulte [manual de usuario](user_manual.md) y [Runtime C++ nativo](native_runtime.md). No siga los comandos Python de esta página para iniciar el daemon C++.

Este modo mantiene la cámara en una vista previa limpia y ejecuta YOLO **solo al
pulsar Detectar ahora**. El resultado anotado se muestra aparte, con fecha de
captura, identificador y duración. Sus cajas describen esa imagen puntual, no
los objetos que aparezcan después en el vídeo.

Conserva el mismo modelo fuente `best.pt`. En la Lichee, la ruta preferida es el
backend **NCNN FP32 320×320**, que carga el export `.param/.bin` con una
biblioteca nativa C++; úsala solo después de que el probe escalar ejecutado en
la placa devuelva `ok: true`. Esa prueba física sigue pendiente, así que este
documento no afirma que NCNN ya funcione allí. Consulta la [guía NCNN para la
Lichee](ncnn_c906.md) para configurar el backend. Si el probe falla o falta una
biblioteca compatible, usa como fallback PyTorch, que ya ejecutó el modelo en
la placa. Ninguna ruta cuantiza ni reentrena los pesos fuente.

## Activar en la Lichee

Detener la instancia actual con **Ctrl+C**. Si usa servicio, detenerlo con
`systemctl --user stop linux-cam.service`. Después:

```bash
cd ~/apps/yolo_webcam
git pull --ff-only origin main
source .venv/bin/activate
python performance.py manual-profile --model "$PWD/best.pt" --apply --app-stopped

python ncnn_tools.py probe --model-dir "$PWD/models/best_map_ncnn_320" \
  --library "$PWD/native/lib/riscv64-scalar/liblinux_cam_ncnn.so"
```

Continúa con NCNN solo si ese comando, ejecutado en la Lichee, devuelve
`"ok": true`:

```bash
LINUX_CAM_PROFILE=lichee-d1 LINUX_CAM_BACKEND=ncnn \
NCNN_MODEL_DIR="$PWD/models/best_map_ncnn_320" \
NCNN_LIBRARY="$PWD/native/lib/riscv64-scalar/liblinux_cam_ncnn.so" \
OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 \
MODEL_PATH="$PWD/best.pt" python app.py
```

Fallback si falla el probe escalar o no está disponible esa biblioteca:

```bash
env -u LINUX_CAM_PROFILE LINUX_CAM_BACKEND=torch \
OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 \
MODEL_PATH="$PWD/best.pt" python app.py
```

El comando de perfil conserva la fuente, confianza y estado de configuración;
guarda un respaldo exacto de la configuración previa. Selecciona modo manual,
tamaño de inferencia **320×320**, captura solicitada **320×240**, vista previa
limitada a 5 FPS, JPEG 75 y un hilo. No garantiza que la cámara negocie esas
dimensiones ni que la placa sostenga 5 FPS. La configuración guardada prevalece
sobre valores iniciales. Para previsualizar el cambio sin escribir, omitir
`--apply --app-stopped`. Si el estado está en una carpeta personalizada, conservar
`APP_STATE_DIR` o añadir `--state-dir /ruta/estado`.

Si no había una configuración válida, el perfil conserva `configured=false`:
completar primero el bring-up del dashboard, seleccionar la cámara y guardar.

Desde el PC, mantener el túnel SSH habitual. Ejemplo, reemplazando la IP:

```bash
ssh -N -L 3002:127.0.0.1:3001 ubuntu@IP_LICHEE
```

Abrir `http://127.0.0.1:3002`.

## Operación

1. En **Cámara**, verificar que se vea **VISTA PREVIA · SIN ANÁLISIS**.
2. Colocar la escena y pulsar **Detectar ahora** una sola vez.
3. La primera solicitud carga el modelo y puede tardar más. Después el modelo
   permanece cargado para solicitudes posteriores. No hay plazo garantizado.
4. Esperar el estado **Análisis terminado** en **Captura analizada**. Revisar
   imagen, cajas, clases, confianza y la fecha de esa captura. Un resultado sin
   detecciones también se muestra expresamente.
5. Pulsar nuevamente para analizar otra imagen; no se procesa una cola de clics.

Durante el análisis se sigue capturando vista previa con el mismo dueño de la
cámara; no se abre otra instancia USB. En una CPU de un núcleo el modelo puede
reducir la fluidez mientras trabaja. No se vuelven a dibujar cajas antiguas en
la vista previa ni se cuentan imágenes repetidas como inferencias nuevas.

Las métricas se rotulan según el modo: FPS y fotogramas corresponden a la vista
previa; **Análisis de captura** mide inferencia + anotación, y **Total de la
solicitud** incluye carga inicial y JPEG del resultado. La fecha **Capturada**
identifica cuándo se tomó la imagen. Los eventos manuales llevan identificador
y fecha de captura; el aviso sonoro opcional se emite al recibir el resultado,
no al instante físico en que apareció el objeto.

Si falla el modelo, el error se muestra en el panel de captura y la vista previa
permanece activa. El resultado anterior se retira al pedir uno nuevo; no se
presenta como resultado de la solicitud fallida. Si falla la cámara, esperar su
reconexión antes de solicitar una captura reciente.

## Detalle y precisión

320 conserva más detalle espacial que 160. Se puede probar **640×640** cambiando
**Tamaño de inferencia** y guardando la configuración. Con el backend PyTorch se
usa el mismo `.pt`; si NCNN está activo, el tamaño debe coincidir con el manifest
del modelo (el export compatible incluido es `models/best_map_ncnn_640`). También
puede aplicarse por CLI con la aplicación detenida:

```bash
python performance.py manual-profile --model "$PWD/best.pt" \
  --image-size 640 --apply --app-stopped
```

Más resolución aumenta trabajo y espera; no garantiza precisión ni elimina
falsos positivos. Se conserva el umbral de confianza existente. Validar con
escenas etiquetadas, distancias e iluminación de operación antes de afirmar
una mejora. No se ha cuantizado a INT8 en esta etapa.

## Reconfiguración, reset y modo continuo

Guardar configuración, probar otra cámara y reset solicitan detener captura y
análisis antes de abrir otra fuente. Una inferencia nativa en curso no se
interrumpe de forma segura: si sigue activa al vencer el tiempo de parada, la
operación se rechaza y se debe esperar y reintentar. No se crea otro worker ni
se publica un resultado tardío de la fuente anterior.

Para volver al funcionamiento continuo, seleccionar **Continuo** en
**Configuración y mantenimiento → Modo de detección** y pulsar **Guardar e
iniciar**. Para restaurar exactamente la configuración anterior, con la
aplicación detenida copiar a `config.json` el archivo
`config.before-manual-<timestamp>.json` cuya ruta informó la CLI.

El factory reset sigue retornando a bring-up y conserva modelos/vídeos. Tras
reset se debe elegir y guardar el modo deseado otra vez.

## Contratos y comprobaciones

`POST /detect` requiere el mismo acceso local y token que configuración/reset,
acepta `{}` y responde 202 al aceptar una sola captura. Responde 409 si ya hay un
análisis o falta imagen reciente; no encola trabajo. `/status.manual` expone
estado, captura, identificador, tiempos, detecciones y error. El JPEG está en
`GET /detection-result.jpg?id=<identificador>` únicamente mientras sea el
resultado actual; un identificador anterior, reset o cambio de fuente da 404.
El historial no convierte el resultado de una captura en seguimiento en vivo.

Verificación real de integración en **PC**, no Lichee: un AVI sintético local se
reprodujo en bucle; la vista previa avanzó antes de importar PyTorch y continuó
durante la primera solicitud. La ruta protegida rechazó acceso sin token y un
segundo clic simultáneo; devolvió JPEG para el identificador correcto y 404 para
uno distinto. El modelo se cargó al pulsar por primera vez. Estos ensayos
comprueban funcionamiento y separación de imágenes, no precisión ni duración
en la placa.
