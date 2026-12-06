# Descripción del sistema

Linux Cam es un prototipo de supervisión visual local que identifica cuchillos y pistolas en una cámara USB. Se desarrolló inicialmente en PC Linux, pasó por una adaptación Lichee RV Dock y actualmente tiene como destino Raspberry Pi 4 ARM64. El servicio activo es un daemon C++17 con ncnn; los pesos propios se cargan desde `.param`/`.bin` con manifest verificable. El checkpoint `best.pt` permanece para exportación y evaluación offline.

La cámara V4L2 captura continuamente mientras un worker independiente analiza el último frame disponible. El navegador presenta video continuo con cajas estimadas entre inferencias, solo frames analizados o preview limpio con análisis a petición. El tracking se basa en asociación geométrica, confirmación temporal y velocidad; no ejecuta YOLO en cada frame de video. Una vista retrasada permite asociar las cajas al momento de captura correcto.

La primera configuración se realiza mediante bring-up: elegir y probar USB, modelo, resolución, límites de captura/salida/inferencia, confianza y opciones del stream. La configuración se guarda atómicamente; factory reset detiene el procesamiento, conserva pesos y vuelve a configuración inicial. El procesamiento continúa sin navegador. La interfaz proporciona alertas visuales/sonoras, historial de sesión y métricas de CPU, RAM, video e inferencia.

El perfil nuevo usa entrada de red 320×256 FP32, captura solicitada 320×240 a 30 FPS, salida máxima 15 FPS, inferencia máxima 5 FPS y retardo 1500 ms. Son ajustes iniciales, no una medición de rendimiento. Una instalación configurada mantiene sus valores hasta guardarlos de nuevo. El buffer de video y los historiales están acotados; no se persisten imágenes de vigilancia por defecto.

Los pesos propios mantienen las clases knife y pistol. El modelo público alternativo FastestV2 solo incluye knife en su cobertura COCO. La validación numérica de exportación acredita paridad de conversión en los inputs registrados, no precisión con escenas reales. Los benchmarks host no se extrapolan a la placa. Faltan evaluación etiquetada, prueba sostenida y escenarios físicos de bring-up/reset/reboot documentados por plataforma.

Jerónimo Novoa trabaja en modelo/lógica, Sergio Gil en Linux embebido/instrumentación y Sebastián Torres en interfaz/carcasa, conforme a la confirmación del equipo. La carcasa fue materializada; faltan fotos. La comunicación SBC–microcontrolador tiene excepción docente documentada y no es un subsistema pendiente. El video explicativo y las exportaciones completas de chats siguen pendientes. Las evidencias y atribuciones se conservan en [matriz](verification_matrix.md), [roles](team_contributions.md) y [uso de IA](ai_usage.md).

Consulte [arquitectura](architecture.md), [diagramas interactivos](diagrams/README.md) y [manual](user_manual.md) para el funcionamiento detallado.
