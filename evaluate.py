"""Evaluate a supplied local YOLO dataset; never fabricate metrics without labels."""
import argparse
import csv
import hashlib
import json
import math
import os
import sys
import tempfile
from datetime import datetime, timezone
from pathlib import Path

IMAGE_SUFFIXES = {".jpg", ".jpeg", ".png", ".bmp", ".webp", ".tif", ".tiff"}


def dataset_manifest(data_path, split="val"):
    import yaml
    data_path = Path(data_path).expanduser().resolve()
    if not data_path.is_file() or data_path.suffix.lower() not in {".yaml", ".yml"}:
        raise ValueError("Indique un YAML local de dataset existente.")
    data = yaml.safe_load(data_path.read_text())
    if not isinstance(data, dict) or "download" in data:
        raise ValueError("El dataset debe ser un objeto YAML local sin instrucciones download.")
    names = data.get("names")
    names = dict(enumerate(names)) if isinstance(names, list) else names
    if names != {0: "knife", 1: "pistol"}:
        raise ValueError("names debe ser {0: knife, 1: pistol}, en el orden del modelo.")
    root_value = str(data.get("path", "."))
    if "://" in root_value:
        raise ValueError("No se admiten datasets remotos.")
    root = Path(root_value).expanduser()
    root = (root if root.is_absolute() else data_path.parent / root).resolve()
    normalized = {"path": str(root), "names": names}
    for key in {"train", "val", split}:
        value = data.get(key)
        if not isinstance(value, str) or "://" in value:
            raise ValueError(f"{key} debe identificar un directorio local de imágenes.")
        directory = (root / value).resolve()
        if not directory.is_dir():
            raise ValueError(f"No existe el directorio {key}: {directory}")
        try:
            directory.relative_to(root / "images")
        except ValueError as exc:
            raise ValueError("Use la estructura estándar images/<split> y labels/<split>.") from exc
        normalized[key] = str(directory)
    images = sorted(p for p in Path(normalized[split]).rglob("*") if p.is_file() and p.suffix.lower() in IMAGE_SUFFIXES)
    if not images:
        raise ValueError("El split no contiene imágenes locales.")
    counts, negatives = {0: 0, 1: 0}, 0
    digest = hashlib.sha256()
    for image in images:
        label = root / "labels" / image.relative_to(root / "images").with_suffix(".txt")
        if not label.is_file():
            raise ValueError(f"Falta etiqueta explícita (vacía para negativo): {label}")
        text = label.read_text()
        digest.update(str(image.relative_to(root)).encode())
        digest.update(image.read_bytes())
        digest.update(text.encode())
        if not text.strip():
            negatives += 1
        for row in text.splitlines():
            if not row.strip():
                continue
            fields = row.split()
            try:
                if len(fields) != 5:
                    raise ValueError()
                cls = int(fields[0])
                x, y, width, height = map(float, fields[1:])
                if cls not in counts or not all(math.isfinite(v) for v in (x, y, width, height)):
                    raise ValueError()
                if not 0 < width <= 1 or not 0 < height <= 1 or not 0 <= x <= 1 or not 0 <= y <= 1:
                    raise ValueError()
                if x - width/2 < -1e-6 or x + width/2 > 1+1e-6 or y - height/2 < -1e-6 or y + height/2 > 1+1e-6:
                    raise ValueError()
            except ValueError as exc:
                raise ValueError(f"Etiqueta YOLO inválida: {label}: {row}") from exc
            counts[cls] += 1
    if not sum(counts.values()):
        raise ValueError("No hay cajas de referencia: no es posible medir recall/mAP del detector.")
    warnings = [f"Sin ground truth para {names[key]}; no interpretar métricas de esa clase." for key in counts if not counts[key]]
    if not negatives:
        warnings.append("No hay imágenes negativas explícitas; la evaluación no cubre ese escenario.")
    return normalized, {"images": len(images), "negative_images": negatives, "instances": counts,
                        "content_sha256": digest.hexdigest(), "warnings": warnings}


def evaluate(data_path, model_path, output, split="val", image_size=416, batch=1, threads=2, loader=None):
    normalized, dataset = dataset_manifest(data_path, split)
    model_path = Path(model_path).expanduser().resolve()
    if not model_path.is_file() or model_path.suffix != ".pt":
        raise ValueError("Indique un modelo .pt local existente y confiable.")
    if not 32 <= image_size <= 2048 or not 1 <= batch <= 16 or not 1 <= threads <= 64:
        raise ValueError("imgsz, batch o threads fuera de los límites permitidos.")
    if split not in {"val", "test"}:
        raise ValueError("El split debe ser val o test.")
    output = Path(output).expanduser().resolve()
    if output.exists():
        raise ValueError("La carpeta de salida ya existe; elija otra para preservar resultados.")
    os.environ["YOLO_OFFLINE"] = "true"
    if loader is None:
        import torch
        torch.set_num_threads(threads)
        from ultralytics import YOLO
        loader = YOLO
    model = loader(str(model_path))
    model_names = dict(enumerate(model.names)) if isinstance(model.names, list) else model.names
    if model_names != {0: "knife", 1: "pistol"}:
        raise ValueError("El orden de clases del modelo no coincide con las etiquetas suministradas.")
    import yaml
    output.mkdir(parents=True)
    # Only normalized local keys reach the framework; no download hooks from input YAML.
    with tempfile.TemporaryDirectory(prefix="linux-cam-evaluation-") as temporary:
        safe_yaml = Path(temporary) / "data.yaml"
        safe_yaml.write_text(yaml.safe_dump(normalized))
        metrics = model.val(data=str(safe_yaml), split=split, imgsz=image_size, batch=batch,
                            device="cpu", workers=0, plots=False, verbose=False,
                            conf=0.001, iou=0.7, project=str(output), name="validation", exist_ok=False)
    per_class = metrics.summary()
    report = {"created_utc": datetime.now(timezone.utc).isoformat(), "model": str(model_path),
        "model_sha256": hashlib.sha256(model_path.read_bytes()).hexdigest(), "data_yaml": str(Path(data_path).resolve()),
        "split": split, "dataset": dataset, "aggregate": dict(metrics.results_dict), "per_class": per_class,
        "parameters": {"imgsz": image_size, "batch": batch, "device": "cpu", "workers": 0, "threads": threads,
                       "conf": 0.001, "nms_iou": 0.7},
        "definitions": {"mAP50": "Average precision at IoU=0.50", "mAP50-95": "Average precision across IoU=0.50:0.05:0.95",
                        "precision_recall": "Official Ultralytics detector metrics at its selected operating point, not pixel accuracy or a fixed 0.5 confidence confusion count."}}
    (output / "metrics.json").write_text(json.dumps(report, ensure_ascii=False, indent=2, allow_nan=False))
    with (output / "per_class.csv").open("w", newline="") as target:
        writer = csv.DictWriter(target, fieldnames=list(dict.fromkeys(key for row in per_class for key in row)))
        writer.writeheader()
        writer.writerows(per_class)
    with (output / "aggregate.csv").open("w", newline="") as target:
        writer = csv.writer(target)
        writer.writerow(["metric", "value"])
        writer.writerows(report["aggregate"].items())
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data", required=True)
    parser.add_argument("--model", default=str(Path(__file__).resolve().parent.parent / "best.pt"))
    parser.add_argument("--output", required=True)
    parser.add_argument("--split", choices=("val", "test"), default="val")
    parser.add_argument("--imgsz", type=int, default=416)
    parser.add_argument("--batch", type=int, default=1)
    parser.add_argument("--threads", type=int, default=2)
    args = parser.parse_args()
    # This CLI is offline even when a dependency tries to fetch fonts or assets.
    # An audit hook is process-local and deliberately installed only by the CLI.
    def deny_network(event, arguments):
        if event in {"socket.connect", "socket.getaddrinfo"}:
            raise OSError("Evaluación offline: no se permiten conexiones ni descargas.")
    sys.addaudithook(deny_network)
    try:
        report = evaluate(args.data, args.model, args.output, args.split, args.imgsz, args.batch, args.threads)
    except (ValueError, OSError, ImportError) as exc:
        parser.exit(2, f"No se realizó la evaluación: {exc}\n")
    print(json.dumps(report, ensure_ascii=False, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
