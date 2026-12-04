# Consolidación documental con información confirmada por el equipo

## Objetivo

Actualizar la documentación académica y el catálogo del apartado Proyecto con la información confirmada por el equipo, conservando la procedencia y las diferencias entre confirmación declarativa, evidencia adjunta y resultados medidos.

## Alcance autorizado

- Actualizar README, índice documental, descripción, arquitectura, requisitos, matriz, manual, contribuciones y uso de IA.
- Actualizar `project_catalog.py` únicamente como contenido documental y `templates/project.html` solo si es necesario para mostrar esos estados/responsables.
- Añadir roles, verificación por área, resultados de PC, pruebas en caliente en PC/Lichee, carcasa completada, excepción académica SBC–microcontrolador y video en elaboración.
- Mantener la etapa estrictamente documental: sin hardware, inferencia, servicios, benchmarks o cambios del pipeline.

## Restricciones y fuentes de verdad

- No modificar módulos funcionales principales ni añadir funciones.
- No ejecutar pruebas físicas ni presentar ejecuciones pasadas como reproducibles hoy.
- No inventar características de Lichee, condiciones de prueba, fotos, transcripciones, aprobaciones cruzadas, fechas ni aportes.
- Separar afirmaciones confirmadas por el equipo de registros cuantitativos existentes y evidencias adjuntas.
- La solicitud inicial no autorizaba commits ni publicación. La autorización posterior del usuario («Subelo al main») autoriza commit y push directo a `main` para esta consolidación, al repositorio `Jenovo22/yolo_webcam`, usando la sesión GitHub CLI previamente confirmada; no utilizar SSH ni otra credencial.
- Preservar `.atl/`, que aparece preexistente sin seguimiento.

## Configuración de verificación

- Ruta: delegada; el mapeo del catálogo, documentos, pruebas y UI abarca más de cuatro archivos. Un único escritor hará los cambios.
- TDD: no requerido para esta tarea, según instrucción explícita del usuario.
- Runner documentado: `python -m unittest discover -s tests -v`; para esta etapa se considerará solo `python3 -m unittest discover -s tests -p 'test_web.py' -v` si confirma que se limita a runtime falso y no accede a cámara/modelo.
- Verificación física: fuera de alcance; no hay hardware conectado.
- Commit/publicación: autorizados posteriormente por el usuario, únicamente para subir esta consolidación a `main` mediante GitHub CLI.
- Estimación inicial de cambios: aprox. 700–1.000 líneas. Diff staged observado antes de integrar el main remoto: 291 inserciones y 98 eliminaciones (389 líneas cambiadas); el conteo se recalculará tras la integración.

## Tareas

- [x] **CON-01 — Inventario y evidencia:** contrastados documentos, catálogo, UI y pruebas disponibles; se distinguieron datos reportados, históricos y confirmaciones del equipo.
- [x] **CON-02 — Requisitos y matriz:** excepción docente CTX-17 documentada como no aplicable; matriz conserva snapshots, añade reportes de equipo, separa fuentes/estados y asigna responsables por área sin atribuir casos desconocidos.
- [x] **CON-03 — Roles e IA:** registradas tres personas, roles, revisión por área y límites de exportaciones; revisiones cruzadas no se presentan como ejecutadas.
- [x] **CON-04 — Documentación de producto:** README, índice, descripción, arquitectura y manual actualizados con cronología, plataformas, carcasa, excepción, mediciones con procedencia, video y estado actual.
- [x] **CON-05 — Catálogo Proyecto:** CTX-01..17 con estados/procedencia/responsables/verificadores y presentación dinámica en plantilla; sin cambios funcionales ni acciones de cámara.
- [x] **CON-06 — Revisión documental:** IDs y referencias contrastados, 35 enlaces relativos sin destinos rotos, catálogo parseado/ejecutado estáticamente con 17 IDs únicos y responsables/estados válidos, sintaxis Python comprobada y `git diff --check` limpio. El test web dirigido (`python3 -m unittest discover -s tests -p 'test_web.py' -v`) se ejecutó: 10 casos omitidos por `Flask no instalado`; no es un pase y no se instalaron dependencias. El renderizado web dinámico queda sin verificar por esa dependencia ausente.

## Criterios de aceptación

- Los 3 integrantes, responsabilidades y verificación humana por área aparecen sin inventar verificaciones cruzadas.
- Carcasa como completada, con Sebastián Torres como diseñador/constructor y Sergio Gil como verificador propuesto; fotos pendientes de suministro.
- Lichee y PC figuran como plataformas de pruebas en caliente según confirmación del equipo; los escenarios individuales y resultados no disponibles no se generalizan.
- Mediciones 14–20 FPS, RSS 410,3 MB y 20 ms inferencia+anotación se registran como resultados iniciales de PC reportados por el equipo, con límites de interpretación.
- Comunicación SBC–microcontrolador figura «No aplica — excepción autorizada por el docente» y conserva el antecedente.
- Bring-up/reset y estados del catálogo se alinean con código y registros históricos disponibles.
- Declaración de IA, revisión humana y video en elaboración reflejan el estado confirmado y pendientes específicas de chats/enlace.
- No se altera el pipeline ni se realizan verificaciones físicas.

## Evidencia y progreso

- Línea base: `main` local en `8a4904b`; `.atl/` sin seguimiento. Al preparar la publicación, se observó remoto `main` en `7af2a15`; esos cambios deben preservarse al integrar.
- Mapeo read-only: `project_catalog.py`, `templates/project.html`, `tests/test_web.py`, documentos y registros históricos.
- Cambios: los 11 archivos autorizados de documentación/catálogo/plantilla y este ODD task report están actualizados. `.atl/` aparece sin seguimiento desde el inicio y no se modificó. No se modificaron tests, app, pipeline, CSS, JS ni otras funciones.
- Commit de trabajo tras integrar `origin/main` actualizado: `d1b5bbd9121dd440fc7ecdbc628ec83bf56d8183` (`docs: consolidate team-confirmed project state`), en `docs/team-confirmed-project-status`.
- Verificación ejecutada en esta sesión: `python3 -m unittest discover -s tests -p 'test_web.py' -v` — 10 tests skipped (`Flask no instalado`); `python3 -m py_compile project_catalog.py` — OK; comprobación AST y `snapshot()` — 17 IDs únicos, owners/verifiers completos y estados válidos; IDs únicos y referencias de matriz, 35 enlaces relativos sin roturas; `git diff --check` — OK. No se usó `.venv` porque no existe; no se instalaron dependencias.
- No se ejecutaron pruebas de cámara/hardware, inferencia/modelo, servicio, benchmark ni operación remota. Fotos de carcasa, exportaciones de chats/referencias y enlace de video son adjuntos pendientes, no bloquean la documentación.
- Correcciones finales solicitadas: RF-008/RF-009/RD-003/RV-003 ahora asignan responsable y revisión por área confirmada, sin convertirla en test pass ni atribuir ejecución; README separa claramente los snapshots históricos de esta tarea y refleja pruebas PC/Lichee confirmadas, carcasa construida, roles/revisión propia documentados y adjuntos aún pendientes; búsqueda documental de estados rezagados realizada. `git diff --check` pasó; no se editaron archivos de código ni se corrieron pruebas en esta ronda.
- Correcciones de consistencia: se especificaron los cuatro pares/asignaciones de revisión cruzada como pendientes de ejecución; se corrigió la descripción de `documented`, CTX-16 pasa a `in_progress`/«En elaboración» con siguiente paso explícito, y RH-001 mide diseño/materialización sin condicionar el completado a inspección. Se quitó la afirmación stale de RDD disabled/unmanaged; se documentó el resultado dirigido omitido junto a los snapshots históricos, sin declarar pase. RSS del reporte del equipo queda como 410,3 MB en español, sin conversión.

## Siguiente paso

Consolidación documental completada. Limitaciones: renderizado web dinámico no verificado porque Flask no está instalado; fotografías de carcasa, exportaciones auténticas de chats/referencias y publicación del video/enlace pendientes. Las revisiones cruzadas asignadas tampoco se han ejecutado. Las pruebas físicas deben ocurrir cuando haya hardware disponible; no se simularon en esta etapa.
