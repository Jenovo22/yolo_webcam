# Arquitectura

## Lectura del diagrama

La imagen del repositorio representa una arquitectura objetivo; no constituye evidencia de que los componentes de hardware estén conectados o funcionen. La arquitectura actual verificable se limita al código Flask, al navegador, al modelo local y a la cámara V4L2.

![Arquitectura objetivo](images/architecture.png)

## Arquitectura general actual

```mermaid
flowchart LR
  Camera[Cámara V4L2] -->|fotogramas| App[Aplicación monolítica Flask + OpenCV + YOLO]
  Weights[best.pt local] --> App
  App -->|HTML /| Browser[Navegador]
  App -->|MJPEG /video_feed| Browser
  Browser -->|GET /status| App
  App -->|JSON de estado| Browser
```

## Flujo de imágenes actual

```mermaid
sequenceDiagram
  participant B as Navegador
  participant F as Flask
  participant C as Cámara V4L2
  participant Y as Modelo YOLO
  B->>F: GET /video_feed
  F->>C: Leer fotograma (bloqueo)
  C-->>F: Fotograma
  F->>Y: predict(conf=0.50, imgsz=416)
  Y-->>F: Resultado
  F->>F: Anotar, medir y codificar JPEG
  F-->>B: Parte multipart MJPEG
```

El endpoint `/status` publica el último estado global observado. Las métricas dependen del flujo de imágenes y no son resultados de verificación.

## SBC–ESP: arquitectura objetivo por definir

```mermaid
flowchart LR
  Camera[Cámara: modelo por confirmar] --> SBC[SBC: modelo por confirmar]
  SBC -. "Interfaz, protocolo y mensajes: desconocidos" .-> ESP[ESP: modelo por confirmar]
  SBC --> Browser[Cliente web / red: configuración por confirmar]
```

La línea discontinua marca una relación objetivo sin interfaz confirmada. No se conoce si la comunicación es serial, inalámbrica u otra; tampoco se conocen firmware, formato de mensajes, frecuencia, pines ni mecanismo de recuperación.

### Límites físicos y de integración

Los diagramas no especifican montaje físico. Deben definirse componentes y revisiones, alimentación y protecciones, distribución eléctrica, nivel lógico, cableado, conectores, periféricos, montaje/carcasa, ventilación y acceso de mantenimiento. La cámara es el único periférico visible en el código; la conexión física y los restantes periféricos son desconocidos. La aplicación configura HTTP en el puerto 3001 y escucha en todas las interfaces; no se dispone de inventario de puertos físicos ni política aprobada de red. No hay umbrales de consumo, rendimiento o estabilidad acordados.

## Ciclo de vida actual

```mermaid
flowchart TD
  Start[Ejecutar app.py] --> Check{Existe best.pt?}
  Check -- No --> Fail[Error de inicialización]
  Check -- Sí --> Load[Cargar modelo YOLO]
  Load --> Open[Abrir cámara V4L2]
  Open --> CameraOK{Cámara abierta?}
  CameraOK -- No --> FailCamera[Error de inicialización]
  CameraOK -- Sí --> Serve[Servir Flask en puerto 3001]
  Serve --> Stop[Detención manual del proceso]
```

No se documenta reinicio automático ni cierre coordinado de recursos más allá del comportamiento visible en el código. El comportamiento de encendido y recuperación del sistema SBC–ESP queda pendiente de diseño y prueba.

## Ciclo objetivo de fábrica y operación (pendiente)

```mermaid
flowchart TD
  Power[Alimentación / condiciones por definir] --> Init[Bring-up: secuencia pendiente]
  Init --> Check[Comprobaciones de SBC, ESP, cámara y periféricos pendientes]
  Check --> Run[Operación integrada pendiente]
  Run --> Fault{Fallo detectado?}
  Fault -- No --> Run
  Fault -- Sí --> Recover[Recuperación según diseño pendiente]
  Recover --> Check
  Run --> Reset[Factory reset según alcance pendiente]
  Reset --> Init
```

Este diagrama expresa necesidades por especificar, no funciones disponibles. La relación del reset con el estado de bring-up requiere definición y verificación en el sistema físico.
