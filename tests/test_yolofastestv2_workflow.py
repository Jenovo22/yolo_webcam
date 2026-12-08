"""Offline workflow regressions with explicit, synthetic unit fixtures only."""
import importlib.util
import json
import math
import os
import subprocess
import sys
from pathlib import Path
import struct
import tempfile
import types
import unittest
from unittest import mock
import zlib

MODULE = Path(__file__).resolve().parents[1] / "native/yolofastestv2/workflow.py"
SPEC = importlib.util.spec_from_file_location("yfast_workflow", MODULE)
workflow = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(workflow)


def png(color):
    def chunk(kind, value):
        return struct.pack(">I", len(value)) + kind + value + struct.pack(">I", zlib.crc32(kind + value))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 8, 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(bytes((0, color, 0, 0)))) + chunk(b"IEND", b""))


class WorkflowTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.dataset = self.root / "dataset"
        for split, start in (("train", 1), ("val", 10)):
            images, labels = self.dataset / "images" / split, self.dataset / "labels" / split
            images.mkdir(parents=True)
            labels.mkdir(parents=True)
            for index in range(2):
                (images / f"{index}.png").write_bytes(png(start + index))
                (labels / f"{index}.txt").write_text("0 0.3 0.3 0.2 0.2\n1 0.7 0.7 0.2 0.2\n")
        self.yaml = self.dataset / "data.yaml"
        self.yaml.write_text(json.dumps({"path": str(self.dataset), "train": "images/train",
                                         "val": "images/val", "names": ["knife", "pistol"]}))

    def tearDown(self):
        self.temp.cleanup()

    def test_preparation_stages_paired_files_and_records_no_training(self):
        output = self.root / "prepared"
        report = workflow.prepare_training(self.yaml, output, batch_size=2)
        self.assertEqual(report["status"], "prepared_only_not_trained")
        paths = (output / "train.txt").read_text().splitlines()
        self.assertEqual(len(paths), 2)
        for path in paths:
            self.assertTrue(Path(path).is_file())
            self.assertTrue(Path(path).with_suffix(".txt").is_file())
        self.assertIn("classes=2", (output / "knife_pistol.data").read_text())
        self.assertEqual((output / "category.names").read_text(), "knife\npistol\n")
        self.assertFalse(list(output.rglob("*.pth")))

    def test_hash_leakage_is_rejected_before_creating_output(self):
        (self.dataset / "images/val/0.png").write_bytes((self.dataset / "images/train/0.png").read_bytes())
        with self.assertRaisesRegex(ValueError, "Fuga train/val"):
            workflow.prepare_training(self.yaml, self.root / "out", batch_size=2)
        self.assertFalse((self.root / "out").exists())

    def test_missing_labels_order_and_empty_training_batches_rejected(self):
        with self.assertRaisesRegex(ValueError, "batch-size"):
            workflow.prepare_training(self.yaml, self.root / "small", batch_size=8)
        (self.dataset / "labels/train/0.txt").unlink()
        with self.assertRaisesRegex(ValueError, "Falta etiqueta"):
            workflow.prepare_training(self.yaml, self.root / "missing", batch_size=2)
        self.yaml.write_text(json.dumps({"path": str(self.dataset), "train": "images/train",
                                         "val": "images/val", "names": ["pistol", "knife"]}))
        with self.assertRaisesRegex(ValueError, "names"):
            workflow.prepare_training(self.yaml, self.root / "wrong", batch_size=2)

    def test_hardlink_is_explicit_and_labels_remain_independent(self):
        output = self.root / "linked"
        report = workflow.prepare_training(self.yaml, output, materialize="hardlink", batch_size=2)
        item = report["files"]["train"][0]
        self.assertEqual(os.stat(item["source"]).st_ino, os.stat(item["staged"]).st_ino)
        self.assertNotEqual(os.stat(item["label"]).st_ino,
                            os.stat(Path(item["staged"]).with_suffix(".txt")).st_ino)

    def model_fixture(self, classes=2):
        rows = ["Input in 0 1 input.1"]
        binary = bytearray()
        for name, channels in (("reg", 12), ("obj", 3), ("cls", classes)):
            rows.append(f"Convolution {name} 1 1 input.1 {name} 0={channels} 1=1 5=1 6={channels}")
            size = (channels * 2 + 3) & ~3
            binary += struct.pack("<I", 0x01306B47) + bytes(size) + bytes(channels * 4)
        rows.append("Softmax softmax 1 1 cls cls_soft 0=0")
        for index in (0, 1):
            rows.append(f"Concat concat{index} 3 1 reg obj cls_soft concat{index}")
            rows.append(f"Permute permute{index} 1 1 concat{index} out{index} 0=3")
        param, weights, names = self.root / "test.param", self.root / "test.bin", self.root / "names.txt"
        param.write_text(f"7767517\n{len(rows)} 9\n" + "\n".join(rows) + "\n")
        weights.write_bytes(binary)
        names.write_text("knife\npistol\n")
        return param, weights, names

    def package(self, param, weights, names, output):
        return workflow.package_model(param, weights, names, output, ["out0", "out1"],
                                      source_repo="https://example.invalid/source",
                                      source_commit="a" * 40)

    def test_packaging_infers_fp16_storage_and_keeps_fp32_compute(self):
        param, weights, names = self.model_fixture()
        output = self.root / "model"
        manifest = self.package(param, weights, names, output)
        self.assertEqual(manifest["weight_storage"], "fp16")
        self.assertEqual(manifest["precision"], "fp32")
        self.assertEqual(manifest["supported_targets"], ["knife", "pistol"])
        self.assertEqual(manifest["verification"]["runtime_probe"], "pending")
        self.assertEqual(manifest["sha256"]["bin"], workflow.sha256(output / "model.ncnn.bin"))
        with self.assertRaisesRegex(ValueError, "ya existe"):
            self.package(param, weights, names, output)

    def test_custom_anchors_and_nms_are_explicit_and_default_is_preserved(self):
        param, weights, names = self.model_fixture()
        anchors = [float(i) for i in range(1, 13)]
        args = (param, weights, names, self.root / "custom", ["out0", "out1"])
        options = dict(anchors=anchors, source_repo="source", source_commit="a" * 40)
        result = workflow.package_model(*args, **options, nms_iou=0.4)
        self.assertEqual(result["anchors"], anchors)
        self.assertEqual(result["nms_iou"], 0.4)
        self.assertEqual(self.package(param, weights, names, self.root / "default")["nms_iou"], 0.25)
        for number, invalid in enumerate((-0.1, 1.1, float("nan"), float("inf"))):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                workflow.package_model(param, weights, names, self.root / f"bad{number}",
                                       ["out0", "out1"], **options, nms_iou=invalid)
            self.assertFalse((self.root / f"bad{number}").exists())

    def test_nms_iou_must_remain_positive_after_float32_rounding(self):
        param, weights, names = self.model_fixture()
        options = dict(source_repo="source", source_commit="a" * 40)
        for index, invalid in enumerate((0.0, 1e-50, 2.0 ** -150, math.nextafter(1.0, math.inf))):
            output = self.root / f"invalid_nms_{index}"
            with self.subTest(value=invalid):
                with self.assertRaises(ValueError):
                    workflow.package_model(param, weights, names, output, ["out0", "out1"],
                                           nms_iou=invalid, **options)
                self.assertFalse(output.exists())
        for index, valid in enumerate((2.0 ** -149, math.nextafter(1.0, 0.0), 1.0, 0.4)):
            output = self.root / f"valid_nms_{index}"
            with self.subTest(value=valid):
                manifest = workflow.package_model(param, weights, names, output, ["out0", "out1"],
                                                  nms_iou=valid, **options)
                self.assertEqual(manifest["nms_iou"], valid)

    def test_packaging_anchor_bounds_follow_float32_runtime_rounding(self):
        param, weights, names = self.model_fixture()
        options = dict(source_repo="source", source_commit="a" * 40)
        just_above = math.nextafter(16384.0, math.inf)
        accepted = [just_above] + [1.0] * 11
        result = workflow.package_model(param, weights, names, self.root / "rounds_down",
                                        ["out0", "out1"], anchors=accepted, **options)
        self.assertEqual(result["anchors"], accepted)
        for i, value in enumerate((16384.01, 0.0, 1e-50, float("inf"))):
            with self.subTest(value=value), self.assertRaises(ValueError):
                workflow.package_model(param, weights, names, self.root / f"invalid_anchor_{i}",
                                       ["out0", "out1"], anchors=[value] + [1.0] * 11, **options)

    def test_cli_custom_values_and_runtime_anchor_bounds(self):
        param, weights, names = self.model_fixture()
        common = [sys.executable, str(MODULE), "package", "--param", str(param),
                  "--bin", str(weights), "--names", str(names), "--output-blobs", "out0", "out1",
                  "--source-repo", "source", "--source-commit", "a" * 40]
        good = self.root / "cli"
        result = subprocess.run(common + ["--output", str(good), "--nms-iou", "0.4",
                                         "--anchors", "1 2 3 4 5 6 7 8 9 10 11 12"],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        manifest = json.loads((good / "manifest.json").read_text())
        self.assertEqual(manifest["nms_iou"], 0.4)
        self.assertEqual(manifest["anchors"], list(range(1, 13)))
        bad = self.root / "bad_anchors"
        result = subprocess.run(common + ["--output", str(bad), "--anchors", "1 2 3 4 5 6 7 8 9 10 11 16385"],
                                capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertFalse(bad.exists())

    def test_cannot_rename_eighty_class_head_as_two_or_accept_truncation(self):
        param, weights, names = self.model_fixture(classes=80)
        with self.assertRaisesRegex(ValueError, "no coinciden"):
            self.package(param, weights, names, self.root / "wrongclasses")
        param, weights, names = self.model_fixture()
        weights.write_bytes(weights.read_bytes()[:-1])
        with self.assertRaisesRegex(ValueError, "truncado"):
            self.package(param, weights, names, self.root / "truncated")
        with self.assertRaisesRegex(ValueError, "terminales"):
            workflow.package_model(param, weights, names, self.root / "intermediate", ["reg", "out1"],
                                   source_repo="source", source_commit="b" * 40)

    def test_transfer_never_reuses_classification_even_if_shapes_match(self):
        class Tensor:
            def __init__(self, shape):
                self.shape = shape
        source = {"backbone.weight": Tensor((2, 2)), "output_cls_layers.weight": Tensor((2, 72, 1, 1)),
                  "output_obj_layers.bias": Tensor((3,)), "other": Tensor((1,))}
        target = {"backbone.weight": Tensor((2, 2)), "output_cls_layers.weight": Tensor((2, 72, 1, 1)),
                  "output_obj_layers.bias": Tensor((4,))}
        transferred, excluded = workflow.select_transfer_tensors(source, target)
        self.assertEqual(list(transferred), ["backbone.weight"])
        self.assertEqual(excluded["output_cls_layers.weight"], "classification_semantics_changed")
        self.assertEqual(excluded["output_obj_layers.bias"], "shape_mismatch")

    def test_torch_operations_reject_wrong_revision_and_shadowed_model(self):
        upstream = self.root / "upstream"
        (upstream / "model").mkdir(parents=True)
        (upstream / "model/detector.py").write_text("# Unit fixture; never executed\n")
        with mock.patch.object(workflow.subprocess, "check_output", return_value="f" * 40):
            with self.assertRaisesRegex(ValueError, "Se requiere upstream"):
                workflow.upstream_detector(upstream)
        shadow = types.SimpleNamespace(__file__="/different-checkout/model/__init__.py")
        with mock.patch.object(workflow.subprocess, "check_output", return_value=workflow.UPSTREAM_COMMIT), \
                mock.patch.dict(workflow.sys.modules, {"model": shadow}):
            with self.assertRaisesRegex(ValueError, "otro módulo model"):
                workflow.upstream_detector(upstream)

    def test_export_rejects_ambiguous_names_before_loading_torch(self):
        names = self.root / "bad.names"
        names.write_text("pistol\nknife\n")
        with self.assertRaisesRegex(ValueError, "names"):
            workflow.export_torchscript(self.root, self.root / "missing.pth", names, self.root / "out")


if __name__ == "__main__":
    unittest.main()
