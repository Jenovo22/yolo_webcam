"""Bounded parent's subprocess worker; no model, configuration writes or persistent loop."""
import json
import sys
from config import Settings
from pipeline import Source


def sample(settings, source_factory=Source):
    source = source_factory(settings)
    try:
        source.open()
        success, frame = source.read()
        if not success or frame is None or not hasattr(frame, "shape"):
            raise RuntimeError("La cámara abrió pero no entregó un fotograma válido.")
        return {"ok": True, "resolution": {"width": int(frame.shape[1]), "height": int(frame.shape[0])}, "error": None}
    finally:
        source.close()


if __name__ == "__main__":
    try:
        settings = Settings.parse({"source": sys.argv[1], "width": int(sys.argv[2]), "height": int(sys.argv[3])})
        print(json.dumps(sample(settings)))
    except Exception as exc:
        print(json.dumps({"ok": False, "error": str(exc)[:500], "resolution": None}))
        raise SystemExit(1)
