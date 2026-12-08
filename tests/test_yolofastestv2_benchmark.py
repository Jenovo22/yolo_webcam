"""Deterministic checks for the isolated benchmark contract; no inference or devices."""
import importlib.util
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock


PATH = Path(__file__).resolve().parents[1] / "native/yolofastestv2/benchmark_isolated.py"
SPEC = importlib.util.spec_from_file_location("yfv2_benchmark", PATH)
benchmark = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(benchmark)


class IsolatedBenchmarkTests(unittest.TestCase):
    def test_required_duration_threads_and_repetitions(self):
        self.assertEqual(benchmark.validate_config(1, 15, 60, 3), None)
        for config in ((3, 15, 60, 3), (1, 14.9, 60, 3), (2, 15, 59.9, 3),
                       (4, 15, 60, 0), (1, float("nan"), 60, 3)):
            with self.subTest(config=config), self.assertRaises(ValueError):
                benchmark.validate_config(*config)

    def test_nearest_rank_summary_is_distinct_from_elapsed_fps(self):
        result = benchmark.summarize([1.0, 2.0, 3.0, 4.0], 2.0)
        self.assertEqual(result, {"count": 4, "mean_ms": 2.5, "median_ms": 2.5,
                                  "p95_ms": 4.0, "p99_ms": 4.0, "max_ms": 4.0,
                                  "elapsed_seconds": 2.0, "fps": 2.0})
        with self.assertRaises(ValueError):
            benchmark.summarize([], 1.0)

    def test_cpu_deltas_do_not_invent_missing_cores(self):
        result = benchmark.cpu_percent({"cpu0": (100, 30), "cpu1": (50, 10)},
                                       {"cpu0": (200, 70), "cpu2": (5, 1)})
        self.assertEqual(result, {"cpu0": 60.0})

    def test_model_validation_checks_fp32_manifest_declaration_and_hashes(self):
        with tempfile.TemporaryDirectory() as folder:
            directory = Path(folder)
            for name in ("model.param", "model.bin"):
                (directory / name).write_bytes(name.encode())
            value = {"version": 1, "format": "yolofastestv2-ncnn", "input_size": 352,
                     "input_width": 352, "input_height": 352, "precision": "fp32",
                     "weight_storage": "fp16", "param": "model.param", "bin": "model.bin",
                     "input_blob": "in0", "output_blobs": ["out0", "out1"],
                     "sha256": {key: hashlib.sha256((directory / filename).read_bytes()).hexdigest()
                                for key, filename in (("param", "model.param"), ("bin", "model.bin"))}}
            manifest = directory / "manifest.json"
            manifest.write_text(json.dumps(value))
            with self.assertRaises(ValueError):
                benchmark.verified_model(directory)
            value["weight_storage"] = "fp32"
            manifest.write_text(json.dumps(value))
            self.assertEqual(benchmark.verified_model(directory), value)
            (directory / "model.bin").write_bytes(b"altered")
            with self.assertRaises(ValueError):
                benchmark.verified_model(directory)

    def test_cli_persists_raw_json_without_overwrite_or_repo_output(self):
        with tempfile.TemporaryDirectory() as folder:
            output = Path(folder) / "raw.json"
            args = ["benchmark", "--model", "candidate", "--threads", "1", "--output", str(output)]
            report = {"results": [{"latencies_ms": [1.0, 2.0]}]}
            with mock.patch.object(sys, "argv", args), mock.patch.object(benchmark, "run", return_value=report) as run:
                benchmark.main()
                self.assertEqual(json.loads(output.read_text()), report)
                with self.assertRaises(SystemExit):
                    benchmark.main()
                self.assertEqual(run.call_count, 1)
            self.assertEqual(json.loads(output.read_text()), report)
            inside = PATH.parent / "forbidden-output.json"
            args[-1] = str(inside)
            with mock.patch.object(sys, "argv", args), mock.patch.object(benchmark, "run") as run:
                with self.assertRaises(SystemExit):
                    benchmark.main()
                run.assert_not_called()
            self.assertFalse(inside.exists())


if __name__ == "__main__":
    unittest.main()
