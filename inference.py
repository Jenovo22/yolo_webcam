"""Local YOLO adapter; never downloads a model or fabricates detections."""
import os
from config import Settings


def annotate(frame, detections):
    """Draw only validated boxes with native OpenCV; no generic plotting stack."""
    if not detections:
        return frame
    import cv2
    image = frame.copy()
    height, width = image.shape[:2]
    for detection in detections:
        x1, y1, x2, y2 = detection["xyxy"]
        left, top = max(0, min(width - 1, int(x1))), max(0, min(height - 1, int(y1)))
        right, bottom = max(0, min(width - 1, int(x2))), max(0, min(height - 1, int(y2)))
        color = (0, 70, 255) if detection["label"] == "pistol" else (0, 190, 255)
        cv2.rectangle(image, (left, top), (right, bottom), color, 2)
        text = f'{detection["label"]} {detection["confidence"]:.0%}'
        cv2.putText(image, text, (left, max(12, top - 5)), cv2.FONT_HERSHEY_SIMPLEX,
                    0.45, color, 1, cv2.LINE_8)
    return image


class Detector:
    def __init__(self, settings: Settings, loader=None, annotator=annotate, device=None):
        self.settings, self.loader = settings, loader
        self.annotator = annotator
        self.device = device
        self.model = None
        self.native = None
        self.backend_info = {"name": "torch"}

    def initialize(self):
        backend = os.environ.get("LINUX_CAM_BACKEND", "torch")
        if backend not in {"torch", "ncnn"}:
            raise ValueError("LINUX_CAM_BACKEND debe ser torch o ncnn.")
        if backend == "ncnn" and self.loader is None:
            from ncnn_backend import NativeDetector
            self.native = NativeDetector(self.settings, self.annotator)
            self.native.initialize()
            self.backend_info = self.native.description
            return
        path = self.settings.resolved_model()
        if not path.is_file():
            raise FileNotFoundError(f"No existe el modelo: {path}")
        loader = self.loader
        if loader is None:
            if self.settings.inference_threads:
                import torch
                torch.set_num_threads(self.settings.inference_threads)
            from ultralytics import YOLO
            loader = YOLO
        self.model = loader(str(path))
        names = self.model.names
        self.names = dict(enumerate(names)) if isinstance(names, list) else names
        self.class_ids = [int(i) for i, label in self.names.items() if str(label).lower() in {"knife", "pistol"}]
        if {str(self.names[i]).lower() for i in self.class_ids} != {"knife", "pistol"}:
            raise ValueError("El modelo debe declarar las clases knife y pistol.")

    def predict(self, frame):
        if self.native is not None:
            return self.native.predict(frame)
        if self.model is None:
            raise RuntimeError("Detector no inicializado.")
        options = {"device": self.device} if self.device is not None else {}
        results = self.model.predict(source=frame, conf=self.settings.confidence,
            imgsz=self.settings.image_size, classes=self.class_ids, verbose=False, **options)
        if not results:
            raise RuntimeError("YOLO no entregó resultado para el fotograma.")
        result = results[0]
        detections = []
        if result.boxes is not None:
            for box in result.boxes:
                class_id = int(box.cls[0])
                label = str(self.names.get(class_id, "")).lower()
                confidence = float(box.conf[0])
                if label in {"knife", "pistol"} and confidence >= self.settings.confidence:
                    detections.append({"class_id": class_id, "label": label,
                        "confidence": round(confidence, 4), "xyxy": [float(v) for v in box.xyxy[0]]})
        return self.annotator(frame, detections), detections
