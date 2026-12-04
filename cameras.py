"""Linux camera discovery never opens a device. Probes run only on explicit request."""
import json
import os
import subprocess
import sys
from pathlib import Path

from config import BASE_DIR, Settings


def camera_path(source):
    validated = Settings.parse({"source": source}).resolved_source()
    return f"/dev/video{validated}" if isinstance(validated, int) else validated


def enumerate_cameras(dev_root=Path("/dev"), sys_root=Path("/sys/class/video4linux")):
    result = []
    for path in sorted(dev_root.glob("video*")):
        try:
            # Reject arbitrary paths and non-video names without opening hardware.
            index = int(path.name.removeprefix("video"))
            if path.name != f"video{index}" or not 0 <= index <= 255:
                continue
            name_file = sys_root / path.name / "name"
            name = name_file.read_text().strip() if name_file.is_file() else path.name
        except (OSError, ValueError):
            name = path.name
            if not path.name.removeprefix("video").isdigit():
                continue
        result.append({"device": str(path), "index": index, "name": name[:200],
                       "readable": os.access(path, os.R_OK), "writable": os.access(path, os.W_OK)})
    return result


def probe_camera(source, width=640, height=480, timeout=5.0):
    """A killed subprocess releases its V4L2 descriptor even if native read hangs."""
    device = camera_path(source)
    info = next((item for item in enumerate_cameras() if item["device"] == device), None)
    if not Path(device).is_char_device():
        raise ValueError("No existe un dispositivo de cámara local válido: " + device)
    result = {"ok": False, "device": device, "name": (info or {}).get("name", Path(device).name),
              "state": "error", "resolution": None, "error": None}
    try:
        process = subprocess.run([sys.executable, str(BASE_DIR / "camera_probe.py"), device,
                                  str(width), str(height)], capture_output=True, text=True,
                                 timeout=timeout, check=False)
        payload = json.loads(process.stdout)
        if process.returncode != 0 or not isinstance(payload, dict):
            raise RuntimeError(payload.get("error", "La prueba de cámara falló.") if isinstance(payload, dict) else "Respuesta de prueba inválida.")
        result.update(ok=bool(payload.get("ok")), state="ready" if payload.get("ok") else "error",
                      resolution=payload.get("resolution"), error=payload.get("error"))
    except subprocess.TimeoutExpired:
        result["error"] = f"La cámara no respondió dentro de {timeout:g} segundos."
    except (OSError, ValueError, RuntimeError) as exc:
        result["error"] = str(exc)[:500]
    return result
