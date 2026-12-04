# Perfil CPU para Lichee RV Dock (Allwinner D1)

La Lichee RV Dock original usa Allwinner D1/C906, un núcleo a aproximadamente 1 GHz y 512 MB de RAM. **No tiene NPU**. La LicheeRV Nano con SG2002 sí incorpora NPU y requiere otro despliegue: son placas diferentes. Confirmar el chip antes de preparar aceleración específica:

```bash
tr '\0' '\n' </proc/device-tree/compatible
lscpu
free -h
```

Fuentes de hardware: [Lichee RV original](https://wiki.sipeed.com/hardware/en/lichee/RV/RV.html), [LicheeRV Nano](https://wiki.sipeed.com/hardware/en/lichee/RV_Nano/1_intro.html).

Esta optimización conserva Flask, OpenCV, PyTorch, Ultralytics, `requirements.txt` y `best.pt`. No instala paquetes, compila librerías ni produce un supuesto modelo INT8 acelerado. El modelo actual es YOLOv8n de dos clases; sus convoluciones ya se ejecutan mediante código nativo de PyTorch. Captura, redimensionado, dibujo y JPEG de OpenCV también son operaciones nativas. Reescribir la coordinación HTTP en C no elimina el costo de las convoluciones.

El C906 sí tiene extensión vectorial de T-Head basada en RVV 0.7.1. Eso no equivale a que los wheels actuales de PyTorch ejecuten sus convoluciones con esos kernels. Un futuro backend nativo tendría que soportar explícitamente ese ISA; compilar para RVV 1.0 de otra placa no acredita compatibilidad con C906. No se compila ni instala ese backend en esta entrega.

## Aplicar en una instalación ya configurada

1. Detener la aplicación con **Ctrl+C** en su terminal. Si usa el servicio de usuario, detenerlo en cambio con `systemctl --user stop linux-cam.service`. No aplicar mientras siga otro proceso de captura/inferencia activo.
2. Actualizar el repositorio y activar el entorno de la Lichee:

```bash
cd ~/apps/yolo_webcam
git pull --ff-only origin main
source .venv/bin/activate
```

3. Previsualizar y aplicar el perfil de menor carga:

```bash
python performance.py profile --model "$PWD/best.pt"
python performance.py profile --model "$PWD/best.pt" --apply --app-stopped
```

El primer comando solo muestra la propuesta. El segundo escribe usando ConfigStore y conserva fuente seleccionada, confianza y estado de bring-up. `--model` actualiza explícitamente la ruta del modelo; sin ese argumento se conserva la anterior. Antes de sobrescribir una configuración existente se guarda una copia exacta `config.before-lichee-<timestamp>.json` junto a `.runtime/config.json`; la salida muestra su ruta. Si se usa `APP_STATE_DIR` personalizado, conservar esa variable o añadir `--state-dir /ruta/estado` a ambos comandos. Con configuración inexistente se mantiene `configured=false`: todavía se debe completar el bring-up en el dashboard.

4. Arrancar con un hilo en las bibliotecas de cómputo:

```bash
OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 \
LINUX_CAM_PROFILE=lichee-d1 MODEL_PATH="$PWD/best.pt" python app.py
```

No hace falta reinstalar dependencias. Para un servicio persistente, añadir esas variables `Environment=` a la unidad propia, ejecutar `systemctl --user daemon-reload` y arrancar el servicio; no ejecutar simultáneamente la aplicación en terminal.

## Qué cambia y cómo compararlo

| Parámetro | Perfil D1 |
|---|---|
| Tamaño de inferencia solicitado | 160 |
| Captura solicitada | 320 × 240 |
| Límite de procesamiento | 5 FPS; es techo, no FPS garantizados |
| Calidad JPEG | 55 |
| Hilos de PyTorch/OpenCV | 1 |
| Anotación | Rectángulos, clase y confianza con OpenCV; sin dibujo genérico de Results |

El perfil se selecciona explícitamente. En una instalación nueva `LINUX_CAM_PROFILE=lichee-d1` cambia los valores iniciales y el modelo predeterminado a `best.pt` en la raíz del repo. Una configuración guardada siempre prevalece; por eso existe el comando de aplicación explícita anterior. Reiniciar con la variable de entorno por sí sola no cambia una configuración guardada. El factory reset vuelve a los valores iniciales del perfil con el que se inició el proceso.

Reducir 416 a 160 disminuye el área de entrada y el trabajo de la red; **puede perder cuchillos/pistolas pequeños o lejanos**. No es una mejora acreditada de precisión. Ultralytics ajusta dimensiones a su stride y puede usar entrada rectangular; no confundir el tamaño solicitado con una resolución efectiva garantizada. La cámara puede negociar otra resolución: comprobar dimensiones reales en el dashboard. La reducción de JPEG afecta calidad del vídeo; no modifica la imagen de entrada de YOLO.

Los FPS del dashboard siguen contando fotogramas realmente inferidos y codificados. No se rellenan con imágenes repetidas ni cajas antiguas para simular rendimiento. La captura y la inferencia siguen siendo secuenciales; no se promete vídeo fluido mientras la red tarda segundos. La fusión de capas y el modo de inferencia ya estaban gestionados por Ultralytics; no se presentan como una aceleración nueva.

### Medir sin ocupar la cámara

Detener la aplicación antes del benchmark para evitar competencia por CPU/memoria. Usar una imagen local representativa:

```bash
OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 \
python performance.py benchmark --model "$PWD/best.pt" \
  --image /ruta/escena.jpg --sizes 160 192 320 --runs 5 --warmup 1 \
  --output .runtime/benchmark-lichee.json
```

El archivo de salida debe ser nuevo. La herramienta no abre la cámara, no modifica el modelo y fuerza CPU para poder comparar. Registra versiones, arquitectura, carga del modelo, primera predicción (incluye preparación interna), calentamiento y tiempos repetidos de inferencia + anotación. Los tiempos de JPEG/HTTP/captura y la precisión no forman parte de esa medición. Sin `--image` usa imagen negra sintética 320×240 y lo declara: sirve para comparar costo computacional, no capacidad de detección. Si el proceso falla, conservar el error; no tratar resultados parciales como benchmark terminado.

Después comparar el dashboard con una escena física equivalente, iluminación y distancia iguales. Medir CPU, RSS, duración y FPS sostenidos; verificar objetos pequeños con datos etiquetados antes de elegir 160 en operación. Para más detalle, probar 192 o 320 en la configuración y volver a medir. No hay factor de aceleración ni FPS garantizado para la placa sin ejecutar estas mediciones allí.

## Cuantización: comprobar primero el backend real

```bash
python performance.py capabilities
```

La salida enumera motores que declara el PyTorch instalado y prueba una Conv2d INT8 mínima con el motor **actual**, sin cambiarlo ni forzar FBGEMM/x86. `passed` solo acredita esa operación pequeña; no significa que el grafo completo de YOLO pueda cuantizarse, mantenga precisión o sea más rápido. `failed`/`unavailable` incluye la causa. No se modifica `best.pt` ni se crea un modelo cuantizado.

RISE documentó ausencia de backend de cuantización RISC-V (`NoQEngine`), operaciones ATen mayormente escalares y oneDNN desactivado en sus wheels: [estado de PyTorch RISC-V, agosto de 2026](https://riseproject.dev/2026/08/18/pytorch-is-available-on-riscv64/). La versión instalada debe comprobarse con el comando anterior. La cuantización dinámica de capas Linear no acelera las convoluciones dominantes de YOLO. Convertir pesos a INT8 sin kernels INT8 ejecutables puede fallar o añadir conversiones y empeorar rendimiento.

Entregar INT8 utilizable requiere un backend que ejecute todo el grafo en ese chip, imágenes representativas para calibración y evaluación con etiquetas. No se dispone de ese dataset en el repo y no se acredita ese backend en el D1. Un backend nativo opcional para C906 requeriría su propia compilación/toolchain RVV 0.7.1, calibración y validación; usar la NPU de una placa Nano también requiere otro despliegue. Estas instrucciones mantienen las librerías actuales.

## Restaurar

Con la aplicación detenida, usar la ruta exacta del backup indicada por `profile`:

```bash
cp .runtime/config.before-lichee-TIMESTAMP.json .runtime/config.json
```

Reiniciar con el comando habitual. Para volver a valores iniciales PC al hacer reset, omitir `LINUX_CAM_PROFILE` al arrancar. Restaurar configuración no cambia modelo ni dependencias.
