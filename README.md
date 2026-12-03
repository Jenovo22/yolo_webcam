# YOLO Webcam

Aplicación web en Flask para capturar vídeo, ejecutar inferencia Ultralytics YOLO y presentar el flujo en un navegador. El repositorio también documenta un sistema objetivo con SBC y ESP; la integración física, los procedimientos integrados y las pruebas de hardware siguen pendientes. Los diagramas objetivo no son evidencia de integración.

## Objetivo del proyecto

Documentar y desarrollar un sistema que capture imágenes, las procese con un modelo YOLO y permita observar el flujo desde una interfaz web. El código actual implementa parte de este objetivo como aplicación Flask; la integración del sistema objetivo con SBC y ESP todavía debe definirse y validarse.

## Características principales

**Disponibles en el código, sin validación funcional registrada:** captura de cámara mediante V4L2, carga local de `best.pt`, inferencia y anotación con YOLO, entrega MJPEG en `/video_feed`, interfaz web en `/` y estado JSON en `/status`.

**Objetivo pendiente:** integración física y comunicación SBC–ESP, puesta en marcha y reset integrados, y funcionamiento autónomo sin navegador. No se afirma que estas funciones estén implementadas.

## Componentes y tecnologías

| Componente | Tecnología / estado |
|---|---|
| Aplicación web y endpoints | Python, Flask |
| Captura y codificación | OpenCV, backend V4L2, JPEG/MJPEG |
| Inferencia | Ultralytics YOLO; pesos locales `best.pt` requeridos |
| Interfaz de usuario | HTML, CSS y JavaScript servidos desde `templates/index.html` |
| Destino previsto | SBC y cámara; hardware exacto por confirmar |
| Integración ESP | Objetivo pendiente; placa, enlace y protocolo desconocidos |

## Estructura del repositorio

```text
.
├── app.py
├── templates/index.html
├── docs/
│   ├── architecture.md
│   ├── ai_usage.md
│   ├── requirements.md
│   ├── system_description.md
│   ├── team_contributions.md
│   ├── user_manual.md
│   ├── verification_matrix.md
│   └── images/architecture.png
└── README.md
```

El archivo `best.pt` es un artefacto local requerido por la aplicación y no está incluido en esta lista de fuentes.

## Documentación

| Documento | Contenido |
|---|---|
| [Descripción del sistema](docs/system_description.md) | Propósito, alcance, contexto y estado conocido |
| [Arquitectura](docs/architecture.md) | Arquitectura actual y objetivo, flujos y límites de conocimiento |
| [Requisitos](docs/requirements.md) | Requisitos RF, RNF, RH, RI, RV y RD con criterios de aceptación |
| [Matriz de verificación](docs/verification_matrix.md) | Casos, métodos, herramientas, responsables y resultados |
| [Manual de usuario](docs/user_manual.md) | Preparación, instalación, ejecución y diagnóstico |
| [Contribuciones del equipo](docs/team_contributions.md) | Registro editable de aportes y responsables |
| [Uso de IA](docs/ai_usage.md) | Registro transparente de asistencia automatizada |

![Diagrama de arquitectura objetivo](docs/images/architecture.png)

## Inicio rápido

La aplicación requiere `app.py`, `templates/index.html`, `best.pt`, una cámara compatible y dependencias Python instaladas. Confirme hardware, modelo y compatibilidad de dependencias en el entorno de destino.

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install flask ultralytics opencv-python-headless
python app.py
```

La configuración actual sirve Flask en `0.0.0.0:3001`. Desde un navegador con acceso de red, abrir `http://<dirección-del-equipo>:3001`. Para preparación del despliegue, transferencia de modelo, cámara, diagnóstico y operación, consultar el [manual](docs/user_manual.md). No hay manifiesto de dependencias ni versiones fijadas.

## Estado y límites

- Implementado en el código: página Flask, flujo MJPEG, inferencia con YOLO, endpoint de estado y captura V4L2.
- No verificado en esta documentación: ejecución en hardware, rendimiento, compatibilidad concreta de cámara/modelo y despliegue.
- Objetivo documentado, aún no confirmado: comunicación entre SBC y ESP. El protocolo y los componentes exactos son desconocidos.

La documentación no registra resultados de pruebas no ejecutadas ni atribuye responsabilidades sin confirmación. Los requisitos, matriz de verificación, contribuciones y uso de IA incluyen campos pendientes. La entrega de video demostrativo también está pendiente.
