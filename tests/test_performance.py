"""Profiles and annotation without torch, camera, or mandatory OpenCV imports."""
from dataclasses import replace
import json
import os
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch

from config import BASE_DIR, ConfigStore, Settings
from inference import annotate
from performance import apply_profile, quantization_capabilities, benchmark


class PerformanceTests(unittest.TestCase):
    def test_torch_benchmark_rejects_native_env_before_loading_any_library(self):
        with patch.dict(os.environ, {"LINUX_CAM_BACKEND": "ncnn"}), \
             patch.dict("sys.modules", {"torch": None, "cv2": None, "ultralytics": None}):
            with self.assertRaisesRegex(ValueError, "ncnn_tools.py benchmark"):
                benchmark("/nonexistent-model.pt", [160])

    def test_profile_is_opt_in_and_saved_settings_take_precedence(self):
        with tempfile.TemporaryDirectory() as directory, patch.dict(os.environ, {}, clear=True):
            store = ConfigStore(Path(directory))
            self.assertEqual(store.defaults.image_size, 416)
            settings = replace(Settings(), image_size=320, source="/dev/video1")
            store.save(settings)
            with patch.dict(os.environ, {"LINUX_CAM_PROFILE": "lichee-d1"}):
                profiled = ConfigStore(Path(directory))
                self.assertEqual(profiled.defaults.image_size, 160)
                self.assertEqual(profiled.defaults.model_path, str(BASE_DIR / "best.pt"))
                self.assertEqual(profiled.load(), (True, settings))

    def test_profile_preview_does_not_write_and_apply_requires_stopped(self):
        with tempfile.TemporaryDirectory() as directory:
            store = ConfigStore(Path(directory))
            preview = apply_profile(store)
            self.assertFalse(preview["applied"])
            self.assertFalse(store.path.exists())
            with self.assertRaises(ValueError):
                apply_profile(store, apply=True)
            report = apply_profile(store, apply=True, app_stopped=True)
            self.assertIsNone(report["backup"])
            self.assertFalse(store.load()[0])
            self.assertEqual(store.load()[1].inference_threads, 1)

    def test_profile_preserves_source_model_and_creates_exact_backup(self):
        with tempfile.TemporaryDirectory() as directory:
            store = ConfigStore(Path(directory))
            old = replace(Settings(), source="/dev/video1", model_path="/tmp/my-model.pt", confidence=0.77)
            store.save(old)
            original = store.path.read_bytes()
            report = apply_profile(store, apply=True, app_stopped=True)
            self.assertEqual(Path(report["backup"]).read_bytes(), original)
            configured, settings = store.load()
            self.assertTrue(configured)
            self.assertEqual((settings.source, settings.model_path, settings.confidence),
                             (old.source, old.model_path, old.confidence))
            self.assertEqual((settings.image_size, settings.width, settings.height, settings.jpeg_quality),
                             (160, 320, 240, 55))

    def test_invalid_profile_and_model_fail_before_write(self):
        with patch.dict(os.environ, {"LINUX_CAM_PROFILE": "nonexistent"}):
            with self.assertRaises(ValueError):
                ConfigStore()
        with tempfile.TemporaryDirectory() as directory:
            store = ConfigStore(Path(directory))
            with self.assertRaises(ValueError):
                apply_profile(store, True, True, model="bad\0path")
            self.assertFalse(store.path.exists())

    def test_native_annotation_does_not_copy_empty_frames(self):
        frame = object()
        self.assertIs(annotate(frame, []), frame)

    def test_native_annotation_clamps_boxes_preserves_original_and_labels(self):
        frame = Mock()
        image = frame.copy.return_value
        image.shape = (240, 320, 3)
        cv2 = SimpleNamespace(rectangle=Mock(), putText=Mock(), FONT_HERSHEY_SIMPLEX=0, LINE_8=8)
        detections = [{"label": "knife", "confidence": 0.9, "xyxy": [-3, 2, 500, 250]}]
        with patch.dict("sys.modules", {"cv2": cv2}):
            self.assertIs(annotate(frame, detections), image)
        self.assertEqual(cv2.rectangle.call_args.args[1:3], ((0, 2), (319, 239)))
        self.assertEqual(cv2.putText.call_args.args[1], "knife 90%")
        self.assertEqual(detections[0]["xyxy"], [-3, 2, 500, 250])

    def test_capabilities_no_engine_does_not_attempt_conv_or_force_backend(self):
        backend = SimpleNamespace(engine="none", supported_engines=["none"])
        torch = SimpleNamespace(__version__="test", backends=SimpleNamespace(quantized=backend))
        report = quantization_capabilities(torch)
        self.assertEqual(report["int8_conv_smoke"], "unavailable")
        self.assertEqual(backend.engine, "none")

    def test_capabilities_backend_failure_is_reported_not_claimed_quantized(self):
        backend = SimpleNamespace(engine="unknown", supported_engines=["unknown"])
        torch = SimpleNamespace(__version__="test", backends=SimpleNamespace(quantized=backend),
                                inference_mode=Mock(side_effect=RuntimeError("NoQEngine")))
        report = quantization_capabilities(torch)
        self.assertEqual(report["int8_conv_smoke"], "failed")
        self.assertIn("NoQEngine", report["error"])
        self.assertEqual(backend.engine, "unknown")


if __name__ == "__main__":
    unittest.main()
