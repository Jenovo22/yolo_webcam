# Manual de desarrollo y operación

Este manual separa la preparación técnica del uso actual. Las instrucciones históricas se originaron para una Raspberry Pi/Linux, pero no certifican compatibilidad con una placa o versión concreta. Los procedimientos de bring-up integrado, configuración persistente, autoarranque y reset aún no están definidos.

## 1. Preparación del despliegue (desarrollador/administrador)

### 1.1 Componentes y estructura

Se requieren `app.py`, `templates/index.html` y pesos compatibles denominados `best.pt` en el mismo directorio que `app.py`. El directorio de la plantilla debe llamarse `templates`. La estructura de ejecución mínima es:

```text
yolo_webcam/
├── app.py
├── best.pt                 # archivo de modelo; su política de distribución debe acordarse
└── templates/
    └── index.html
```

El repositorio no incluye un `requirements.txt` ni versiones fijadas. No se proporciona una ruta de usuario, nombre de host ni credencial de ejemplo.

Para preparar directorios en el equipo de destino cuando aún no existan:

```bash
mkdir -p ~/yolo_webcam/templates
cd ~/yolo_webcam
```

### 1.2 Acceso remoto y transferencia (si aplica)

Desde una estación autorizada, se puede acceder por SSH y transferir el modelo con `scp`. En PowerShell, la forma general de conexión es `ssh <usuario>@<host>`; utilizar una cuenta y destino definidos por el administrador, sin publicar claves. Si SSH informa que cambió una clave de host, verificar primero la identidad del equipo por un canal confiable. Solo después de confirmar el cambio legítimo, retirar la clave anterior con `ssh-keygen -R <host>` y volver a conectar.

Plantilla de transferencia desde una terminal compatible:

```bash
scp "/ruta/local/al/modelo.pt" usuario@equipo:~/yolo_webcam/best.pt
```

En PowerShell puede emplearse la misma sintaxis de `scp` con una ruta local entre comillas, por ejemplo `scp "<ruta-local>\best.pt" <usuario>@<host>:~/yolo_webcam/best.pt`.

Comprobar en el equipo de destino:

```bash
ls -lh ~/yolo_webcam/best.pt
```

### 1.3 Dependencias del sistema y entorno Python

Las instrucciones históricas para Debian/Ubuntu/Raspberry Pi indicaban:

```bash
sudo apt update
sudo apt install -y python3-venv python3-pip libgl1 libglib2.0-0
cd ~/yolo_webcam
python3 -m venv .venv
source .venv/bin/activate
pip install --upgrade pip
pip install flask ultralytics opencv-python-headless
```

`torch` y `numpy` normalmente se instalan como dependencias de Ultralytics. La instalación puede depender de arquitectura, versión de Python y disponibilidad de paquetes binarios; no hay versiones garantizadas en este proyecto.

### 1.4 Comprobación de estructura y cámara

```bash
cd ~/yolo_webcam
ls -lah
ls -lah templates
ls /dev/video*
```

El código usa índice de cámara `0` y backend V4L2. La correspondencia entre `/dev/video*` e índice se debe confirmar localmente. Cambiar `CAMERA_INDEX` o los valores de rendimiento supone modificar código y queda fuera de este manual. No se debe cambiar hardware ni conexión eléctrica sin un diseño aprobado.

Prueba puntual histórica de captura, desde el entorno Python activo:

```bash
python - <<'PY'
import cv2

cap = cv2.VideoCapture(0, cv2.CAP_V4L2)
print("Cámara abierta:", cap.isOpened())
ret, frame = cap.read()
print("Fotograma leído:", ret)
cap.release()
PY
```

Esta comprobación no sustituye la prueba integrada con la aplicación y no se ha ejecutado como parte de esta documentación.

## 2. Operación de la aplicación actualmente disponible

La aplicación requiere simultáneamente el archivo `best.pt` y una cámara que pueda abrirse. El arranque carga el modelo y abre la cámara; en ausencia de cualquiera, falla durante la inicialización. El procesamiento de imágenes se produce dentro del generador solicitado por `/video_feed`, por lo que no debe suponerse operación autónoma sin navegador.

Activar el entorno y ejecutar:

```bash
cd ~/yolo_webcam
source .venv/bin/activate
python app.py
```

El servidor configura escucha en `0.0.0.0:3001`. Desde un navegador con acceso de red, abrir `http://<dirección-del-equipo>:3001`. La dirección y el nombre de host dependen de la red configurada. La disponibilidad depende también de las reglas de firewall.

La página solicita `/video_feed` (MJPEG) y consulta `/status` periódicamente. El endpoint JSON ofrece ruta de modelo, índice de cámara, confianza, tamaño de imagen, FPS, tiempo de inferencia y último error. Para detener el proceso, usar `Ctrl+C` en la terminal que lo ejecuta. Tras reiniciar el equipo, repetir manualmente los comandos de activación y ejecución.

## 3. Diagnóstico de la implementación actual

| Síntoma | Acción de diagnóstico |
|---|---|
| No se encuentra el modelo | Confirmar que `best.pt` está junto a `app.py`, existe y el proceso puede leerlo. |
| No abre la cámara | Revisar conexión, permisos y dispositivos con `ls /dev/video*`; confirmar el índice configurado. No alterar pines o alimentación por ensayo. |
| `TemplateNotFound: index.html` | Comprobar que `index.html` está en `templates/index.html` relativo a `app.py`. |
| No se accede desde otro equipo | Confirmar la dirección actual, conectividad, puerto 3001 y firewall del entorno. |
| No aparece vídeo / error de lectura | Revisar la salida de la terminal y `last_error` en `/status`; determinar la causa antes de cambiar configuración. |
| Dependencia no instalable | Registrar Python, sistema operativo y arquitectura; comprobar compatibilidad de los paquetes sin asumir versiones. |

Si la plantilla fue colocada accidentalmente en el directorio del proyecto en vez de `templates/`, se puede reubicar con `mkdir -p templates` y `mv index.html templates/index.html`; confirmar primero que no se sobrescribe un archivo existente. Reiniciar el proceso después del arreglo.

La guía histórica proponía bajar `IMG_SIZE`, `FRAME_WIDTH` y `FRAME_HEIGHT` para mejorar rendimiento. No es un cambio validado ni se recomienda aplicarlo sin medir y revisar el efecto; los valores actuales observados son 416, 640 × 480 y confianza 0,50.

## 4. Procedimientos de sistema integrado todavía pendientes

Los siguientes no son procedimientos de usuario disponibles hoy. Deben diseñarse, aprobarse y probarse con hardware definido antes de publicarse como instrucciones operativas:

- Bring-up y secuencia de encendido de SBC, ESP, cámara y periféricos.
- Configuración persistente, restauración y política de almacenamiento.
- Autoarranque y supervisión de procesos.
- Procesamiento autónomo sin navegador.
- Factory reset, alcance de datos eliminados y recuperación posterior.
- Recuperación de errores de comunicación o periféricos.

No ejecutar un reset ni energizar un montaje integrado basándose únicamente en esta documentación.
