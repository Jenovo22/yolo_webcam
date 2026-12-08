# Protocolo pendiente de benchmark de sistema completo

**No ejecutar sin autorización explícita para la máquina, la cámara y el servicio.**
Este protocolo no se ejecutó en esta sesión. Requiere un binario nativo ya
construido y el modelo candidato dentro del repositorio. El candidato aún no
está validado operativamente ni se ha comprobado el orden de sus anchors.

El runtime admite como máximo 60 FPS de inferencia y no ofrece desactivar el
limitador. Este protocolo fija temporalmente captura, salida e inferencia a 60
FPS. Si la cámara no admite esos valores o el resultado se acerca al límite,
registrarlo como **limitado**, no como rendimiento sin limitación. La resolución
solicitada de captura es 352 × 352; anotar la resolución, el formato y los FPS
efectivos de la cámara. No sustituirlos por los solicitados sin verificarlos.

## Preparación y ejecución por el operador

En la máquina autorizada, desde la raíz del repositorio, asignar `DAEMON` al
binario absoluto ya construido, `DEVICE` a la cámara autorizada y `PORT` a un
puerto local libre. El directorio creado bajo `/tmp/opencode` es exclusivo de
esta ejecución; no se modifica la configuración operativa ni se sobrescriben
resultados. Se realizan tres repeticiones para cada uno de 1, 2 y 4 hilos.

```bash
DAEMON=/ruta/absoluta/linux_cam_daemon
DEVICE=/dev/video0
PORT=3301
ROOT="$(pwd -P)"
OUT="$(mktemp -d /tmp/opencode/yfv2-full.XXXXXXXX)"
export ROOT DEVICE PORT OUT
for THREADS in 1 2 4; do
  for REP in 1 2 3; do
    RUN="$OUT/t${THREADS}-r${REP}"
    mkdir -p "$RUN/state"
    export RUN THREADS
    python3 - <<'PY'
import json, os
from pathlib import Path
settings = dict(source_kind="camera", source=os.environ["DEVICE"],
    model_path="models/yolofastestv2_knife_pistol_352_candidate",
    image_size=352, width=352, height=352, fps=60, output_fps=60,
    inference_fps=60, inference_threads=int(os.environ["THREADS"]),
    confidence=0.35, detection_mode="continuous", stream_mode="inference",
    draw_boxes=True, video_delay_ms=0, jpeg_quality=55, loop_video=False)
with (Path(os.environ["RUN"]) / "state/config.json").open("x") as stream:
    json.dump(dict(version=1, configured=True, settings=settings), stream)
PY
    "$DAEMON" serve --root "$ROOT" --state-dir "$RUN/state" \
      --model-dir "$ROOT/models/yolofastestv2_knife_pistol_352_candidate" \
      --threads "$THREADS" --host 127.0.0.1 --port "$PORT" \
      > "$RUN/daemon.log" 2>&1 &
    PID=$!
    export PID
    # Esperar hasta 30 s a captura y modelo; no continuar si fallan.
    if ! python3 - <<'PY'
import json, os, time, urllib.request
url = 'http://127.0.0.1:' + os.environ['PORT'] + '/status'
end = time.monotonic() + 30
while time.monotonic() < end:
    try:
        os.kill(int(os.environ['PID']), 0)
        with urllib.request.urlopen(url, timeout=2) as response:
            status = json.load(response)
        if status.get('state') == 'running' and status.get('backend', {}).get('model_loaded'):
            break
    except (OSError, ValueError):
        pass
    time.sleep(1)
else:
    raise SystemExit('Servicio o modelo no disponible; revisar daemon.log')
PY
    then kill "$PID" 2>/dev/null; wait "$PID" 2>/dev/null; break 2; fi
    sleep 15
    # Guardar respuestas completas y errores durante 61 s, sin sobrescribir.
    python3 - <<'PY' &
import json, os, time, urllib.request
from pathlib import Path
url = 'http://127.0.0.1:' + os.environ['PORT'] + '/status'
rows, start = [], time.monotonic()
while time.monotonic() - start < 61:
    elapsed = time.monotonic() - start
    try:
        with urllib.request.urlopen(url, timeout=2) as response:
            rows.append(dict(elapsed_s=elapsed, status=json.load(response)))
    except (OSError, ValueError) as exc:
        rows.append(dict(elapsed_s=elapsed, error=str(exc)))
    time.sleep(1)
with (Path(os.environ['RUN']) / 'status-raw.json').open('x') as stream:
    json.dump(rows, stream)
PY
    RECORDER=$!
    python3 native/measure_runtime.py --url "http://127.0.0.1:$PORT" \
      --pid "$PID" --duration 61 --interval 1 --output-dir "$RUN"
    SAMPLE_RESULT=$?
    wait "$RECORDER"; RAW_RESULT=$?
    kill "$PID" 2>/dev/null; wait "$PID" 2>/dev/null
    if [ "$SAMPLE_RESULT" -ne 0 ] || [ "$RAW_RESULT" -ne 0 ]; then
      printf 'Medición incompleta: %s\n' "$RUN" >&2; break 2
    fi
  done
done
printf 'Resultados: %s\n' "$OUT"
```

El sampler produce CSV por intervalo y resumen JSON; `status-raw.json` conserva
respuestas completas o errores, no muestras por inferencia. Verificar que hubo
al menos 60 s útiles, que `state` y `source_status` permanecieron activos, que
los contadores crecieron y que ambos muestreos no registraron errores. Conservar
los hashes, la versión y la configuración junto con la resolución y FPS
efectivos. Si se interrumpe el procedimiento, detener únicamente el PID iniciado
por el operador y conservar los resultados parciales identificados como tales.

## Límites de la evidencia

El sampler recoge RSS, CPU total del proceso y temperatura si existe; no mide
CPU por núcleo, frecuencia ni deadlines/drops fiables. Sus medias y p95 son de
valores muestreados, no de latencias individuales: **mediana, p95/p99/máximo por
cuadro y pérdidas/deadlines de extremo a extremo quedan pendientes** de otra
instrumentación. No convertir datos ausentes en cero ni presentar este protocolo
como validación completa del sistema o como una medición ya ejecutada.
