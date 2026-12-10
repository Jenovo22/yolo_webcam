# Roles, actividades y aportes del equipo

## Equipo y distribución de responsabilidades

El proyecto fue desarrollado por **tres integrantes**. La distribución siguiente
recoge la aclaración más reciente del equipo y sustituye las atribuciones
parciales de documentos históricos. La integración en **Raspberry Pi con cámara
USB y detección en tiempo real está realizada**, según confirmación del usuario.
Este reporte describe contribuciones por área; no atribuye cada línea o commit
a una persona ni convierte una responsabilidad en una prueba ejecutada.

| Integrante | Rol principal | Aporte al resultado final |
|---|---|---|
| **Sergio Alejandro Gil Rios** | Integración de detección en tiempo real y despliegue en Raspberry Pi | Integración del detector, la cámara USB y la ejecución conjunta en la placa; articulación del flujo de captura, procesamiento y visualización durante la operación. |
| **Jeronimo Novoa Giralda** | Machine learning y desarrollo del modelo | Creación, entrenamiento, ajuste y optimización del detector personalizado de cuchillos y pistolas; definición del componente de aprendizaje automático que utiliza el sistema. |
| **Sebastion Torres Gamboa** | Diseño de arquitectura y flujos del sistema | Diseño general de la arquitectura y organización de los flujos de código, funcionamiento y verificación; representación de las relaciones entre componentes y de los recorridos del usuario. |

## Sergio Alejandro Gil Rios — integración y operación en Raspberry Pi

Su aporte se concentra en transformar el detector en un sistema operativo de
visión en tiempo real sobre la Raspberry Pi. Integra la captura de la cámara USB
con el motor de inferencia y la presentación de los resultados, de modo que
hardware y software funcionen conjuntamente en el dispositivo de destino.

El alcance de su área comprende la preparación de la ejecución en Linux,
selección y acceso al dispositivo de video, puesta en marcha del programa,
integración de parámetros de captura/inferencia y comprobación operativa del
flujo completo. También comprende la coordinación de los ajustes de rendimiento
que relacionan cámara, modelo y recursos de la placa. La implementación en
Raspberry ya está confirmada; los ensayos específicos de reinicio, desconexión
USB y ciclo reset→bring-up conservan su propio estado en la matriz.

Referencias del área: [captura V4L2](../native/daemon/v4l2_camera.cpp),
[controlador de ejecución](../native/daemon/runtime.cpp),
[arranque nativo](../native/run_daemon.sh),
[guía Raspberry Pi](../docs/rpi4_migration.md) y [métricas](../docs/dashboard_metrics.md).
Las rutas ubican los componentes asociados al aporte; no son prueba de autoría
individual de todos sus cambios.

## Jeronimo Novoa Giralda — machine learning y modelo personalizado

Su aporte cubre la parte de aprendizaje automático: creación del detector,
entrenamiento, ajuste de sus parámetros y optimización para reconocer las
clases **cuchillo (`knife`) y pistola (`pistol`)**. Esta área conecta los objetivos
de detección con los pesos que posteriormente se ejecutan en el sistema.

El alcance comprende la preparación y revisión del proceso de entrenamiento,
selección de versiones del modelo, ajustes orientados al equilibrio entre
costo computacional y capacidad de detección y preparación de los artefactos
que consume la inferencia. El repositorio incluye exports YOLOv8 y candidatos
personalizados YOLO-FastestV2 épocas 52/60. Su existencia o una inferencia correcta
no equivalen a una evaluación de precisión/recall con imágenes etiquetadas;
las métricas de calidad deben respaldarse con el protocolo y datos utilizados.

Referencias del área: [modelos](../models),
[detector ncnn](../native/daemon/detector.cpp),
[decoder FastestV2](../native/daemon/yolofastestv2.cpp),
[flujo FastestV2](../docs/yolofastestv2.md) y [herramientas de exportación](../tools).

## Sebastion Torres Gamboa — arquitectura y flujos

Su aporte se concentra en el diseño general del sistema y en hacer explícita
la relación entre sus componentes. Organiza los flujos de código y los recorridos
funcionales: configuración inicial, captura, inferencia, seguimiento, entrega
de video, consulta de estado y recuperación del sistema.

En verificación, su área comprende la estructuración de escenarios, entradas,
resultados esperados y relaciones con los requisitos, así como la organización
de diagramas y documentación que permiten explicar y revisar el proyecto.
Esto facilita que el equipo identifique responsabilidades, estados y puntos
de interacción. Diseñar un flujo de verificación no significa haber ejecutado
cada ensayo: la matriz distingue pruebas automatizadas, confirmaciones del
equipo y escenarios físicos sin acta individual.

Referencias del área: [arquitectura](../docs/architecture.md), [mapa de código](../docs/code_map.md),
[catálogo funcional](../docs/functional_catalog.md), [diagramas](../docs/diagrams/README.md),
[interacción del usuario](../docs/user_interaction.md) y [matriz](03_matriz_verificacion.md).

## Registro consolidado de actividades y resultados

| ID | Integrante / coordinación | Actividad y aporte | Resultado disponible | Base del registro |
|---|---|---|---|---|
| ACT-01 | Sergio Alejandro Gil Rios | Integración de cámara USB, detección en tiempo real y ejecución en Raspberry Pi | Sistema integrado y operativo en la placa, confirmado por el usuario | Confirmación explícita del equipo; la fecha exacta de instalación y el commit cargado no se han adjuntado |
| ACT-02 | Jeronimo Novoa Giralda | Creación, entrenamiento, ajuste y optimización del modelo | Pesos personalizados y exports utilizados por el detector | Atribución del equipo y artefactos de `models/`; no se inventan datasets o métricas de entrenamiento |
| ACT-03 | Sebastion Torres Gamboa | Diseño de arquitectura, organización de código y flujos funcionales | Arquitectura, mapa y diagramas del programa y del usuario | Atribución del equipo y documentación disponible |
| ACT-04 | Sebastion Torres Gamboa, con aportes de las áreas de modelo e integración | Organización de flujos y criterios de verificación | Matriz con escenarios, resultados, herramientas y límites | Atribución del equipo; ejecución automática identificada por separado |
| ACT-05 | Equipo | Integración entre modelo, plataforma y arquitectura | Prototipo de detección con dashboard y modos de operación | Responsabilidad conjunta; no se asigna un porcentaje de aporte sin información |

## Responsables de implementación y verificación

Las columnas de implementación de la matriz se asignan por las áreas anteriores.
La persona que prueba cada caso se registra únicamente cuando existe esa
información. Las pruebas automatizadas documentadas fueron ejecutadas con
asistencia Codex; donde no hay nombre del verificador humano se indica
**«No registrado»**. La confirmación de funcionamiento en Raspberry respalda
la integración, pero no implica aprobación individual de todos los escenarios.

No se asignan revisiones cruzadas como si ya hubieran ocurrido. El equipo puede
completar cada acta de prueba con fecha, configuración, resultado y nombre de
quien la ejecutó. Los antecedentes de Lichee, interfaz/carcasa y atribuciones
anteriores se conservan como historia y no sustituyen esta distribución vigente.
