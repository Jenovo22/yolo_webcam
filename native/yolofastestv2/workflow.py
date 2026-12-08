#!/usr/bin/env python3
"""Prepare supplied data and package existing YOLO-FastestV2 exports offline.

This module never trains, downloads, relabels a model, or fabricates metrics.
The only non-stdlib dependency is the project's existing PyYAML for data.yaml.
"""
import argparse
import hashlib
import json
import math
import os
import shutil
import struct
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
UPSTREAM_COMMIT = "ac2a5e3060bff76dd1e45f9b921dd77bfbeb194d"
DEFAULT_ANCHORS = [12.64, 19.39, 37.88, 51.48, 55.71, 138.31,
                   126.91, 78.23, 131.57, 214.55, 279.92, 258.87]
NAMES = ["knife", "pistol"]


def sha256(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def parse_anchors(value):
    """Read six width/height pairs in input-pixel units, without inventing anchors."""
    values = [float(item) for item in value.replace(",", " ").split()]
    if len(values) != 12 or not all(math.isfinite(v) and v > 0 for v in values):
        raise ValueError("anchors requiere exactamente 12 números positivos finitos.")
    return values


def inside(path, root):
    try:
        Path(path).resolve().relative_to(Path(root).resolve())
        return True
    except ValueError:
        return False


def json_write(path, value):
    Path(path).write_text(json.dumps(value, ensure_ascii=False, indent=2, allow_nan=False) + "\n")


def prepare_training(data_path, output, materialize="copy", image_size=352,
                     anchors=None, epochs=300, batch_size=8):
    """Validate existing train/val, then stage paired images/labels for upstream.

    Both splits must contain both target classes. Identical image bytes across
    train/val are rejected even when names or paths differ. Sources stay intact.
    """
    sys.path.insert(0, str(ROOT))
    from evaluate import IMAGE_SUFFIXES, dataset_manifest
    if image_size not in {320, 352}:
        raise ValueError("El entrenamiento preparado admite entrada 320 o 352.")
    if materialize not in {"copy", "hardlink"}:
        raise ValueError("materialize debe ser copy o hardlink.")
    if epochs < 3 or batch_size < 2:
        raise ValueError("epochs >= 3 y batch-size >= 2 para el loader upstream.")
    anchors = list(DEFAULT_ANCHORS if anchors is None else anchors)
    anchors = parse_anchors(" ".join(map(str, anchors)))
    output = Path(output).expanduser().resolve()
    if output.exists():
        raise ValueError("La salida ya existe; elija una carpeta nueva.")

    records, splits, hashes = {}, {}, {}
    for split in ("train", "val"):
        normalized, summary = dataset_manifest(data_path, split)
        if any(not summary["instances"][cls] for cls in (0, 1)):
            raise ValueError(f"{split} necesita etiquetas reales de knife y pistol.")
        root = Path(normalized["path"])
        if inside(output, root):
            raise ValueError("La salida debe estar fuera del dataset de origen.")
        images = sorted(p for p in Path(normalized[split]).rglob("*")
                        if p.is_file() and p.suffix.lower() in IMAGE_SUFFIXES)
        records[split] = []
        for image in images:
            label = root / "labels" / image.relative_to(root / "images").with_suffix(".txt")
            if not inside(image, root / "images") or not inside(label, root / "labels"):
                raise ValueError("No se admiten enlaces a imágenes/etiquetas fuera del dataset.")
            if any(c in str(image) for c in "\n\r"):
                raise ValueError("El loader upstream no admite nombres de imagen con saltos de línea.")
            digest = sha256(image)
            previous = hashes.get(digest)
            if previous and previous != split:
                raise ValueError("Fuga train/val: una imagen tiene contenido idéntico en ambos splits.")
            hashes[digest] = split
            records[split].append({"source": str(image.resolve()), "label": str(label.resolve()),
                                   "image_sha256": digest, "label_sha256": sha256(label)})
        splits[split] = summary
    if len(records["train"]) < batch_size:
        raise ValueError("train tiene menos imágenes que batch-size; upstream drop_last dejaría cero lotes.")

    # Build only after all input checks. Clean up only the directory created here.
    output.mkdir(parents=True)
    try:
        for split, items in records.items():
            destination = output / split
            destination.mkdir()
            paths = []
            for index, item in enumerate(items):
                source = Path(item["source"])
                staged = destination / (f"{index:07d}" + source.suffix.lower())
                if materialize == "copy":
                    shutil.copy2(source, staged)
                else:
                    os.link(source, staged)
                # Labels are always independent copies; editing a staged label cannot
                # alter the reference annotations, even in hardlink-image mode.
                shutil.copy2(item["label"], staged.with_suffix(".txt"))
                item["staged"] = str(staged)
                paths.append(str(staged))
            (output / f"{split}.txt").write_text("\n".join(paths) + "\n")
        (output / "category.names").write_text("knife\npistol\n")
        (output / "anchors6.txt").write_text(",".join(map(str, anchors)) + "\n")
        steps = sorted({max(1, epochs // 2), max(2, epochs * 5 // 6)})
        config = ("[name]\nmodel_name=knife_pistol\n\n[train-configure]\n"
                  f"epochs={epochs}\nsteps={','.join(map(str, steps))}\nbatch_size={batch_size}\n"
                  "subdivisions=1\nlearning_rate=0.001\n\n[model-configure]\npre_weights=None\n"
                  f"classes=2\nwidth={image_size}\nheight={image_size}\nanchor_num=3\n"
                  f"anchors={','.join(map(str, anchors))}\n\n[data-configure]\n"
                  f"train={output / 'train.txt'}\nval={output / 'val.txt'}\nnames={output / 'category.names'}\n")
        (output / "knife_pistol.data").write_text(config)
        report = {"created_utc": datetime.now(timezone.utc).isoformat(),
                  "status": "prepared_only_not_trained", "source_yaml": str(Path(data_path).resolve()),
                  "source_yaml_sha256": sha256(data_path), "upstream_commit": UPSTREAM_COMMIT,
                  "materialize": materialize, "names": NAMES, "input_size": image_size,
                  "anchors": anchors, "anchors_status": "supplied_or_public_defaults_not_fitted_here",
                  "splits": splits, "files": records,
                  "warnings": ["Preparar archivos no verifica exactitud del modelo ni autenticidad de las etiquetas.",
                               "Revisar anchors con genanchors.py usando únicamente train."]}
        json_write(output / "preparation.json", report)
    except BaseException:
        shutil.rmtree(output)
        raise
    return report


def inspect_param(path):
    """Parse ncnn topology without loading executable Python model weights."""
    lines = [line.split() for line in Path(path).read_text().splitlines() if line.strip()]
    if len(lines) < 3 or lines[0] != ["7767517"] or len(lines[1]) != 2:
        raise ValueError("El archivo param no tiene cabecera ncnn válida.")
    count, _ = map(int, lines[1])
    if count != len(lines) - 2:
        raise ValueError("El número de capas param no coincide con su cabecera.")
    layers, producers, consumed = [], {}, set()
    for fields in lines[2:]:
        if len(fields) < 4:
            raise ValueError("Capa param truncada.")
        ni, no = map(int, fields[2:4])
        if ni < 0 or no <= 0 or len(fields) < 4 + ni + no:
            raise ValueError("Conteo de blobs inválido.")
        inputs, outputs = fields[4:4 + ni], fields[4 + ni:4 + ni + no]
        params = dict(item.split("=", 1) for item in fields[4 + ni + no:] if "=" in item)
        layer = {"type": fields[0], "inputs": inputs, "outputs": outputs, "params": params}
        if any(blob in producers for blob in outputs):
            raise ValueError("El grafo redefine un blob.")
        layers.append(layer)
        producers.update((blob, layer) for blob in outputs)
        consumed.update(inputs)
    return layers, producers, set(producers) - consumed


def inspect_weight_storage(path, layers):
    """Verify convolution storage tags and exact EOF; flags are not quantization."""
    size, offset, formats = Path(path).stat().st_size, 0, set()
    with Path(path).open("rb") as stream:
        for layer in layers:
            if layer["type"] not in {"Convolution", "ConvolutionDepthWise"}:
                continue
            params = layer["params"]
            count, channels = int(params.get("6", "0")), int(params.get("0", "0"))
            if count <= 0 or channels <= 0:
                raise ValueError("Convolución sin dimensiones válidas.")
            tag_bytes = stream.read(4)
            if len(tag_bytes) != 4:
                raise ValueError("Pesos truncados antes de una convolución.")
            tag = struct.unpack("<I", tag_bytes)[0]
            if tag == 0x01306B47:
                data_size, storage = (count * 2 + 3) & ~3, "fp16"
            elif tag == 0:
                data_size, storage = count * 4, "fp32"
            else:
                raise ValueError("Este empaquetador admite pesos FP16/FP32, no INT8 ni tablas desconocidas.")
            if int(params.get("8", "0")):
                raise ValueError("Param cuantizado: se requiere un flujo INT8 con calibración verificable.")
            offset += 4 + data_size + (channels * 4 if int(params.get("5", "0")) else 0)
            if offset > size:
                raise ValueError("Archivo de pesos truncado.")
            stream.seek(offset)
            formats.add(storage)
    if offset != size or len(formats) != 1:
        raise ValueError("Pesos extra, formatos mezclados o capas ponderadas no soportadas.")
    return formats.pop()


def validate_heads(producers, outputs, classes):
    """Check head channel counts so an 80-class export cannot be renamed as two."""
    passthrough = {"Permute", "Softmax", "Split", "Reshape", "Sigmoid", "Noop"}

    def trace(blob, stop_types):
        visited, types = set(), []
        while blob in producers and blob not in visited:
            visited.add(blob)
            layer = producers[blob]
            types.append(layer["type"])
            if layer["type"] in stop_types:
                return layer, types
            if layer["type"] not in passthrough or len(layer["inputs"]) != 1:
                break
            blob = layer["inputs"][0]
        raise ValueError("La salida no tiene el diseño de cabeza YOLO-FastestV2 esperado.")

    for blob in outputs:
        concat, _ = trace(blob, {"Concat"})
        if len(concat["inputs"]) != 3:
            raise ValueError("Cada cabeza debe concatenar reg, obj y cls.")
        for component, channels in zip(concat["inputs"], (12, 3, classes)):
            conv, types = trace(component, {"Convolution"})
            if int(conv["params"].get("0", 0)) != channels:
                raise ValueError("Las clases/anchors del manifest no coinciden con las cabezas del grafo.")
            if channels == classes and component == concat["inputs"][2] and "Softmax" not in types:
                raise ValueError("La rama de clases exportada debe incluir softmax.")


def package_model(param, binary, names_path, output, output_blobs, input_blob="input.1",
                  image_size=352, anchors=None, source_repo="", source_commit="",
                  source_checkpoint=None, nms_iou=0.25):
    """Package existing exports with validated topology, storage and provenance."""
    if image_size not in {320, 352}:
        raise ValueError("input-size debe ser 320 o 352.")
    if (not math.isfinite(nms_iou) or not 0 < nms_iou <= 1 or
            not 0 < struct.unpack("<f", struct.pack("<f", nms_iou))[0] <= 1):
        raise ValueError("nms-iou debe estar en (0, 1] y ser positivo al convertirlo a float32.")
    names = Path(names_path).read_text().splitlines()
    if not names or any(not n.strip() or n != n.strip() for n in names) or len(set(names)) != len(names):
        raise ValueError("names requiere etiquetas únicas, no vacías y sin espacios laterales.")
    if names != NAMES and not (len(names) == 80 and names[43] == "knife" and "pistol" not in names):
        raise ValueError("Se admite knife/pistol personalizado o el orden COCO80 (knife=43, sin pistol).")
    if len(output_blobs) != 2 or len(set(output_blobs)) != 2:
        raise ValueError("Indique dos blobs de salida distintos, en orden stride16/stride32.")
    if not source_repo or not source_commit or len(source_commit) != 40 or any(c not in "0123456789abcdef" for c in source_commit):
        raise ValueError("Indique source-repo y source-commit SHA completo para trazabilidad.")
    param, binary = Path(param).resolve(), Path(binary).resolve()
    layers, producers, terminal = inspect_param(param)
    if input_blob not in producers or producers[input_blob]["type"] != "Input":
        raise ValueError("El input-blob no corresponde a una entrada del grafo.")
    if any(blob not in terminal for blob in output_blobs):
        raise ValueError("Los output-blobs deben existir y ser salidas terminales del grafo.")
    validate_heads(producers, output_blobs, len(names))
    storage = inspect_weight_storage(binary, layers)
    anchors = parse_anchors(" ".join(map(str, DEFAULT_ANCHORS if anchors is None else anchors)))
    try:
        runtime_anchors = [struct.unpack("<f", struct.pack("<f", value))[0] for value in anchors]
    except OverflowError as exc:
        raise ValueError("anchors no se puede representar en float32.") from exc
    if any(not 0 < value <= 16384 for value in runtime_anchors):
        raise ValueError("anchors debe estar en (0, 16384] después de convertir a float32.")
    output = Path(output).expanduser().resolve()
    if output.exists():
        raise ValueError("La salida ya existe; no se reemplaza ningún modelo.")
    manifest = {"version": 1, "format": "yolofastestv2-ncnn", "input_size": image_size,
                "input_width": image_size, "input_height": image_size,
                "precision": "fp32", "weight_storage": storage, "names": names,
                "param": "model.ncnn.param", "bin": "model.ncnn.bin",
                "input_blob": input_blob, "output_blobs": list(output_blobs),
                "anchors": anchors, "strides": [16, 32], "nms_iou": nms_iou,
                "sha256": {"param": sha256(param), "bin": sha256(binary)},
                "source_repo": source_repo, "source_commit": source_commit,
                "supported_targets": [name for name in NAMES if name in names],
                "missing_targets": [name for name in NAMES if name not in names],
                "verification": {"packaging": "topology_names_hashes_storage_checked",
                                 "runtime_probe": "pending", "labeled_accuracy": "pending"}}
    if source_checkpoint is not None:
        manifest["source_checkpoint_sha256"] = sha256(source_checkpoint)
    output.mkdir(parents=True)
    try:
        shutil.copy2(param, output / manifest["param"])
        shutil.copy2(binary, output / manifest["bin"])
        json_write(output / "manifest.json", manifest)
    except BaseException:
        shutil.rmtree(output)
        raise
    return manifest


def upstream_detector(upstream):
    """Import explicitly selected local training code only for torch operations."""
    upstream = Path(upstream).expanduser().resolve()
    if not (upstream / "model/detector.py").is_file():
        raise ValueError("Indique un checkout local de Yolo-FastestV2.")
    try:
        revision = subprocess.check_output(["git", "-C", str(upstream), "rev-parse", "HEAD"],
                                           stderr=subprocess.DEVNULL, text=True).strip()
    except subprocess.CalledProcessError as exc:
        raise ValueError("El checkout upstream debe conservar su revisión Git verificable.") from exc
    if revision != UPSTREAM_COMMIT:
        raise ValueError(f"Se requiere upstream {UPSTREAM_COMMIT}; se encontró {revision}.")
    existing = sys.modules.get("model")
    if existing:
        source = getattr(existing, "__file__", None)
        paths = [source] if source else list(getattr(existing, "__path__", []))
        if not paths or any(not inside(path, upstream) for path in paths):
            raise ValueError("El proceso ya importó otro módulo model; use un proceso Python nuevo.")
    import torch
    try:
        import torchsummary  # noqa: F401; imported by the pinned upstream backbone
    except ImportError as exc:
        raise ImportError("Esta operación necesita torchsummary en el entorno offline de entrenamiento.") from exc
    sys.path.insert(0, str(upstream))
    from model.detector import Detector
    return torch, Detector


def checkpoint_tensors(torch, checkpoint):
    """Load tensor-only state dictionaries rather than serialized module objects."""
    source = torch.load(checkpoint, map_location="cpu", weights_only=True)
    if isinstance(source, dict) and "state_dict" in source:
        source = source["state_dict"]
    if not isinstance(source, dict) or not source or not all(isinstance(k, str) and isinstance(v, torch.Tensor)
                                                          for k, v in source.items()):
        raise ValueError("El checkpoint debe contener únicamente un state_dict de tensores.")
    return source


def prepare_weights(upstream, checkpoint, output):
    """Transfer compatible detector tensors, always initialize target classification anew.

    The source checkpoint must be a trusted tensor state_dict. This operation
    initializes a two-class architecture; it does not train its new head.
    """
    upstream, checkpoint, output = (Path(p).expanduser().resolve()
                                    for p in (upstream, checkpoint, output))
    if output.exists():
        raise ValueError("La salida ya existe; no se reemplaza ningún checkpoint.")
    # Lazy imports keep dataset preparation/model packaging usable without torch.
    torch, Detector = upstream_detector(upstream)
    model = Detector(2, 3, True)
    source = checkpoint_tensors(torch, checkpoint)
    transfer, excluded = select_transfer_tensors(source, model.state_dict())
    if not transfer:
        raise ValueError("No hay tensores compatibles para transferir al detector.")
    result = model.load_state_dict(transfer, strict=False)
    output.mkdir(parents=True)
    try:
        torch.save(model.state_dict(), output / "initial-two-class.pth")
        report = {"status": "initialized_only_not_trained", "source_checkpoint": str(checkpoint),
                  "source_checkpoint_sha256": sha256(checkpoint), "upstream": str(upstream),
                  "upstream_commit": UPSTREAM_COMMIT,
                  "upstream_source_sha256": {name: sha256(upstream / name) for name in
                      ("model/detector.py", "model/fpn.py", "model/backbone/shufflenetv2.py")},
                  "names": NAMES, "transferred": sorted(transfer), "excluded": excluded,
                  "initialized_keys": list(result.missing_keys),
                  "checkpoint_sha256": sha256(output / "initial-two-class.pth"),
                  "warning": "La cabeza knife/pistol se inicializa desde cero; falta entrenar y evaluar."}
        json_write(output / "transfer.json", report)
    except BaseException:
        shutil.rmtree(output)
        raise
    return report


def select_transfer_tensors(source, destination):
    """Class identities differ even when shapes match; never transfer cls tensors."""
    transfer, excluded = {}, {}
    for key, tensor in source.items():
        if key.startswith("output_cls_layers."):
            excluded[key] = "classification_semantics_changed"
        elif key not in destination:
            excluded[key] = "key_not_in_target"
        elif tuple(tensor.shape) != tuple(destination[key].shape):
            excluded[key] = "shape_mismatch"
        else:
            transfer[key] = tensor
    return transfer, excluded


def export_torchscript(upstream, checkpoint, names_path, output, image_size=352):
    """Trace an existing strict-matching checkpoint for conversion by host pnnx."""
    if image_size not in {320, 352}:
        raise ValueError("input-size debe ser 320 o 352.")
    output = Path(output).expanduser().resolve()
    if output.exists():
        raise ValueError("La salida ya existe; elija una carpeta nueva.")
    names = Path(names_path).read_text().splitlines()
    if names != NAMES and not (len(names) == 80 and names[43] == "knife" and "pistol" not in names):
        raise ValueError("names debe identificar knife/pistol o COCO80.")
    torch, Detector = upstream_detector(upstream)
    torch.set_num_threads(1)
    model = Detector(len(names), 3, True, True).cpu().eval()
    model.load_state_dict(checkpoint_tensors(torch, checkpoint), strict=True)
    example = torch.zeros((1, 3, image_size, image_size), dtype=torch.float32)
    with torch.no_grad():
        expected = model(example)
        expected_shapes = [(1, image_size // stride, image_size // stride, 15 + len(names))
                           for stride in (16, 32)]
        if not isinstance(expected, tuple) or [tuple(t.shape) for t in expected] != expected_shapes:
            raise ValueError("El modelo no exporta las dos cabezas NHWC de YOLO-FastestV2 esperadas.")
        traced = torch.jit.trace(model, example, strict=True, check_trace=True)
        actual = traced(example)
        if any(not torch.allclose(a, b, rtol=1e-5, atol=1e-6) for a, b in zip(expected, actual)):
            raise ValueError("La traza no conserva las salidas de referencia en la entrada de prueba.")
    output.mkdir(parents=True)
    try:
        target = output / "model.torchscript.pt"
        traced.save(str(target))
        (output / "category.names").write_text("\n".join(names) + "\n")
        report = {"status": "traced_not_converted_to_ncnn", "input_size": image_size,
                  "upstream_commit": UPSTREAM_COMMIT,
                  "source_checkpoint_sha256": sha256(checkpoint), "torchscript_sha256": sha256(target),
                  "torch_version": torch.__version__, "names": names, "output_shapes": expected_shapes,
                  "input_preprocessing": "BGR CHW float32 resize /255",
                  "trace_check": "zero input shapes and numerical parity only; not accuracy or calibration",
                  "pnnx_arguments": [str(target), f"inputshape=[1,3,{image_size},{image_size}]"],
                  "next": "Run compatible host pnnx, inspect blob names, then package and probe."}
        json_write(output / "export.json", report)
    except BaseException:
        shutil.rmtree(output)
        raise
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    train = sub.add_parser("prepare-training", help="Validate and stage an existing labeled dataset; no training")
    train.add_argument("--data", required=True)
    train.add_argument("--output", required=True)
    train.add_argument("--materialize", choices=("copy", "hardlink"), default="copy")
    train.add_argument("--input-size", type=int, choices=(320, 352), default=352)
    train.add_argument("--anchors", type=parse_anchors)
    train.add_argument("--epochs", type=int, default=300)
    train.add_argument("--batch-size", type=int, default=8)
    weights = sub.add_parser("prepare-weights", help="Transfer a trusted state_dict to a fresh two-class head; no training")
    weights.add_argument("--upstream", required=True)
    weights.add_argument("--checkpoint", required=True)
    weights.add_argument("--output", required=True)
    export = sub.add_parser("export-torchscript", help="Trace an existing YOLO-FastestV2 state_dict for host pnnx")
    export.add_argument("--upstream", required=True)
    export.add_argument("--checkpoint", required=True)
    export.add_argument("--names", required=True)
    export.add_argument("--output", required=True)
    export.add_argument("--input-size", type=int, choices=(320, 352), default=352)
    package = sub.add_parser("package", help="Package existing param/bin; does not convert architectures")
    package.add_argument("--param", required=True)
    package.add_argument("--bin", required=True, dest="binary")
    package.add_argument("--names", required=True)
    package.add_argument("--output", required=True)
    package.add_argument("--input-size", type=int, choices=(320, 352), default=352)
    package.add_argument("--input-blob", default="input.1")
    package.add_argument("--output-blobs", nargs=2, required=True)
    package.add_argument("--anchors", type=parse_anchors)
    package.add_argument("--nms-iou", type=float, default=0.25)
    package.add_argument("--source-repo", required=True)
    package.add_argument("--source-commit", required=True)
    package.add_argument("--source-checkpoint")
    args = parser.parse_args()
    try:
        if args.command == "prepare-training":
            result = prepare_training(args.data, args.output, args.materialize,
                                      args.input_size, args.anchors, args.epochs, args.batch_size)
            print(json.dumps({"status": result["status"], "output": str(Path(args.output).resolve()),
                              "splits": result["splits"]}, ensure_ascii=False, indent=2))
        elif args.command == "prepare-weights":
            result = prepare_weights(args.upstream, args.checkpoint, args.output)
            print(json.dumps(result, ensure_ascii=False, indent=2))
        elif args.command == "export-torchscript":
            result = export_torchscript(args.upstream, args.checkpoint, args.names, args.output, args.input_size)
            print(json.dumps(result, ensure_ascii=False, indent=2))
        else:
            result = package_model(args.param, args.binary, args.names, args.output,
                                   args.output_blobs, args.input_blob, args.input_size,
                                   args.anchors, args.source_repo, args.source_commit,
                                   args.source_checkpoint, args.nms_iou)
            print(json.dumps(result, ensure_ascii=False, indent=2))
    except (OSError, ValueError, ImportError, KeyError, RuntimeError, struct.error) as exc:
        parser.exit(2, f"No se completó la operación: {exc}\n")


if __name__ == "__main__":
    main()
