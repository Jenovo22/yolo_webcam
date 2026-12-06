# Matriz visual y evidencia vigente

Abra [index.html](index.html) descargado en un navegador, o `/verification.html` desde Proyecto en el daemon. Funciona sin red ni librerías externas. No ejecuta tests: presenta resultados auditados. Filtros por búsqueda, grupo, estado y tipo; expansión de escenarios, impresión PDF y descarga de JSON. No se muestra un porcentaje de “cumplimiento”: mezcla de pruebas host/documentos/hardware haría ese porcentaje engañoso.

- [data.json](data.json): 27 escenarios con resultados, entradas/salidas esperadas, referencias, responsable de área, verificador, fecha, entorno y límites.
- [template.html](template.html) y [generate.py](generate.py): vista mantenible. Regenerar con `python3 docs/verification/generate.py`.
- [Matriz Markdown](../verification_matrix.md): criterios y registros históricos.
- [Requisitos](../requirements.md): correspondencia con el enunciado original.

Las referencias de código se muestran como rutas relativas del repositorio porque el servicio no expone un navegador de archivos arbitrarios. Los enlaces documentales se adaptan al abrir localmente o desde el daemon. Una responsabilidad de área no atribuye autoría de cada línea ni una prueba humana concreta.

## Ejecución registrada

Actualización documental del 2026-12-06, PC Linux, Codex ejecutó:

```bash
cmake --build .runtime/native-build/rpi-fix-host -j3
ctest --test-dir .runtime/native-build/rpi-fix-host --output-on-failure
.venv/bin/python -m unittest discover -s tests -q
node tests/test_alerts.cjs
```

Resultado: compilación correcta; CTest6/6, Python32/32 y Node15 aserciones correctas. Los tests actuales usan fuentes sintéticas/fixtures para captura. No se probó webcam física ni se abrió una sesión remota. Los tests de evaluación emplean dobles; no produjeron accuracy real. El test de overlay fuerza confianza cero para recorrer cajas: no demuestra detección correcta de un objeto real.

Para afirmar cobertura adicional, registrar nuevo escenario/procedimiento/esperado/observado y evidencia; no cambiar solo el color. La validación humana, hardware sostenido, excepción MCU acreditada, carcasa con fotos, chats completos y video siguen abiertos según las filas.

## Verificación de la presentación

[Recibo de navegador](browser-check.json) y [captura inspeccionada](preview.png). Chrome headless/CDP comprobó tanto el archivo local como la ruta HTTP real `/verification.html`: 27 filas, filtro Pendiente=2, grupo Académico=8, búsqueda CPU=2, expansión/contracción y enlaces adaptados al contexto. A390px no hubo desborde horizontal. Captura1440×1000 inspeccionada: filtros, tarjetas y títulos legibles; no se revisó visualmente cada detalle expandido. La comprobación abrió instancias temporales locales sin cámara física y las cerró al terminar.
