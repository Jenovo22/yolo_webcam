"""Product behavior without a camera, model runtime, network, or third-party libraries."""
import json
import os
import tempfile
import threading
import time
import unittest
from dataclasses import asdict, replace
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

from app import Controller
from config import ConfigStore, Settings
from inference import Detector
from monitoring import Monitor
from pipeline import Events, Pipeline


def eventually(predicate, timeout=2):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if predicate():
            return
        time.sleep(0.005)
    raise AssertionError("Condition did not become true")


class FakeDetector:
    def __init__(self, settings):
        pass

    def initialize(self):
        pass

    def predict(self, frame):
        return frame, []


class FakeSource:
    def __init__(self, settings):
        self.opens, self.reads, self.closed = 0, 0, False

    def open(self):
        self.opens += 1
        self.closed = False

    def read(self):
        self.reads += 1
        return True, "frame"

    def close(self):
        self.closed = True


class ProductTests(unittest.TestCase):
    def test_configuration_roundtrip_reset_preserves_external_assets(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            model = root / "best.pt"
            model.write_bytes(b"model")
            store = ConfigStore(root / "state")
            self.assertFalse(store.load()[0])
            settings = replace(Settings(), model_path=str(model), confidence=0.7)
            store.save(settings)
            self.assertEqual(store.load(), (True, settings))
            self.assertEqual(store.path.stat().st_mode & 0o777, 0o600)
            store.reset()
            self.assertFalse(store.load()[0])
            self.assertEqual(model.read_bytes(), b"model")

    def test_corrupt_configuration_is_not_silently_accepted(self):
        with tempfile.TemporaryDirectory() as directory:
            store = ConfigStore(Path(directory))
            store.path.write_text('{"version":1,"configured":true,"settings":{"confidence":NaN}}')
            with self.assertRaises(ValueError):
                store.load()

    def test_configuration_rejects_remote_and_invalid_values(self):
        for values in ({"source_kind": "video", "source": "https://example/video"},
                       {"source": "rtsp://camera"}, {"fps": True}, {"confidence": float("nan")},
                       {"model_path": "https://example/model.pt"}, {"unknown": 1}):
            with self.subTest(values=values), self.assertRaises(ValueError):
                Settings.parse(values)

    def test_worker_runs_without_http_and_multiple_readers_share_frame(self):
        source = FakeSource(Settings())
        pipeline = Pipeline(replace(Settings(), fps=60), source_factory=lambda _: source,
                            detector_factory=FakeDetector, encoder=lambda f, q: b"jpeg")
        pipeline.start()
        pipeline.start()
        try:
            eventually(lambda: pipeline.status()["sequence"] >= 2)
            frame = pipeline.wait_frame(0)
            self.assertEqual(frame[1], b"jpeg")
            self.assertEqual(pipeline.wait_frame(0)[1], frame[1])
            self.assertEqual(source.opens, 1)
            self.assertEqual(pipeline.status()["detections"], [])
        finally:
            self.assertTrue(pipeline.stop())
        self.assertTrue(source.closed)
        self.assertEqual(pipeline.status()["state"], "stopped")

    def test_video_eof_completes_without_camera_reconnect(self):
        class Video(FakeSource):
            def read(self):
                self.reads += 1
                return (True, "frame") if self.reads == 1 else (False, None)
        source = Video(Settings())
        pipeline = Pipeline(replace(Settings(), source_kind="video", fps=60),
            source_factory=lambda _: source, detector_factory=FakeDetector, encoder=lambda f, q: b"jpeg")
        pipeline.start()
        eventually(lambda: pipeline.status()["state"] == "completed")
        self.assertEqual(source.opens, 1)
        self.assertEqual(pipeline.status()["sequence"], 1)
        self.assertTrue(source.closed)
        pipeline.stop()

    def test_empty_video_errors_even_when_looping(self):
        source = FakeSource(Settings())
        source.read = lambda: (False, None)
        pipeline = Pipeline(replace(Settings(), source_kind="video", loop_video=True),
            source_factory=lambda _: source, detector_factory=FakeDetector)
        pipeline.start()
        eventually(lambda: pipeline.status()["state"] == "error")
        self.assertEqual(source.opens, 1)
        pipeline.stop()

    def test_camera_recovers_and_stop_interrupts_backoff(self):
        class Recovering(FakeSource):
            def read(self):
                self.reads += 1
                return (False, None) if self.opens == 1 else (True, "frame")
        source = Recovering(Settings())
        pipeline = Pipeline(Settings(), source_factory=lambda _: source,
            detector_factory=FakeDetector, encoder=lambda f, q: b"jpeg")
        pipeline.start()
        eventually(lambda: pipeline.status()["sequence"] > 0)
        self.assertGreaterEqual(source.opens, 2)
        self.assertTrue(pipeline.stop())
        class Missing(FakeSource):
            def open(self):
                raise RuntimeError("missing camera")
        missing = Pipeline(Settings(), source_factory=Missing, detector_factory=FakeDetector)
        missing.start()
        eventually(lambda: missing.status()["state"] == "reconnecting")
        started = time.monotonic()
        self.assertTrue(missing.stop())
        self.assertLess(time.monotonic() - started, 0.5)

    def test_model_failure_is_reported_without_frames(self):
        class Broken(FakeDetector):
            def initialize(self):
                raise RuntimeError("model unavailable")
        pipeline = Pipeline(Settings(), detector_factory=Broken)
        pipeline.start()
        eventually(lambda: pipeline.status()["state"] == "error")
        self.assertEqual(pipeline.status()["sequence"], 0)
        self.assertIsNone(pipeline.wait_frame(0))
        self.assertEqual(pipeline.status()["last_error"], "model unavailable")
        pipeline.stop()

    def test_detection_adapter_counts_only_real_target_boxes(self):
        class Model:
            names = {0: "knife", 1: "pistol", 2: "person"}
            boxes = [SimpleNamespace(cls=[0], conf=[.9], xyxy=[[1, 2, 3, 4]]),
                     SimpleNamespace(cls=[1], conf=[.2], xyxy=[[1, 2, 3, 4]]),
                     SimpleNamespace(cls=[2], conf=[.9], xyxy=[[1, 2, 3, 4]])]
            def predict(self, **kwargs):
                self.arguments = kwargs
                return [SimpleNamespace(boxes=self.boxes, plot=lambda: "annotated")]
        with tempfile.TemporaryDirectory() as directory:
            model_path = Path(directory) / "model.pt"
            model_path.touch()
            model = Model()
            detector = Detector(replace(Settings(), model_path=str(model_path)), lambda _: model,
                                annotator=lambda frame, detections: frame)
            detector.initialize()
            _, detections = detector.predict("frame")
            self.assertEqual(len(detections), 1)
            self.assertEqual(detections[0]["label"], "knife")
            self.assertEqual(model.arguments["classes"], [0, 1])
            model.boxes = []
            self.assertEqual(detector.predict("frame")[1], [])

    def test_controller_restarts_configured_without_browser_and_reset_returns_setup(self):
        instances = []
        class Runtime:
            def __init__(self, settings, events):
                self.started, self.stopped = False, False
                instances.append(self)
            def start(self):
                self.started = True
            def stop(self):
                self.stopped = True
                return True
            def status(self):
                return {"state": "running"}
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            model = root / "model.pt"
            model.touch()
            store = ConfigStore(root / "state")
            controller = Controller(store, Runtime)
            self.assertIsNone(controller.runtime)
            controller.configure(asdict(replace(Settings(), model_path=str(model))))
            self.assertTrue(instances[-1].started)
            controller.stop()
            restarted = Controller(store, Runtime)
            self.assertTrue(instances[-1].started)
            restarted.events.add("detection", "old event")
            restarted.reset()
            self.assertTrue(instances[-1].stopped)
            self.assertEqual(restarted.status()["state"], "needs_setup")
            self.assertEqual([e["kind"] for e in restarted.events.snapshot()], ["factory_reset"])
            self.assertTrue(model.exists())
            restarted.configure(asdict(replace(Settings(), model_path=str(model))))
            self.assertTrue(instances[-1].started)
            restarted.stop()

    def test_bounded_events_and_monitor_missing_proc(self):
        events = Events(2)
        for i in range(4):
            events.add("test", str(i))
        self.assertEqual([e["message"] for e in events.snapshot()], ["3", "2"])
        result = Monitor(Path("/definitely-absent-proc")).snapshot()
        self.assertIsNone(result["process_rss_bytes"])
        self.assertIn("network", result["unavailable"])

    def test_monitor_caches_snapshot_within_window(self):
        calls = 0
        def sample():
            nonlocal calls
            calls += 1
            return {"count": calls}
        cached = Monitor(Path("/definitely-absent-proc"), cache_seconds=5.0)
        cached._sample = sample
        first = cached.snapshot()
        first["count"] = 99
        second = cached.snapshot()
        self.assertEqual(calls, 1)
        self.assertEqual(second["count"], 1)

        uncached = Monitor(Path("/definitely-absent-proc"), cache_seconds=0)
        uncached._sample = sample
        self.assertEqual(uncached.snapshot()["count"], 2)
        self.assertEqual(uncached.snapshot()["count"], 3)

    def test_controller_status_samples_monitor_outside_lock(self):
        with tempfile.TemporaryDirectory() as directory:
            controller = Controller(ConfigStore(Path(directory) / "state"))
            acquired = []
            def probe_lock():
                def check():
                    got = controller.lock.acquire(blocking=False)
                    acquired.append(got)
                    if got:
                        controller.lock.release()
                thread = threading.Thread(target=check)
                thread.start()
                thread.join(timeout=1)
                return {"ok": True}
            controller.monitor.snapshot = probe_lock
            status = controller.status()
            self.assertEqual(acquired, [True])
            self.assertEqual(status["instrumentation"], {"ok": True})


if __name__ == "__main__":
    unittest.main()
