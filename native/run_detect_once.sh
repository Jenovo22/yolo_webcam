#!/usr/bin/env bash
# Run one direct C++/ncnn inference from a fresh local camera frame.
set -euo pipefail

script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
repo_dir=$(cd -- "$script_dir/.." && pwd)
model_dir=${NCNN_MODEL_DIR:-"$repo_dir/models/best_map_ncnn_320"}
arch=$(uname -m)

if [[ ! -d "$model_dir" ]]; then
  echo "NCNN model directory not found: $model_dir" >&2
  exit 1
fi

candidates=()
if [[ "$arch" == "riscv64" ]]; then
  candidates=(
    "$repo_dir/.runtime/native-build/bridge-c906/linux_cam_daemon"
    "$repo_dir/.runtime/native-build/bridge-c906-novec/linux_cam_daemon"
    "$repo_dir/.runtime/native-build/bridge-riscv64-scalar/linux_cam_daemon"
    "$script_dir/lib/c906/linux_cam_daemon"
    "$script_dir/lib/c906-novec/linux_cam_daemon"
    "$script_dir/lib/riscv64-scalar/linux_cam_daemon"
  )
else
  candidates=("$repo_dir/.runtime/native-build/bridge-host/linux_cam_daemon")
fi

selected=""
for bin in "${candidates[@]}"; do
  if [[ ! -x "$bin" ]]; then
    continue
  fi
  usage_output=$("$bin" 2>&1 || true)
  if [[ "$usage_output" != *"detect-once"* ]]; then
    echo "Skipping binary without detect-once support: $bin" >&2
    continue
  fi
  echo "Probing $bin" >&2
  if probe_output=$("$bin" probe --model-dir "$model_dir" 2>&1); then
    printf '%s\n' "$probe_output" >&2
    selected=$bin
    break
  else
    probe_status=$?
    printf '%s\n' "$probe_output" >&2
    echo "Probe exit status: $probe_status" >&2
  fi
done

if [[ -z "$selected" ]]; then
  echo "No native daemon passed the isolated ncnn probe for arch=$arch model=$model_dir" >&2
  exit 1
fi

echo "Selected native target: $selected" >&2
exec "$selected" detect-once --model-dir "$model_dir" "$@"
