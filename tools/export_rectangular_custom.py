#!/usr/bin/env python3
"""Export this project's unchanged knife/pistol checkpoint for 320x256 NCNN input.

Run on the prepared PC export environment. Nothing is downloaded or installed;
the destination must be new. This is a spatial export, not training/calibration.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tools.best_map_export import EXPECTED, offline_setup, verify_fp32_weights

EXPECTED_CONVOLUTION_SHA256 = "be60ee1d9f945e1bb60d442220a9b361856583357d3a4c1faea594ab14efa438"


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def convolution_fingerprint(param: Path, binary: Path) -> str:
    """Hash serialized convolution tags, weights and biases, excluding shape constants."""
    verify_fp32_weights(param, binary)
    data = binary.read_bytes()
    offset = 0
    fingerprint = hashlib.sha256()
    for line in param.read_text().splitlines()[2:]:
        fields = line.split()
        options = dict(item.split("=", 1) for item in fields[4 + int(fields[2]) + int(fields[3]):] if "=" in item)
        if fields[0] == "Convolution":
            size = 4 + 4 * int(options["6"])
            if int(options.get("5", "0")):
                size += 4 * int(options["0"])
            fingerprint.update(data[offset:offset + size])
            offset += size
        elif fields[0] == "MemoryData":
            offset += 4 * int(options.get("0", "1")) * int(options.get("1", "1")) * int(options.get("2", "1"))
    return fingerprint.hexdigest()


def export_rectangular(source: Path, destination: Path, images: list[Path]) -> dict:
    """Validate provenance, export FP32 and compare decoded heads before publishing."""
    source = source.resolve(strict=True)
    destination = destination.absolute()
    if not source.is_file() or sha256(source) != EXPECTED:
        raise ValueError("The source must match the project's original knife/pistol checkpoint.")
    if os.path.lexists(destination):
        raise FileExistsError(destination)
    for image in images:
        if not image.is_file():
            raise FileNotFoundError(image)
    # Block third-party network access before importing exporter/model code.
    offline_setup()
    import cv2
    import ncnn
    import numpy as np
    import pnnx
    import torch
    import ultralytics
    from ultralytics import YOLO
    from ncnn_backend import preprocess

    if pnnx.__version__ != "20260526":
        raise ValueError("This export requires the already prepared pnnx==20260526.")
    torch.set_num_threads(1)
    cv2.setNumThreads(1)
    workspace = ROOT / ".runtime" / "export-rectangular"
    workspace.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="export-", dir=workspace) as temporary:
        copied = Path(temporary) / "source.pt"
        shutil.copyfile(source, copied)
        model = YOLO(str(copied))
        if model.task != "detect" or model.names != {0: "knife", 1: "pistol"}:
            raise ValueError("Unexpected task or class ordering.")
        previous = Path.cwd()
        try:
            os.chdir(temporary)
            exported = Path(model.export(format="ncnn", imgsz=[256, 320], batch=1,
                                         device="cpu", nms=False, half=False,
                                         quantize=None))
        finally:
            os.chdir(previous)
        convolutions = verify_fp32_weights(exported / "model.ncnn.param",
                                           exported / "model.ncnn.bin")
        convolution_sha256 = convolution_fingerprint(exported / "model.ncnn.param", exported / "model.ncnn.bin")
        if convolution_sha256 != EXPECTED_CONVOLUTION_SHA256:
            raise ValueError("Exported convolution weights/biases differ from the project's verified FP32 exports.")
        net = ncnn.Net()
        net.opt.num_threads = 1
        net.opt.use_fp16_packed = False
        net.opt.use_fp16_storage = False
        net.opt.use_fp16_arithmetic = False
        if net.load_param(str(exported / "model.ncnn.param")) or net.load_model(str(exported / "model.ncnn.bin")):
            raise RuntimeError("NCNN could not load the rectangular export.")
        inputs, outputs = list(net.input_names()), list(net.output_names())
        if len(inputs) != 1 or len(outputs) != 1:
            raise ValueError("Expected a single input and decoded output.")

        reference = YOLO(str(copied)).model.float().eval().fuse()
        frames = []
        for image in images:
            frame = cv2.imread(str(image), cv2.IMREAD_COLOR)
            if frame is None:
                raise ValueError(f"Image is unreadable: {image}")
            frames.append((image.name, sha256(image), frame))
        yy, xx = np.indices((240, 320))
        gradient = np.stack((xx % 256, yy % 256, (xx + yy) % 256), axis=-1).astype(np.uint8)
        frames.append(("synthetic_gradient_320x240", None, gradient))
        if len(frames) < 3:
            frames.append(("synthetic_black_320x240", None, np.zeros((240, 320, 3), np.uint8)))
        if len(frames) < 3:
            frames.append(("synthetic_white_320x240", None, np.full((240, 320, 3), 255, np.uint8)))
        comparisons = []
        for name, image_hash, frame in frames:
            tensor, _ = preprocess(frame, (320, 256))
            with torch.inference_mode():
                raw = reference(torch.from_numpy(tensor[None]))
                expected = (raw[0] if isinstance(raw, (tuple, list)) else raw).cpu().numpy()[0]
            extractor = net.create_extractor()
            if extractor.input(inputs[0], ncnn.Mat(tensor)):
                raise RuntimeError("NCNN input failed.")
            result, actual = extractor.extract(outputs[0])
            if result:
                raise RuntimeError("NCNN output failed.")
            actual = np.array(actual, copy=True)
            if expected.shape != (6, 1680) or actual.shape != expected.shape:
                raise ValueError(f"Unexpected rectangular output shapes: {expected.shape}, {actual.shape}")
            if not np.isfinite(actual).all() or not np.isfinite(expected).all():
                raise ValueError("Non-finite reference/export result.")
            coordinate_error = float(np.abs(actual[:4] - expected[:4]).max())
            score_error = float(np.abs(actual[4:] - expected[4:]).max())
            if coordinate_error > 0.05 or score_error > 0.0005:
                raise ValueError(f"Reference parity failed: coordinates={coordinate_error}, scores={score_error}")
            comparisons.append({"input": name, "image_sha256": image_hash,
                                "output_shape": list(actual.shape),
                                "coordinate_max_abs_error": coordinate_error,
                                "score_max_abs_error": score_error,
                                "class_argmax_matches": int((actual[4:].argmax(0) == expected[4:].argmax(0)).sum()),
                                "anchors": 1680})
        manifest = {"version": 1, "format": "yolov8-decoded-ncnn", "input_size": 320,
                    "input_width": 320, "input_height": 256, "names": ["knife", "pistol"],
                    "precision": "fp32", "param": "model.ncnn.param", "bin": "model.ncnn.bin",
                    "input_blob": inputs[0], "output_blob": outputs[0],
                    "sha256": {"param": sha256(exported / "model.ncnn.param"),
                               "bin": sha256(exported / "model.ncnn.bin")},
                    "source_pt_sha256": EXPECTED, "pnnx_fp16": 0,
                    "convolution_weights_sha256": convolution_sha256,
                    "fp32_convolution_layers_verified": convolutions,
                    "export_versions": {"torch": torch.__version__, "ultralytics": ultralytics.__version__,
                                        "pnnx": pnnx.__version__, "ncnn": ncnn.__version__},
                    "validation": "Numerical head parity checked on the recorded inputs; labeled accuracy and target-board performance pending."}
        report = {"scope": "Same checkpoint and classes, FP32 rectangular spatial export; no training or calibration.",
                  "input_shape": [1, 3, 256, 320], "output_shape": [6, 1680],
                  "thresholds": {"coordinate_max_abs_error": 0.05, "score_max_abs_error": 0.0005},
                  "comparisons": comparisons, "labeled_accuracy": "not evaluated",
                  "raspberry_pi_performance": "not measured", "source_pt_sha256": EXPECTED}
        report["convolution_weights_sha256"] = convolution_sha256
        # Commit files only after a complete export and successful parity checks.
        destination.mkdir(parents=True, exist_ok=False)
        for filename in ("model.ncnn.param", "model.ncnn.bin", "metadata.yaml"):
            shutil.copyfile(exported / filename, destination / filename)
        (destination / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
        (destination / "export-validation.json").write_text(json.dumps(report, indent=2) + "\n")
    if sha256(source) != EXPECTED:
        raise ValueError("Source checkpoint changed during export.")
    return manifest


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=ROOT / "best.pt")
    parser.add_argument("--output", type=Path, default=ROOT / "models/best_map_ncnn_320x256")
    parser.add_argument("--image", type=Path, action="append", default=[], help="Additional local parity image; repeat as needed.")
    args = parser.parse_args()
    print(json.dumps(export_rectangular(args.source, args.output, args.image), indent=2))


if __name__ == "__main__":
    main()
