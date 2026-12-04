"""Exclusive camera probing, runtime restoration and timeouts without physical hardware."""
import subprocess
import tempfile
import threading
import unittest
from dataclasses import asdict, replace
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

from app import Controller
from camera_probe import sample
from cameras import camera_path, enumerate_cameras, probe_camera
from config import ConfigStore, Settings


class CameraWorkflowTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.model = self.root / "model.pt"
        self.model.touch()
        self.store = ConfigStore(self.root / "state")
        self.settings = replace(Settings(), model_path=str(self.model))
        self.store.save(self.settings)
        self.instances = []
        instances = self.instances

        class Runtime:
            def __init__(self, settings, events):
                self.active = False
                instances.append(self)
            def start(self):
                self.active = True
            def stop(self):
                self.active = False
                return True
            def status(self):
                return {"state": "running", "worker_alive": self.active}
        self.factory = Runtime
        self.controller = None

    def tearDown(self):
        if self.controller:
            self.controller.stop()
        self.temporary.cleanup()

    def test_probe_releases_runtime_and_restores_without_persisting_selection(self):
        before = self.store.path.read_bytes()
        def probe(source, width, height):
            self.assertFalse(any(item.active for item in self.instances))
            self.assertEqual(source, "/dev/video1")
            self.assertEqual((width, height), (320, 240))
            return {"ok": True, "device": source, "name": "USB test", "state": "ready", "resolution": {"width": width, "height": height}, "error": None}
        self.controller = Controller(self.store, self.factory, probe)
        result = self.controller.test_camera({"source": "/dev/video1", "width": 320, "height": 240})
        self.assertTrue(result["runtime_restored"])
        self.assertFalse(result["selection_saved"])
        self.assertTrue(self.instances[-1].active)
        self.assertEqual(len(self.instances), 2)
        self.assertEqual(self.store.path.read_bytes(), before)
        self.assertEqual(self.controller.settings.source, "0")

    def test_probe_exception_restores_and_rate_limits_followup(self):
        def broken(*args):
            raise RuntimeError("camera read failed")
        self.controller = Controller(self.store, self.factory, broken)
        result = self.controller.test_camera({"source": "1"})
        self.assertFalse(result["ok"])
        self.assertEqual(result["error"], "camera read failed")
        self.assertTrue(result["runtime_restored"])
        self.assertTrue(self.instances[-1].active)
        with self.assertRaisesRegex(RuntimeError, "dos segundos"):
            self.controller.test_camera({"source": "1"})

    def test_probe_is_exclusive_with_configuration_and_status_remains_readable(self):
        entered, release = threading.Event(), threading.Event()
        def probe(*args):
            entered.set()
            release.wait(2)
            return {"ok": False, "error": "unavailable", "device": "1"}
        self.controller = Controller(self.store, self.factory, probe)
        worker = threading.Thread(target=lambda: self.controller.test_camera({"source": "1"}))
        worker.start()
        try:
            self.assertTrue(entered.wait(1))
            self.assertEqual(self.controller.status()["state"], "testing_camera")
            with self.assertRaisesRegex(RuntimeError, "operación"):
                self.controller.configure(asdict(self.settings))
            with self.assertRaises(RuntimeError):
                self.controller.reset()
        finally:
            release.set()
            worker.join(2)
        self.assertFalse(worker.is_alive())
        self.assertTrue(self.instances[-1].active)

    def test_failed_stop_prevents_probe_and_new_camera_owner(self):
        invoked = []
        self.controller = Controller(self.store, self.factory, lambda *args: invoked.append(args))
        with patch.object(self.controller.runtime, "stop", return_value=False):
            with self.assertRaisesRegex(RuntimeError, "no se detuvo"):
                self.controller.test_camera({"source": "1"})
        self.assertEqual(invoked, [])
        self.assertEqual(len(self.instances), 1)

    def test_shutdown_during_probe_does_not_restart_runtime(self):
        entered, release = threading.Event(), threading.Event()
        results = []
        def probe(*args):
            entered.set()
            release.wait(2)
            return {"ok": False, "error": "probe failed"}
        self.controller = Controller(self.store, self.factory, probe)
        worker = threading.Thread(target=lambda: results.append(self.controller.test_camera({"source": "1"})))
        worker.start()
        try:
            self.assertTrue(entered.wait(1))
            self.controller.stop()
        finally:
            release.set()
            worker.join(2)
        self.assertEqual(len(self.instances), 1)
        self.assertFalse(results[0]["runtime_restored"])
        self.assertIn("cerrando", results[0]["restore_error"])

    def test_failed_configuration_write_restores_previous_runtime(self):
        self.controller = Controller(self.store, self.factory)
        with patch.object(self.store, "save", side_effect=OSError("disk full")):
            with self.assertRaises(OSError):
                self.controller.configure(asdict(self.settings))
        self.assertTrue(self.instances[-1].active)
        self.assertEqual(self.store.load(), (True, self.settings))

    def test_subprocess_timeout_is_bounded_and_reports_error(self):
        with patch("cameras.enumerate_cameras", return_value=[]), patch("pathlib.Path.is_char_device", return_value=True), patch("cameras.subprocess.run", side_effect=subprocess.TimeoutExpired("probe", 5)) as run:
            result = probe_camera("1")
        self.assertFalse(result["ok"])
        self.assertIn("5 segundos", result["error"])
        self.assertEqual(run.call_args.kwargs["timeout"], 5)
        self.assertFalse(run.call_args.kwargs.get("shell", False))

    def test_sample_releases_source_on_failed_read(self):
        source = SimpleNamespace(open=lambda: None, read=lambda: (False, None))
        calls = []
        source.close = lambda: calls.append("closed")
        with self.assertRaisesRegex(RuntimeError, "fotograma"):
            sample(Settings(), lambda _: source)
        self.assertEqual(calls, ["closed"])

    def test_discovery_reads_name_without_opening_capture_and_rejects_paths(self):
        dev, sys = self.root / "dev", self.root / "sys"
        dev.mkdir(); sys.mkdir()
        (dev / "video0").touch()
        (dev / "videobad").touch()
        (sys / "video0").mkdir()
        (sys / "video0/name").write_text("Test USB camera\n")
        self.assertEqual(enumerate_cameras(dev, sys)[0]["name"], "Test USB camera")
        self.assertEqual(len(enumerate_cameras(dev, sys)), 1)
        self.assertEqual(camera_path("0"), "/dev/video0")
        for value in ("/dev/video0/../../etc/passwd", "http://camera", "256", "-1"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                camera_path(value)
