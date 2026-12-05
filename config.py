"""Validated, atomic local configuration. Credentials stay in the environment."""
from __future__ import annotations
import json
import math
import os
import re
import tempfile
from dataclasses import asdict, dataclass, fields, replace
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent

# Deliberately opt-in: existing saved settings always take precedence.
LICHEE_D1_VALUES = {"image_size": 320, "width": 320, "height": 240,
                   "fps": 5, "jpeg_quality": 55, "inference_threads": 1}


def lichee_d1_settings(settings=None):
    """Reduce CPU load, preserving the selected source/model when provided."""
    base = settings if settings is not None else Settings(model_path=str(BASE_DIR / "best.pt"))
    return Settings.parse(asdict(replace(base, **LICHEE_D1_VALUES)))


@dataclass(frozen=True)
class Settings:
    source_kind: str = "camera"
    source: str = "0"
    model_path: str = str(BASE_DIR.parent / "best.pt")
    confidence: float = 0.5
    image_size: int = 416
    width: int = 640
    height: int = 480
    fps: int = 15
    jpeg_quality: int = 75
    loop_video: bool = False
    inference_threads: int = 0
    detection_mode: str = "continuous"

    @classmethod
    def parse(cls, values):
        if not isinstance(values, dict):
            raise ValueError("La configuración debe ser un objeto JSON.")
        if set(values) - {f.name for f in fields(cls)}:
            raise ValueError("La configuración contiene campos desconocidos.")
        result = cls(**values)
        if not isinstance(result.detection_mode, str) or result.detection_mode not in {"continuous", "manual"}:
            raise ValueError("detection_mode debe ser continuous o manual.")
        if not isinstance(result.source_kind, str) or result.source_kind not in {"camera", "video"}:
            raise ValueError("source_kind debe ser camera o video.")
        for name in ("source", "model_path"):
            value = getattr(result, name)
            if not isinstance(value, str) or not value.strip() or "\x00" in value:
                raise ValueError(f"{name} debe ser una ruta o identificador válido.")
        if result.source_kind == "camera":
            match = re.fullmatch(r"(?:/dev/video)?([0-9]{1,3})", result.source)
            if not match or int(match[1]) > 255:
                raise ValueError("La cámara debe ser un índice o una ruta /dev/video*.")
        elif "://" in result.source:
            raise ValueError("Solo se admiten archivos de vídeo locales.")
        if "://" in result.model_path:
            raise ValueError("El modelo debe ser un archivo local.")
        if type(result.confidence) not in (int, float) or not math.isfinite(result.confidence) or not 0 <= result.confidence <= 1:
            raise ValueError("confidence debe estar entre 0 y 1.")
        for name, low, high in (("image_size", 32, 2048), ("width", 16, 4096), ("height", 16, 4096), ("fps", 1, 60), ("jpeg_quality", 1, 100), ("inference_threads", 0, 64)):
            value = getattr(result, name)
            if type(value) is not int or not low <= value <= high:
                raise ValueError(f"{name} debe ser entero entre {low} y {high}.")
        if type(result.loop_video) is not bool:
            raise ValueError("loop_video debe ser booleano.")
        return result

    def resolved_model(self):
        path = Path(self.model_path).expanduser()
        return path if path.is_absolute() else BASE_DIR / path

    def resolved_source(self):
        if self.source_kind == "camera":
            return int(self.source) if self.source.isdecimal() else self.source
        path = Path(self.source).expanduser()
        return str(path if path.is_absolute() else BASE_DIR / path)


class ConfigStore:
    def __init__(self, directory=None):
        self.directory = directory or Path(os.environ.get("APP_STATE_DIR", str(BASE_DIR / ".runtime")))
        self.path = self.directory / "config.json"
        profile = os.environ.get("LINUX_CAM_PROFILE", "")
        if profile not in {"", "lichee-d1"}:
            raise ValueError("LINUX_CAM_PROFILE debe estar vacío o ser lichee-d1.")
        defaults = lichee_d1_settings() if profile == "lichee-d1" else Settings()
        self.defaults = Settings.parse(asdict(replace(defaults,
            model_path=os.environ.get("MODEL_PATH", defaults.model_path))))

    def load(self):
        if not self.path.exists():
            return False, self.defaults
        try:
            data = json.loads(self.path.read_text())
            if not isinstance(data, dict) or data.get("version") != 1 or type(data.get("configured")) is not bool:
                raise ValueError("Versión o estado de configuración inválidos.")
            return data["configured"], Settings.parse(data["settings"])
        except (ValueError, KeyError, TypeError) as exc:
            raise ValueError(f"Configuración dañada: {self.path}: {exc}") from exc

    def save(self, settings, configured=True):
        settings = Settings.parse(asdict(settings))
        self.directory.mkdir(parents=True, exist_ok=True, mode=0o700)
        descriptor, temporary = tempfile.mkstemp(prefix="config-", suffix=".tmp", dir=self.directory)
        try:
            with os.fdopen(descriptor, "w") as target:
                json.dump({"version": 1, "configured": configured, "settings": asdict(settings)}, target, indent=2)
                target.flush()
                os.fsync(target.fileno())
            os.replace(temporary, self.path)
        finally:
            if os.path.exists(temporary):
                os.unlink(temporary)

    def reset(self):
        self.save(self.defaults, configured=False)
