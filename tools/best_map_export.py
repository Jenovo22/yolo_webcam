"""Offline, CPU-only export and measurement of the local best_map checkpoint."""
import argparse
import ctypes
from datetime import datetime, timezone
import errno
import hashlib
from importlib.metadata import version
import json
import os
from pathlib import Path
import platform
import resource
import shutil
import statistics
import stat
import struct
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "models" / "best_map.pt"
EXPECTED = "1bd459304f6873b3e079035188f567d09798e0cc94cb5c8b178f3a5357255d2d"
sys.path.insert(0, str(ROOT))


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def validate_destination(source, output):
    if not Path(source).is_file():
        raise FileNotFoundError(source)
    if os.path.lexists(output):
        raise FileExistsError(output)


def verify_fp32_weights(param, binary):
    """Check this graph's convolution tags and account for its complete weight file."""
    data = Path(binary).read_bytes()
    offset = 0
    convolutions = 0
    allowed = {"Input", "Swish", "Split", "Concat", "BinaryOp", "Slice", "Reshape",
               "Pooling", "Interp", "Permute", "Softmax", "Sigmoid"}
    for line in Path(param).read_text().splitlines()[2:]:
        fields = line.split()
        kind = fields[0]
        options = dict(item.split("=", 1) for item in fields[4 + int(fields[2]) + int(fields[3]):] if "=" in item)
        if kind == "Convolution":
            if offset + 4 > len(data) or struct.unpack_from("<I", data, offset)[0] != 0:
                raise ValueError(f"Non-FP32 weight tag at offset {offset}")
            offset += 4 + 4 * int(options["6"])
            if int(options.get("5", "0")):
                offset += 4 * int(options["0"])
            convolutions += 1
        elif kind == "MemoryData":
            offset += 4 * int(options.get("0", "1")) * int(options.get("1", "1")) * int(options.get("2", "1"))
        elif kind not in allowed:
            raise ValueError(f"Unknown weight layout for {kind}")
    if offset != len(data):
        raise ValueError(f"Weight file length mismatch: parsed {offset}, actual {len(data)}")
    return convolutions


def block_network():
    """Apply an inherited Linux seccomp filter before loading third-party code."""
    lib = ctypes.CDLL("libseccomp.so.2", use_errno=True)
    lib.seccomp_init.argtypes = [ctypes.c_uint32]
    lib.seccomp_init.restype = ctypes.c_void_p
    lib.seccomp_syscall_resolve_name.argtypes = [ctypes.c_char_p]
    lib.seccomp_syscall_resolve_name.restype = ctypes.c_int
    lib.seccomp_rule_add.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_int, ctypes.c_uint]
    lib.seccomp_load.argtypes = [ctypes.c_void_p]
    lib.seccomp_release.argtypes = [ctypes.c_void_p]
    ctx = lib.seccomp_init(0x7FFF0000)
    if not ctx:
        raise RuntimeError("seccomp_init failed")
    try:
        for name in ("socket", "socketpair", "connect", "sendto", "sendmsg", "sendmmsg", "io_uring_setup"):
            number = lib.seccomp_syscall_resolve_name(name.encode())
            if number < 0 or lib.seccomp_rule_add(ctx, 0x00050000 | errno.EPERM, number, 0) != 0:
                raise RuntimeError(f"seccomp rule failed: {name}")
        if lib.seccomp_load(ctx) != 0:
            raise RuntimeError("seccomp_load failed")
    finally:
        lib.seccomp_release(ctx)


def offline_setup():
    for fd in range(3):
        try:
            if stat.S_ISSOCK(os.fstat(fd).st_mode):
                raise RuntimeError("Inherited socket on standard stream")
        except OSError:
            pass
    for name in os.listdir("/proc/self/fd"):
        fd = int(name)
        if fd > 2:
            try:
                os.close(fd)
            except OSError as error:
                if error.errno != errno.EBADF:
                    raise
    os.environ.update(YOLO_OFFLINE="True", YOLO_AUTOINSTALL="False", ULTRALYTICS_SAFE_LOAD="True",
                      YOLO_CONFIG_DIR="/tmp/opencode/ncnn-best-map-venv/config", YOLO_VERBOSE="False")
    block_network()


def check_model():
    if digest(SOURCE) != EXPECTED:
        raise ValueError("Unexpected source checkpoint hash")


def provenance():
    packages = ("ultralytics", "torch", "torchvision", "pnnx", "ncnn", "onnx", "numpy", "opencv-python")
    cpu = next((line.split(":", 1)[1].strip() for line in Path("/proc/cpuinfo").read_text().splitlines()
                if line.startswith("model name") and ":" in line), "unknown")
    return {"recorded_at_utc": datetime.now(timezone.utc).isoformat(), "platform": platform.platform(),
            "machine": platform.machine(), "cpu": cpu, "python": sys.version,
            "versions": {p: version(p) for p in packages},
            "artifacts": {str(size): {name: digest(ROOT / "models" / f"best_map_ncnn_{size}" / name)
                                      for name in ("model.ncnn.param", "model.ncnn.bin", "metadata.yaml")}
                          for size in (320, 640)}}


def export(size):
    check_model()
    target = ROOT / "models" / f"best_map_ncnn_{size}"
    validate_destination(SOURCE, target)
    offline_setup()
    import ncnn
    import pnnx
    from ultralytics import YOLO
    if pnnx.__version__ != "20260526":
        raise RuntimeError("Unexpected pnnx version")
    with tempfile.TemporaryDirectory(prefix="best-map-export-", dir="/tmp/opencode") as tmp:
        copied = Path(tmp) / "source.pt"
        shutil.copyfile(SOURCE, copied)
        model = YOLO(str(copied))
        if model.task != "detect" or model.names != {0: "knife", 1: "pistol"}:
            raise ValueError("Unexpected task or class mapping")
        previous_dir = Path.cwd()
        try:
            os.chdir(tmp)
            result = Path(model.export(format="ncnn", imgsz=size, batch=1, device="cpu", nms=False, half=False))
        finally:
            os.chdir(previous_dir)
        net = ncnn.Net()
        net.opt.use_fp16_storage = False
        net.opt.use_fp16_packed = False
        net.opt.use_fp16_arithmetic = False
        if net.load_param(str(result / "model.ncnn.param")) or net.load_model(str(result / "model.ncnn.bin")):
            raise RuntimeError("NCNN could not load exported files")
        inputs, outputs = list(net.input_names()), list(net.output_names())
        if len(inputs) != 1 or len(outputs) != 1:
            raise ValueError("Expected one input and one output")
        weight_layers = verify_fp32_weights(result / "model.ncnn.param", result / "model.ncnn.bin")
        target.mkdir(exist_ok=False)
        for name in ("model.ncnn.param", "model.ncnn.bin", "metadata.yaml"):
            shutil.copyfile(result / name, target / name)
        manifest = {"version": 1, "format": "yolov8-decoded-ncnn", "input_size": size,
                    "names": ["knife", "pistol"], "precision": "fp32", "param": "model.ncnn.param",
                    "bin": "model.ncnn.bin", "input_blob": inputs[0], "output_blob": outputs[0],
                    "sha256": {"param": digest(target / "model.ncnn.param"), "bin": digest(target / "model.ncnn.bin")},
                    "source_pt_sha256": EXPECTED, "export_versions": {"ncnn": ncnn.__version__, "pnnx": pnnx.__version__},
                    "pnnx_fp16": 0, "fp32_convolution_layers_verified": weight_layers}
        (target / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    check_model()
    print(json.dumps(manifest, indent=2))


def worker(backend, size, raw_path, runs, warmup):
    offline_setup()
    from ncnn_backend import load_manifest, preprocess, postprocess
    directory, manifest = load_manifest(ROOT / "models" / f"best_map_ncnn_{size}")
    if manifest["input_size"] != size or manifest.get("source_pt_sha256") != EXPECTED:
        raise ValueError("Manifest size or source checkpoint hash mismatch")
    import cv2
    import numpy as np
    cv2.setNumThreads(1)
    frame = np.random.default_rng(0).integers(0, 256, (240, 320, 3), dtype=np.uint8)
    if backend == "torch":
        import torch
        from ultralytics import YOLO
        torch.set_num_threads(1)
        network = YOLO(str(SOURCE)).model.float().eval().fuse(verbose=False)
        network.model[-1].export = True
        network.model[-1].format = "ncnn"

        def infer(tensor):
            with torch.inference_mode():
                return network(torch.from_numpy(tensor[None])).numpy()[0]
    else:
        import ncnn
        net = ncnn.Net()
        net.opt.num_threads = 1
        net.opt.use_fp16_storage = False
        net.opt.use_fp16_packed = False
        net.opt.use_fp16_arithmetic = False
        if net.load_param(str(directory / manifest["param"])) or net.load_model(str(directory / manifest["bin"])):
            raise RuntimeError("NCNN model load failed")

        def infer(tensor):
            extractor = net.create_extractor()
            if extractor.input(manifest["input_blob"], ncnn.Mat(tensor)):
                raise RuntimeError("NCNN input failed")
            status, output = extractor.extract(manifest["output_blob"])
            if status:
                raise RuntimeError("NCNN output failed")
            return np.array(output, copy=True)

    inference, total = [], []
    for i in range(warmup + runs):
        start = time.perf_counter()
        tensor, transform = preprocess(frame, size)
        begin = time.perf_counter()  # Includes backend setup and output conversion, not just graph execution.
        raw = infer(tensor)
        elapsed = time.perf_counter()
        detections = postprocess(raw, transform, 0.25, iou=0.7)
        end = time.perf_counter()
        if i >= warmup:
            inference.append((elapsed - begin) * 1000)
            total.append((end - start) * 1000)
    np.save(raw_path, raw)
    def summary(values):
        mean = statistics.mean(values)
        return {"samples_ms": values, "mean_ms": mean, "max_ms": max(values), "fps_from_mean": 1000 / mean}
    report = {"backend": backend, "size": size, "pid": os.getpid(), "inference": summary(inference),
              "total_preprocess_inference_postprocess": summary(total), "peak_rss_kib": resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
              "detections": detections, "output_shape": list(raw.shape)}
    print("REPORT=" + json.dumps(report), flush=True)


def measure(runs, warmup, output):
    check_model()
    validate_destination(SOURCE, output)
    offline_setup()
    import numpy as np
    results = []
    comparisons = []
    with tempfile.TemporaryDirectory(prefix="best-map-measure-", dir="/tmp/opencode") as tmp:
        for size in (640, 320):
            pair = []
            for backend in ("torch", "ncnn"):
                raw = Path(tmp) / f"{backend}-{size}.npy"
                command = [sys.executable, __file__, "worker", backend, str(size), str(raw), str(runs), str(warmup)]
                proc = subprocess.run(command, capture_output=True, text=True, timeout=300, check=True)
                report_line = next(line for line in proc.stdout.splitlines() if line.startswith("REPORT="))
                results.append(json.loads(report_line[7:]))
                pair.append(np.load(raw))
            if pair[0].shape != pair[1].shape:
                raise RuntimeError("Output shapes differ")
            error = np.abs(pair[0] - pair[1])
            comparisons.append({"size": size, "rtol": 0.001, "atol": 0.001,
                                "allclose": bool(np.allclose(pair[0], pair[1], rtol=0.001, atol=0.001)),
                                "max_abs_error": float(error.max()), "mean_abs_error": float(error.mean()),
                                "detections_exact_match": results[-2]["detections"] == results[-1]["detections"]})
    report = {"source_sha256": EXPECTED, "input": "synthetic random BGR 240x320, numpy seed 0",
              "device": "cpu", "threads": 1, "warmup": warmup, "iterations": runs,
              "confidence": 0.25, "iou": 0.7, "results": results, "comparisons": comparisons,
              "timing_definitions": {
                  "inference": "Backend call including PyTorch tensor/NumPy conversion or NCNN extractor setup and output copy; not graph-only time.",
                  "total_preprocess_inference_postprocess": "Preprocessing, backend call and postprocessing; NMS runs only when candidates reach it."
              },
              "provenance": provenance()}
    Path(output).write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))


def main():
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("network-probe")
    export_parser = sub.add_parser("export")
    export_parser.add_argument("size", type=int, choices=(320, 640))
    bench = sub.add_parser("measure")
    bench.add_argument("output")
    bench.add_argument("--runs", type=int, default=10)
    bench.add_argument("--warmup", type=int, default=3)
    child = sub.add_parser("worker")
    child.add_argument("backend", choices=("torch", "ncnn"))
    child.add_argument("size", type=int)
    child.add_argument("raw")
    child.add_argument("runs", type=int)
    child.add_argument("warmup", type=int)
    args = parser.parse_args()
    if args.command == "network-probe":
        offline_setup()
        code = "import socket; socket.socket()"
        result = subprocess.run([sys.executable, "-c", code], capture_output=True, text=True, timeout=10)
        if result.returncode == 0 or "Operation not permitted" not in result.stderr:
            raise RuntimeError("Child network filter was not verified")
        print("network blocked in child")
    elif args.command == "export":
        export(args.size)
    elif args.command == "measure":
        if args.runs < 1 or args.warmup < 0:
            raise ValueError("Invalid run counts")
        measure(args.runs, args.warmup, args.output)
    else:
        worker(args.backend, args.size, args.raw, args.runs, args.warmup)


if __name__ == "__main__":
    main()
