"""Setup, autonomous runtime, bounded events and application factory reset."""
import atexit
import ipaddress
import os
import secrets
import threading
import time
from contextlib import contextmanager
from dataclasses import asdict
from pathlib import Path
from config import BASE_DIR, ConfigStore, Settings
from monitoring import Monitor
from pipeline import Events, Pipeline
from cameras import enumerate_cameras, probe_camera


def loopback(host):
    if host == "localhost":
        return True
    try:
        return ipaddress.ip_address(host).is_loopback
    except ValueError:
        return False


class Controller:
    def __init__(self, store, pipeline_factory=Pipeline, probe_runner=None):
        self.store, self.pipeline_factory = store, pipeline_factory
        self.lock, self.events, self.monitor = threading.RLock(), Events(100), Monitor()
        self.runtime = None
        self.operation_lock = threading.Lock()
        self.activity, self.last_camera_test = None, None
        self.last_probe_at = float("-inf")
        self.probe_runner = probe_runner or probe_camera
        self.shutting_down = False
        self.configured, self.settings = store.load()
        if self.configured:
            self._start()

    def _start(self):
        self.runtime = self.pipeline_factory(self.settings, events=self.events)
        self.runtime.start()

    def _stop(self):
        if self.runtime is not None and not self.runtime.stop():
            raise RuntimeError("La fuente no se detuvo; reinicie el servicio antes de reconfigurar.")
        self.runtime = None

    @contextmanager
    def operation(self):
        if not self.operation_lock.acquire(blocking=False):
            raise RuntimeError("Hay una operación de cámara/configuración en curso. Espere y reintente.")
        try:
            if self.shutting_down:
                raise RuntimeError("La aplicación está cerrando; no se admiten nuevas operaciones.")
            yield
        finally:
            self.operation_lock.release()

    def configure(self, values):
        settings = Settings.parse(values)
        if not settings.resolved_model().is_file():
            raise ValueError("No existe el archivo local del modelo.")
        if settings.source_kind == "video" and not Path(settings.resolved_source()).is_file():
            raise ValueError("No existe el archivo de vídeo local.")
        with self.operation(), self.lock:
            self._stop()
            try:
                self.store.save(settings)
            except Exception:
                if self.configured:
                    self._start()
                raise
            self.configured, self.settings = True, settings
            self.events.add("configuration", "Configuración guardada; iniciando procesamiento.")
            self._start()

    def reset(self):
        with self.operation(), self.lock:
            self._stop()
            try:
                self.store.reset()
            except Exception:
                if self.configured:
                    self._start()
                raise
            self.configured, self.settings = self.store.load()
            self.events.clear()
            self.events.add("factory_reset", "Configuración restaurada. Complete el bring-up.")

    def test_camera(self, values):
        if not isinstance(values, dict) or set(values) - {"source", "width", "height"} or "source" not in values:
            raise ValueError("Indique source y opcionalmente width/height.")
        selected = Settings.parse({"source": values["source"], "width": values.get("width", 640),
                                   "height": values.get("height", 480)})
        with self.operation():
            if time.monotonic() - self.last_probe_at < 2.0:
                raise RuntimeError("Espere dos segundos antes de repetir la prueba de cámara.")
            self.last_probe_at = time.monotonic()
            with self.lock:
                # A probe never overlaps a live V4L2 owner. A failed stop aborts it.
                was_configured = self.configured
                self._stop()
                self.activity = "testing_camera"
            result = None
            restore_error = None
            try:
                result = self.probe_runner(selected.source, selected.width, selected.height)
            except Exception as exc:
                result = {"ok": False, "device": selected.source, "name": selected.source,
                          "state": "error", "resolution": None, "error": str(exc)[:500]}
            finally:
                with self.lock:
                    if was_configured and not self.shutting_down:
                        try:
                            self._start()
                        except Exception as exc:
                            restore_error = str(exc)[:500]
                    elif was_configured:
                        restore_error = "La aplicación está cerrando; no se reinicia el worker."
                    self.activity = None
            result["runtime_restored"] = bool(was_configured and restore_error is None)
            result["restore_error"] = restore_error
            result["selection_saved"] = False
            with self.lock:
                self.last_camera_test = result
                self.events.add("camera_test", "Prueba de cámara finalizada; selección no guardada.",
                                device=result.get("device"), ok=result.get("ok"), restore_error=restore_error)
            return result

    def detect(self, values):
        if values != {}:
            raise ValueError("La solicitud de captura debe ser un objeto vacío.")
        with self.operation(), self.lock:
            if self.runtime is None:
                raise RuntimeError("Complete la configuración antes de detectar.")
            return self.runtime.request_detection()

    def detection_result(self, job_id):
        with self.lock:
            return self.runtime.detection_result(job_id) if self.runtime is not None else None

    def status(self):
        with self.lock:
            state = self.runtime.status() if self.runtime is not None else {"state": "needs_setup", "detections": [],
                "metrics": {"frames_processed": 0}, "last_error": None}
            if self.activity:
                state = {**state, "state": self.activity, "worker_alive": False, "source_status": "testing"}
            payload = {**state, "configured": self.configured, "settings": asdict(self.settings),
                       "events": self.events.snapshot(), "camera_test": self.last_camera_test}
        payload["instrumentation"] = self.monitor.snapshot()
        return payload

    def stop(self):
        with self.lock:
            self.shutting_down = True
            self.events.close()
            self._stop()


def create_app(store=None, pipeline_factory=Pipeline, host=None, probe_runner=None):
    from flask import Flask, Response, abort, jsonify, render_template, request, send_file
    bind = host or os.environ.get("HOST", "127.0.0.1")
    local = loopback(bind)
    username, password = os.environ.get("DASHBOARD_USERNAME", ""), os.environ.get("DASHBOARD_PASSWORD", "")
    if not local and (not username.strip() or not password.strip() or any(c in username for c in ":\r\n")):
        raise ValueError("HOST externo requiere credenciales; configure primero en loopback.")
    controller = Controller(store or ConfigStore(), pipeline_factory, probe_runner)
    app = Flask(__name__)
    app.config["MAX_CONTENT_LENGTH"] = 16384
    app.config["SSE_HEARTBEAT"] = 15.0
    app.extensions["controller"] = controller
    token = secrets.token_urlsafe(32)
    atexit.register(controller.stop)

    @app.before_request
    def protect():
        from urllib.parse import urlsplit
        if local and not loopback(urlsplit("http://" + request.host).hostname or ""):
            return jsonify(error="Host local inválido."), 403
        if not local:
            auth = request.authorization
            if not (auth and (auth.type or "").lower() == "basic" and
                    secrets.compare_digest((auth.username or "").encode(), username.encode()) and
                    secrets.compare_digest((auth.password or "").encode(), password.encode())):
                return Response("Autenticación requerida.", 401, {"WWW-Authenticate": 'Basic realm="Linux Cam"'})
        if request.method != "GET":
            if not local or not loopback(request.remote_addr or ""):
                return jsonify(error="Configuración y reset solo desde loopback."), 403
            if not secrets.compare_digest(request.headers.get("X-Setup-Token", ""), token):
                return jsonify(error="Token inválido; recargue la página."), 403
            if not request.is_json:
                return jsonify(error="Se requiere JSON."), 415

    @app.after_request
    def headers(response):
        response.headers["Cache-Control"] = "no-store"
        response.headers["X-Content-Type-Options"] = "nosniff"
        response.headers["Content-Security-Policy"] = "frame-ancestors 'none'"
        return response

    @app.get("/")
    def dashboard():
        return render_template("index.html", setup_token=token if local else "", local_setup=local)

    @app.get("/project")
    def project():
        from project_catalog import snapshot
        return render_template("project.html", project=snapshot())

    # Fixed routes, closed allowlist: no URL path or query selects a filesystem file.
    document_files = {
        "index": "README.md", "manual": "user_manual.md", "requirements": "requirements.md",
        "verification": "verification_matrix.md", "system": "system_description.md",
        "architecture": "architecture.md", "team": "team_contributions.md", "ai": "ai_usage.md",
        "history": "history/documentacion-inicial.md",
    }
    def serve_document(relative):
        root = (BASE_DIR / "docs").resolve()
        path = (root / relative).resolve()
        if request.args or not root.is_relative_to(BASE_DIR.resolve()) or not path.is_relative_to(root) or path.suffix != ".md" or not path.is_file():
            abort(404)
        return send_file(path, mimetype="text/plain", as_attachment=False, download_name=path.name)

    for document_key, relative_file in document_files.items():
        app.add_url_rule("/documents/" + document_key, endpoint="doc_" + document_key,
                         view_func=lambda relative=relative_file: serve_document(relative), methods=["GET"])

    @app.get("/status")
    def status():
        return jsonify(controller.status())

    @app.get("/events")
    def event_stream():
        # Subscription captures its cursor now, not on the first generator read.
        stream = controller.events.stream(request.headers.get("Last-Event-ID"),
                                          heartbeat=app.config["SSE_HEARTBEAT"])
        return Response(stream, mimetype="text/event-stream", headers={"X-Accel-Buffering": "no"})

    @app.get("/cameras")
    def cameras():
        return jsonify(cameras=enumerate_cameras(), opens_devices=False)

    @app.post("/camera-test")
    def camera_test():
        try:
            result = controller.test_camera(request.get_json())
            return jsonify(result), 409 if result["restore_error"] else 200 if result["ok"] else 422
        except (ValueError, TypeError) as exc:
            return jsonify(error=str(exc)), 400
        except (RuntimeError, OSError) as exc:
            return jsonify(error=str(exc)), 409

    @app.post("/detect")
    def detect():
        try:
            return jsonify(controller.detect(request.get_json())), 202
        except (ValueError, TypeError) as exc:
            return jsonify(error=str(exc)), 400
        except (RuntimeError, OSError) as exc:
            return jsonify(error=str(exc)), 409

    @app.get("/detection-result.jpg")
    def detection_result():
        if set(request.args) != {"id"}:
            abort(404)
        jpeg = controller.detection_result(request.args["id"])
        if jpeg is None:
            abort(404)
        return Response(jpeg, mimetype="image/jpeg")

    @app.post("/configure")
    def configure():
        try:
            controller.configure(request.get_json())
            return jsonify(ok=True)
        except (ValueError, TypeError) as exc:
            return jsonify(error=str(exc)), 400
        except (RuntimeError, OSError) as exc:
            return jsonify(error=str(exc)), 409

    @app.post("/factory-reset")
    def factory_reset():
        if request.get_json() != {"confirm": "RESET"}:
            return jsonify(error="Confirmación RESET requerida."), 400
        try:
            controller.reset()
            return jsonify(ok=True)
        except (RuntimeError, OSError) as exc:
            return jsonify(error=str(exc)), 409

    @app.get("/video_feed")
    def video_feed():
        with controller.lock:
            runtime = controller.runtime
        if runtime is None:
            return jsonify(error="Complete la configuración inicial."), 409

        def frames():
            sequence = 0
            while True:
                published = runtime.wait_frame(sequence)
                if published is not None:
                    sequence, jpeg = published
                    yield b"--frame\r\nContent-Type: image/jpeg\r\n\r\n" + jpeg + b"\r\n"
                if runtime.status()["state"] in {"error", "completed", "stopped"}:
                    return
                if getattr(runtime, "stop_event", None) is not None and runtime.stop_event.is_set():
                    return
        return Response(frames(), mimetype="multipart/x-mixed-replace; boundary=frame")

    return app


if __name__ == "__main__":
    import signal
    host = os.environ.get("HOST", "127.0.0.1")
    app = create_app(host=host)

    def terminate(signum, frame):
        raise SystemExit(0)

    signal.signal(signal.SIGTERM, terminate)
    try:
        app.run(host=host, port=int(os.environ.get("PORT", "3001")), debug=False, threaded=True, use_reloader=False)
    finally:
        app.extensions["controller"].stop()
