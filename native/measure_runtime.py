#!/usr/bin/env python3
"""Read-only sampler for a running local linux_cam_daemon; never starts/stops it."""

from __future__ import annotations

import argparse
import csv
import glob
import json
import os
import statistics
import subprocess
import sys
import time
from datetime import datetime, timezone
from pathlib import Path
from urllib.parse import urlsplit
from urllib.request import Request, urlopen


CSV_FIELDS = [
    "timestamp_utc", "elapsed_s", "http_ok", "state", "source_status",
    "target", "precision", "preview_fps", "captured_fps", "inference_fps", "inference_ms",
    "inference_latency_ms", "frames_captured", "frames_inferred",
    "process_pid", "process_cpu_one_core_pct", "process_rss_bytes",
    "system_ram_total_bytes", "system_ram_free_bytes", "system_ram_available_bytes",
    "temperature_c", "error",
]


def local_status_url(value: str) -> str:
    parsed = urlsplit(value)
    if parsed.scheme not in {"http", "https"} or parsed.hostname not in {"127.0.0.1", "localhost", "::1"}:
        raise ValueError("--url debe apuntar a localhost; el sampler solo consulta el servicio local.")
    return value.rstrip("/") + ("" if parsed.path.rstrip("/").endswith("/status") else "/status")


def find_daemon_pid() -> int:
    matches = []
    for entry in os.scandir("/proc"):
        if not entry.name.isdecimal():
            continue
        try:
            raw = Path(entry.path, "cmdline").read_bytes().split(b"\0")
            args = [part.decode(errors="replace") for part in raw if part]
        except (OSError, PermissionError):
            continue
        if args and "linux_cam_daemon" in os.path.basename(args[0]) and "serve" in args[1:]:
            matches.append(int(entry.name))
    if len(matches) != 1:
        raise RuntimeError(f"Se esperaba un linux_cam_daemon serve local; encontrados: {matches}. Use --pid.")
    return matches[0]


def process_sample(pid: int, previous_ticks: int | None, previous_time: float | None):
    proc = Path("/proc", str(pid))
    stat = (proc / "stat").read_text()
    close = stat.rfind(")")
    if close < 0:
        raise RuntimeError(f"/proc/{pid}/stat no se pudo interpretar.")
    fields = stat[close + 2 :].split()
    ticks = int(fields[11]) + int(fields[12])
    rss_kb = 0
    for line in (proc / "status").read_text().splitlines():
        if line.startswith("VmRSS:"):
            rss_kb = int(line.split()[1])
            break
    now = time.monotonic()
    cpu = None
    if previous_ticks is not None and previous_time is not None and now > previous_time:
        hz = os.sysconf("SC_CLK_TCK")
        cpu = 100.0 * (ticks - previous_ticks) / hz / (now - previous_time)
    return ticks, now, cpu, rss_kb * 1024


def system_memory():
    try:
        result = subprocess.run(
            ["free", "-b"], check=True, capture_output=True, text=True, timeout=2,
            env={**os.environ, "LC_ALL": "C"},
        )
        for line in result.stdout.splitlines():
            columns = line.split()
            if columns and columns[0] == "Mem:" and len(columns) >= 7:
                return {
                    "total": int(columns[1]), "free": int(columns[3]),
                    "available": int(columns[6]), "source": "free -b",
                }
    except (OSError, subprocess.SubprocessError, ValueError):
        pass
    values = {}
    try:
        for line in Path("/proc/meminfo").read_text().splitlines():
            key, rest = line.split(":", 1)
            amount = int(rest.strip().split()[0]) * 1024
            values[key] = amount
    except (OSError, ValueError, IndexError):
        return {"total": None, "free": None, "available": None, "source": "unavailable"}
    return {
        "total": values.get("MemTotal"), "free": values.get("MemFree"),
        "available": values.get("MemAvailable"), "source": "/proc/meminfo",
    }


def temperature_c():
    samples = []
    for path in glob.glob("/sys/class/thermal/thermal_zone*/temp"):
        try:
            raw = float(Path(path).read_text().strip())
            samples.append(raw / 1000.0 if abs(raw) > 1000 else raw)
        except (OSError, ValueError):
            continue
    return max(samples) if samples else None


def read_status(url: str):
    request = Request(url, headers={"Accept": "application/json", "Cache-Control": "no-cache"})
    with urlopen(request, timeout=5) as response:
        if response.status != 200:
            raise RuntimeError(f"/status respondió HTTP {response.status}.")
        return json.loads(response.read().decode("utf-8"))


def summarize(rows):
    numeric = (
        "preview_fps", "inference_fps", "inference_ms", "inference_latency_ms",
        "process_cpu_one_core_pct", "process_rss_bytes", "system_ram_available_bytes",
        "temperature_c",
    )
    report = {}
    for name in numeric:
        values = [float(row[name]) for row in rows if row.get(name) not in ("", None)]
        if not values:
            report[name] = None
            continue
        ordered = sorted(values)
        report[name] = {
            "min": min(values), "mean": statistics.fmean(values),
            "p95": ordered[min(len(ordered) - 1, int(0.95 * (len(ordered) - 1)))],
            "max": max(values),
        }
    return report


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--url", default="http://127.0.0.1:3001", help="Base URL local del dashboard.")
    parser.add_argument("--pid", type=int, help="PID exacto del linux_cam_daemon; autodetecta si se omite.")
    parser.add_argument("--duration", type=float, default=60, help="Duración en segundos (default: 60).")
    parser.add_argument("--interval", type=float, default=1, help="Intervalo de muestreo en segundos (default: 1).")
    parser.add_argument("--output-dir", default=".runtime/measurements")
    args = parser.parse_args(argv)
    if args.duration <= 0 or args.interval <= 0:
        parser.error("--duration y --interval deben ser positivos.")
    try:
        status_url = local_status_url(args.url)
        pid = args.pid if args.pid is not None else find_daemon_pid()
        output_dir = Path(args.output_dir).expanduser()
        output_dir.mkdir(parents=True, exist_ok=True)
        stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
        csv_path = output_dir / f"runtime-{stamp}.csv"
        summary_path = output_dir / f"runtime-{stamp}.summary.json"
        started_at = datetime.now(timezone.utc)
        start = time.monotonic()
        end = start + args.duration
        next_sample = start
        previous_ticks = previous_cpu_time = None
        rows = []
        with csv_path.open("w", newline="", encoding="utf-8") as stream:
            writer = csv.DictWriter(stream, fieldnames=CSV_FIELDS)
            writer.writeheader()
            while time.monotonic() < end:
                now = time.monotonic()
                status = {}
                error = ""
                try:
                    status = read_status(status_url)
                except Exception as exc:  # Keep sampling and preserve endpoint errors in the CSV.
                    error = f"{type(exc).__name__}: {exc}"
                cpu = rss = None
                try:
                    previous_ticks, previous_cpu_time, cpu, rss = process_sample(
                        pid, previous_ticks, previous_cpu_time
                    )
                except (OSError, ValueError, IndexError, RuntimeError) as exc:
                    error = (error + "; " if error else "") + f"process: {exc}"
                instrumentation = status.get("instrumentation") or {}
                metrics = status.get("metrics") or {}
                backend = status.get("backend") or {}
                ram = system_memory()
                row = {
                    "timestamp_utc": datetime.now(timezone.utc).isoformat(),
                    "elapsed_s": round(now - start, 3),
                    "http_ok": bool(status),
                    "state": status.get("state", ""),
                    "source_status": status.get("source_status", ""),
                    "target": backend.get("target", ""),
                    "precision": backend.get("precision", ""),
                    "preview_fps": metrics.get("preview_fps", metrics.get("fps")),
                    "captured_fps": metrics.get("captured_fps", metrics.get("preview_fps", metrics.get("fps"))),
                    "inference_fps": metrics.get("inference_fps"),
                    "inference_ms": metrics.get("processing_ms"),
                    "inference_latency_ms": metrics.get("inference_latency_ms"),
                    "frames_captured": metrics.get("frames_captured"),
                    "frames_inferred": metrics.get("frames_inferred"),
                    "process_pid": pid,
                    "process_cpu_one_core_pct": cpu,
                    "process_rss_bytes": rss if rss is not None else instrumentation.get("process_rss_bytes"),
                    "system_ram_total_bytes": ram["total"],
                    "system_ram_free_bytes": ram["free"],
                    "system_ram_available_bytes": ram["available"],
                    "temperature_c": temperature_c(),
                    "error": error,
                }
                writer.writerow(row)
                stream.flush()
                rows.append(row)
                next_sample += args.interval
                delay = next_sample - time.monotonic()
                if delay > 0:
                    time.sleep(min(delay, max(0.0, end - time.monotonic())))
        summary = {
            "scope": "Muestreo local de solo lectura; no inicia, detiene ni configura el servicio.",
            "status_url": status_url,
            "process_pid": pid,
            "started_at_utc": started_at.isoformat(),
            "requested_duration_seconds": args.duration,
            "sample_count": len(rows),
            "csv": str(csv_path),
            "metrics": summarize(rows),
            "errors": [row["error"] for row in rows if row["error"]],
            "board_measurement": "Solo representa esta máquina y esta ejecución; no se extrapola a otra placa.",
        }
        summary_path.write_text(json.dumps(summary, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print(json.dumps(summary, indent=2, ensure_ascii=False))
        return 0 if rows and not summary["errors"] else 1
    except (OSError, RuntimeError, ValueError) as exc:
        print(str(exc), file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
