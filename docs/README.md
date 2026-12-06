# Documentación de Linux Cam

Para operar el prototipo, comenzar por el [manual de usuario](user_manual.md#inicio-rápido-persona-operadora). Desde la aplicación, la pestaña Proyecto muestra la misma guía antes del seguimiento CTX; Cámara contiene los controles.

| Documento | Uso |
|---|---|
| [Manual de usuario y desarrollo](user_manual.md) | Inicio rápido, selección/prueba de fuente, audio, errores, bring-up/reset, servicio, diagnóstico y evaluación |
| [Runtime C++ nativo](native_runtime.md) | Compilar/ejecutar el daemon, contrato operativo, modelo ncnn y límites de plataforma |
| [Raspberry Pi 4: pesos personalizados y rendimiento](rpi4_custom_performance.md) | Perfiles propios 320×320, 320×256 y 160, pools ncnn, benchmark por etapas y límites de FPS |
| [Migración Raspberry Pi 4](rpi4_migration.md) | Build ARM64, controles del stream y registros de la placa |
| [YOLO-FastestV2 y flujo offline](yolofastestv2.md) | Detector alternativo ligero, cobertura pública knife sin pistol, preparación de datos/pesos, exportación y empaquetado |
| [Optimización para Lichee RV Dock D1](lichee_optimization.md) | Perfil CPU optativo, benchmark, comprobación INT8 y límites de hardware |
| [Detección manual de capturas](manual_detection.md) | Vista previa limpia, botón de análisis, tiempos y resultado separado; perfil manual para la Lichee |
| [Descripción del sistema](system_description.md) | Propósito, funcionamiento y límites conocidos |
| [Arquitectura](architecture.md) | Módulos, flujo de vídeo/eventos y responsabilidades |
| [Mapa de código](code_map.md) | Entradas, carpetas, módulos, comandos y recorridos principales |
| [Revisión de código y optimización](code_review.md) | Hallazgos, cambios aplicados, riesgos y siguientes mejoras |
| [Requisitos](requirements.md) | Criterios de aceptación de la implementación |
| [Matriz de verificación](verification_matrix.md) | Pruebas, herramientas, resultados y escenarios pendientes |
| [Guion del video explicativo](video_script.md) | Storyboard y narración listos para grabar; evidencia física pendiente |
| [Integrantes y aportes](team_contributions.md) | Responsabilidades confirmadas, verificación por área y asignaciones cruzadas |
| [Uso de IA](ai_usage.md) | Declaración, resumen no literal de conversaciones y verificación de resultados; exportaciones completas pendientes |
| [Backend nativo C906 y cuantización](ncnn_c906.md) | ncnn opcional, compilación cruzada, paridad, captura y calibración INT8 real |
| [Historia documental](history/README.md) | Antecedentes preservados, separados del estado vigente |
| [Bitácoras históricas](history/task-logs/) | Registros de tareas previas, conservados para trazabilidad |

El catálogo de la interfaz Python anterior contiene **17 entradas CTX**. El Proyecto del daemon C++ ofrece el inicio rápido y enlaces documentales; el detalle de requisitos sigue en [requirements.md](requirements.md). CTX-17 conserva el antecedente de comunicación SBC–microcontrolador con estado **No aplica — excepción autorizada por el docente**; no es un pendiente. Desarrollo inicial en PC Linux y adaptación/comprobaciones en caliente PC/Lichee son confirmados por el equipo. La plataforma objetivo informada es Lichee RV Dock con Ubuntu 24.04.5 Server; las pruebas de ciclo de vida y la evaluación etiquetada del modelo siguen pendientes. La carcasa fue diseñada y materializada por Sebastián Torres; fotos pendientes y Sergio Gil propuesto para verificación, sin inspección declarada. El [guion de video](video_script.md) está preparado; la grabación y publicación siguen pendientes.

Las rutas fijas `/documents/index`, `/documents/manual`, `/documents/native-runtime`, `/documents/requirements`, `/documents/verification`, `/documents/system`, `/documents/architecture`, `/documents/team`, `/documents/ai` y `/documents/history` sirven únicamente estos archivos Markdown como texto. La lista es cerrada: no se aceptan rutas o consultas para leer otros archivos. Heredan la autenticación de la aplicación. Los enlaces Markdown relativos se resuelven al leer los archivos en el repositorio; en el dashboard utilice los enlaces de Proyecto.

## Organización

El daemon C++/ncnn y su servidor HTTP están en `native/daemon/`; sus páginas y recursos siguen en `templates/` y `static/`. Los módulos Python permanecen en la raíz para conservar las herramientas offline y el pipeline anterior. `tests/` contiene pruebas; `deployment/` guarda ejemplos de despliegue; `docs/` agrupa documentación. El modelo y el estado local no se trasladan como parte de esta organización.

Los diagramas interactivos de arquitectura y ciclo de vida se guardan en `.archify/`; el mapa textual incluye además el recorrido del fotograma y enlaza los diagramas desde [code_map.md](code_map.md). Los documentos de `history/task-logs/` registran procesos pasados y no gobiernan el trabajo actual.

La interfaz Python anterior conserva en `project_catalog.py` el catálogo histórico y una guía de referencia cuyos pasos coinciden con el manual vigente del runtime nativo. Al editar esa guía, actualizar también su sección Markdown: las pruebas comprueban que no diverjan. El daemon C++ sirve su propio dashboard y enlaza los documentos vigentes. El equipo confirma desarrollo inicial en PC Linux y comprobaciones en caliente posteriores en Lichee; faltan resultados detallados por escenario y mediciones sostenidas de la Lichee RV Dock. Los registros de pruebas son evidencia técnica; no implican precisión de detección acreditada.
