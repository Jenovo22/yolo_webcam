"""Optional local ncnn C ABI runtime. Does not import torch or ultralytics."""
from __future__ import annotations
import ctypes as ct
import hashlib
import json
import os
from pathlib import Path
import subprocess
import signal
import sys



def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def manifest_dimensions(data):
    size = data.get("input_size")
    width = data.get("input_width", size)
    height = data.get("input_height", size)
    for value in (size, width, height):
        if type(value) is not int or not 32 <= value <= 2048 or value % 32:
            raise ValueError("Dimensiones NCNN deben ser múltiplos de 32 entre 32 y 2048.")
    if size != max(width, height):
        raise ValueError("input_size debe coincidir con max(input_width, input_height).")
    return width, height


def load_manifest(directory):
    directory = Path(directory).expanduser().resolve()
    data = json.loads((directory / "manifest.json").read_text())
    if data.get("version") != 1 or data.get("format") != "yolov8-decoded-ncnn":
        raise ValueError("Manifest NCNN no compatible; exporte con ncnn_tools.py.")
    manifest_dimensions(data)
    if data.get("names") != ["knife", "pistol"] or data.get("precision") not in {"fp32", "fp16", "int8"}:
        raise ValueError("Manifest debe declarar knife/pistol y precisión conocida.")
    for key in ("param", "bin"):
        name = data.get(key)
        if not isinstance(name, str) or Path(name).name != name or name in {"", ".", ".."}:
            raise ValueError("Los archivos del manifest deben estar en el directorio del modelo.")
        path = directory / name
        if not path.is_file() or digest(path) != data.get("sha256", {}).get(key):
            raise ValueError(f"Archivo NCNN ausente o hash incorrecto: {name}")
    for key in ("input_blob", "output_blob"):
        if not isinstance(data.get(key), str) or not data[key] or "\0" in data[key]:
            raise ValueError("Nombre de blob NCNN inválido.")
    return directory, data


def preprocess(frame, size):
    """Ultralytics-compatible fixed square or rectangular letterbox, RGB CHW [0,1]."""
    import cv2
    import numpy as np
    if isinstance(size, (tuple, list)):
        if len(size) != 2:
            raise ValueError("Tamaño objetivo debe ser entero o (width, height).")
        target_w, target_h = int(size[0]), int(size[1])
    else:
        target_w = target_h = int(size)
    if frame.ndim != 3 or frame.shape[2] != 3 or frame.dtype != np.uint8:
        raise ValueError("Se requiere imagen BGR uint8 H×W×3.")
    height, width = frame.shape[:2]
    if not height or not width:
        raise ValueError("Imagen vacía.")
    gain = min(target_h / height, target_w / width)
    resized_w, resized_h = round(width * gain), round(height * gain)
    left = round((target_w - resized_w) / 2 - 0.1)
    top = round((target_h - resized_h) / 2 - 0.1)
    image = cv2.resize(frame, (resized_w, resized_h), interpolation=cv2.INTER_LINEAR)
    image = cv2.copyMakeBorder(image, top, target_h - resized_h - top,
                              left, target_w - resized_w - left, cv2.BORDER_CONSTANT, value=(114, 114, 114))
    tensor = np.ascontiguousarray(image[:, :, ::-1].transpose(2, 0, 1), dtype=np.float32)
    tensor *= 1 / 255
    return tensor, (gain, left, top, width, height)


def postprocess(raw, transform, confidence, iou=0.7, max_det=300):
    """Decode already-decoded YOLOv8 outputs and apply class-aware native NMS."""
    import cv2
    import numpy as np
    if raw.ndim != 2 or raw.shape[0] != 6 or not np.isfinite(raw).all():
        raise ValueError("Salida YOLOv8 inválida; se esperaba [6,N] finita.")
    gain, left, top, width, height = transform
    labels = raw[4:].argmax(axis=0)
    scores = raw[4:].max(axis=0)
    selected = np.flatnonzero((scores >= confidence) & (raw[2] > 0) & (raw[3] > 0))
    if not selected.size:
        return []
    coords = raw[:4, selected].T.copy()
    coords[:, :2] -= coords[:, 2:] / 2
    detections = []
    for class_id, label in enumerate(("knife", "pistol")):
        local = np.flatnonzero(labels[selected] == class_id)
        if not local.size:
            continue
        keep = cv2.dnn.NMSBoxes(coords[local].tolist(), scores[selected[local]].tolist(), confidence, iou)
        for item in np.asarray(keep).reshape(-1):
            index = local[int(item)]
            x, y, w, h = coords[index]
            box = [float(np.clip((x-left)/gain, 0, width)), float(np.clip((y-top)/gain, 0, height)),
                   float(np.clip((x+w-left)/gain, 0, width)), float(np.clip((y+h-top)/gain, 0, height))]
            if box[2] > box[0] and box[3] > box[1]:
                detections.append({"class_id": class_id, "label": label,
                                   "confidence": round(float(scores[selected[index]]), 4), "xyxy": box})
    return sorted(detections, key=lambda d: d["confidence"], reverse=True)[:max_det]


class NativeRuntime:
    """One ncnn context; C++ exceptions are returned as errors across the ABI."""
    def __init__(self, directory, library, threads=1):
        import numpy as np
        self.directory, self.manifest = load_manifest(directory)
        self.handle = None
        self.lib = ct.CDLL(str(Path(library).expanduser().resolve()))
        self.lib.lc_ncnn_abi.restype = ct.c_int
        if self.lib.lc_ncnn_abi() != 1:
            raise ValueError("ABI NCNN incompatible.")
        self.lib.lc_ncnn_error.restype = ct.c_char_p
        self.lib.lc_ncnn_target.restype = ct.c_char_p
        self.lib.lc_ncnn_create.argtypes = [ct.c_char_p] * 4 + [ct.c_int] * 3
        self.lib.lc_ncnn_create.restype = ct.c_void_p
        self.lib.lc_ncnn_destroy.argtypes = [ct.c_void_p]
        self.lib.lc_ncnn_destroy.restype = None
        self.lib.lc_ncnn_infer.argtypes = [ct.c_void_p, ct.POINTER(ct.c_float), ct.c_int,
                                          ct.POINTER(ct.c_float), ct.c_int, ct.POINTER(ct.c_int), ct.POINTER(ct.c_int)]
        self.lib.lc_ncnn_infer.restype = ct.c_int
        m = self.manifest
        self.width, self.height = manifest_dimensions(m)
        self.size = m["input_size"]
        if hasattr(self.lib, "lc_ncnn_create_rect"):
            self.lib.lc_ncnn_create_rect.argtypes = [ct.c_char_p] * 4 + [ct.c_int] * 4
            self.lib.lc_ncnn_create_rect.restype = ct.c_void_p
            self.handle = self.lib.lc_ncnn_create_rect(
                str(self.directory / m["param"]).encode(), str(self.directory / m["bin"]).encode(),
                m["input_blob"].encode(), m["output_blob"].encode(),
                self.width, self.height, max(1, threads), int(m["precision"] == "fp16"))
        else:
            if self.width != self.height:
                raise ValueError("La biblioteca nativa cargada no soporta entrada rectangular.")
            self.handle = self.lib.lc_ncnn_create(str(self.directory / m["param"]).encode(),
                str(self.directory / m["bin"]).encode(), m["input_blob"].encode(), m["output_blob"].encode(),
                self.size, max(1, threads), int(m["precision"] == "fp16"))
        if not self.handle:
            raise RuntimeError(self.lib.lc_ncnn_error().decode(errors="replace"))
        anchors = sum((self.width // stride) * (self.height // stride) for stride in (8, 16, 32))
        self.output = np.empty((6, anchors), dtype=np.float32)

    def infer(self, tensor):
        import numpy as np
        if tensor.shape != (3, self.height, self.width) or tensor.dtype != np.float32 or not tensor.flags.c_contiguous:
            raise ValueError("Tensor debe ser CHW float32 contiguo del tamaño exportado.")
        if not self.handle:
            raise RuntimeError("Runtime NCNN cerrado.")
        w, h = ct.c_int(), ct.c_int()
        status = self.lib.lc_ncnn_infer(self.handle, tensor.ctypes.data_as(ct.POINTER(ct.c_float)), tensor.size,
            self.output.ctypes.data_as(ct.POINTER(ct.c_float)), self.output.size, ct.byref(w), ct.byref(h))
        if status:
            raise RuntimeError(self.lib.lc_ncnn_error().decode(errors="replace"))
        if (h.value, w.value) != self.output.shape:
            raise RuntimeError("Número de anclas distinto del manifest/exportación fija.")
        return self.output

    def close(self):
        if getattr(self, "handle", None):
            self.lib.lc_ncnn_destroy(self.handle)
            self.handle = None

    def __del__(self):
        self.close()


def probe_report(directory, library, timeout=120):
    """Return a structured child result, including signals; parent imports no NumPy."""
    command = [sys.executable, str(Path(__file__).with_name("ncnn_tools.py")),
        "probe", "--worker", "--model-dir", str(Path(directory).expanduser().resolve()),
        "--library", str(Path(library).expanduser().resolve())]
    try:
        result = subprocess.run(command, capture_output=True, text=True, timeout=timeout, check=False)
    except subprocess.TimeoutExpired as exc:
        return {"ok": False, "exit_code": None, "signal": None, "error": "Timeout en prueba nativa.",
                "stderr_tail": (exc.stderr or "")[-1500:] if isinstance(exc.stderr, str) else ""}
    report = {"ok": False, "exit_code": result.returncode, "signal": None,
              "stderr_tail": result.stderr[-1500:], "stdout_tail": result.stdout[-1500:]}
    if result.returncode < 0:
        try:
            report["signal"] = signal.Signals(-result.returncode).name
        except ValueError:
            report["signal"] = f"signal_{-result.returncode}"
        report["error"] = "El proceso hijo terminó por señal; la causa ISA/kernel/biblioteca aún no está confirmada."
        return report
    if result.returncode:
        report["error"] = "Falló la carga/inferencia nativa; no se habilita backend."
        return report
    try:
        native = json.loads(result.stdout)
        if not isinstance(native, dict) or native.get("ok") is not True:
            raise ValueError("Respuesta sin ok=true.")
        report.update(native)
    except (ValueError, TypeError) as exc:
        report["error"] = f"Respuesta de prueba inválida: {exc}"
    return report


def probe(directory, library, timeout=120):
    """Raise an actionable error for Flask; a failed native child never enables it."""
    report = probe_report(directory, library, timeout)
    if not report["ok"]:
        raise RuntimeError("Prueba NCNN falló: " + json.dumps(report, ensure_ascii=False))
    return report


class NativeDetector:
    def __init__(self, settings, annotator):
        self.settings, self.annotator = settings, annotator
        self.runtime = None

    def initialize(self):
        directory = os.environ.get("NCNN_MODEL_DIR", "")
        library = os.environ.get("NCNN_LIBRARY", "")
        if not directory or not library:
            raise ValueError("Backend ncnn requiere NCNN_MODEL_DIR y NCNN_LIBRARY locales.")
        directory, manifest = load_manifest(directory)
        if self.settings.image_size != manifest["input_size"]:
            raise ValueError("image_size guardado debe coincidir con input_size del manifest NCNN.")
        probe(directory, library)
        self.runtime = NativeRuntime(directory, library, self.settings.inference_threads or 1)
        w, h = manifest_dimensions(manifest)
        self.description = {"name": "ncnn", "target": self.runtime.lib.lc_ncnn_target().decode(),
                            "precision": manifest["precision"], "input_size": manifest["input_size"],
                            "input_width": w, "input_height": h}

    def predict(self, frame):
        if self.runtime is None:
            raise RuntimeError("NCNN no inicializado.")
        tensor, transform = preprocess(frame, (self.runtime.width, self.runtime.height))
        detections = postprocess(self.runtime.infer(tensor), transform, self.settings.confidence)
        return self.annotator(frame, detections), detections
