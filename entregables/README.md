# Entregables — Linux Cam

Copia documental consolidada para entrega del proyecto de detección local de
cuchillos y pistolas en Raspberry Pi con cámara USB. La implementación conjunta
está confirmada por el equipo. El video se excluye por solicitud del usuario.

| Entregable | Copia de entrega |
|---|---|
| 1. Descripción del sistema | [01_descripcion_sistema.md](01_descripcion_sistema.md) |
| 2. Análisis de requerimientos | [02_analisis_requerimientos.md](02_analisis_requerimientos.md) |
| 3. Matriz: pruebas unitarias e integración, bring-up y reset | [Markdown](03_matriz_verificacion.md) · [Matriz visual](03_matriz_verificacion.html) · [Datos](anexos/verificacion/data.json) |
| 4. Repositorio GitHub con códigos | [04_repositorio_github.md](04_repositorio_github.md) |
| 5. Roles, actividades y aportes | [05_roles_actividades_aportes.md](05_roles_actividades_aportes.md) |
| 6. Declaración de uso de IA y resultados disponibles | [06_declaracion_uso_ia.md](06_declaracion_uso_ia.md) · [Anexos](anexos/ia/README.md) |

## Equipo

- **Sergio Alejandro Gil Rios:** integración de detección en tiempo real y
  ejecución conjunta de Raspberry y cámara.
- **Jeronimo Novoa Giralda:** creación, ajuste y optimización del modelo de
  aprendizaje automático.
- **Sebastion Torres Gamboa:** arquitectura general y flujos de código,
  funcionamiento y verificación.

## Evidencia y lectura

La matriz contiene29escenarios y distingue pruebas host, integración Raspberry
confirmada por el equipo, documentos disponibles y ensayos físicos por caso sin
registro. [Resultados del cierre](anexos/verificacion/delivery-close-host.json):
CTest6/6, Node FIFO/audio y recorrido Chrome correctos, con fuente sintética.
Los prompts y resultados de IA disponibles están adjuntos; no se presentan
como transcripciones completas cuando no lo son.

La [evidencia visual de validación](anexos/ia/Training/README.md) reúne una
matriz de confusión y predicciones en lotes. Es material adicional y no figura
en el inventario de copias del cierre.

La matriz visual se abre en un navegador, permite filtrar y expandir escenarios
y ofrece impresión/guardar PDF. Esta carpeta se conserva dentro del repositorio:
los enlaces de documentación incluida apuntan a estas copias; las referencias
complementarias a código, modelos e historia apuntan a la raíz y a `docs/`.

[Inventario de copias y hashes](inventario.json). El contenido de los Markdown
se copió del cierre vigente, adaptando únicamente enlaces relativos para su nueva
ubicación. Los archivos de evidencia JSON/TXT se conservan byte por byte. El
inventario registra ambos hashes cuando hay adaptación de vínculos. No se añade
un resultado de prueba por el hecho de copiar un documento.
