"""One background capture/inference owner, independent of HTTP consumers."""
import threading
import time
import uuid
import json
from collections import deque
from datetime import datetime, timezone
from inference import Detector


class Events:
    def __init__(self, limit=100):
        self.lock, self.items = threading.Condition(), deque(maxlen=limit)
        self.epoch, self.sequence, self.closed = uuid.uuid4().hex, 0, False

    def add(self, kind, message, **details):
        with self.lock:
            if self.closed:
                return
            self.sequence += 1
            item = {"time": datetime.now(timezone.utc).isoformat(), "kind": kind,
                    "message": message, **details, "id": f"{self.epoch}:{self.sequence}", "sequence": self.sequence}
            self.items.append(item)
            self.lock.notify_all()
            return item

    def snapshot(self):
        with self.lock:
            return list(reversed(self.items))

    def clear(self):
        with self.lock:
            self.items.clear()
            self.lock.notify_all()

    def close(self):
        with self.lock:
            self.closed = True
            self.lock.notify_all()

    def stream(self, last_event_id=None, heartbeat=15.0):
        """Subscribe eagerly: events arriving before the first yield cannot be lost.

        First connection starts at the current cursor, with no history replay.
        Reconnect backfill is tagged so it never triggers a delayed audible alarm.
        No producer lock is held during a yield or network write.
        """
        with self.lock:
            attached = self.sequence
            cursor, reset = attached, False
            if last_event_id:
                try:
                    epoch, number = last_event_id.rsplit(":", 1)
                    requested = int(number)
                    oldest = self.items[0]["sequence"] if self.items else attached + 1
                    if epoch != self.epoch or not oldest - 1 <= requested <= attached:
                        raise ValueError()
                    cursor = requested
                except (ValueError, AttributeError):
                    reset = True
            ready = {"cursor": f"{self.epoch}:{cursor}", "reset": reset}

        def packet(kind, data, identifier=None):
            return (f"id: {identifier}\n" if identifier else "") + f"event: {kind}\ndata: {json.dumps(data, ensure_ascii=False)}\n\n"

        def generate():
            nonlocal cursor
            yield packet("ready", ready, ready["cursor"])
            while True:
                with self.lock:
                    self.lock.wait_for(lambda: self.closed or self.sequence > cursor, timeout=heartbeat)
                    if self.closed:
                        return
                    oldest = self.items[0]["sequence"] if self.items else self.sequence + 1
                    gap = cursor < oldest - 1
                    if gap:
                        cursor = self.sequence
                        batch = []
                    else:
                        batch = [dict(item, replayed=item["sequence"] <= attached) for item in self.items if item["sequence"] > cursor]
                if gap:
                    yield packet("resync", {"reason": "buffer_gap"}, f"{self.epoch}:{cursor}")
                elif batch:
                    for item in batch:
                        cursor = item["sequence"]
                        yield packet("signal", item, item["id"])
                else:
                    yield ": keepalive\n\n"
        return generate()


class Source:
    def __init__(self, settings):
        self.settings, self.capture = settings, None

    def open(self):
        import cv2
        self.close()
        if self.settings.inference_threads:
            cv2.setNumThreads(self.settings.inference_threads)
        backend = cv2.CAP_V4L2 if self.settings.source_kind == "camera" else cv2.CAP_ANY
        self.capture = cv2.VideoCapture(self.settings.resolved_source(), backend)
        if not self.capture.isOpened():
            self.close()
            raise RuntimeError(f"No se pudo abrir la fuente: {self.settings.source}")
        try:
            if self.settings.source_kind == "camera":
                self.capture.set(cv2.CAP_PROP_FRAME_WIDTH, self.settings.width)
                self.capture.set(cv2.CAP_PROP_FRAME_HEIGHT, self.settings.height)
                self.capture.set(cv2.CAP_PROP_FPS, self.settings.fps)
                self.capture.set(cv2.CAP_PROP_BUFFERSIZE, 1)
        except Exception:
            self.close()
            raise

    def read(self):
        return self.capture.read()

    def close(self):
        if self.capture is not None:
            self.capture.release()
            self.capture = None


def encode(frame, quality):
    import cv2
    success, buffer = cv2.imencode(".jpg", frame, [cv2.IMWRITE_JPEG_QUALITY, quality])
    if not success:
        raise RuntimeError("No se pudo codificar JPEG.")
    return buffer.tobytes()


class Pipeline:
    def __init__(self, settings, events=None, source_factory=Source, detector_factory=Detector, encoder=encode):
        self.settings = settings
        self.events = events if events is not None else Events()
        self.source_factory, self.detector_factory, self.encoder = source_factory, detector_factory, encoder
        self.condition, self.stop_event = threading.Condition(), threading.Event()
        self.thread, self.state, self.error = None, "stopped", None
        self.runtime_id, self.source_status = uuid.uuid4().hex, "closed"
        self.jpeg, self.sequence, self.detections = None, 0, []
        self.metrics = {"fps": 0.0, "processing_ms": 0.0, "latency_ms": 0.0, "frames_processed": 0}
        self.dimensions, self.last_frame_at = None, None
        self.backend_info = {"name": "pending"}
        self.manual_session = None
        if self.settings.detection_mode == "manual":
            from manual_pipeline import ManualSession
            self.manual_session = ManualSession(self)

    def start(self):
        with self.condition:
            if self.thread is not None:
                return
            self.state = "starting"
            self.thread = threading.Thread(target=self._run, name="vision-worker", daemon=True)
            self.thread.start()

    def stop(self, timeout=5.0):
        started = time.monotonic()
        self.stop_event.set()
        if self.manual_session is not None:
            self.manual_session.cancel()
        with self.condition:
            self.condition.notify_all()
        if self.thread is not None:
            self.thread.join(timeout)
            capture_stopped = not self.thread.is_alive()
        else:
            capture_stopped = True
        job_stopped = self.manual_session.join(timeout-(time.monotonic()-started)) if self.manual_session else True
        return capture_stopped and job_stopped

    def status(self):
        with self.condition:
            return {"state": self.state, "last_error": self.error, "sequence": self.sequence,
                "runtime_id": self.runtime_id, "worker_alive": bool(self.thread and self.thread.is_alive()),
                "source_status": self.source_status, "backend": dict(self.backend_info),
                "detections": list(self.detections), "metrics": dict(self.metrics),
                "detection_mode": self.settings.detection_mode,
                "manual": self.manual_session.status() if self.manual_session else None,
                "dimensions": self.dimensions, "last_frame_at": self.last_frame_at,
                "source": {"kind": self.settings.source_kind, "value": self.settings.source}}

    def wait_frame(self, after, timeout=1):
        with self.condition:
            self.condition.wait_for(lambda: self.sequence > after or self.state in {"error", "completed", "stopped"}
                                    or self.stop_event.is_set(), timeout)
            if self.sequence > after and self.jpeg is not None:
                return self.sequence, self.jpeg
            return None

    def _state(self, state, error=None):
        with self.condition:
            changed = self.state != state or self.error != error
            self.state, self.error = state, error
            if state in {"reconnecting", "error", "stopped"}:
                self.detections = []
            self.condition.notify_all()
        if changed:
            self.events.add("runtime_state", "Estado del procesamiento: " + state,
                            state=state, error=error, runtime_id=self.runtime_id)

    def request_detection(self):
        if self.manual_session is None:
            raise RuntimeError("Seleccione modo manual antes de solicitar una captura.")
        return self.manual_session.request()

    def detection_result(self, job_id):
        return self.manual_session.result(job_id) if self.manual_session else None

    def _run(self):
        if self.manual_session is not None:
            return self.manual_session.run()
        source = None
        try:
            detector = self.detector_factory(self.settings)
            detector.initialize()
            with self.condition:
                self.backend_info = dict(getattr(detector, "backend_info", {"name": "custom"}))
            source = self.source_factory(self.settings)
            opened, backoff, previous = False, 0.25, None
            last_classes = frozenset()
            reported_error = None
            while not self.stop_event.is_set():
                started = time.monotonic()
                if not opened:
                    with self.condition:
                        self.source_status = "connecting"
                    try:
                        source.open()
                        opened = True
                        with self.condition:
                            self.source_status = "online"
                    except Exception as exc:
                        with self.condition:
                            self.source_status = "offline"
                        if self.settings.source_kind == "video":
                            raise
                        self._state("reconnecting", str(exc))
                        if str(exc) != reported_error:
                            self.events.add("source_error", str(exc))
                            reported_error = str(exc)
                        if self.stop_event.wait(backoff):
                            break
                        backoff = min(5.0, backoff * 2)
                        continue
                try:
                    success, frame = source.read()
                except Exception as exc:
                    if self.settings.source_kind == "video":
                        raise
                    success, frame = False, None
                    self.events.add("source_error", str(exc))
                if not success or frame is None:
                    last_classes = frozenset()
                    if self.settings.source_kind == "video":
                        if self.settings.loop_video and previous is not None:
                            source.close()
                            opened, previous = False, None
                            continue
                        if previous is None:
                            raise RuntimeError("El vídeo no contiene fotogramas decodificables.")
                        self._state("completed")
                        self.events.add("video_end", "Fin del vídeo local.")
                        return
                    self._state("reconnecting", "La cámara no entrega fotogramas.")
                    with self.condition:
                        self.source_status = "offline"
                    source.close()
                    opened = False
                    if self.stop_event.wait(backoff):
                        break
                    backoff = min(5.0, backoff * 2)
                    continue
                backoff = 0.25
                inference_start = time.monotonic()
                annotated, detections = detector.predict(frame)
                processing_ms = (time.monotonic() - inference_start) * 1000
                classes = frozenset(item["label"] for item in detections)
                if classes != last_classes:
                    self.events.add("detection" if classes else "detection_clear",
                                    "Cambio de clases detectadas." if classes else "Sin detecciones en la fuente.",
                                    detections=detections, classes=sorted(classes), runtime_id=self.runtime_id,
                                    frame_sequence=self.sequence + 1, source=self.settings.source)
                    last_classes = classes
                jpeg = self.encoder(annotated, self.settings.jpeg_quality)
                completed = time.monotonic()
                with self.condition:
                    self.jpeg, self.detections = jpeg, detections
                    self.sequence += 1
                    self.last_frame_at = datetime.now(timezone.utc).isoformat()
                    shape = getattr(frame, "shape", None)
                    self.dimensions = {"width": int(shape[1]), "height": int(shape[0])} if shape is not None else None
                    self.metrics = {"fps": round(1 / (completed - previous), 2) if previous is not None and completed > previous else 0.0,
                        "processing_ms": round(processing_ms, 2), "latency_ms": round((completed - inference_start) * 1000, 2),
                        "frames_processed": self.sequence}
                    self.state, self.error = "running", None
                    self.condition.notify_all()
                previous = completed
                self.stop_event.wait(max(0, 1 / self.settings.fps - (time.monotonic() - started)))
        except Exception as exc:
            self._state("error", str(exc))
            self.events.add("error", str(exc))
        finally:
            if source is not None:
                try:
                    source.close()
                except Exception as exc:
                    self.events.add("error", f"Error cerrando fuente: {exc}")
            if self.stop_event.is_set():
                self._state("stopped")
            with self.condition:
                self.source_status = "closed"
