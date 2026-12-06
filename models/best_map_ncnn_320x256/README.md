# Pesos personalizados YOLOv8: entrada rectangular 320×256

Export ncnn FP32 del mismo checkpoint `best.pt` del proyecto, con las clases
`0: knife` y `1: pistol`. SHA-256 del checkpoint:
`1bd459304f6873b3e079035188f567d09798e0cc94cb5c8b178f3a5357255d2d`.
No hubo entrenamiento, poda ni cuantización; el checkpoint original permanece
intacto. Los hashes del grafo y del binario están en `manifest.json`.

Al concatenar los bloques serializados de las 64 convoluciones (tag FP32,
pesos y biases), los exports 320×320, 320×256 y 160×160 producen exactamente
el mismo SHA-256:
`be60ee1d9f945e1bb60d442220a9b361856583357d3a4c1faea594ab14efa438`.
Los hashes de los archivos `.bin` completos difieren porque también contienen
constantes ligadas a las dimensiones del grafo. El script comprueba esta huella
de convoluciones antes de publicar un nuevo export.

Las dimensiones del nombre son **ancho×alto**. El tensor de entrada es
`[1,3,256,320]`, RGB normalizado a [0,1], con letterbox de valor 114. No usar el
resize BGR directo de YOLO-FastestV2. La salida decodificada es `[6,1680]`, con
blobs `in0` y `out0`. `input_size=320` corresponde al mayor lado del manifest.

Frente a 320×320, el grafo procesa 20 % menos píxeles de entrada. Una captura
320×240 conserva su tamaño y recibe 8 filas de padding arriba y abajo; el
export cuadrado recibe 40 filas a cada lado. Esto conserva el ancho de imagen
en 320 y reduce principalmente trabajo sobre el padding. El cambio de forma
puede alterar las predicciones; no significa que la precisión sea idéntica.
No se cambia el modelo predeterminado automáticamente.

Se verificaron 64 capas de convolución con pesos FP32, incluido el final exacto
del binario. `export-validation.json` registra paridad de las cabezas ncnn con
PyTorch sobre dos imágenes locales y un gradiente sintético. El máximo error
de coordenadas fue inferior a 0,00075 píxeles y el de puntuaciones inferior a
3,4×10⁻⁷; las clases máximas coincidieron en las 1680 posiciones de las tres
entradas. El daemon host también pudo cargar e inferir el modelo. Es una
comprobación de conversión; **no** acredita precisión de detección ni FPS en
Raspberry Pi. Las imágenes originales no se incluyen en esta carpeta.

Para repetir el export en el entorno preparado del PC, el destino debe ser
nuevo; no se instalan paquetes ni se descargan pesos:

```bash
.runtime/native-build/export312/bin/python tools/export_rectangular_custom.py \
  --source best.pt --output /ruta/nuevo-export-320x256 \
  --image /ruta/escena1.jpg --image /ruta/escena2.jpg
```

El export conserva el uso y la licencia de los pesos originales del proyecto.
La conversión a ncnn no cambia su procedencia ni añade nuevas clases.
