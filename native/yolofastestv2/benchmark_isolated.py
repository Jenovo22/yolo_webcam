"""Measure NCNN head extraction only; never start the application or use a camera."""
import argparse
import hashlib
import json
import math
import platform
from pathlib import Path
import resource
import statistics
import time


def validate_config(threads, warmup, duration, repetitions):
    if (threads not in (1, 2, 4) or not math.isfinite(warmup) or warmup < 15 or
            not math.isfinite(duration) or duration < 60 or repetitions < 1):
        raise ValueError("Require threads 1/2/4, warmup >= 15 s, duration >= 60 s and repetitions >= 1")


def summarize(samples, elapsed):
    if not samples or not math.isfinite(elapsed) or elapsed <= 0:
        raise ValueError("A positive elapsed time and at least one sample are required")
    values = sorted(samples)
    nearest = lambda p: values[math.ceil(p * len(values)) - 1]
    return {"count": len(values), "mean_ms": statistics.fmean(values),
            "median_ms": statistics.median(values), "p95_ms": nearest(.95),
            "p99_ms": nearest(.99), "max_ms": values[-1],
            "elapsed_seconds": elapsed, "fps": len(values) / elapsed}


def read_cpu_ticks():
    try:
        lines = Path("/proc/stat").read_text().splitlines()
    except OSError:
        return {}
    result = {}
    for line in lines:
        fields = line.split()
        if fields and fields[0].startswith("cpu") and fields[0][3:].isdigit():
            values = [int(item) for item in fields[1:]]
            if len(values) >= 4:
                result[fields[0]] = (sum(values[:8]), values[3] + (values[4] if len(values) > 4 else 0))
    return result


def cpu_percent(before, after):
    result = {}
    for core in sorted(before.keys() & after.keys()):
        total = after[core][0] - before[core][0]
        idle = after[core][1] - before[core][1]
        if total > 0 and 0 <= idle <= total:
            result[core] = 100.0 * (total - idle) / total
    return result


def verified_model(directory):
    manifest = json.loads((directory / "manifest.json").read_text())
    if (manifest.get("format") != "yolofastestv2-ncnn" or manifest.get("version") != 1 or
            manifest.get("input_size") != 352 or manifest.get("input_width") != 352 or
            manifest.get("input_height") != 352 or manifest.get("precision") != "fp32" or
            manifest.get("weight_storage") != "fp32"):
        raise ValueError("Expected manifest declarations for a 352x352 FP32 YOLO-FastestV2 model")
    for key in ("param", "bin"):
        name = manifest.get(key)
        if not isinstance(name, str) or Path(name).name != name or name in (".", ".."):
            raise ValueError("Invalid model artifact name")
        artifact = directory / name
        if artifact.is_symlink() or artifact.resolve().parent != directory.resolve():
            raise ValueError("Model artifacts must be regular local files")
        digest = hashlib.sha256(artifact.read_bytes()).hexdigest()
        if digest != manifest.get("sha256", {}).get(key):
            raise ValueError("Model artifact hash mismatch: " + key)
    if (not isinstance(manifest.get("input_blob"), str) or not manifest["input_blob"] or
            not isinstance(manifest.get("output_blobs"), list) or len(manifest["output_blobs"]) != 2 or
            any(not isinstance(x, str) or not x for x in manifest["output_blobs"]) or
            manifest["output_blobs"][0] == manifest["output_blobs"][1]):
        raise ValueError("Invalid input or output blob names")
    return manifest


def run(directory, threads, warmup, duration, repetitions):
    validate_config(threads, warmup, duration, repetitions)
    manifest = verified_model(directory)
    import ncnn
    import numpy as np

    net = ncnn.Net()
    net.opt.num_threads = threads
    net.opt.use_vulkan_compute = False
    net.opt.use_fp16_packed = False
    net.opt.use_fp16_storage = False
    net.opt.use_fp16_arithmetic = False
    if net.load_param(str(directory / manifest["param"])) != 0 or net.load_model(str(directory / manifest["bin"])) != 0:
        raise RuntimeError("NCNN model load failed")
    tensor = ncnn.Mat(np.zeros((1, 3, 352, 352), dtype=np.float32), batch_index=0).clone()

    def extract():
        with net.create_extractor() as extractor:
            if extractor.input(manifest["input_blob"], tensor) != 0:
                raise RuntimeError("Input blob failed")
            started = time.perf_counter()
            outputs = []
            for name in manifest["output_blobs"]:
                status, output = extractor.extract(name)
                if status != 0:
                    raise RuntimeError("Output blob failed: " + name)
                outputs.append(output)
            elapsed_ms = (time.perf_counter() - started) * 1000
        return elapsed_ms, outputs

    results = []
    for _ in range(repetitions):
        deadline = time.perf_counter() + warmup
        while time.perf_counter() < deadline:
            _, outputs = extract()
        shapes = [list(output.numpy(batch_index=0).shape) for output in outputs]
        if shapes != [[1, 22, 22, 17], [1, 11, 11, 17]]:
            raise RuntimeError("Unexpected head shapes: " + repr(shapes))
        cpu_before = read_cpu_ticks()
        samples = []
        start = time.perf_counter()
        deadline = start + duration
        while time.perf_counter() < deadline:
            sample, _ = extract()
            samples.append(sample)
        elapsed = time.perf_counter() - start
        cpu_after = read_cpu_ticks()
        results.append({**summarize(samples, elapsed), "latencies_ms": samples,
                        "system_cpu_percent_per_core": cpu_percent(cpu_before, cpu_after),
                        "process_peak_rss_kib": resource.getrusage(resource.RUSAGE_SELF).ru_maxrss})
    return {"scope": "ncnn_python_head_extraction_only_not_full_system", "platform": platform.platform(),
            "processor": platform.processor(), "threads": threads, "warmup_seconds": warmup,
            "minimum_measurement_seconds": duration, "repetitions": repetitions,
            "input": "synthetic_zero_nchw_1x3x352x352", "limiter": "not_used",
            "model_hashes": manifest["sha256"], "head_shapes": shapes, "results": results,
            "temperature_c": None, "cpu_frequency": None, "deadlines": None, "drops": None,
            "limitations": ["No camera, preprocessing, decoding, postprocessing or system throughput measured",
                            "FP32 weight storage is a manifest declaration; hashes do not validate encoding",
                            "Temperature, frequency, deadline and drop telemetry not collected",
                            "Per-core CPU is system-wide; RSS is process lifetime peak on Linux",
                            "Candidate anchor mapping and positive-class accuracy remain unverified"]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model", type=Path, required=True)
    parser.add_argument("--threads", type=int, choices=(1, 2, 4), required=True)
    parser.add_argument("--warmup", type=float, default=15)
    parser.add_argument("--duration", type=float, default=60)
    parser.add_argument("--repetitions", type=int, default=3)
    parser.add_argument("--output", type=Path, required=True, help="New JSON file outside the repository")
    args = parser.parse_args()
    try:
        validate_config(args.threads, args.warmup, args.duration, args.repetitions)
        if args.output.resolve().is_relative_to(Path(__file__).resolve().parents[2]):
            raise ValueError("Output must be outside the repository")
        with args.output.open("x", encoding="utf-8") as output:
            report = run(args.model, args.threads, args.warmup, args.duration, args.repetitions)
            json.dump(report, output, allow_nan=False)
            output.write("\n")
        print(f"Results saved to {args.output}")
    except (OSError, ValueError, ImportError, RuntimeError) as exc:
        parser.exit(2, f"Benchmark failed: {exc}\n")


if __name__ == "__main__":
    main()
