#!/usr/bin/env python3
"""Reproducible Raspberry Pi 4 ncnn benchmark runner using Python stdlib only."""

from __future__ import annotations

import argparse
import csv
import hashlib
import json
import os
import platform
import re
import subprocess
from datetime import datetime, timezone
from pathlib import Path

DEFAULT_MODELS = (
    "models/best_map_ncnn_320",
    "models/best_map_ncnn_640",
    "models/ncnn160-fp32",
    "models/yolofastestv2_coco_352",
)

CSV_FIELDS = (
    "timestamp_utc",
    "status",
    "board",
    "os",
    "arch",
    "commit",
    "model",
    "model_bin_sha256",
    "target",
    "precision",
    "input_width",
    "input_height",
    "threads",
    "confidence_threshold",
    "runs",
    "warmup",
    "load_ms",
    "first_prediction_ms",
    "median_ms",
    "p95_ms",
    "mean_ms",
    "inference_fps_from_median",
    "preprocess_median_ms",
    "network_median_ms",
    "postprocess_median_ms",
    "rss_kb",
    "temp_before_c",
    "temp_after_c",
    "throttled_before",
    "throttled_after",
    "cpu_freq_khz",
    "error",
)


def read_text_or_none(path: Path) -> str | None:
    """Read a sysfs or procfs text file safely, stripping trailing nulls."""
    try:
        raw = path.read_bytes().replace(b"\x00", b"").decode("utf-8", errors="replace").strip()
        return raw or None
    except OSError:
        return None


def run_capture(cmd: list[str], cwd: Path | None = None) -> str | None:
    """Execute a small read-only helper command and return stdout on success."""
    try:
        res = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, timeout=10, check=True)
        out = res.stdout.strip()
        return out or None
    except (OSError, subprocess.SubprocessError):
        return None


def detect_os_pretty_name() -> str:
    """Read PRETTY_NAME from /etc/os-release if available."""
    raw = read_text_or_none(Path("/etc/os-release"))
    if not raw:
        return platform.platform()
    for line in raw.splitlines():
        if line.startswith("PRETTY_NAME="):
            return line.split("=", 1)[1].strip().strip('"')
    return platform.platform()


def read_temp_c() -> str:
    """Read SoC temperature in Celsius from thermal_zone0 or vcgencmd."""
    sysfs = read_text_or_none(Path("/sys/class/thermal/thermal_zone0/temp"))
    if sysfs is not None:
        try:
            return f"{int(sysfs) / 1000.0:.1f}"
        except ValueError:
            pass
    vc = run_capture(["vcgencmd", "measure_temp"])
    if vc:
        match = re.search(r"([0-9]+(?:\.[0-9]+)?)", vc)
        if match:
            return match.group(1)
    return ""


def read_throttled() -> str:
    """Read Raspberry Pi vcgencmd throttling flags when available."""
    vc = run_capture(["vcgencmd", "get_throttled"])
    if not vc:
        return ""
    if "=" in vc:
        return vc.split("=", 1)[1].strip()
    return vc


def read_cpu_freq_khz() -> str:
    """Read current cpu0 scaling frequency in kHz."""
    return read_text_or_none(Path("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq")) or ""


def sha256_file(path: Path) -> str:
    """Compute SHA-256 hex digest of a file without loading it all at once."""
    if not path.is_file():
        return ""
    h = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def resolve_model_bin_sha256(model_dir: Path) -> str:
    """Hash the model .bin file declared in manifest.json or model.ncnn.bin."""
    manifest_path = model_dir / "manifest.json"
    if manifest_path.is_file():
        try:
            data = json.loads(manifest_path.read_text(encoding="utf-8"))
            bin_name = data.get("bin")
            if isinstance(bin_name, str) and bin_name:
                return sha256_file(model_dir / bin_name)
        except (OSError, ValueError):
            pass
    return sha256_file(model_dir / "model.ncnn.bin")


def run_single_benchmark(
    daemon: Path,
    repo_root: Path,
    model_spec: str,
    threads: int,
    runs: int,
    warmup: int,
    image_path: str | None,
    system_meta: dict[str, str],
    confidence: float = 0.3,
) -> dict[str, object]:
    """Execute one daemon benchmark run and return a flat CSV-ready row."""
    model_path = Path(model_spec)
    resolved_model = model_path if model_path.is_absolute() else (repo_root / model_path)
    temp_before = read_temp_c()
    throttled_before = read_throttled()

    row: dict[str, object] = {
        "timestamp_utc": datetime.now(timezone.utc).isoformat(),
        "status": "error",
        "board": system_meta["board"],
        "os": system_meta["os"],
        "arch": system_meta["arch"],
        "commit": system_meta["commit"],
        "model": model_spec,
        "model_bin_sha256": resolve_model_bin_sha256(resolved_model),
        "target": "",
        "precision": "",
        "input_width": "",
        "input_height": "",
        "threads": threads,
        "confidence_threshold": confidence,
        "runs": runs,
        "warmup": warmup,
        "load_ms": "",
        "first_prediction_ms": "",
        "median_ms": "",
        "p95_ms": "",
        "mean_ms": "",
        "inference_fps_from_median": "",
        "preprocess_median_ms": "",
        "network_median_ms": "",
        "postprocess_median_ms": "",
        "rss_kb": "",
        "temp_before_c": temp_before,
        "temp_after_c": "",
        "throttled_before": throttled_before,
        "throttled_after": "",
        "cpu_freq_khz": "",
        "error": "",
    }

    cmd = [
        str(daemon),
        "benchmark",
        "--model-dir",
        str(resolved_model),
        "--threads",
        str(threads),
        "--runs",
        str(runs),
        "--warmup",
        str(warmup),
        "--conf",
        str(confidence),
    ]
    if image_path:
        cmd.extend(["--image", image_path])

    try:
        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=600)
    except (OSError, subprocess.SubprocessError) as exc:
        row["temp_after_c"] = read_temp_c()
        row["throttled_after"] = read_throttled()
        row["cpu_freq_khz"] = read_cpu_freq_khz()
        row["error"] = str(exc)
        return row

    row["temp_after_c"] = read_temp_c()
    row["throttled_after"] = read_throttled()
    row["cpu_freq_khz"] = read_cpu_freq_khz()

    if proc.returncode != 0:
        err_msg = (proc.stderr or proc.stdout or f"exit code {proc.returncode}").strip()
        row["error"] = err_msg.replace("\n", " ")[:400]
        return row

    try:
        payload = json.loads(proc.stdout)
    except ValueError as exc:
        row["error"] = f"Invalid benchmark JSON: {exc}"
        return row

    row["status"] = "ok"
    for field in (
        "target",
        "precision",
        "input_width",
        "input_height",
        "load_ms",
        "first_prediction_ms",
        "median_ms",
        "p95_ms",
        "mean_ms",
        "inference_fps_from_median",
        "rss_kb",
    ):
        if field in payload:
            row[field] = payload[field]
    stages = payload.get("stages_ms", {})
    for stage in ("preprocess", "network", "postprocess"):
        row[f"{stage}_median_ms"] = stages.get(stage, {}).get("median", "")
    return row


def format_num(value: object, digits: int = 2) -> str:
    """Format numeric values concisely for the Markdown summary table."""
    if value == "" or value is None:
        return "-"
    try:
        return f"{float(value):.{digits}f}"
    except (TypeError, ValueError):
        return str(value)


def write_summary(output_path: Path, rows: list[dict[str, object]], system_meta: dict[str, str]) -> None:
    """Write a readable Markdown report alongside benchmark.csv."""
    lines = [
        "# Raspberry Pi 4 ncnn Benchmark Summary",
        "",
        f"- Generated (UTC): `{datetime.now(timezone.utc).isoformat()}`",
        f"- Board: `{system_meta['board']}`",
        f"- OS: `{system_meta['os']}`",
        f"- Architecture: `{system_meta['arch']}`",
        f"- Commit: `{system_meta['commit']}`",
        "",
        "| Model | Threads | Precision | Input | Status | Median (ms) | p95 (ms) | FPS (median) | RSS (MB) | Temp before/after (C) | Throttled |",
        "|---|---:|---|---|---|---:|---:|---:|---:|---|---|",
    ]
    for row in rows:
        rss_mb = ""
        if row["rss_kb"] not in ("", None):
            try:
                rss_mb = f"{float(row['rss_kb']) / 1024.0:.1f}"
            except (TypeError, ValueError):
                rss_mb = ""
        input_dim = (
            f"{row['input_width']}x{row['input_height']}"
            if row["input_width"] != "" and row["input_height"] != ""
            else "-"
        )
        temps = f"{row['temp_before_c'] or '-'} -> {row['temp_after_c'] or '-'}"
        throttled = row["throttled_after"] or row["throttled_before"] or "-"
        status = str(row["status"])
        if status != "ok" and row["error"]:
            status = f"error: {row['error']}"
        lines.append(
            f"| `{row['model']}` | {row['threads']} | {row['precision'] or '-'} | {input_dim} | "
            f"{status} | {format_num(row['median_ms'])} | {format_num(row['p95_ms'])} | "
            f"{format_num(row['inference_fps_from_median'])} | {rss_mb or '-'} | {temps} | `{throttled}` |"
        )
    lines.append("")
    output_path.write_text("\n".join(lines), encoding="utf-8")


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Run reproducible ncnn benchmarks across models and thread counts.")
    parser.add_argument("--daemon", required=True, help="Path to linux_cam_daemon binary.")
    parser.add_argument(
        "--models",
        default=",".join(DEFAULT_MODELS),
        help="Comma-separated model directories (relative to repo root or absolute).",
    )
    parser.add_argument(
        "--threads",
        default="1,2,3,4",
        help="Comma-separated thread counts to test.",
    )
    parser.add_argument("--runs", type=int, default=30, help="Measured inference runs per configuration.")
    parser.add_argument("--warmup", type=int, default=5, help="Warmup runs before measurement.")
    parser.add_argument("--confidence", type=float, default=0.3, help="Detection confidence used for postprocessing (default 0.3).")
    parser.add_argument("--image", default=None, help="Optional input image path for realistic frame benchmarking.")
    parser.add_argument("--output-dir", required=True, help="Directory where benchmark.csv and summary.md are written.")
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    repo_root = Path(__file__).resolve().parent.parent
    daemon = Path(args.daemon).expanduser().resolve()
    if not daemon.is_file() or not os.access(daemon, os.X_OK):
        raise SystemExit(f"Daemon binary is missing or not executable: {daemon}")

    models = [item.strip() for item in args.models.split(",") if item.strip()]
    threads_list = [int(item.strip()) for item in args.threads.split(",") if item.strip()]
    if not 0 <= args.confidence <= 1:
        raise SystemExit("--confidence must be between 0 and 1.")
    if not models or not threads_list:
        raise SystemExit("--models and --threads must each contain at least one value.")

    output_dir = Path(args.output_dir).expanduser().resolve()
    output_dir.mkdir(parents=True, exist_ok=True)

    system_meta = {
        "board": read_text_or_none(Path("/proc/device-tree/model")) or "unknown",
        "os": detect_os_pretty_name(),
        "arch": platform.machine(),
        "commit": run_capture(["git", "rev-parse", "--short", "HEAD"], cwd=repo_root) or "unknown",
    }

    rows: list[dict[str, object]] = []
    for model_spec in models:
        for threads in threads_list:
            row = run_single_benchmark(
                daemon=daemon,
                repo_root=repo_root,
                model_spec=model_spec,
                threads=threads,
                runs=args.runs,
                warmup=args.warmup,
                image_path=args.image,
                system_meta=system_meta,
                confidence=args.confidence,
            )
            rows.append(row)

    csv_path = output_dir / "benchmark.csv"
    with csv_path.open("w", newline="", encoding="utf-8") as fh:
        writer = csv.DictWriter(fh, fieldnames=CSV_FIELDS)
        writer.writeheader()
        writer.writerows(rows)

    summary_path = output_dir / "summary.md"
    write_summary(summary_path, rows, system_meta)
    print(f"Wrote {csv_path} and {summary_path} ({len(rows)} runs)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
