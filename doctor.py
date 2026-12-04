"""Read-only local prerequisites report; never opens a camera or installs packages."""
import argparse
import hashlib
import importlib.metadata
import importlib.util
import json
import platform
import shutil
import subprocess

from cameras import enumerate_cameras
from config import ConfigStore
from monitoring import Monitor


def diagnose(store=None):
    store = store or ConfigStore()
    report = {"python": platform.python_version(), "architecture": platform.machine(),
              "platform": platform.platform(), "packages": {}, "errors": [], "warnings": []}
    for module, distribution in (("flask", "Flask"), ("cv2", "opencv-python"),
                                  ("ultralytics", "ultralytics"), ("torch", "torch"), ("yaml", "PyYAML")):
        try:
            report["packages"][distribution] = importlib.metadata.version(distribution) if importlib.util.find_spec(module) else None
        except (ImportError, importlib.metadata.PackageNotFoundError):
            report["packages"][distribution] = None
        if report["packages"][distribution] is None:
            report["errors"].append(f"Dependencia ausente: {distribution}")
    try:
        configured, settings = store.load()
        report["configuration"] = {"path": str(store.path), "configured": configured,
                                   "source_kind": settings.source_kind, "source": settings.source}
        model = settings.resolved_model()
        report["model"] = {"path": str(model), "exists": model.is_file()}
        if model.is_file():
            report["model"].update(bytes=model.stat().st_size, sha256=hashlib.sha256(model.read_bytes()).hexdigest())
        else:
            report["errors"].append("Modelo local inexistente; no se descargará.")
        if not configured:
            report["warnings"].append("Bring-up pendiente: configuración no guardada.")
    except (OSError, ValueError) as exc:
        report["errors"].append(str(exc))
    report["cameras"] = enumerate_cameras()
    report["camera_probe"] = "No ejecutada: use Probar cámara desde la interfaz local para coordinar exclusión con el runtime."
    if not report["cameras"]:
        report["warnings"].append("No se enumeran /dev/video*; puede utilizarse un vídeo local.")
    sample = Monitor().snapshot()
    report["memory"] = {key: sample[key] for key in ("process_rss_bytes", "system_available_bytes", "unavailable")}
    report["memory"]["scope"] = "Proceso doctor, no proceso del servicio ni benchmark."
    report["service"] = {"available": False}
    if shutil.which("systemctl"):
        try:
            result = subprocess.run(["systemctl", "--user", "show", "linux-cam.service",
                "--property=ActiveState,SubState,UnitFileState"], capture_output=True, text=True, timeout=2, check=False)
            report["service"] = {"available": result.returncode == 0, "properties": dict(
                line.split("=", 1) for line in result.stdout.splitlines() if "=" in line)}
        except (OSError, subprocess.TimeoutExpired) as exc:
            report["service"]["error"] = str(exc)
    report["ok"] = not report["errors"]
    report["limits"] = "Versiones y presencia de archivos no prueban carga YOLO, captura física, precisión ni compatibilidad SBC."
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--json", action="store_true", help="Salida JSON (también es el formato predeterminado)")
    parser.parse_args()
    report = diagnose()
    print(json.dumps(report, ensure_ascii=False, indent=2))
    return 0 if report["ok"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
