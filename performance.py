"""CPU profile, local benchmark and INT8 capability checks; never opens a camera."""
from __future__ import annotations

import argparse
from dataclasses import asdict, replace
import json
import os
from pathlib import Path
import platform
import shutil
import statistics
import sys
import time

from config import ConfigStore, Settings, lichee_d1_settings


def apply_profile(store, apply=False, app_stopped=False, model=None):
    """Preview by default; an explicit stopped assertion is required for writes."""
    if apply and not app_stopped:
        raise ValueError("Detenga la aplicación y añada --app-stopped antes de --apply.")
    configured, old = store.load()
    settings = lichee_d1_settings(old)
    if model is not None:
        settings = Settings.parse(asdict(replace(settings, model_path=str(Path(model).expanduser().resolve()))))
    report = {"profile": "lichee-d1", "applied": False, "configured": configured,
              "path": str(store.path), "settings": asdict(settings), "backup": None,
              "warning": "La entrada 320 conserva más detalle que 160, pero no garantiza precisión ni rendimiento en Lichee; evalúe escenas reales."}
    if apply:
        if store.path.exists():
            backup = store.path.with_name(f"config.before-lichee-{time.time_ns()}.json")
            shutil.copy2(store.path, backup)
            report["backup"] = str(backup)
        store.save(settings, configured=configured)
        report["applied"] = True
    return report


def apply_manual_profile(store, apply=False, app_stopped=False, model=None, image_size=320):
    if apply and not app_stopped:
        raise ValueError("Detenga la aplicación y añada --app-stopped antes de --apply.")
    configured, old = store.load()
    settings = Settings.parse(asdict(replace(old, detection_mode="manual", image_size=image_size,
        width=320, height=240, fps=5, jpeg_quality=75, inference_threads=1,
        model_path=str(Path(model).expanduser().resolve()) if model else old.model_path)))
    report = {"profile":"manual-snapshot", "applied":False, "configured":configured,
              "path":str(store.path), "settings":asdict(settings), "backup":None,
              "warning":"La inferencia está fijada por defecto en 320; evalúe precisión y duración en la Lichee con escenas reales."}
    if apply:
        if store.path.exists():
            backup=store.path.with_name(f"config.before-manual-{time.time_ns()}.json")
            shutil.copy2(store.path,backup);report["backup"]=str(backup)
        store.save(settings, configured=configured)
        report["applied"]=True
    return report


def quantization_capabilities(torch_module=None):
    """Smoke test of the current backend, not model calibration/quantization."""
    report = {"architecture": platform.machine(), "supported_engines": [], "engine": None,
              "int8_conv_smoke": "unavailable", "error": None,
              "scope": "Solo Conv2d INT8 mínima; no acredita YOLO INT8, aceleración ni NPU."}
    try:
        if torch_module is None:
            print("Cargando PyTorch para comprobar INT8; puede tardar en la Lichee...", file=sys.stderr, flush=True)
            import torch as torch_module
        torch = torch_module
        report["torch"] = torch.__version__
        report["supported_engines"] = list(torch.backends.quantized.supported_engines)
        report["engine"] = torch.backends.quantized.engine
        if report["engine"] in {None, "", "none"}:
            report["error"] = "No hay motor cuantizado activo. No se fuerza un motor de otra arquitectura."
            return report
        # Keep global backend selection unchanged. All tensors are small CPU tensors.
        with torch.inference_mode():
            image = torch.quantize_per_tensor(torch.ones(1, 3, 8, 8), 0.1, 128, torch.quint8)
            weight = torch.quantize_per_tensor(torch.ones(2, 3, 3, 3), 0.1, 0, torch.qint8)
            packed = torch.ops.quantized.conv2d_prepack(weight, torch.zeros(2),
                                                      [1, 1], [0, 0], [1, 1], 1)
            output = torch.ops.quantized.conv2d(image, packed, 0.1, 128)
            if tuple(output.shape) != (1, 2, 6, 6) or not output.is_quantized:
                raise RuntimeError("Salida Conv2d INT8 inesperada.")
        report["int8_conv_smoke"] = "passed"
    except Exception as exc:
        report["int8_conv_smoke"] = "failed"
        report["error"] = f"{type(exc).__name__}: {exc}"
    return report


def benchmark(model, sizes, runs=5, warmup=1, image=None, threads=1):
    if os.environ.get("LINUX_CAM_BACKEND", "torch") != "torch":
        raise ValueError("Este benchmark solo mide PyTorch CPU; use ncnn_tools.py benchmark para el backend ncnn.")
    print("Cargando librerías para benchmark CPU; puede tardar en la Lichee...", file=sys.stderr, flush=True)
    import cv2
    import numpy as np
    import torch
    import ultralytics
    from inference import Detector
    if runs < 1 or warmup < 0:
        raise ValueError("runs debe ser >=1 y warmup >=0.")
    frame = cv2.imread(str(image)) if image else np.zeros((240, 320, 3), dtype=np.uint8)
    if frame is None:
        raise ValueError(f"No se pudo leer la imagen local: {image}")
    if threads:
        cv2.setNumThreads(threads)
    report = {"architecture": platform.machine(), "input": str(image) if image else "synthetic_black_320x240",
              "synthetic": image is None, "runs": runs, "warmup": warmup, "threads": threads,
              "device": "cpu", "frame_shape": list(frame.shape),
              "versions": {"torch": torch.__version__, "opencv": cv2.__version__,
                           "ultralytics": ultralytics.__version__},
              "model": str(Path(model).expanduser().resolve()), "results": [],
              "scope": "Inferencia + anotación; sin cámara, JPEG, HTTP ni métricas de precisión. No es FPS del dashboard."}
    for size in sizes:
        # Validate before loading a model and release each instance between sizes.
        settings = Settings.parse(asdict(replace(Settings(), model_path=report["model"],
                                                image_size=size, inference_threads=threads)))
        detector = Detector(settings, device="cpu")
        print(f"Tamaño {size}: cargando modelo...", file=sys.stderr, flush=True)
        started = time.perf_counter()
        detector.initialize()
        load_ms = (time.perf_counter() - started) * 1000
        print(f"Tamaño {size}: primera inferencia, luego {warmup} calentamientos y {runs} mediciones...",
              file=sys.stderr, flush=True)
        started = time.perf_counter()
        detector.predict(frame)
        cold_ms = (time.perf_counter() - started) * 1000
        for _ in range(warmup):
            detector.predict(frame)
        samples = []
        for _ in range(runs):
            started = time.perf_counter()
            detector.predict(frame)
            samples.append((time.perf_counter() - started) * 1000)
        median = statistics.median(samples)
        # Inspect actual preprocessing outside timed samples (rect/stride can change H/W).
        tensor_shape = list(detector.model.predictor.preprocess([frame]).shape)
        report["results"].append({"requested_image_size": size,
            "input_tensor_shape": tensor_shape, "load_ms": load_ms,
            "first_prediction_ms": cold_ms, "samples_ms": samples, "median_ms": median,
            "mean_ms": statistics.mean(samples), "inference_fps_from_median": 1000 / median})
        del detector
    return report


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    profile = commands.add_parser("profile", help="Previsualizar/aplicar perfil CPU de Lichee D1")
    profile.add_argument("--apply", action="store_true")
    profile.add_argument("--app-stopped", action="store_true", help="Confirma que detuvo la aplicación")
    profile.add_argument("--state-dir", type=Path)
    profile.add_argument("--model", help="Ruta local; si se omite conserva el modelo guardado")
    manual = commands.add_parser("manual-profile", help="Vista previa y detección de una captura al pulsar")
    manual.add_argument("--apply",action="store_true")
    manual.add_argument("--app-stopped",action="store_true")
    manual.add_argument("--state-dir",type=Path)
    manual.add_argument("--model")
    manual.add_argument("--image-size",type=int,default=320)
    commands.add_parser("capabilities", help="Comprobar backend Conv2d INT8 real")
    bench = commands.add_parser("benchmark", help="Medir inferencia sin abrir cámara")
    bench.add_argument("--model", default=str(Path(__file__).resolve().parent / "best.pt"))
    bench.add_argument("--sizes", nargs="+", type=int, default=[160, 192, 320])
    bench.add_argument("--runs", type=int, default=5)
    bench.add_argument("--warmup", type=int, default=1)
    bench.add_argument("--threads", type=int, default=1)
    bench.add_argument("--image", type=Path, help="Imagen local representativa, preferible al negro sintético")
    bench.add_argument("--output", type=Path, help="JSON nuevo; no sobrescribe archivos existentes")
    args = parser.parse_args(argv)
    try:
        if args.command == "profile":
            report = apply_profile(ConfigStore(args.state_dir), args.apply, args.app_stopped, args.model)
        elif args.command == "manual-profile":
            report = apply_manual_profile(ConfigStore(args.state_dir),args.apply,args.app_stopped,args.model,args.image_size)
        elif args.command == "capabilities":
            report = quantization_capabilities()
        else:
            if args.output and args.output.exists():
                raise ValueError(f"El archivo de salida ya existe: {args.output}")
            report = benchmark(args.model, args.sizes, args.runs, args.warmup, args.image, args.threads)
            if args.output:
                args.output.parent.mkdir(parents=True, exist_ok=True)
                with args.output.open("x") as target:
                    json.dump(report, target, ensure_ascii=False, indent=2)
        print(json.dumps(report, ensure_ascii=False, indent=2))
        return 0
    except (ValueError, OSError, RuntimeError, ImportError) as exc:
        print(json.dumps({"error": str(exc)}, ensure_ascii=False), file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
