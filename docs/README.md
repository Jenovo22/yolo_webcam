# Documentación de Linux Cam

Para operar el prototipo, comenzar por el [manual de usuario](user_manual.md#inicio-rápido-persona-operadora). Desde la aplicación, la pestaña Proyecto muestra la misma guía antes del seguimiento CTX; Cámara contiene los controles.

| Documento | Uso |
|---|---|
| [Manual de usuario y desarrollo](user_manual.md) | Inicio rápido, selección/prueba de fuente, audio, errores, bring-up/reset, servicio, diagnóstico y evaluación |
| [Optimización para Lichee RV Dock D1](lichee_optimization.md) | Perfil CPU optativo, benchmark, comprobación INT8 y límites de hardware |
| [Detección manual de capturas](manual_detection.md) | Vista previa limpia, botón de análisis, tiempos y resultado separado; perfil manual para la Lichee |
| [Descripción del sistema](system_description.md) | Propósito, funcionamiento y límites conocidos |
| [Arquitectura](architecture.md) | Módulos, flujo de vídeo/eventos y responsabilidades |
| [Requisitos](requirements.md) | Criterios de aceptación de la implementación |
| [Matriz de verificación](verification_matrix.md) | Pruebas, herramientas, resultados y escenarios pendientes |
| [Integrantes y aportes](team_contributions.md) | Responsabilidades confirmadas, verificación por área y asignaciones cruzadas |
| [Uso de IA](ai_usage.md) | Herramientas/modelos declarados, revisión humana y exportaciones pendientes |
| [Backend nativo C906 y cuantización](ncnn_c906.md) | ncnn opcional, compilación cruzada, paridad, captura y calibración INT8 real |
| [Historia documental](history/README.md) | Antecedentes preservados, separados del estado vigente |

El catálogo Proyecto contiene **17 entradas CTX**. CTX-17 conserva el antecedente de comunicación SBC–microcontrolador con estado **No aplica — excepción autorizada por el docente**; no es un pendiente. Desarrollo inicial en PC Linux y adaptación/comprobaciones en caliente PC/Lichee son confirmados por el equipo. La carcasa fue diseñada y materializada por Sebastián Torres; fotos pendientes y Sergio Gil propuesto para verificación, sin inspección declarada. Video en elaboración, enlace pendiente.

Las rutas fijas `/documents/index`, `/documents/manual`, `/documents/requirements`, `/documents/verification`, `/documents/system`, `/documents/architecture`, `/documents/team`, `/documents/ai` y `/documents/history` sirven únicamente estos archivos Markdown como texto. La lista es cerrada: no se aceptan rutas o consultas para leer otros archivos. Heredan la autenticación de la aplicación. Los enlaces Markdown relativos se resuelven al leer los archivos en el repositorio; en el dashboard utilice los enlaces de Proyecto.

## Organización

Los módulos Python permanecen en la raíz para conservar los imports locales de `python app.py`. `templates/` y `static/` mantienen las rutas esperadas por Flask; `tests/` contiene pruebas; `deployment/` solo ejemplos de despliegue; `docs/` agrupa documentación. El modelo y el estado local no se trasladan como parte de esta organización.

La fuente común de los pasos, estados y problemas frecuentes del manual rápido y la pestaña Proyecto está en `project_catalog.py`. Cuando se edite esa guía, actualizar también su sección Markdown: las pruebas comprueban que no diverjan. El equipo confirma desarrollo inicial en PC Linux y comprobaciones en caliente posteriores en Lichee; especificaciones y resultados por escenario de esa placa no están disponibles. Los registros de pruebas son evidencia técnica; no implican precisión de detección acreditada.
