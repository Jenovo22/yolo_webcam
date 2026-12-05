# Exportación NCNN de best_map

## Objetivo y alcance

Exportar `models/best_map.pt` a NCNN FP32 con entrada 640 y 320; validar clases, grafo, inferencia y paridad; comparar rendimiento local en procesos separados y documentar resultados y limitaciones. No alterar el modelo original, entrenar, cuantizar, modificar webcam ni implementar C++.

## Restricciones y autorización

- Archivo original no rastreado: SHA-256 `1bd459304f6873b3e079035188f567d09798e0cc94cb5c8b178f3a5357255d2d`, 6247658 bytes; preservar bytes y estado Git salvo autorización explícita posterior.
- El usuario autorizó descargar dependencias mediante HTTPS público desde PyPI y el índice oficial CPU de PyTorch, sin credenciales, dentro de un entorno virtual local. No usar otros destinos remotos ni canales de autenticación sin autorización.
- No hacer commits ni publicaciones remotas sin autorización explícita; preservar `.atl/`.
- Las métricas reportadas del modelo requieren dataset etiquetado y condiciones de entrenamiento para verificarse; no atribuir una estimación de FLOPs a mediciones reales.
- No hay hardware Lichee conectado; rendimiento de host no implica rendimiento ni compatibilidad binaria en Lichee.

## Ruta y pruebas

- La implementación se delegó a un único autor local.
- Modo TDD del proyecto: no encontrado; se aplicó test-first de manera conservadora. La exención previa del usuario correspondía a otra etapa.
- Runner existente: `python -m unittest discover -s tests -v`; pruebas dirigidas a seleccionar según cambios, sin hardware.
- Estrategia `ask-on-risk`; estimación preliminar 300–500 líneas de scripts y documentación, binarios generados excluidos; sin publicación en esta etapa.

## Tareas

- [x] **NCNN-01 — Entorno e inspección:** entorno aislado y checkpoint inspeccionado; hash original preservado.
- [x] **NCNN-02 — Exportación:** modelos FP32 de 640/320 generados en destinos separados; PNNX informó `fp16 = 0` y se verificaron los bloques de pesos.
- [x] **NCNN-03 — Validación y medición:** paridad en fotograma sintético y cuatro procesos medidos; sin dataset etiquetado, mAP ni detecciones positivas verificadas.
- [x] **NCNN-04 — Documentación y revisión:** versiones, comandos, resultados, limitaciones y revisión local documentados en `docs/exportacion-best-map-ncnn.md`; sin publicación.

## Estado inicial

- Rama `main` en `714230c`; `.atl/` y `models/best_map.pt` aparecen sin seguimiento.
- Python del sistema no dispone de Ultralytics, torch, ncnn, onnx, pnnx ni cv2; no se encontró `data.yaml` en el repositorio.
- La exportación oficial usa una carpeta basada en el checkpoint y puede sobrescribirla; aislar cada exportación.

## Siguiente paso

Para verificar precisión real, obtener por separado autorización y un dataset de validación etiquetado. Para evaluar Lichee se necesita hardware y autorización explícita; las mediciones del host no lo sustituyen.

## Evidencia de ejecución

- Test-first: `python -m unittest discover -s tests -p test_best_map_export.py -v` observó RED por módulo ausente, después RED por verificador ausente y finalmente 4 pruebas correctas con el Python del entorno aislado; se corrigió además un error de manejo de sockets en una prueba nueva.
- Exportaciones `tools/best_map_export.py export 320` y `export 640`: código 0, bajo filtro seccomp heredado por PNNX; cada conversión registró `fp16 = 0` y verificó 64 bloques de convolución FP32.
- Medición: `tools/best_map_export.py measure models/best_map_ncnn_measurements.json --runs 10 --warmup 3`, código 0; cuatro procesos y paridad numérica dentro de `rtol=atol=0,001`. Ambas listas de detecciones fueron vacías.
- Hash final del original: `1bd459304f6873b3e079035188f567d09798e0cc94cb5c8b178f3a5357255d2d`. No se modificaron webcam, pipeline, backend ni C++; no hay commits.
- Unidad reversible: `tools/best_map_export.py`, `tests/test_best_map_export.py`, `docs/exportacion-best-map-ncnn.md`, los directorios `models/best_map_ncnn_320/` y `models/best_map_ncnn_640/`, el JSON de medición y esta actualización de tarea. No incluye el checkpoint original ni `.atl/`.
- Revisión independiente: se aclararon los tiempos (incluyen sobrecarga del backend; no son tiempo puro del grafo) y que la llamada al posprocesado no demuestra ejecución efectiva de NMS. Se añadió comprobación de hashes antes de cargar, sin alterar la medición histórica. La suite dirigida final pasó 5/5; el hash del original se mantuvo y `git diff --check` no cubre archivos sin seguimiento.
- RDD: el modo está activo; la evaluación no pudo clasificar los archivos sin seguimiento y STATUS pidió la operación `external.select_intended_untracked`, no disponible en las herramientas expuestas. No se ejecutó START ni se inventó una revisión aprobada. El trabajo permanece sin commit por la restricción del usuario.
- El proceso de exploración creó `.codegraph/` sin seguimiento; se conserva sin borrar y debe revisarse como artefacto local antes de cualquier commit.

## Corrección de verificación independiente

- Se aclaró que la llamada medida incluye conversiones y overhead de cada motor, y que el posprocesado se ejecutó sin haber registrado si se llegó a invocar NMS.
- Antes de cargar modelos, cada proceso de medición ahora verifica los hashes del manifiesto. La prueba con `.param` y `.bin` alterados falló antes de la corrección; después, `/tmp/opencode/ncnn-best-map-venv/bin/python -m unittest discover -s tests -p test_best_map_export.py -v` terminó con 5 pruebas correctas.
- Una comprobación posterior confirmó que ambos manifiestos coinciden con los archivos actuales y que sus hashes coinciden con la procedencia guardada. El JSON histórico se preservó sin recalcular; su SHA-256 es `e5b651b514fdbc2827ee0b7280ecd4bcd9613d9451190dd98913f3decc32d1af`. Esto no demuestra que el control nuevo se ejecutara en la medición histórica.
- `git diff --check` sin errores; los archivos no rastreados quedan fuera de ese comando. El checkpoint conserva SHA-256 `1bd459304f6873b3e079035188f567d09798e0cc94cb5c8b178f3a5357255d2d`. Sin red, hardware, servicios ni commits durante esta corrección.
