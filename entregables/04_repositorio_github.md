# Repositorio de código del proyecto

- Repositorio: [Jenovo22/yolo_webcam](https://github.com/Jenovo22/yolo_webcam).
- Rama de entrega: **main**.
- Código y recursos del proyecto: [raíz del repositorio](../README.md).
- Código de cámara, inferencia y servidor: [native/](../native/).
- Interfaz: [static/](../static/) y [templates/](../templates/).
- Pesos y manifests: [models/](../models/).
- Pruebas: [native/tests/](../native/tests/) y [tests/](../tests/).
- Revisión base de código durante las pruebas del cierre: `cc5a09480d823f75e9512b494221fb23e166e741`.
- La carpeta `entregables/` y los documentos de cierre se publican en un commit
  posterior sobre esa base; la revisión exacta se obtiene con `git log -1 -- entregables`.

El entregable de código es este repositorio completo. Este archivo conserva su
identificación, ubicación y relación con la documentación copiada para entrega.
No identifica automáticamente el commit instalado en la Raspberry, que no fue
aportado durante el cierre documental.

## Obtener las fuentes

```bash
git clone https://github.com/Jenovo22/yolo_webcam.git
cd yolo_webcam
git switch main
```

La [guía de Raspberry](../docs/rpi4_migration.md) y el [manual](../docs/user_manual.md)
explican compilación y ejecución. Las carpetas generadas `.runtime/` y entornos
virtuales son locales; el código se compila para la arquitectura de destino.
