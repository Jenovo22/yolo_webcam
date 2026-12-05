"""Explicit local export, capture, INT8 calibration and ncnn diagnostics."""
from __future__ import annotations
import argparse
import json
import os
import platform
import signal
from pathlib import Path
import shutil
import subprocess
import sys
import time

NCNN_COMMIT = "b764ebb660a108562bd2754911c0b76a607ac91b"


def export_model(model, output, size=160, ncnn_commit=NCNN_COMMIT, precision="fp32", height=None):
    if precision not in {"fp32", "fp16"}:
        raise ValueError("Exportar fp32 o fp16; INT8 requiere calibrate.")
    width = size
    height = size if height is None else height
    for dim in (width, height):
        if type(dim) is not int or dim < 32 or dim > 2048 or dim % 32:
            raise ValueError("width/height deben ser múltiplos de 32 entre 32 y 2048.")
    from ncnn_backend import digest
    # Ultralytics can auto-install export extras: refuse that; use an isolated tooling env.
    os.environ["YOLO_AUTOINSTALL"] = "false"
    import ncnn
    import pnnx
    if pnnx.__version__ != "20260526":
        raise ValueError("Se requiere pnnx==20260526 por compatibilidad del exportador.")
    from ultralytics import YOLO
    model = Path(model).expanduser().resolve()
    output = Path(output).resolve()
    if not model.is_file():
        raise ValueError("Modelo .pt local ausente.")
    output.mkdir(parents=True, exist_ok=False)
    copied = output / "source.pt"
    shutil.copy2(model, copied)
    yolo = YOLO(str(copied))
    if yolo.task != "detect" or [yolo.names[i] for i in sorted(yolo.names)] != ["knife", "pistol"]:
        raise ValueError("Se requiere YOLOv8 detect con knife/pistol en ese orden.")
    # INT8 is a separate calibrated conversion, never quantize=8 here.
    imgsz = [height, width] if height != width else width
    result = Path(yolo.export(format="ncnn", imgsz=imgsz, device="cpu", batch=1, nms=False, quantize=16 if precision == "fp16" else None))
    for filename in ("model.ncnn.param", "model.ncnn.bin"):
        shutil.copy2(result / filename, output / filename)
    net = ncnn.Net()
    if net.load_param(str(output / "model.ncnn.param")) or net.load_model(str(output / "model.ncnn.bin")):
        raise RuntimeError("ncnn no puede cargar el modelo exportado.")
    inputs, outputs = list(net.input_names()), list(net.output_names())
    if len(inputs) != 1 or len(outputs) != 1:
        raise ValueError("Se requiere exactamente una entrada y una salida decodificada.")
    manifest = {"version": 1, "format": "yolov8-decoded-ncnn", "input_size": max(width, height),
        "input_width": width, "input_height": height,
        "names": ["knife", "pistol"], "precision": precision, "param": "model.ncnn.param",
        "bin": "model.ncnn.bin", "input_blob": inputs[0], "output_blob": outputs[0],
        "sha256": {"param": digest(output / "model.ncnn.param"), "bin": digest(output / "model.ncnn.bin")},
        "source_pt_sha256": digest(model), "ncnn_commit": ncnn_commit,
        "export_versions": {"ncnn": ncnn.__version__, "pnnx": pnnx.__version__},
        "calibration": None, "validation": "Pendiente de comparación numérica y evaluación con etiquetas."}
    (output / "manifest.json").write_text(json.dumps(manifest, indent=2))
    return manifest


def calibration_images(directory, minimum=30):
    directory = Path(directory).expanduser().resolve()
    files = sorted(p for p in directory.rglob("*") if p.is_file() and p.suffix.lower() in {".jpg", ".jpeg", ".png", ".bmp"})
    if len(files) < minimum:
        raise ValueError(f"Se requieren al menos {minimum} imágenes reales; encontradas {len(files)}. Recomendadas300+ variadas.")
    return files


def calibrate(directory, images, output, table_tool, int8_tool):
    from ncnn_backend import digest, load_manifest, manifest_dimensions, preprocess
    import cv2
    import numpy as np
    directory, manifest = load_manifest(directory)
    width, height = manifest_dimensions(manifest)
    if manifest["precision"] != "fp32":
        raise ValueError("Partir del modelo NCNN FP32, no recuantizar un artefacto INT8/FP16.")
    files = calibration_images(images)
    tools = [Path(table_tool).resolve(), Path(int8_tool).resolve()]
    if not all(p.is_file() and os.access(p, os.X_OK) for p in tools):
        raise ValueError("Faltan ejecutables ncnn2table/ncnn2int8 de la compilación host.")
    output = Path(output).resolve()
    if any(char.isspace() for char in str(output)) or "," in str(output):
        raise ValueError("La carpeta de salida de calibración no debe contener espacios ni comas.")
    output.mkdir(parents=True, exist_ok=False)
    samples = output / "calibration-inputs"
    samples.mkdir()
    provenance, npy_files = [], []
    for index, path in enumerate(files):
        frame = cv2.imread(str(path))
        if frame is None:
            raise ValueError(f"Imagen ilegible: {path}")
        tensor, _ = preprocess(frame, (width, height))
        sample = samples / f"{index:06d}.npy"
        np.save(sample, tensor, allow_pickle=False)
        npy_files.append(str(sample))
        provenance.append({"file": str(path), "sha256": digest(path)})
    filelist = output / "calibration-list.txt"
    filelist.write_text("\n".join(npy_files) + "\n")
    table = output / "calibration.table"
    table_args = [str(tools[0]), str(directory / manifest["param"]), str(directory / manifest["bin"]),
                  str(filelist), str(table), f"shape=[{width},{height},3]", "type=1", "method=kl", "thread=1"]
    with (output / "calibration.log").open("w") as log:
        subprocess.run(table_args, check=True, stdout=log, stderr=subprocess.STDOUT)
        if not table.is_file() or table.stat().st_size == 0:
            raise RuntimeError("La herramienta no produjo tabla de calibración.")
        subprocess.run([str(tools[1]), str(directory / manifest["param"]), str(directory / manifest["bin"]),
                        str(output / manifest["param"]), str(output / manifest["bin"]), str(table)],
                       check=True, stdout=log, stderr=subprocess.STDOUT)
    # Verify actual quantized convolution flags instead of trusting an export argument.
    lines = (output / manifest["param"]).read_text().splitlines()
    convs = [line.split() for line in lines if line.split() and line.split()[0] in {"Convolution", "ConvolutionDepthWise"}]
    quantized = sum(any(x.startswith("8=") and x != "8=0" for x in row) for row in convs)
    if not convs or quantized == 0:
        raise RuntimeError("No se detectaron convoluciones INT8; no se etiqueta el resultado como cuantizado.")
    manifest.update(precision="int8", sha256={"param": digest(output / manifest["param"]), "bin": digest(output / manifest["bin"])},
        calibration={"method": "kl", "preprocessing": "same RGB float32 CHW letterbox114 /255 as runtime",
                     "input_width": width, "input_height": height,
                     "count": len(files), "images": provenance, "quantized_convolutions": quantized,
                     "total_convolutions": len(convs)},
        validation="Cuantizado; pendiente de prueba runtime/latencia y precisión con datos etiquetados.")
    (output / "manifest.json").write_text(json.dumps(manifest, indent=2))
    return manifest


def native_probe(directory, library):
    # This function is called only by the explicit worker CLI path.
    import resource
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    print("stage: numpy-import", file=sys.stderr, flush=True)
    import numpy as np
    print("stage: native-library-and-model", file=sys.stderr, flush=True)
    from ncnn_backend import NativeRuntime
    runtime = NativeRuntime(directory, library)
    started = time.perf_counter()
    print("stage: native-inference", file=sys.stderr, flush=True)
    raw = runtime.infer(np.zeros((3, runtime.height, runtime.width), dtype=np.float32))
    if not np.isfinite(raw).all():
        raise RuntimeError("Salida nativa no finita.")
    report = {"ok": True, "target": runtime.lib.lc_ncnn_target().decode(), "precision": runtime.manifest["precision"],
              "input_width": runtime.width, "input_height": runtime.height,
              "shape": list(raw.shape), "first_inference_ms": (time.perf_counter()-started)*1000,
              "scope": "Carga/inferencia sintética; no precisión ni FPS sostenidos."}
    runtime.close()
    return report


def isolated_import(module, timeout=120):
    if module not in {"numpy", "cv2"}:
        raise ValueError("Solo se comprueban numpy y cv2.")
    code = ("import resource; resource.setrlimit(resource.RLIMIT_CORE,(0,0)); "
            "import importlib,json; m=importlib.import_module("+repr(module)+"); "
            "print(json.dumps({'version':getattr(m,'__version__','unknown')}))")
    try:
        result = subprocess.run([sys.executable, "-c", code], capture_output=True, text=True,
                                timeout=timeout, check=False)
    except subprocess.TimeoutExpired:
        return {"ok": False, "exit_code": None, "error": "Import timeout", "signal": None}
    report = {"ok": result.returncode == 0, "exit_code": result.returncode,
              "signal": None, "stderr_tail": result.stderr[-1500:]}
    if result.returncode < 0:
        try: report["signal"] = signal.Signals(-result.returncode).name
        except ValueError: report["signal"] = f"signal_{-result.returncode}"
    if result.returncode == 0:
        try: report.update(json.loads(result.stdout))
        except ValueError: report["stdout_tail"] = result.stdout[-1500:]
    return report


def diagnose_system(directory=None, library=None):
    """Read kernel metadata; isolate imports and optionally the requested native model."""
    def read(path, limit=16384):
        try: return Path(path).read_bytes()[:limit].replace(b"\0",b"\n").decode(errors="replace")
        except OSError as exc: return f"unavailable: {exc}"
    report = {"architecture": platform.machine(), "kernel": platform.release(),
              "device_tree_compatible": read("/proc/device-tree/compatible"),
              "cpuinfo": read("/proc/cpuinfo"),
              "ghostwrite": read("/sys/devices/system/cpu/vulnerabilities/ghostwrite"),
              "imports": {}, "native": None,
              "scope": "Diagnóstico local. SIGILL por sí solo no confirma bloqueo de RVV ni su causa."}
    config = read(f"/boot/config-{platform.release()}", 2_000_000)
    report["kernel_config"] = [line for line in config.splitlines()
        if "RISCV_ISA_XTHEADVECTOR" in line or "ERRATA_THEAD_GHOSTWRITE" in line]
    for module in ("numpy", "cv2"):
        print(f"Comprobando importación aislada de {module}...",file=sys.stderr,flush=True)
        report["imports"][module] = isolated_import(module)
    if bool(directory) != bool(library):
        raise ValueError("Indique juntos --model-dir y --library para probar el modelo.")
    if directory and library:
        from ncnn_backend import probe_report
        report["native"] = probe_report(directory, library)
    report["ok"] = all(item["ok"] for item in report["imports"].values()) and (report["native"] is None or report["native"]["ok"])
    return report


def compare(directory, library, model, image=None, runs=3):
    from ncnn_backend import NativeRuntime, preprocess, digest
    if runs < 1:
        raise ValueError("runs debe ser al menos1.")
    import cv2
    import numpy as np
    import torch
    from ultralytics import YOLO
    torch.set_num_threads(1)
    cv2.setNumThreads(1)
    runtime = NativeRuntime(directory, library)
    if digest(model) != runtime.manifest["source_pt_sha256"]:
        raise ValueError("El .pt de referencia no coincide con el hash de origen del manifest.")
    frame = cv2.imread(str(image)) if image else np.random.default_rng(0).integers(0,256,(240,320,3),dtype=np.uint8)
    if frame is None:
        raise ValueError("Imagen de comparación ilegible.")
    tensor, _ = preprocess(frame, (runtime.width, runtime.height))
    network = YOLO(str(model)).model.eval().fuse(verbose=False)
    network.model[-1].export = True
    network.model[-1].format = "ncnn"
    with torch.inference_mode():
        reference = network(torch.from_numpy(tensor[None])).numpy()[0]
    actual = runtime.infer(tensor).copy()
    error = np.abs(reference - actual)
    tolerance_ok = bool(np.allclose(reference,actual,rtol=1e-3,atol=1e-3))
    samples = []
    for _ in range(runs):
        started=time.perf_counter(); runtime.infer(tensor); samples.append((time.perf_counter()-started)*1000)
    runtime.close()
    return {"precision": runtime.manifest["precision"], "shape": list(actual.shape), "input": str(image) if image else "synthetic_random_seed0",
            "fp32_parity_rtol1e-3_atol1e-3": tolerance_ok, "max_abs_error": float(error.max()),
            "mean_abs_error": float(error.mean()), "native_inference_samples_ms": samples,
            "scope": "Paridad numérica en esta entrada; no precisión de detección ni rendimiento de otra placa."}


def benchmark_native(directory, library, image=None, runs=5, warmup=1):
    from ncnn_backend import NativeRuntime, preprocess, postprocess
    from inference import annotate
    import cv2
    import numpy as np
    import statistics
    if runs < 1 or warmup < 0:
        raise ValueError("runs>=1 y warmup>=0 requeridos.")
    cv2.setNumThreads(1)
    frame = cv2.imread(str(image)) if image else np.zeros((240,320,3),np.uint8)
    if frame is None:
        raise ValueError("Imagen ilegible.")
    print("Cargando runtime nativo; esta prueba no importa PyTorch...",file=sys.stderr,flush=True)
    started=time.perf_counter(); runtime=NativeRuntime(directory,library); load_ms=(time.perf_counter()-started)*1000
    samples=[]
    for index in range(1+warmup+runs):
        started=time.perf_counter()
        tensor,transform=preprocess(frame,(runtime.width, runtime.height))
        detections=postprocess(runtime.infer(tensor),transform,.5)
        annotate(frame,detections)
        elapsed=(time.perf_counter()-started)*1000
        if index==0:first_ms=elapsed
        elif index>warmup:samples.append(elapsed)
        print(f"Medición nativa {index+1}/{1+warmup+runs}: {elapsed:.2f}ms",file=sys.stderr,flush=True)
    report={"target":runtime.lib.lc_ncnn_target().decode(),"precision":runtime.manifest["precision"],
            "input_size":runtime.size,"input_width":runtime.width,"input_height":runtime.height,
            "input":str(image) if image else "synthetic_black_320x240",
            "load_ms":load_ms,"first_prediction_ms":first_ms,"samples_ms":samples,
            "median_ms":statistics.median(samples),"inference_fps_from_median":1000/statistics.median(samples),
            "scope":"Preprocesado + inferencia + NMS + anotación. Sin cámara/JPEG/HTTP ni evaluación de precisión."}
    runtime.close()
    return report


def capture(source, output, count=100, interval=1.0):
    import cv2
    if count < 30 or interval < 0.2:
        raise ValueError("Capturar al menos30 imágenes con intervalo mínimo0.2s.")
    output = Path(output).resolve()
    output.mkdir(parents=True, exist_ok=False)
    cap = cv2.VideoCapture(int(source) if source.isdecimal() else source, cv2.CAP_V4L2)
    try:
        if not cap.isOpened():
            raise RuntimeError("No se pudo abrir cámara; detenga primero la aplicación.")
        cap.set(cv2.CAP_PROP_FRAME_WIDTH,640); cap.set(cv2.CAP_PROP_FRAME_HEIGHT,480)
        saved, last = 0, -float("inf")
        while saved < count:
            ok, frame = cap.read()
            if not ok:
                raise RuntimeError("Falló lectura de cámara durante captura.")
            if time.monotonic()-last >= interval:
                if not cv2.imwrite(str(output/f"scene-{saved:05d}.jpg"),frame):
                    raise RuntimeError("Falló escritura de imagen.")
                saved += 1; last=time.monotonic()
                print(f"Capturadas {saved}/{count}: varíe escena, distancia e iluminación.",file=sys.stderr,flush=True)
        return {"saved": saved,"directory":str(output),"scope":"Captura real sin etiquetas; diversidad requiere supervisión humana."}
    finally:
        cap.release()


def main(argv=None):
    parser=argparse.ArgumentParser(description=__doc__)
    sub=parser.add_subparsers(dest="command",required=True)
    p=sub.add_parser("export"); p.add_argument("--model",required=True);p.add_argument("--output",required=True)
    p.add_argument("--size",type=int,default=160);p.add_argument("--height",type=int);p.add_argument("--ncnn-commit",default=NCNN_COMMIT)
    p.add_argument("--precision",choices=("fp32","fp16"),default="fp32")
    p=sub.add_parser("calibrate");p.add_argument("--model-dir",required=True);p.add_argument("--images",required=True)
    p.add_argument("--output",required=True);p.add_argument("--table-tool",required=True);p.add_argument("--int8-tool",required=True)
    for name in ("probe","compare"):
        p=sub.add_parser(name);p.add_argument("--model-dir",required=True);p.add_argument("--library",required=True)
        if name=="probe": p.add_argument("--worker",action="store_true",help=argparse.SUPPRESS)
        if name=="compare":
            p.add_argument("--model",required=True);p.add_argument("--image");p.add_argument("--runs",type=int,default=3)
    p=sub.add_parser("diagnose");p.add_argument("--model-dir");p.add_argument("--library")
    p=sub.add_parser("benchmark");p.add_argument("--model-dir",required=True);p.add_argument("--library",required=True)
    p.add_argument("--image");p.add_argument("--runs",type=int,default=5);p.add_argument("--warmup",type=int,default=1)
    p=sub.add_parser("capture");p.add_argument("--source",default="0");p.add_argument("--output",required=True)
    p.add_argument("--count",type=int,default=100);p.add_argument("--interval",type=float,default=1.0)
    args=parser.parse_args(argv)
    try:
        if args.command=="export": report=export_model(args.model,args.output,args.size,args.ncnn_commit,args.precision,args.height)
        elif args.command=="calibrate": report=calibrate(args.model_dir,args.images,args.output,args.table_tool,args.int8_tool)
        elif args.command=="probe":
            if args.worker: report=native_probe(args.model_dir,args.library)
            else:
                from ncnn_backend import probe_report
                report=probe_report(args.model_dir,args.library)
        elif args.command=="diagnose": report=diagnose_system(args.model_dir,args.library)
        elif args.command=="compare": report=compare(args.model_dir,args.library,args.model,args.image,args.runs)
        elif args.command=="benchmark": report=benchmark_native(args.model_dir,args.library,args.image,args.runs,args.warmup)
        else: report=capture(args.source,args.output,args.count,args.interval)
        print(json.dumps(report,indent=2,ensure_ascii=False))
        if args.command in {"probe", "diagnose"} and not report["ok"]:
            return 1
        if args.command=="compare" and report["precision"]=="fp32" and not report["fp32_parity_rtol1e-3_atol1e-3"]:
            return 1
        return 0
    except (OSError,ValueError,RuntimeError,ImportError,subprocess.SubprocessError) as exc:
        print(str(exc),file=sys.stderr);return 1

if __name__=="__main__":
    raise SystemExit(main())
