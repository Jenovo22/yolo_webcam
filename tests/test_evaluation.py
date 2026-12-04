"""Evaluation contract uses supplied labels and framework metrics, not synthetic accuracy."""
import importlib.util
import json
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

from evaluate import dataset_manifest, evaluate


@unittest.skipUnless(importlib.util.find_spec("yaml"), "PyYAML no instalado en este intérprete")
class EvaluationTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        for name in ("images/val", "images/train", "labels/val"):
            (self.root / name).mkdir(parents=True)
        # Parser fixtures; no real inference is attributed to these bytes.
        (self.root / "images/val/frame.jpg").write_bytes(b"fixture")
        (self.root / "labels/val/frame.txt").write_text("0 0.5 0.5 0.2 0.2\n1 0.2 0.2 0.1 0.1\n")
        self.data = self.root / "data.yaml"
        self.data.write_text("path: .\ntrain: images/train\nval: images/val\nnames: [knife, pistol]\n")
        self.model = self.root / "model.pt"
        self.model.touch()

    def tearDown(self):
        self.temp.cleanup()

    def test_manifest_counts_and_requires_explicit_annotation(self):
        _, manifest = dataset_manifest(self.data)
        self.assertEqual(manifest["instances"], {0: 1, 1: 1})
        (self.root / "labels/val/frame.txt").unlink()
        with self.assertRaisesRegex(ValueError, "Falta etiqueta"):
            dataset_manifest(self.data)

    def test_no_ground_truth_or_bad_boxes_cannot_produce_accuracy(self):
        label = self.root / "labels/val/frame.txt"
        for content in ("", "2 0.5 0.5 0.2 0.2", "0 nan 0.5 0.2 0.2", "0 0.0 0.0 1.0 1.0"):
            label.write_text(content)
            with self.subTest(content=content), self.assertRaises(ValueError):
                dataset_manifest(self.data)

    def test_download_hooks_and_missing_dataset_are_rejected_before_output(self):
        self.data.write_text(self.data.read_text() + "download: echo unsafe\n")
        output = self.root / "results"
        with self.assertRaisesRegex(ValueError, "download"):
            evaluate(self.data, self.model, output)
        self.assertFalse(output.exists())

    def test_exports_official_metric_values_and_cpu_validation_parameters(self):
        seen = {}
        class FakeModel:
            names = {0: "knife", 1: "pistol"}
            def val(self, **kwargs):
                seen.update(kwargs)
                return SimpleNamespace(results_dict={"metrics/precision(B)": .75, "metrics/recall(B)": .5},
                    summary=lambda: [{"Class": "knife", "Box-P": .75, "Box-R": .5, "mAP50": .7}])
        output = self.root / "results"
        report = evaluate(self.data, self.model, output, loader=lambda _: FakeModel())
        self.assertEqual(report["aggregate"]["metrics/precision(B)"], .75)
        self.assertEqual(seen["device"], "cpu")
        self.assertEqual(seen["workers"], 0)
        self.assertEqual(seen["conf"], .001)
        self.assertFalse(seen["plots"])
        self.assertEqual(json.loads((output / "metrics.json").read_text())["per_class"][0]["Class"], "knife")
        self.assertIn("knife", (output / "per_class.csv").read_text())
        self.assertIn("metrics/recall(B),0.5", (output / "aggregate.csv").read_text())
