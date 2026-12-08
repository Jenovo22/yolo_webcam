# Integración de YOLO-FastestV2 personalizado

## Objetivo

Convertir y empaquetar el TorchScript personalizado de 352 × 352, validar su compatibilidad con el motor NCNN nativo y preparar comparaciones reproducibles sin reemplazar YOLOv8n ni romper el sistema existente.

## Alcance y restricciones

- Inspeccionar los resultados suministrados por el usuario y conservarlos sin modificaciones.
- El usuario confirmó usar esa carpeta aunque `training_config.json` y `export/export.json` indiquen 60 épocas y mejor época 52, no dos. Documentar los metadatos verificables sin atribuirles otro entrenamiento.
- Usar anchors de `export.json`, comprobar orden de escalas, blobs reales, trazabilidad y activaciones antes de suponer equivalencia.
- Preservar `.atl/`, `.codegraph/`, `models/best_map.pt` y el código/sistema existente; no entrenar nuevamente.
- Sin publicación remota ni ejecución/transferencia a Raspberry Pi sin autorización explícita de destino, operación y sesión/credencial.
- El usuario completó las condiciones del benchmark: sin limitador artificial de 5 FPS, 1/2/4 hilos, calentamiento de 15 s, medición mínima de 60 s y tres repeticiones cuando sea posible; separar inferencia aislada y sistema completo, registrar las diferencias de resolución y configuración.
- Toda cifra de plataforma debe basarse en ejecución real y diferenciar host de Raspberry Pi; no afirmar éxito de clases, tracking, dashboard o precisión sin evidencia.

## Tareas

- [ ] **YFV2-01 — Inspección:** inventario y hash de checkpoint, TorchScript, nombres, configuración y métricas; herramientas y muestras disponibles. Ruta delegada: más de cuatro archivos.
- [ ] **YFV2-02 — Conversión:** PNNX en entorno aislado, comprobando blob y forma reales, preservando fuentes; empaquetar con manifest y anchors personalizados. Ruta delegada: preparación y generación multiartefacto.
- [ ] **YFV2-03 — Validación:** comparar PyTorch/TorchScript/NCNN con varias entradas, comprobar trazado de tamaño fijo, decoder, NMS y pruebas sin hardware. Ruta delegada: integración nativa y pruebas coordinadas.
- [ ] **YFV2-04 — Integración:** preservar selección YOLOv8n y asegurar el uso del paquete personalizado con pruebas de regresión. Ruta delegada: múltiples subsistemas.
- [ ] **YFV2-05 — Benchmark y documentación:** preparar o ejecutar los escenarios de 1/2/4 hilos con límite deshabilitado o suficientemente alto, 15 s de calentamiento y al menos 60 s de medición; tres repeticiones cuando sea posible. Separar host/Raspberry y sistema completo/inferencia aislada, documentar faltantes y no inventar evidencia. Ruta delegada: medición y documentación.

## Verificación y entrega

- TDD: no consta un modo global; el trabajo previo de exportación aplicó test-first conservador. Mantener RED/GREEN observado cuando se añadan pruebas; no inventar resultados.
- Runner existente: `python3 -m unittest discover -s tests -p 'test_yolofastestv2_workflow.py' -v`; pruebas nativas según configuración y dependencias disponibles.
- Archivos iniciales sin seguimiento: `.atl/`, `.codegraph/`, `models/best_map.pt`. No incluirlos en commits.
- Continuación: rama local `feat/yolofastestv2-custom-validation` creada sin perder los cambios preexistentes que estaban en `main`; no hacer commits ni publicaciones según instrucción explícita.
- No publicar remotamente sin autorización nueva. Cada commit requiere autorización explícita según política vigente.
- Estimación inicial: 300–600 líneas de pruebas, integración y documentación, sin contar pesos generados; heurística orientativa, sin omitir pruebas por tamaño. Estrategia `ask-on-risk`.

## Estado inicial y siguiente paso

Rama `main`, HEAD `be0bb9f`. Metadatos de salida declaran BGR/255, cabezas `[1,22,22,17]` y `[1,11,11,17]`; todavía no son equivalencia ejecutada. El entrenamiento informa NMS IoU 0,4 y el empaquetador usa 0,25 por defecto, por lo que se debe verificar y documentar sin cambiar comportamiento arbitrariamente. Continuar con inspección de hashes y herramientas locales.

## Inspección local parcial

- La carpeta autorizada contiene 75 archivos regulares y ningún enlace simbólico. El SHA-256 del inventario antes y después de la inspección es `26fd32339df2ec3a019c9e7f67f81a9d3842af6c68bb77f8c4f7d7bffab2781d`. Se calculó ordenando las rutas relativas y aplicando SHA-256 al texto `ruta + espacio + SHA-256 del contenido`, separado por saltos de línea, sin salto final.
- Los cuatro archivos de `export/` indicados en `export.json` coinciden con sus hashes: `best.pth` `b757490181a6947d38a28ed50866ae43d51aeba502cff07bf34b1eb768ab3151`, `model.torchscript.pt` `39bc52a31747c2dde3ce8cabb54ff42e96a906d1cdb1e0d7ba4f92276f33e59b`, `metrics_final.json` `7af306126226b9b14fcedcd393378919b8442874bf80f58f3fd1396b5eaf2deb` y `category.names` `b60e67ce67ab81ac880b0ed670c63bc646557c6506c7df4b540392c8c92b22b9`.
- `weights/best.pth` tiene el mismo hash que `export/best.pth`; `weights/epoch_052.pth` tiene hash distinto (`b489a6f98367f86aaf77d1b96288c10cc7c7efab8df129c2ba7162b9b5fad0e5`). Esa diferencia por sí sola no determina una diferencia entre los pesos internos. La configuración declara 60 épocas y el manifiesto declara mejor época 52; ambos declaran los mismos anchors personalizados y revisión upstream.
- Inspección estática del código serializado en el archivo TorchScript, sin cargar ni ejecutar el modelo: cada cabeza aplica sigmoid a regresión y objetividad, softmax a clases en dimensión 1, concatena en ese orden y permuta `[0,2,3,1]`. Las formas y el orden de escalas aún requieren validación ejecutada.
- El entorno autorizado `/tmp/opencode/ncnn-best-map-venv` no existe; el Python del sistema no tiene `torch`, `pnnx`, `ncnn` ni `onnx`, y no se encontró `pnnx` en PATH. No se instalaron dependencias. No se generaron blobs, ONNX ni paquete NCNN y no hay evidencia de paridad, tolerancias, detecciones o rendimiento.
- `python3 -m unittest discover -s tests -p 'test_yolofastestv2_workflow.py' -v`: 9 pruebas existentes, OK, Python 3.12.3. No se añadieron pruebas ni cambios funcionales, por lo que no hubo ciclo RED/GREEN nuevo. No se encontró una compilación nativa existente ni `libncnn` dentro del proyecto; las pruebas nativas no se ejecutaron.
- Pendiente: conversión aislada con herramientas locales autorizadas, blobs y formas reales, correspondencia de anchors, validación ONNX/NCNN y paridad con varias entradas; fuente upstream verificable para comparar checkpoint; pruebas con imágenes representativas y clases positivas; benchmark infer-only en host y mediciones Raspberry Pi con 1, 2 y 4 hilos. Sin alterar el límite existente de 5 fps ni presentar mediciones no realizadas.

## Continuación con descargas autorizadas

- Se preparó `/tmp/opencode/yfv2-venv` con Python 3.12.3, PyTorch 2.5.1+cpu, pnnx 20261020, ncnn 1.0.20261020, onnx 1.17.0 y NumPy 1.26.4. Las descargas verificaron host y redirecciones permitidos, y SHA-256 de cada wheel; pip instaló después sin índice. `pip check`: sin conflictos. El índice oficial listó un host alternativo no autorizado, que no se contactó; se obtuvo el mismo wheel y hash por `download.pytorch.org`.
- Sobre copia aislada: `/tmp/opencode/yfv2-venv/bin/pnnx model.pt 'inputshape=[1,3,352,352]' fp16=0`. Resultado NCNN `in0`, `out0`, `out1`, almacenamiento FP32. El candidato está en `models/yolofastestv2_knife_pistol_352_candidate/`; param SHA-256 `0cfcc43fccb8ffd782585dc8bba7f1ae15390c82e68987c71339b9e000bf46f1`, bin SHA-256 `ca4f178101e1de6fb6c8bf096a7642267ae4e5b22f10d718c065303a150577d7`. `source_repo` y revisión son procedencia declarada, no checkout verificado.
- `out0`/`out1` coinciden con cabezas TorchScript 22/11 en las tres entradas sintéticas descritas en `docs/yolofastestv2.md`, error absoluto máximo `4.1425228e-6` con `rtol=1e-3`, `atol=1e-4`; no se establece aún correspondencia de grupos de anchors ni paridad del decoder. El TorchScript rechazó una entrada 320. El ONNX intermedio falló el checker: `ir_version=0` y sin opset. No se entrega como ONNX válido.
- `package` ahora admite `--nms-iou 0.4`, valida el rango y anchors frente al límite nativo, y conserva el valor predeterminado 0.25. Se observaron dos ciclos RED/GREEN: primero faltaba `nms_iou`; después el CLI aceptaba un anchor de 16385. Finalmente `python3 -m unittest discover -s tests -p 'test_yolofastestv2_workflow.py' -v`: 11 OK. `git diff --check`: OK; no incluye archivos sin seguimiento.
- No se encontró checkout upstream ni build nativo existente; comparación checkpoint, prueba nativa y equivalencia de integración quedan pendientes. No hubo cámara, servicio ni Raspberry Pi. La medición auxiliar Python incluye copias y no sustituye el benchmark infer-only. No se ajustó el límite de 5 fps.
- Inventario externo antes y después: 75 archivos, SHA-256 `26fd32339df2ec3a019c9e7f67f81a9d3842af6c68bb77f8c4f7d7bffab2781d`. `models/best_map.pt` al final: `1bd459304f6873b3e079035188f567d09798e0cc94cb5c8b178f3a5357255d2d`; no se registró un hash inicial en esta sesión, por lo que no se afirma comparación antes/después de ese archivo.

## Corrección acotada de NMS float32

- El cargador nativo convierte el IoU a `float` y exige `(0, 1]`; el empaquetador aceptaba `1e-50`, que redondea a cero en float32. RED observado: la prueba nueva falló para `1e-50` y `2**-150`. Se añadió validación con `struct` antes de crear la salida, sin cambiar el valor almacenado ni el predeterminado `0.25`.
- Se probaron rechazo de cero, ambos valores diminutos y el siguiente double superior a 1; aceptación de `2**-149`, el double inmediatamente inferior a 1, 1 y `0.4`. El conjunto enfocado pasó 12 pruebas; `git diff --check` pasó. No se ejecutó el cargador nativo en esta corrección. El candidato continúa sin validación operativa, con los pendientes indicados arriba.

## Continuación: preparación del benchmark y evidencia local

- La búsqueda local no encontró `model/detector.py`, archivos Python ni imágenes en la carpeta de resultados; tampoco encontró `net.h`, `libncnn.so` o `libncnn.a` bajo el proyecto o `/tmp/opencode`. No se compiló ni ejecutó la prueba C++ nativa. La carpeta contiene métricas declaradas: 60 épocas, mejor época 52, split test, mAP50 0.4225325 y mAP50-95 0.2274378; no son una evaluación repetida.
- Con `/tmp/opencode/yfv2-venv/bin/python`, `torch.load(..., weights_only=True)` devolvió un `OrderedDict` de 444 tensores; sus claves, tipos, formas y valores coinciden exactamente con los 444 tensores del `state_dict` del TorchScript. No se ejecutó el modelo del checkpoint ni se compararon cajas decodificadas. La traza serializada muestra sigmoid en regresión/objetividad y softmax en clases; el manifest declara BGR/255. El decoder C++ utiliza seis valores de anchor por índice de cabeza y NMS por clase, pero no hay código de entrenamiento que confirme esa correspondencia o equivalencia de NMS. No se afirma validación de anchors por escala ni detecciones reales.
- Se añadió `native/yolofastestv2/benchmark_isolated.py`, sin cambios en el runtime o sus valores predeterminados. Comprueba las declaraciones de dimensiones, precisión y almacenamiento FP32 del manifest y los hashes; no inspecciona la codificación binaria. Exige 1/2/4 hilos, al menos 15 s de calentamiento y 60 s de medición, con tres repeticiones por defecto. Mide extracción de cabezas Python/NCNN con ceros; no activa limitador, cámara o servicio. No mide temperatura, frecuencia, plazos ni pérdidas y los informa como `null`. CPU por núcleo es del sistema completo y RSS máximo es acumulado del proceso.
- RED/GREEN: primero faltaba el módulo de benchmark; luego una prueba detectó que no rechazaba almacenamiento FP16. Resultado final de `python3 -m unittest discover -s tests -p 'test_yolofastestv2_benchmark.py' -v`: 4 pruebas OK. La suite previa de 12 pruebas y la paridad sintética previa no se repitieron.
- Se ejecutó una sola repetición host x86_64, un hilo, con `b.run(Path("models/yolofastestv2_knife_pistol_352_candidate"),1,15,60,1)` desde el Python aislado: 60.0062 s de medición, 9188 extracciones, 153.117 FPS, media 6.511 ms, mediana 6.318 ms, p95 8.240 ms, p99 9.380 ms, máximo 11.691 ms, RSS máximo 1 380 092 KiB. Se descartaron las muestras crudas al imprimir el resumen. La comprobación se hizo antes de añadir la validación adicional de `weight_storage`; después se confirmó que el candidato la satisface. No son resultados de Raspberry Pi ni del sistema completo.
- Continúan pendientes: prueba nativa, imágenes representativas y cajas, equivalencia del decoder/anchors, instrumentación completa de temperatura/frecuencia/plazos/pérdidas, 2/4 hilos y tres repeticiones, y benchmark de sistema completo. Los comandos preparados y límites están en `docs/yolofastestv2.md`; no se realizó la suite larga ni trabajo remoto. Inventario externo tras la inspección: 75 archivos, SHA-256 `26fd32339df2ec3a019c9e7f67f81a9d3842af6c68bb77f8c4f7d7bffab2781d`.
- Límite de reversión de esta continuación: retirar `native/yolofastestv2/benchmark_isolated.py`, `tests/test_yolofastestv2_benchmark.py` y las secciones de esta continuación en la documentación; no retirar el paquete ni los cambios anteriores del usuario.

Comando exacto de la comprobación host, ejecutado desde la raíz del proyecto:

```bash
/tmp/opencode/yfv2-venv/bin/python -c 'import sys,json,pathlib; sys.path.insert(0,"native/yolofastestv2"); import benchmark_isolated as b; report=b.run(pathlib.Path("models/yolofastestv2_knife_pistol_352_candidate"),1,15,60,1); [item.pop("latencies_ms") for item in report["results"]]; print(json.dumps(report,allow_nan=False))'
```

Comando exacto de comparación de tensores, sin ejecutar el checkpoint original:

```bash
/tmp/opencode/yfv2-venv/bin/python -c 'import torch; from pathlib import Path; e=Path("/home/jero/Documentos/Linux Embebidos/yolofastestv2_knife_pistol_resultados/export"); a=torch.load(e/"best.pth",map_location="cpu",weights_only=True); b=torch.jit.load(str(e/"model.torchscript.pt"),map_location="cpu").state_dict(); print("checkpoint",len(a),"torchscript",len(b)); print("checkpoint_only",list(a.keys()-b.keys())); print("torchscript_only",list(b.keys()-a.keys())); common=a.keys()&b.keys(); diff=[k for k in common if a[k].shape!=b[k].shape or a[k].dtype!=b[k].dtype or not torch.equal(a[k],b[k])]; print("unequal_tensors",len(diff),diff[:20])'
```

## Corrección acotada posterior

- RED: el empaquetador rechazó `math.nextafter(16384.0, math.inf)`, aunque al convertirse a float32 es 16384. Ahora valida el intervalo nativo `(0, 16384]` después de convertir con `struct`; rechaza también valores que redondeen a cero o excedan el límite y conserva los valores originales aceptados. Prueba enfocada de workflow: 13 OK.
- El benchmark aislado comprueba la **declaración del manifest y los hashes**, no la codificación binaria; el FP32 del candidato se inspeccionó previamente por separado. RED: faltaba `--output`. Ahora el CLI exige un archivo JSON nuevo fuera del repositorio y guarda las muestras crudas sin sobrescribir; si la medición falla puede quedar vacío. Pruebas enfocadas de benchmark: 5 OK. Las muestras crudas de la medición histórica se habían descartado y no se recrearon.
- `docs/benchmark-sistema-yolofastestv2.md` contiene pasos parametrizados para un operador autorizado: 1/2/4 hilos, tres repeticiones, 15 s tras disponibilidad y muestreos durante 61 s, estado aislado y JSON crudo. No se iniciaron servicio, cámara ni otra medición. El límite de inferencia del runtime solo puede elevarse a 60 FPS, no desactivarse; por tanto las ejecuciones cercanas al límite o limitadas por captura no demuestran rendimiento sin límite. Faltan CPU por núcleo, frecuencia, deadlines/drops fiables y distribución de latencias por cuadro; el sistema completo continúa pendiente.
- `git diff --check` verifica solo archivos rastreados; los nuevos archivos sin seguimiento requieren revisión aparte. Límite de reversión: esta sección, los cambios de validación de anchors y sus pruebas, la salida exclusiva del benchmark y sus pruebas, y la documentación de benchmark de esta corrección; conservar el candidato y trabajo previo.
- El bloque de comandos del protocolo se comprobó únicamente con `bash -n` (salida 0), sin ejecutar el servicio ni validar funcionalmente el procedimiento completo.
