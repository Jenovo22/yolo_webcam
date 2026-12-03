# Descripción del sistema

## Introducción

YOLO Webcam es un proyecto de aplicación web que captura imágenes de una cámara y las procesa mediante un modelo Ultralytics YOLO. Este documento presenta el producto observado en el código y diferencia sus capacidades actuales del sistema objetivo aún pendiente de integración.

## Contexto del proyecto

El repositorio contiene una aplicación Flask monolítica (`app.py`) y una plantilla web (`templates/index.html`). La aplicación utiliza OpenCV con V4L2 y pesos locales `best.pt`. El contexto académico contempla además una SBC y una ESP; no se confirmó hardware específico ni integración física o lógica entre ellas.

## Objetivo general

Desarrollar y documentar un sistema capaz de capturar imágenes, procesarlas con YOLO y ofrecer una forma de observar los resultados, manteniendo trazabilidad entre requisitos y verificaciones. La arquitectura objetivo con SBC y ESP debe completarse a partir de hardware e interfaces aprobados.

## Objetivos específicos

- Capturar fotogramas desde una cámara compatible y someterlos a inferencia YOLO.
- Presentar el vídeo anotado y el estado disponible mediante una interfaz web.
- Especificar la integración física y de comunicación SBC–ESP sin asumir componentes ni protocolos no confirmados.
- Definir procedimientos verificables para puesta en marcha, persistencia, reset, operación y recuperación del sistema integrado.
- Mantener documentación, responsabilidades y evidencias de verificación sin atribuir resultados no obtenidos.

Los puntos que exceden el código actual son objetivos de desarrollo, no capacidades existentes confirmadas.

## Alcance

El alcance implementado e inspeccionable comprende inicialización de Flask, carga de pesos locales, apertura de una cámara V4L2, generación de fotogramas anotados y publicación de página, MJPEG y JSON de estado. No se documentan clases de detección específicas porque el contenido del modelo no se caracterizó.

El alcance objetivo incluye una SBC, cámara y ESP; su modelo, revisión, firmware, conexión, protocolo, alimentación y comportamiento conjunto permanecen por definir. No se presupone control de actuadores ni telemetría adicional.

## Descripción del producto

### Entradas, salidas y usuarios

| Elemento | Descripción / estado |
|---|---|
| Entrada visual | Fotogramas de cámara V4L2; el código solicita 640 × 480. |
| Entrada del modelo | Pesos locales `best.pt`; artefacto, etiquetas y entrenamiento no caracterizados aquí. |
| Entrada de control actual | Solicitudes HTTP a `/`, `/video_feed` y `/status`; no se confirmó interfaz web para cambiar parámetros. |
| Salidas | Vídeo JPEG anotado por MJPEG; HTML; JSON de estado y errores disponibles. |
| Usuario actual | Persona que accede desde un navegador con conectividad al servidor. |
| Usuario objetivo | Operador o revisor del sistema SBC–ESP por definir; perfiles y permisos no especificados. |

### Componentes y características funcionales

La implementación actual se compone de Flask, OpenCV/V4L2, Ultralytics YOLO, los pesos locales y una plantilla HTML/CSS/JavaScript. Sus características observables en código son captura, inferencia, anotación, métricas de FPS/tiempo de inferencia y publicación web. Cada consumidor de `/video_feed` ejecuta su propio generador de captura e inferencia; la lectura de cámara está protegida por un bloqueo.

No se afirma almacenamiento persistente de vídeo, procesamiento independiente del navegador, gestión de usuarios ni control del ESP.

## Operación general

Al iniciar `app.py`, la aplicación comprueba que exista `best.pt`, carga el modelo y abre la cámara con V4L2 e índice 0. Si falta el modelo o la cámara no abre, la inicialización falla. Con el proceso activo, `/` sirve HTML, `/video_feed` produce partes JPEG en una respuesta MJPEG y `/status` devuelve JSON con ruta del modelo, índice de cámara, parámetros, FPS, tiempo de inferencia y último error.

El servidor configura `0.0.0.0:3001`. La captura/inferencia se activa mediante el generador solicitado por `/video_feed`; por tanto, no se debe asumir que el procesamiento actual continúa sin cliente de vídeo. Autoarranque y operación autónoma son requisitos objetivo pendientes.

## Sistema objetivo e integración física

La futura arquitectura física debe identificar modelos y revisiones de SBC, ESP, cámara, almacenamiento y fuente; distribución y protecciones de alimentación; cableado, buses, pines y niveles eléctricos; periféricos; montaje/carcasa, ventilación y acceso de mantenimiento. Actualmente se desconocen tensiones/corrientes, diseño mecánico, almacenamiento y periféricos aparte de la cámara. No se debe inferir conexión eléctrica a partir de diagramas lógicos.

Tampoco se confirmaron interfaz de red del destino, puertos físicos, protocolo SBC–ESP, dirección o formato de mensajes ni firmware. La aplicación configura HTTP en el puerto 3001 y escucha en todas las interfaces; la exposición permitida dependerá de una política de despliegue todavía pendiente.

## Restricciones técnicas y estado

- Se requiere un modelo compatible llamado `best.pt` junto a `app.py` y una cámara accesible mediante V4L2.
- No hay versiones fijadas ni evidencia de compatibilidad con una SBC específica.
- No se han definido umbrales de rendimiento, consumo, estabilidad o disponibilidad.
- No existe diseño verificado de carcasa, fuente, sistema térmico o cableado integrado.
- Bring-up, persistencia, autoarranque, funcionamiento autónomo, factory reset y recuperación integrada permanecen pendientes de diseño y prueba.
- La integración con ESP no aparece implementada o confirmada en el código inspeccionado.
