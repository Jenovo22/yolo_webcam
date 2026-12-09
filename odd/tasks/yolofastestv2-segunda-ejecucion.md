# Segunda ejecución YOLO-FastestV2 como opción independiente

## Objetivo

Procesar y empaquetar la segunda ejecución de entrenamiento como alternativa independiente, sin sobrescribir el primer candidato ni modificar los archivos originales. Verificar hashes, arquitectura, nombres, anchors, conversión e inferencia comparada hasta donde exista evidencia local.

## Alcance y restricciones

- Fuente autorizada: directorio local de resultados identificado por el usuario con sufijo `(2)`; tratarlo como solo lectura.
- No alterar `.atl/`, `.codegraph/`, `models/best_map.pt` ni `models/yolofastestv2_knife_pistol_352_candidate/`.
- El usuario autorizó previamente descargas públicas HTTPS de PyTorch CPU desde su índice oficial y PNNX/NCNN/ONNX desde PyPI para este flujo; sin credenciales, otros destinos, operaciones remotas de dispositivos o instalaciones globales.
- No entrenar, no inventar detecciones, métricas, compatibilidad de anchors o resultados en Raspberry Pi; no acceder a hardware remoto sin autorización de destino, operación y sesión.
- No realizar commits ni publicaciones sin autorización explícita.

## Tareas

- [x] **YF2-01 — Inspección y entorno:** hashes declarados, metadatos y entorno aislado verificados; fuente preservada.
- [x] **YF2-02 — Conversión y paquete:** copia convertida offline a FP32; paquete separado con anchors, NMS y blobs inspeccionados.
- [x] **YF2-03 — Validación y comparación:** paridad sintética y tensores comprobados; decoder, escenas y anchors por escala pendientes.
- [x] **YF2-04 — Documentación y revisión:** evidencia y límites registrados en `docs/yolofastestv2.md` y catálogo de modelos.

## Verificación y estado inicial

- Modo TDD global no consta; usar test-first conservador cuando se agregue código, sin fingir RED/GREEN.
- Pruebas pertinentes: `python3 -m unittest discover -s tests -p 'test_yolofastestv2_workflow.py' -v` y pruebas de benchmark si se modifican.
- Rama inicial `main`, HEAD `33a041a`; `.atl/`, `.codegraph/` y `models/best_map.pt` sin seguimiento.
- `export/best.pth` SHA-256 `f28dbd7a7b8c9628d75056ba6a560d6c623175046088a4f9c714440fdbd4f7d1`; TorchScript SHA-256 `1774373140075149bf8e7f0c90c0108f557f532ab650de9ae2dc42041546ef9b`.
- Metadatos informan mejor época 60 frente a 52 del candidato previo; son resultados suministrados, no evaluación reproducida. Los anchors y NMS declarados coinciden con el primer candidato, pero se deben verificar por archivo y no inferir correspondencia por escala.
- `/tmp/opencode/yfv2-venv` no existe en el entorno actual; la preparación requerirá comprobar dependencias sin instalar globalmente.
- Estimación orientativa 200–400 líneas de código/pruebas/documentación, pesos generados aparte; estrategia `ask-on-risk`, sin publicación prevista.

## Siguiente paso

Validar correspondencia de anchors con el código de entrenamiento, decoder C++, imágenes etiquetadas y Raspberry Pi cuando exista un entorno autorizado. No se ejecutó hardware ni benchmark prolongado.

## Resultado observado

- Paquete separado `models/yolofastestv2_knife_pistol_352_candidate_epoch60/`; manifest y archivos del primer candidato conservaron sus hashes iniciales.
- Ceros, unos y uniforme semilla 42: ambas cabezas coinciden con `rtol=1e-3`, `atol=1e-4`; error absoluto máximo `1.3113022e-6`. Checkpoint y TorchScript tienen 444 tensores idénticos; no se ejecutó el checkpoint con upstream.
- ONNX intermedio rechazado por `onnx.checker`: `ir_version=0`, sin opset. NCNN comprobado por separado.
- `python3 -m unittest discover -s tests -p 'test_yolofastestv2_workflow.py' -v`: 13 pruebas OK; `test_yolofastestv2_benchmark.py`: 5 pruebas OK. No se cambió código de ejecución.
- Retiro de la unidad: eliminar únicamente el nuevo directorio de modelo y revertir las secciones añadidas en `docs/yolofastestv2.md`, `models/README.md` y este registro; no afecta al primer candidato.
