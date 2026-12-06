#!/usr/bin/env bash
# Run the first linux_cam_daemon variant, in priority order, whose isolated probe passes.
set -euo pipefail

script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
repo_dir=$(cd -- "$script_dir/.." && pwd)
model_dir=${NCNN_MODEL_DIR:-"$repo_dir/models/best_map_ncnn_320x256"}
arch=$(uname -m)
target=auto
serve_args=()

while (($#)); do
  case "$1" in
    --target)
      if (($# < 2)); then echo "--target requiere auto|rpi4|c906|c906-novec|scalar" >&2; exit 2; fi
      target=$2
      shift 2
      ;;
    --target=*)
      target=${1#*=}
      shift
      ;;
    --model-dir)
      if (($# < 2)); then echo "--model-dir requiere una ruta" >&2; exit 2; fi
      model_dir=$2
      shift 2
      ;;
    --)
      shift
      serve_args+=("$@")
      break
      ;;
    *)
      serve_args+=("$1")
      shift
      ;;
  esac
done

case "$target" in
  auto|rpi4|c906|c906-novec|scalar) ;;
  *) echo "Target desconocido: $target (use auto|rpi4|c906|c906-novec|scalar)" >&2; exit 2 ;;
esac
if [[ "$model_dir" != /* ]]; then model_dir="$repo_dir/$model_dir"; fi

candidates=()
if [[ "$target" == "auto" ]]; then
  if [[ "$arch" == "riscv64" ]]; then
    candidates=(
      "$script_dir/lib/c906/linux_cam_daemon"
      "$script_dir/lib/c906-novec/linux_cam_daemon"
      "$script_dir/lib/riscv64-scalar/linux_cam_daemon"
    )
  elif [[ "$arch" == "aarch64" ]]; then
    candidates=(
      "$repo_dir/.runtime/native-build/bridge-rpi4/linux_cam_daemon"
      "$script_dir/lib/rpi4-arm64/linux_cam_daemon"
      "$repo_dir/.runtime/native-build/bridge-host/linux_cam_daemon"
    )
  else
    candidates=("$repo_dir/.runtime/native-build/bridge-host/linux_cam_daemon")
  fi
elif [[ "$target" == "rpi4" ]]; then
  if [[ "$arch" != "aarch64" ]]; then
    echo "--target rpi4 solo se puede seleccionar en una placa aarch64." >&2
    exit 2
  fi
  candidates=(
    "$repo_dir/.runtime/native-build/bridge-rpi4/linux_cam_daemon"
    "$script_dir/lib/rpi4-arm64/linux_cam_daemon"
  )
elif [[ "$arch" != "riscv64" ]]; then
  echo "--target $target solo se puede seleccionar en una placa riscv64." >&2
  exit 2
else
  case "$target" in
    c906) candidates=("$script_dir/lib/c906/linux_cam_daemon") ;;
    c906-novec) candidates=("$script_dir/lib/c906-novec/linux_cam_daemon") ;;
    scalar) candidates=("$script_dir/lib/riscv64-scalar/linux_cam_daemon") ;;
  esac
fi

selected=""
for bin in "${candidates[@]}"; do
  if [[ ! -x "$bin" ]]; then
    if [[ "$target" != "auto" ]]; then echo "No existe el target seleccionado: $bin" >&2; exit 1; fi
    continue
  fi
  if [[ "$target" != "auto" ]]; then
    echo "Probe aislado del target solicitado ($target): $bin" >&2
    if "$bin" probe --model-dir "$model_dir"; then
      selected=$bin
      break
    fi
    echo "El probe falló; no se usará otro target automáticamente." >&2
    exit 1
  elif "$bin" probe --model-dir "$model_dir" >/dev/null 2>&1; then
    selected=$bin
    break
  fi
done

if [[ -z "$selected" ]]; then
  echo "No compatible linux_cam_daemon passed probe for arch=$arch model=$model_dir" >&2
  exit 1
fi

echo "Selected linux_cam_daemon: $selected" >&2
exec "$selected" serve --root "$repo_dir" --model-dir "$model_dir" "${serve_args[@]}"
