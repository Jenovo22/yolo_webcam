"""Local YOLO adapter; never downloads a model or fabricates detections."""
from config import Settings


class Detector:
    def __init__(self, settings: Settings, loader=None):
        self.settings, self.loader = settings, loader
        self.model = None

    def initialize(self):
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
        if self.model is None:
            raise RuntimeError("Detector no inicializado.")
        results = self.model.predict(source=frame, conf=self.settings.confidence,
            imgsz=self.settings.image_size, classes=self.class_ids, verbose=False)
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
        return result.plot(), detections
