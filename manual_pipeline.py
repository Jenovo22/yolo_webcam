"""Single-owner clean preview with one explicitly requested snapshot inference job."""
from datetime import datetime, timezone
import threading
import time
import uuid


def utcnow():
    return datetime.now(timezone.utc).isoformat()


class ManualSession:
    def __init__(self, pipeline):
        self.pipeline = pipeline
        self.latest = None
        self.latest_at = None
        self.latest_mono = None
        self.detector = None
        self.job_thread = None
        self.result_jpeg = None
        self.job = {"state": "idle", "id": None, "detections": [], "error": None}

    def status(self):
        # Called under the parent condition; never exposes mutable result internals.
        return {**self.job, "detections": [dict(item) for item in self.job.get("detections", [])],
                "busy": bool(self.job_thread and self.job_thread.is_alive())}

    def request(self):
        p = self.pipeline
        with p.condition:
            if p.stop_event.is_set() or p.state != "running" or self.latest is None:
                raise RuntimeError("No hay un fotograma actual de la cámara para analizar.")
            if self.job_thread and self.job_thread.is_alive():
                raise RuntimeError("Ya hay una captura en análisis; no se encolan solicitudes.")
            if self.latest_mono is None or time.monotonic() - self.latest_mono > 10:
                raise RuntimeError("El último fotograma no es reciente; espere una imagen de la cámara.")
            snapshot = self.latest.copy()
            job_id = uuid.uuid4().hex
            self.result_jpeg = None
            self.job = {"state": "loading" if self.detector is None else "processing", "id": job_id,
                        "captured_at": self.latest_at, "requested_at": utcnow(), "completed_at": None,
                        "capture_sequence": p.sequence, "detections": [], "error": None,
                        "inference_ms": None, "total_ms": None, "model_load_ms": None,
                        "capture_age_ms": round((time.monotonic()-self.latest_mono)*1000,2)}
            p.detections = []
            self.job_thread = threading.Thread(target=self._analyze,
                args=(snapshot, job_id, time.monotonic()), name="manual-inference", daemon=True)
            self.job_thread.start()
            p.condition.notify_all()
            return self.status()

    def result(self, job_id):
        p = self.pipeline
        with p.condition:
            if self.job.get("id") != job_id or self.job.get("state") != "completed" or self.result_jpeg is None:
                return None
            return self.result_jpeg

    def cancel(self):
        p = self.pipeline
        with p.condition:
            self.latest = None
            self.result_jpeg = None
            self.job = {"state": "cancelled", "id": None, "detections": [], "error": None}
            p.detections = []
            p.condition.notify_all()

    def join(self, timeout):
        thread = self.job_thread
        if thread is not None:
            thread.join(max(0, timeout))
        return not (thread and thread.is_alive())

    def _analyze(self, snapshot, job_id, requested_mono):
        p = self.pipeline
        try:
            load_start = time.monotonic()
            if self.detector is None:
                detector = p.detector_factory(p.settings)
                detector.initialize()
                self.detector = detector
            load_ms = (time.monotonic()-load_start)*1000
            with p.condition:
                if p.stop_event.is_set() or self.job.get("id") != job_id:
                    return
                self.job["state"] = "processing"
                p.backend_info = dict(getattr(self.detector, "backend_info", {"name": "custom"}))
            started = time.monotonic()
            annotated, detections = self.detector.predict(snapshot)
            inference_ms = (time.monotonic()-started)*1000
            jpeg = p.encoder(annotated, p.settings.jpeg_quality)
            with p.condition:
                if p.stop_event.is_set() or self.job.get("id") != job_id:
                    return
                self.result_jpeg = jpeg
                self.job.update(state="completed", completed_at=utcnow(), detections=list(detections),
                    inference_ms=round(inference_ms,2), total_ms=round((time.monotonic()-requested_mono)*1000,2),
                    model_load_ms=round(load_ms,2))
                # These boxes belong exclusively to the snapshot, never the live preview.
                p.detections = []
                classes = sorted({item["label"] for item in detections})
                p.events.add("detection" if classes else "detection_clear",
                    "Resultado de captura manual." if classes else "Captura manual sin detecciones.",
                    detections=detections, classes=classes, runtime_id=p.runtime_id,
                    frame_sequence=self.job["capture_sequence"], source=p.settings.source,
                    detection_mode="manual", result_id=job_id, captured_at=self.job["captured_at"])
                p.condition.notify_all()
        except Exception as exc:
            # A bad/slow model never stops the clean camera preview.
            self.detector = None
            with p.condition:
                if p.stop_event.is_set() or self.job.get("id") != job_id:
                    return
                self.result_jpeg = None
                self.job.update(state="error", error=str(exc), detections=[], completed_at=utcnow(),
                                total_ms=round((time.monotonic()-requested_mono)*1000,2))
                p.events.add("manual_error", "Falló el análisis de la captura: " + str(exc),
                             runtime_id=p.runtime_id, result_id=job_id)
                p.condition.notify_all()

    def run(self):
        p = self.pipeline
        source = None
        opened, backoff, previous = False, .25, None
        try:
            source = p.source_factory(p.settings)
            while not p.stop_event.is_set():
                started = time.monotonic()
                if not opened:
                    with p.condition: p.source_status = "connecting"
                    try:
                        source.open()
                        opened = True
                        with p.condition: p.source_status = "online"
                    except Exception as exc:
                        if p.settings.source_kind == "video": raise
                        p._state("reconnecting", str(exc))
                        with p.condition: p.source_status = "offline"
                        if p.stop_event.wait(backoff): break
                        backoff = min(5,backoff*2)
                        continue
                try:
                    success, frame = source.read()
                except Exception:
                    if p.settings.source_kind == "video": raise
                    success, frame = False, None
                if not success or frame is None:
                    with p.condition:
                        self.latest = None
                        self.latest_mono = None
                    if p.settings.source_kind == "video":
                        if p.settings.loop_video and previous is not None:
                            source.close(); opened=False; previous=None
                            continue
                        if previous is None: raise RuntimeError("El vídeo no contiene fotogramas decodificables.")
                        p._state("completed")
                        return
                    p._state("reconnecting", "La cámara no entrega fotogramas.")
                    with p.condition: p.source_status = "offline"
                    source.close(); opened=False
                    if p.stop_event.wait(backoff): break
                    backoff=min(5,backoff*2)
                    continue
                captured_at, captured_mono = utcnow(), time.monotonic()
                jpeg = p.encoder(frame, p.settings.jpeg_quality)
                completed = time.monotonic()
                shape = getattr(frame,"shape",None)
                with p.condition:
                    if p.stop_event.is_set(): break
                    self.latest, self.latest_at, self.latest_mono = frame, captured_at, captured_mono
                    p.jpeg, p.detections = jpeg, []
                    p.sequence += 1
                    p.last_frame_at = captured_at
                    p.dimensions = {"width":int(shape[1]),"height":int(shape[0])} if shape is not None else None
                    p.metrics = {"fps":round(1/(completed-previous),2) if previous and completed>previous else 0,
                                 "processing_ms":0,"latency_ms":round((completed-captured_mono)*1000,2),
                                 "frames_processed":p.sequence}
                    p.state, p.error = "running", None
                    p.condition.notify_all()
                backoff=.25; previous=completed
                p.stop_event.wait(max(0,1/p.settings.fps-(time.monotonic()-started)))
        except Exception as exc:
            p._state("error", str(exc)); p.events.add("error",str(exc))
        finally:
            if source is not None:
                try: source.close()
                except Exception as exc: p.events.add("error",str(exc))
            if p.stop_event.is_set(): p._state("stopped")
            with p.condition:
                self.latest = None
                p.source_status = "closed"
                p.condition.notify_all()
