import importlib.util
import json
import socket
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import MagicMock, patch


SCRIPT = Path(__file__).resolve().parents[1] / "tools" / "best_map_export.py"
spec = importlib.util.spec_from_file_location("best_map_export", SCRIPT)
tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tool)


class ExportSafetyTests(unittest.TestCase):
    def test_worker_refuses_modified_artifacts_before_ncnn_load(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            directory = root / "models" / "best_map_ncnn_320"
            directory.mkdir(parents=True)
            param, binary = directory / "model.param", directory / "model.bin"
            param.write_bytes(b"graph")
            binary.write_bytes(b"weights")
            manifest = {"version": 1, "format": "yolov8-decoded-ncnn", "input_size": 320,
                        "names": ["knife", "pistol"], "precision": "fp32", "param": param.name,
                        "bin": binary.name, "input_blob": "in0", "output_blob": "out0",
                        "source_pt_sha256": tool.EXPECTED,
                        "sha256": {"param": tool.digest(param), "bin": tool.digest(binary)}}
            (directory / "manifest.json").write_text(json.dumps(manifest))
            from ncnn_backend import load_manifest
            self.assertEqual(load_manifest(directory)[1], manifest)
            for artifact in (param, binary):
                for backend in ("torch", "ncnn"):
                    with self.subTest(artifact=artifact.name, backend=backend):
                        original = artifact.read_bytes()
                        artifact.write_bytes(b"altered")
                        fake_ncnn = MagicMock()
                        with patch.object(tool, "ROOT", root), patch.object(tool, "offline_setup"), \
                                patch.dict(sys.modules, {"ncnn": fake_ncnn}):
                            with self.assertRaisesRegex(ValueError, "hash"):
                                tool.worker(backend, 320, root / "raw.npy", 1, 0)
                        fake_ncnn.Net.assert_not_called()
                        artifact.write_bytes(original)

    def test_weight_encoding_requires_complete_float32_layout(self):
        graph = "7767517\n1 1\nConvolution conv 1 1 in out 0=1 5=1 6=2\n"
        with tempfile.TemporaryDirectory() as folder:
            param, binary = Path(folder) / "model.param", Path(folder) / "model.bin"
            param.write_text(graph)
            binary.write_bytes(struct.pack("<Ifff", 0, 1.0, 2.0, 3.0))
            self.assertEqual(tool.verify_fp32_weights(param, binary), 1)
            binary.write_bytes(struct.pack("<Ifff", 0x01306B47, 1.0, 2.0, 3.0))
            with self.assertRaises(ValueError):
                tool.verify_fp32_weights(param, binary)

    def test_refuses_existing_destination_and_source(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            source = root / "source.pt"
            source.write_bytes(b"source")
            tool.validate_destination(source, root / "new")
            with self.assertRaises(FileExistsError):
                tool.validate_destination(source, root)
            with self.assertRaises(FileExistsError):
                tool.validate_destination(source, source)
            self.assertEqual(source.read_bytes(), b"source")

    def test_network_filter_is_inherited_by_subprocess(self):
        result = subprocess.run([sys.executable, str(SCRIPT), "network-probe"],
                                stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=20)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("network blocked in child", result.stdout)

    def test_network_filter_rejects_socket_standard_stream(self):
        left, right = socket.socketpair()
        with left, right:
            result = subprocess.run([sys.executable, str(SCRIPT), "network-probe"],
                                    stdin=subprocess.DEVNULL, stdout=left, stderr=subprocess.PIPE,
                                    text=True, timeout=20)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Inherited socket on standard stream", result.stderr)


if __name__ == "__main__":
    unittest.main()
