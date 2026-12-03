# Organización inicial y formalización documental

## Objetivo y problema

Organizar la documentación permanente de `yolo_webcam` para presentar el producto, formalizar requisitos y verificaciones, y preparar el trabajo posterior sin modificar el comportamiento de la aplicación. El README existente contiene instrucciones que deben conservarse y redistribuirse; la implementación y el hardware real aún tienen validaciones pendientes.

## Alcance autorizado

- Actualizar `README.md` y crear documentación en español bajo `docs/`.
- Reubicar `Arquitecture.png` a `docs/images/architecture.png` y actualizar referencias.
- Crear o actualizar `.gitignore` sin alterar `.atl/`.
- Describir separadamente lo implementado, lo previsto y lo pendiente.
- Revisar documentación, enlaces, trazabilidad y estado del repositorio.

## Restricciones

- No editar `app.py` ni `templates/index.html`, ni cambiar su funcionamiento o parámetros.
- No implementar funcionalidades, firmware ESP o sustitutos de hardware.
- No atribuir resultados, responsabilidades, hardware concreto ni características no confirmadas.
- No instalar dependencias ni tocar `.atl/`. La instrucción inicial prohibió commits/publicación; la autorización posterior del usuario habilita el commit y publicación directa a `main` en `https://github.com/Jenovo22/yolo_webcam`, usando GitHub CLI.
- Mantener los resultados experimentales y verificaciones sin evidencia como pendientes.

## Configuración de desarrollo

- Ruta: delegada; el contexto abarca README, arquitectura, requisitos, matriz y manual.
- TDD: modo efectivo desconocido; no se verificó configuración de TDD en esta etapa documental. Resolver antes de una tarea de implementación funcional.
- Runner: no establecido ni localizado en los archivos del proyecto inspeccionados; no inventar comando de pruebas.
- Estrategia de entrega: `ask-on-risk` como valor por defecto ODD; no aplica publicación en esta etapa.
- Estimación de cambio documental: aproximadamente 1.253 líneas añadidas + eliminadas (incluye el reemplazo del README extenso y los nuevos documentos; cálculo posterior a la creación). No se recortó contenido para ajustarse a presupuesto.

## Tareas

- [x] **DOC-01 — Inventario y preservación:** revisar README, imagen, código y referencias; identificar instrucciones aprovechables y contrastar arquitectura con el código. Evidencia: comparación del README original en `HEAD` con el manual; se conservaron instrucciones útiles de SSH/SCP, paquetes, entorno virtual, dependencias, cámara, ejecución, acceso, diagnóstico, rendimiento, detención y reinicio. `app.py` y `templates/index.html` solo se inspeccionaron.
- [x] **DOC-02 — Requisitos y trazabilidad:** redactar requerimientos únicos y matriz enlazada con métodos, herramientas, responsables pendientes y resultados no ejecutados. Evidencia: `docs/requirements.md` tiene 43 IDs únicos (RF=17, RNF=5, RH=4, RI=11, RV=2, RD=4); `docs/verification_matrix.md` tiene 29 IDs T únicos y cada referencia mapea a un requisito.
- [x] **DOC-03 — Documentación del producto:** crear descripción, arquitectura, manual de usuario, registro de contribuciones y declaración de uso de IA. Evidencia: `docs/system_description.md`, `docs/architecture.md` (5 diagramas Mermaid), `docs/user_manual.md`, `docs/team_contributions.md` y `docs/ai_usage.md`.
- [x] **DOC-04 — Presentación y organización:** rehacer README, reubicar imagen, ajustar `.gitignore` y organizar archivos sin tocar `.atl/` ni código funcional. Evidencia: README con objetivo, características, tecnologías, componentes, árbol y enlaces; imagen trasladada con contenido binario idéntico; `.gitignore` agregado sin reglas globales para formatos de modelos.
- [x] **DOC-05 — Revisión documental:** comprobar coherencia, cobertura, enlaces, imagen, privacidad y que el código funcional no cambió; registrar resultados y limitaciones. Evidencia: `git diff --check` limpio; 10 enlaces relativos, 0 destinos rotos; 43 requisitos únicos, 29 pruebas únicas y 0 referencias sin mapear; 5 diagramas Mermaid; imagen en ruta nueva con SHA-256 idéntico a la original; `git diff -- app.py templates/index.html` vacío; `.atl/` permanece preexistente y sin modificaciones. Sin pruebas funcionales ni de hardware.

## Criterios de aceptación

Se cumplen los 16 criterios de la instrucción del usuario para la Etapa 1: estructura documental, README como entrada, cobertura de requisitos académicos, identificadores únicos, matriz trazable con bring-up/factory reset, responsables pendientes, herramientas, preservación del README útil, plantillas de contribuciones y uso de IA, enlaces válidos, ninguna evidencia inventada, código intacto y ninguna operación remota o commit.

## Evidencia y progreso

- Línea base observada: rama `main`, `git status --short` muestra únicamente `?? .atl/`; no se modificará esa ruta.
- Inspección previa: Flask monolítico en `app.py`, interfaz en `templates/index.html`, README y `Arquitecture.png`; no hay `requirements.txt` ni índice `.codegraph/`.
- Cambios: README, siete documentos bajo `docs/`, imagen reubicada y `.gitignore` creado; también se mantiene este documento ODD requerido por el flujo de trabajo. Aplicación y plantilla sin modificar.
- Validación documental: completada con los resultados indicados en DOC-05; no se ejecutaron pruebas de aplicación ni hardware. `.atl/` permanece sin cambios. Al cierre inicial de la etapa aún no se habían realizado commits ni operaciones remotas; la autorización posterior se registra a continuación.
- Revisión nativa: `gentle-ai review mode status` indicó RDD activo; el assess quedó `high/unassessable` por inventario de archivos nuevos y el STATUS selectorless devolvió `collect` para `intended_untracked_selection` mediante `external.select_intended_untracked`. Esa operación de captura no está expuesta entre las herramientas disponibles; no se sintetizó una entrada ni se ejecutó START. Revisión nativa pendiente.
- Commit/publicación: autorizados posteriormente por el usuario para publicar en `main` del repositorio indicado, mediante sesión GitHub CLI. No usar SSH ni otras credenciales; no modificar configuración global/local de Git.
- Commit de trabajo: `19406e3` (`docs: formalize project documentation`) en la rama `docs/stage1-project-documentation`.

## Siguiente paso

Etapa documental terminada. Esperar una nueva instrucción antes de iniciar cambios funcionales. Confirmar TDD y runner del proyecto antes de implementar; los commits y cualquier publicación requieren autorización posterior. Reanudar la revisión nativa solo cuando el runtime permita satisfacer exactamente `external.select_intended_untracked` para la captura pendiente.
