#!/usr/bin/env python3
"""Compare a 320x320 FP32 ncnn export with same-weight FP16 or calibrated INT8."""

from __future__ import annotations

import argparse
import hashlib
import json
import statistics
import subprocess
import sys
from pathlib import Path


IMAGE_SUFFIXES = {".jpg", ".jpeg", ".png", ".bmp"}
LABEL_NAMES = {0: "knife", 1: "pistol"}


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def load_manifest(directory: Path):
    manifest_path = directory / "manifest.json"
    if not manifest_path.is_file():
        raise ValueError(f"Falta {manifest_path}")
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    if manifest.get("format") != "yolov8-decoded-ncnn" or manifest.get("version") != 1:
        raise ValueError(f"Manifest ncnn no compatible: {manifest_path}")
    width = manifest.get("input_width", manifest.get("input_size"))
    height = manifest.get("input_height", manifest.get("input_size"))
    if (width, height) != (320, 320):
        raise ValueError(f"El A/B exige entrada 320x320; {directory} informa {width}x{height}.")
    if manifest.get("names") != ["knife", "pistol"]:
        raise ValueError(f"Orden de clases no compatible: {directory}")
    for name, hash_key in ((manifest.get("param"), "param"), (manifest.get("bin"), "bin")):
        if not name or Path(name).name != name:
            raise ValueError(f"Nombre de artefacto inválido en {directory}/manifest.json")
        artifact = directory / name
        expected = (manifest.get("sha256") or {}).get(hash_key, "")
        if not artifact.is_file() or not expected or sha256(artifact) != expected:
            raise ValueError(f"El archivo {artifact} no coincide con su SHA-256 del manifest.")
    source_hash = manifest.get("source_pt_sha256", "")
    if len(source_hash) != 64 or any(c not in "0123456789abcdefABCDEF" for c in source_hash):
        raise ValueError(f"source_pt_sha256 inválido en {manifest_path}")
    return manifest, source_hash.lower()


def image_paths(path: Path):
    if path.is_file():
        if path.suffix.lower() not in IMAGE_SUFFIXES:
            raise ValueError(f"Formato de imagen no soportado: {path}")
        return [path.resolve()], path.resolve().parent
    if not path.is_dir():
        raise ValueError(f"No existe el conjunto de imágenes: {path}")
    items = sorted(p.resolve() for p in path.rglob("*") if p.is_file() and p.suffix.lower() in IMAGE_SUFFIXES)
    if not items:
        raise ValueError(f"No se encontraron imágenes en {path}")
    return items, path.resolve()


def run_benchmark(binary: Path, model_dir: Path, image: Path | None, runs: int, warmup: int, confidence: float):
    command = [
        str(binary), "benchmark", "--model-dir", str(model_dir),
        "--runs", str(runs), "--warmup", str(warmup), "--threads", "1",
        "--conf", str(confidence),
    ]
    if image is not None:
        command += ["--image", str(image)]
    result = subprocess.run(command, capture_output=True, text=True, check=False)
    if result.returncode != 0:
        raise RuntimeError(
            f"Falló benchmark de {model_dir} con {image or 'entrada sintética'} "
            f"(código {result.returncode}): {result.stderr.strip()}"
        )
    try:
        return json.loads(result.stdout)
    except json.JSONDecodeError as exc:
        raise RuntimeError(f"El binario no devolvió JSON válido: {result.stdout[:500]}") from exc


def box_iou(a, b):
    x1, y1 = max(a[0], b[0]), max(a[1], b[1])
    x2, y2 = min(a[2], b[2]), min(a[3], b[3])
    intersection = max(0.0, x2 - x1) * max(0.0, y2 - y1)
    area_a = max(0.0, a[2] - a[0]) * max(0.0, a[3] - a[1])
    area_b = max(0.0, b[2] - b[0]) * max(0.0, b[3] - b[1])
    union = area_a + area_b - intersection
    return intersection / union if union > 0 else 0.0


def read_labels(path: Path, width: int, height: int):
    if not path.exists():
        return []
    boxes = []
    for line_number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip():
            continue
        fields = line.split()
        if len(fields) != 5:
            raise ValueError(f"Etiqueta YOLO inválida en {path}:{line_number}")
        class_id = int(fields[0])
        if class_id not in LABEL_NAMES:
            raise ValueError(f"Clase {class_id} fuera de 0/1 en {path}:{line_number}")
        cx, cy, bw, bh = map(float, fields[1:])
        if not all(0.0 <= v <= 1.0 for v in (cx, cy, bw, bh)):
            raise ValueError(f"Coordenada normalizada fuera de [0,1] en {path}:{line_number}")
        boxes.append({
            "class_id": class_id,
            "xyxy": [(cx - bw / 2) * width, (cy - bh / 2) * height,
                     (cx + bw / 2) * width, (cy + bh / 2) * height],
        })
    return boxes


def evaluate(predictions, truths, iou_threshold=0.5):
    totals = {class_id: {"tp": 0, "fp": 0, "fn": 0} for class_id in LABEL_NAMES}
    for predicted, actual in zip(predictions, truths):
        for class_id in LABEL_NAMES:
            candidates = sorted(
                (item for item in predicted if item["class_id"] == class_id),
                key=lambda item: item["confidence"], reverse=True,
            )
            expected = [item for item in actual if item["class_id"] == class_id]
            unmatched = set(range(len(expected)))
            for item in candidates:
                best_index, best_iou = None, iou_threshold
                for index in unmatched:
                    overlap = box_iou(item["xyxy"], expected[index]["xyxy"])
                    if overlap >= best_iou:
                        best_index, best_iou = index, overlap
                if best_index is None:
                    totals[class_id]["fp"] += 1
                else:
                    totals[class_id]["tp"] += 1
                    unmatched.remove(best_index)
            totals[class_id]["fn"] += len(unmatched)
    combined = {key: sum(item[key] for item in totals.values()) for key in ("tp", "fp", "fn")}
    def metrics(counts):
        precision = counts["tp"] / (counts["tp"] + counts["fp"]) if counts["tp"] + counts["fp"] else 0.0
        recall = counts["tp"] / (counts["tp"] + counts["fn"]) if counts["tp"] + counts["fn"] else 0.0
        return {**counts, "precision": precision, "recall": recall,
                "f1": 2 * precision * recall / (precision + recall) if precision + recall else 0.0}
    return {
        "protocol": "umbral de confianza fijo y IoU>=0.50; no es COCO mAP",
        "overall": metrics(combined),
        "by_class": {LABEL_NAMES[class_id]: metrics(counts) for class_id, counts in totals.items()},
    }


def detection_agreement(reference, candidate, threshold=0.5):
    matched = 0
    ref_unmatched = 0
    candidate_unmatched = 0
    ious = []
    for ref, cand in zip(reference, candidate):
        remaining = set(range(len(cand)))
        for item in sorted(ref, key=lambda entry: entry["confidence"], reverse=True):
            best_index, best_iou = None, threshold
            for index in remaining:
                other = cand[index]
                if item["class_id"] != other["class_id"]:
                    continue
                overlap = box_iou(item["xyxy"], other["xyxy"])
                if overlap >= best_iou:
                    best_index, best_iou = index, overlap
            if best_index is None:
                ref_unmatched += 1
            else:
                matched += 1
                ious.append(best_iou)
                remaining.remove(best_index)
        candidate_unmatched += len(remaining)
    return {
        "matched_same_class_iou50": matched,
        "fp32_unmatched": ref_unmatched,
        "candidate_unmatched": candidate_unmatched,
        "mean_matched_iou": statistics.fmean(ious) if ious else None,
        "scope": "Acuerdo entre salidas; no equivale a precisión/recall sin etiquetas.",
    }


def aggregate(results):
    samples = [value for item in results for value in item["samples_ms"]]
    return {
        "runs_per_image": len(results[0]["samples_ms"]) if results else 0,
        "median_inference_ms": statistics.median(samples) if samples else None,
        "mean_inference_ms": statistics.fmean(samples) if samples else None,
        "inference_fps_from_median": 1000 / statistics.median(samples) if samples else None,
        "peak_rss_kb": max((item["rss_kb"] for item in results), default=None),
        "mean_model_load_ms": statistics.fmean(item["load_ms"] for item in results) if results else None,
        "per_image": results,
    }


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model-dir-fp32", required=True)
    parser.add_argument("--model-dir-candidate", required=True, help="Manifest FP16 o INT8 calibrado.")
    parser.add_argument("--daemon", default=".runtime/native-build/bridge-host/linux_cam_daemon")
    parser.add_argument("--images", help="Imagen o directorio de imágenes reales.")
    parser.add_argument("--labels", help="Directorio de etiquetas YOLO; etiquetas ausentes cuentan como negativos.")
    parser.add_argument("--runs", type=int, default=10)
    parser.add_argument("--warmup", type=int, default=2)
    parser.add_argument("--confidence", type=float, default=0.5)
    parser.add_argument("--output", help="Ruta JSON; stdout si se omite.")
    args = parser.parse_args(argv)
    try:
        fp32_dir = Path(args.model_dir_fp32).resolve()
        candidate_dir = Path(args.model_dir_candidate).resolve()
        binary = Path(args.daemon).resolve()
        if not binary.is_file():
            raise ValueError(f"No existe el binario C++: {binary}")
        if args.runs < 1 or args.warmup < 0 or not 0 <= args.confidence <= 1:
            raise ValueError("--runs>=1, --warmup>=0 y --confidence entre 0 y 1 requeridos.")
        fp32_manifest, fp32_source = load_manifest(fp32_dir)
        candidate_manifest, candidate_source = load_manifest(candidate_dir)
        if fp32_manifest.get("precision") != "fp32":
            raise ValueError("--model-dir-fp32 debe indicar un manifest FP32.")
        candidate_precision = candidate_manifest.get("precision")
        if candidate_precision not in {"fp16", "int8"}:
            raise ValueError("El candidato debe ser FP16 o INT8.")
        if candidate_source != fp32_source:
            raise ValueError("Los manifests no comparten source_pt_sha256; comparación rechazada.")
        if args.labels and not args.images:
            raise ValueError("--labels requiere --images.")
        if args.images:
            images, image_root = image_paths(Path(args.images).resolve())
        else:
            images, image_root = [None], None
        label_root = Path(args.labels).resolve() if args.labels else None

        ref_results, cand_results = [], []
        ref_predictions, cand_predictions, truths = [], [], []
        for index, image in enumerate(images, 1):
            print(f"A/B {index}/{len(images)}: {image or 'synthetic_black_320x240'}", file=sys.stderr, flush=True)
            ref = run_benchmark(binary, fp32_dir, image, args.runs, args.warmup, args.confidence)
            cand = run_benchmark(binary, candidate_dir, image, args.runs, args.warmup, args.confidence)
            if (ref["image_width"], ref["image_height"]) != (cand["image_width"], cand["image_height"]):
                raise RuntimeError("Los dos modelos procesaron dimensiones de imagen distintas.")
            if ref["precision"] != "fp32" or cand["precision"] != candidate_precision:
                raise RuntimeError("El binario cargó una precisión distinta de la indicada en los manifests.")
            ref_results.append(ref)
            cand_results.append(cand)
            ref_predictions.append(ref.get("detections", []))
            cand_predictions.append(cand.get("detections", []))
            if label_root:
                relative = image.relative_to(image_root)
                label_path = (label_root / relative).with_suffix(".txt")
                truths.append(read_labels(label_path, ref["image_width"], ref["image_height"]))

        report = {
            "same_source_weights": True,
            "source_pt_sha256": fp32_source,
            "input_shape": [320, 320],
            "evaluation_images": len(images) if args.images else 0,
            "benchmark_input": "real images" if args.images else "synthetic_black_320x240",
            "target": ref_results[0]["target"] if ref_results else None,
            "fp32": {
                "manifest_precision": "fp32",
                "model_bin_bytes": (fp32_dir / fp32_manifest["bin"]).stat().st_size,
                **aggregate(ref_results),
            },
            "candidate": {
                "manifest_precision": candidate_precision,
                "model_bin_bytes": (candidate_dir / candidate_manifest["bin"]).stat().st_size,
                **aggregate(cand_results),
            },
            "detection_agreement": detection_agreement(ref_predictions, cand_predictions),
            "evaluation": {
                "fp32": evaluate(ref_predictions, truths),
                "candidate": evaluate(cand_predictions, truths),
            } if label_root else None,
            "limits": [
                "La latencia y RSS son de este proceso/host y de las imágenes indicadas; no predicen la ejecución en Lichee.",
                "Sin --labels se reporta acuerdo entre modelos, no precisión de detección.",
                "La evaluación con etiquetas usa confianza fija y matching IoU 0.50; no calcula COCO mAP.",
            ],
        }
        encoded = json.dumps(report, indent=2, ensure_ascii=False)
        if args.output:
            Path(args.output).write_text(encoded + "\n", encoding="utf-8")
            print(args.output)
        else:
            print(encoded)
        return 0
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError, json.JSONDecodeError) as exc:
        print(str(exc), file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
