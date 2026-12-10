# Prompts disponibles y resultados de la asistencia

Este anexo contiene extractos literales de solicitudes visibles en la conversación
y resultados resumidos de las intervenciones. La columna de resultados es una
síntesis documental, no una reproducción literal de una respuesta del chat.
No incluye credenciales, acceso SSH ni una transcripción completa.

## Extractos de solicitudes y su resultado

| Solicitud original (extracto) | Resultado conservado | Cómo se contrastó |
|---|---|---|
| «pasa todo a c++» | Runtime de operación C++17/ncnn, captura V4L2, HTTP, configuración y métricas; Python queda para herramientas offline | [Arquitectura](../../../docs/architecture.md), [mapa](../../../docs/code_map.md), fuentes nativas y CTest descritos en [verificación](../verificacion/README.md) |
| «Activemos el modo captura continua» | Separación de captura e inferencia y consumo del frame más reciente | Código `capture_loop`/`inference_loop`, contadores y regresiones sintéticas; no afirma rendimiento sostenido físico |
| «Me refiero a unos pesos nuevos del repo, yolofastestv2_knife_pistol_352_candidate_epoch60» | Selector del candidato época 60, entrada352 automática y carga ncnn | Manifest/hashes, probe host y [registro de export](../../../odd/tasks/yolofastestv2-segunda-ejecucion.md) |
| «Un problema importante, ya funciono esto pero no funciona el modo de traqueo ni el modo de analizar solo una captura y no en inferencia continua» | Corrección del bloqueo de modo manual con `--inference-only`, edición de controles y suscripción de preview | CTest 6/6 y Chrome: continuo→manual→JPEG puntual→seguimiento; [prueba reproducible](../../../tests/test_dashboard_browser.cjs) |
| «Hazme tambien un diagrama que explique como el usario interactura con el program un diagrama de interacion, ademas actualiza en general la documentacion» | Manual, guía de interacción y diagramas enlazados desde Proyecto | Referencias de código y smoke HTTP del servidor local |
| «Esta demasiado vertiical y no se logra apreciar bien los elementos mejora la disposivion , actualiza archify» | Archify 3.3.5 y diagramas reorganizados como cuatro recorridos horizontales | Validación, navegador, capturas claro/oscuro e [inspección de disposición](../../../docs/diagrams/checks/user-interaction/layout-review.md) |
| «LA implementacion en la rasberry ya esta, terminala matriz de verificacion» | Consolidación de matriz con despliegue confirmado por el equipo, reparto de aportes actualizado y esta declaración | Confirmación del usuario más los registros adjuntos; no equivale a repetir pruebas físicas en esta edición |

Los extractos mantienen la redacción original de las solicitudes. Las
confirmaciones de nombres y responsabilidades del último mensaje se reflejan
en [roles y aportes](../../05_roles_actividades_aportes.md); no se usan para inventar fechas,
comandos o resultados individuales de pruebas.

## Resultados técnicos registrados en los archivos aportados

| Intervención | Resultado registrado | Interpretación correcta |
|---|---|---|
| Contextualización inicial | Enunciado, alcance y mapa documental; posterior suite histórica14/14 y ciclo HTTP de configuración/reset en PC | Fuente: [contexto original](sources/contexto-y-requisitos-original.txt). Corresponde al pipeline histórico; no se presenta como prueba actual Pi |
| Migración orientada por prompt | Fases de auditoría, medición y adaptación a Pi4 | Fuente: [guía aportada](sources/guia-agente-raspberry-original.txt). Instrucciones planificadas; no prueba de que todos sus comandos se ejecutaron |
| Exportación YOLOv8 a ncnn | Hashes, comparación de salida y cinco comprobaciones dirigidas registradas | [Bitácora](../../../docs/history/task-logs/exportacion-best-map-ncnn.md). Paridad de conversión sintética, sin precisión etiquetada |
| Candidato FastestV2 época 52 | Paridad sintética de cabezas: error máximo 4.1425228e-6 | [Bitácora](../../../odd/tasks/yolofastestv2-personalizado.md). No acredita calidad de detección ni ejecución Pi |
| Candidato FastestV2 época 60 | 444 tensores idénticos checkpoint/TorchScript; error máximo sintético1.3113022e-6 | [Bitácora](../../../odd/tasks/yolofastestv2-segunda-ejecucion.md). Las métricas de entrenamiento suministradas no se reprodujeron en esa intervención |
| Medición histórica Pi4 | YOLOv8 FP32 320×320, cuatro hilos: mediana178.03 ms, 5.62 FPS y RSS 76.8 MB | [Resumen y tabla](../../../docs/benchmarks/rpi4-initial/summary.md). Modelo y sesión históricos; commit no registrado; no es epoch60 ni benchmark completo de video |
| Medición del candidato en PC | Detector y servicio sintético medidos con datos JSON | [Resumen](../../../docs/benchmarks/yolofastestv2-pc/summary.md). No extrapolar a la Raspberry ni interpretar los FPS aislados como FPS de cámara |
| Correcciones de configuración y modos | CTest 6/6, Node FIFO,15 aserciones de audio y recorrido Chrome registrados | [Registro](../verificacion/README.md). Prueba de software en PC; no validación independiente de precisión ni altavoz físico |

[El protocolo de benchmark completo](../../../docs/benchmark-sistema-yolofastestv2.md) se
conserva como procedimiento pendiente de su sesión original. No se contabiliza
como un benchmark físico ejecutado por el simple hecho de tener comandos.

## Errores identificados y corrección asistida

- Tamaño heredado incompatible al cambiar pesos: se obtiene la geometría desde
  el manifest al cargar/guardar y se comprueba con cambios320→640→352→320.
- Guardados omitidos o expirados en el navegador: snapshots y cola FIFO con
  estado de cada operación; serialización en el controlador nativo.
- Modo manual bloqueado por `--inference-only`: se respeta la selección guardada;
  una captura devuelve resultado JPEG asociado a un ID.
- Preview sin inicio en manual/seguimiento: suscripción del navegador al haber
  captura activa, antes del primer JPEG publicado.
- Seguimiento oculto por el polling: los controles reaccionan a la edición;
  las consultas de estado no reemplazan la selección que el usuario prepara.

Los cambios están relacionados con pruebas en el repositorio y con los registros
de commits; no se declara que todos los errores posibles hayan sido descartados.
