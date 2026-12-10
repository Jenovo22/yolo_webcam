# Matriz visual y evidencia vigente

Abra [index.html](../../03_matriz_verificacion.html) descargado en un navegador, o `/verification.html` desde Proyecto en el daemon. Funciona sin red ni librerías externas. No ejecuta tests: presenta resultados auditados. Filtros por búsqueda, grupo, estado y tipo; expansión de escenarios, impresión PDF y descarga de JSON. No se muestra un porcentaje de “cumplimiento”: mezcla de pruebas host/documentos/hardware haría ese porcentaje engañoso.

- [data.json](data.json): 29 escenarios con resultados, entradas/salidas esperadas, referencias, responsable de área, verificador, fecha, entorno y límites.
- [template.html](../../../docs/verification/template.html) y [generate.py](../../../docs/verification/generate.py): vista mantenible. Regenerar con `python3 docs/verification/generate.py`.
- [Matriz Markdown](../../03_matriz_verificacion.md): criterios y registros históricos.
- [Requisitos](../../02_analisis_requerimientos.md): correspondencia con el enunciado original.

Las referencias de código se muestran como rutas relativas del repositorio porque el servicio no expone un navegador de archivos arbitrarios. Los enlaces documentales se adaptan al abrir localmente o desde el daemon. Una responsabilidad de área no atribuye autoría de cada línea ni una prueba humana concreta.

## Cierre documental y ejecución actual

La matriz contiene 29 escenarios y los responsables indicados por el usuario.
`confirmed` identifica implementación Raspberry/cámara confirmada por el equipo;
`excluded` identifica video fuera de este cierre. No convierten pruebas físicas
sin registro en aprobadas. Los entregables de aportes y declaración de IA están
redactados; esta última incluye [prompts y resultados disponibles](../ia/README.md).

Se repitieron CTest 6/6, Node FIFO,15 aserciones de audio, sintaxis JavaScript y
el recorrido Chrome de continuo→manual→JPEG→seguimiento y reset. Todos pasaron.
[Resumen de ejecución](delivery-close-host.json), con commit y plataforma;
no es benchmark ni prueba física Raspberry. La identidad de un verificador
humano individual no se infiere de estas ejecuciones automatizadas.

La presentación final también se comprobó con
`node tests/test_verification_delivery.cjs`: matriz canónica por HTTP y copia
`entregables/` por archivo,29 casos, filtros de confirmación/exclusión, nombres,
expansión/contracción, lista de límites vigente y390px sin desborde ni excepciones
JavaScript. [Resumen de navegador](executions/matrix-delivery-browser.json).

## Registros anteriores

Registro anterior: 2026-12-08, PC Linux x86_64. Build y probe del candidato FastestV2 FP32 352×352 correctos; CTest 6/6; smoke dashboard/MJPEG con fuente sintética correcto; benchmark detector con 1/2/4 hilos y servicio sintético durante 60,19 s. La suite Python completa registra 36 aprobados y 5 fallidos por falta de `cv2`; 27 pruebas y 29 subtests pasan al excluir `tests/test_ncnn.py`. El detalle está en [benchmark PC](../../../docs/benchmarks/yolofastestv2-pc/summary.md). No se usó cámara física ni Raspberry Pi.

Ejecución anterior del 2026-12-06, PC Linux, Codex ejecutó:

```bash
cmake --build .runtime/native-build/rpi-fix-host -j3
ctest --test-dir .runtime/native-build/rpi-fix-host --output-on-failure
.venv/bin/python -m unittest discover -s tests -q
node tests/test_alerts.cjs
```

Resultado anterior: compilación correcta; CTest 6/6, Python 32/32 y Node 15 aserciones correctas. Los tests actuales usan fuentes sintéticas/fixtures para captura. No se probó webcam física ni se abrió una sesión remota. Los tests de evaluación emplean dobles; no produjeron accuracy real. El test de overlay fuerza confianza cero para recorrer cajas: no demuestra detección correcta de un objeto real.

Para afirmar cobertura adicional se registra procedimiento, esperado, observado y evidencia. La implementación Raspberry está confirmada por el equipo; los ensayos físicos por caso conservan su estado. La declaración de IA y sus anexos contienen los resultados disponibles. El video está excluido del cierre solicitado. La excepción MCU y las fotos/inspección de carcasa mantienen sus límites propios.

## Verificación de la presentación

[Recibo de navegador](../../../docs/verification/browser-check.json) y [captura inspeccionada](../../../docs/verification/preview.png). El recibo histórico enlazado comprobó archivo local y `/verification.html` antes de la consolidación: 27 filas, filtro Pendiente=2, grupo Académico=8, búsqueda CPU=2, expansión/contracción y enlaces adaptados al contexto. A390px no hubo desborde horizontal. Captura1440×1000 inspeccionada: filtros, tarjetas y títulos legibles; no se revisó visualmente cada detalle expandido. La comprobación abrió instancias temporales locales sin cámara física y las cerró al terminar.

## Regresión de configuración (2026-12-09)

CTest host 6/6 y pruebas Node FIFO/audio correctas. Chrome headless/CDP comprobó
el selector epoch60 visible desde bring-up, entrada352 automática, cuatro hilos,
inferencia con fuente sintética, cuatro guardados completados en orden y reset.
No se registraron excepciones JavaScript en ese recorrido. La prueba C++ cubre
configuración persistida con tamaño obsoleto, cambios320→640→352→320 y rechazo
de un modelo inexistente sin perder el perfil activo. Esto no certifica precisión,
conexión USB física ni funcionamiento sostenido en Raspberry Pi.

### Regresión de modos manual/seguimiento

`node tests/test_dashboard_browser.cjs` usa un daemon host y Chrome temporales,
fuente sintética y estado aislado. Comprueba selector epoch60, cuatro guardados,
continuo→manual (sin inferencia autónoma)→captura puntual/JPEG→continuo con
seguimiento y retardo1000 ms, publicación de vista previa, controles editados que
sobreviven al polling y reset sin excepciones JS. Requiere Node22+, Chrome y el
build host. `CHROME_BIN` permite elegir el ejecutable. Usa puertos locales3334 y9334.
El test nativo cubre además inicio manual persistido con `--inference-only` y una
segunda captura tras volver a manual. Las pruebas de tracker existentes cubren
asociación/interpolación sintética; no acreditan seguimiento de objetos reales.

## Documentación de interacción (2026-12-09)

Se incorporaron los diagramas usuario–programa e interacción interna. Ambos
pasaron validación de referencias, procedencia y comprobación automatizada en
Chrome; sin revisión visual manual. Los HTML publicados coinciden por SHA-256
con sus artefactos verificados. Un smoke HTTP del daemon host comprobó los
enlaces en Proyecto, `/diagrams/user-interaction.html`, `/diagrams/interaction.html`
y `/documents/interaction`; los cuatro funcionaron. También se comprobaron los
enlaces relativos de los Markdown modificados. Fue una prueba local con estado
aislado y fuente sintética, sin cámara ni Raspberry Pi.

### Reorganización horizontal con Archify 3.3.5

Los dos diagramas de interacción sustituyen la línea temporal vertical por
recorridos de izquierda a derecha. Se regeneraron fuentes y recibos; los nuevos
artefactos se comprobaron con Chrome y las capturas quedan en sus carpetas
`docs/diagrams/checks/`. La revisión visual del usuario incluye1440×900 claro y
2048×1320 oscuro. Esta revisión es de presentación; no añade evidencia física.
