# Descripción del sistema

Linux Cam es un prototipo de supervisión visual local que identifica cuchillos y pistolas en una cámara USB. Se desarrolló inicialmente en PC Linux, pasó por una adaptación Lichee RV Dock y actualmente está integrado y operativo en Raspberry Pi 4 ARM64 con cámara USB, según confirmación del equipo. El servicio activo es un daemon C++17 con ncnn; los pesos propios se cargan desde `.param`/`.bin` con manifest verificable. El checkpoint `best.pt` permanece para exportación y evaluación offline.

La cámara V4L2 captura continuamente mientras un worker independiente analiza el último frame disponible. El navegador presenta video continuo con cajas estimadas entre inferencias, solo frames analizados o preview limpio con análisis a petición. El tracking se basa en asociación geométrica, confirmación temporal y velocidad; no ejecuta YOLO en cada frame de video. Una vista retrasada permite asociar las cajas al momento de captura correcto.

La primera configuración se realiza mediante bring-up: elegir y probar USB, modelo, resolución, límites de captura/salida/inferencia, confianza y opciones del stream. La configuración se guarda atómicamente; factory reset detiene el procesamiento, conserva pesos y vuelve a configuración inicial. El procesamiento continúa sin navegador. La interfaz proporciona alertas visuales/sonoras, historial de sesión y métricas de CPU, RAM, video e inferencia.

El perfil nuevo usa entrada de red 320×256 FP32, captura solicitada 320×240 a 30 FPS, salida máxima 15 FPS, inferencia máxima 5 FPS y retardo 1500 ms. Son ajustes iniciales, no una medición de rendimiento. Una instalación configurada mantiene sus valores hasta guardarlos de nuevo. El buffer de video y los historiales están acotados; no se persisten imágenes de vigilancia por defecto.

Los pesos propios mantienen las clases knife y pistol; incluyen exports YOLOv8 y candidatos FastestV2 personalizados épocas 52/60. El modelo público alternativo FastestV2 solo incluye knife en su cobertura COCO. La validación numérica de exportación acredita paridad de conversión en los inputs registrados, no precisión con escenas reales. Los benchmarks host no se extrapolan a la placa. La integración física Raspberry está confirmada; la evaluación etiquetada, las mediciones sostenidas del perfil actual y los escenarios individuales de bring-up/reset/reboot conservan su propio estado documental.

Sergio Alejandro Gil Rios integra la detección en tiempo real y la ejecución
conjunta de Raspberry y cámara; Jeronimo Novoa Giralda crea, ajusta y optimiza el
modelo de aprendizaje automático; Sebastion Torres Gamboa diseña la arquitectura
y los flujos de código, operación y verificación. La matriz y el reporte de
aportes utilizan esta distribución vigente. La carcasa tiene construcción
reportada en antecedentes, con fotos/inspección separadas. La excepción de
comunicación SBC–microcontrolador sigue reportada sin respaldo docente nuevo
adjunto; no se atribuye aceptación académica a una exclusión documental.
El video no forma parte del cierre solicitado. La [declaración de IA](06_declaracion_uso_ia.md)
y sus [anexos](anexos/ia/README.md) incluyen los prompts y resultados disponibles,
identificados por su naturaleza y sin inventar transcripciones completas.

Consulte [arquitectura](../docs/architecture.md), [diagramas interactivos](../docs/diagrams/README.md) y [manual](../docs/user_manual.md) para el funcionamiento detallado.
