#!/usr/bin/env bash
# Build additional local binaries; never replaces Python packages or system libraries.
set -euo pipefail
if [[ $# -ne 3 || ( "$1" != host && "$1" != c906 && "$1" != c906-novec && "$1" != riscv64-scalar && "$1" != rpi4 ) ]]; then
  echo "Usage: bash native/build.sh <host|c906|c906-novec|riscv64-scalar|rpi4> <ncnn-source> <build-root>" >&2
  exit 2
fi
target=$1
source_dir=$(realpath "$2")
mkdir -p "$3"
build_root=$(realpath "$3")
repo_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
expected=b764ebb660a108562bd2754911c0b76a607ac91b
actual=$(git -C "$source_dir" rev-parse HEAD)
if [[ "$actual" != "$expected" ]]; then
  echo "Expected ncnn commit $expected, got $actual. Use the documented pinned source." >&2
  exit 1
fi
args=(-DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON
  -DNCNN_VULKAN=OFF -DNCNN_INT8=ON -DNCNN_BUILD_EXAMPLES=OFF -DNCNN_BUILD_TESTS=OFF
  -DNCNN_SIMPLEOCV=ON)
bridge_args=(-DCMAKE_BUILD_TYPE=Release)
if [[ "$target" == c906 ]]; then
  : "${RISCV_ROOT_PATH:?Set RISCV_ROOT_PATH to Xuantie Linux glibc compiler root}"
  toolchain="$repo_dir/native/c906.toolchain.cmake"
  args+=(-DCMAKE_TOOLCHAIN_FILE="$toolchain" -DNCNN_RUNTIME_CPU=OFF
    -DNCNN_OPENMP=OFF -DNCNN_THREADS=OFF
    -DNCNN_RVV=OFF -DNCNN_XTHEADVECTOR=ON -DNCNN_ZFH=ON -DNCNN_ZVFH=OFF -DNCNN_BUILD_TOOLS=OFF)
  bridge_args+=(-DCMAKE_TOOLCHAIN_FILE="$toolchain")
elif [[ "$target" == c906-novec ]]; then
  : "${RISCV_ROOT_PATH:?Set RISCV_ROOT_PATH to Xuantie Linux glibc compiler root}"
  toolchain="$repo_dir/native/c906-novec.toolchain.cmake"
  args+=(-DCMAKE_TOOLCHAIN_FILE="$toolchain" -DNCNN_RUNTIME_CPU=OFF
    -DNCNN_OPENMP=OFF -DNCNN_THREADS=OFF
    -DNCNN_RVV=OFF -DNCNN_XTHEADVECTOR=OFF -DNCNN_ZFH=ON -DNCNN_ZVFH=OFF
    -DNCNN_BF16=OFF -DNCNN_ZVFBFMIN=OFF -DNCNN_ZVFBFWMA=OFF -DNCNN_BUILD_TOOLS=OFF)
  bridge_args+=(-DCMAKE_TOOLCHAIN_FILE="$toolchain")
elif [[ "$target" == riscv64-scalar ]]; then
  : "${RISCV_ROOT_PATH:?Set RISCV_ROOT_PATH to Xuantie Linux glibc compiler root}"
  toolchain="$repo_dir/native/riscv64-scalar.toolchain.cmake"
  args+=(-DCMAKE_TOOLCHAIN_FILE="$toolchain" -DNCNN_RUNTIME_CPU=OFF
    -DNCNN_OPENMP=OFF -DNCNN_THREADS=OFF
    -DNCNN_RVV=OFF -DNCNN_XTHEADVECTOR=OFF -DNCNN_ZFH=OFF -DNCNN_ZVFH=OFF
    -DNCNN_BF16=OFF -DNCNN_ZVFBFMIN=OFF -DNCNN_ZVFBFWMA=OFF -DNCNN_BUILD_TOOLS=OFF)
  bridge_args+=(-DCMAKE_TOOLCHAIN_FILE="$toolchain")
elif [[ "$target" == rpi4 ]]; then
  if [[ "$(uname -m)" != aarch64 && -z "${ARM64_TOOLCHAIN_FILE:-}" ]]; then
    echo "rpi4 build must run natively on ARM64 (aarch64) or with ARM64_TOOLCHAIN_FILE set." >&2
    exit 1
  fi
  args+=(-DNCNN_OPENMP=ON -DNCNN_THREADS=ON -DNCNN_RUNTIME_CPU=ON -DNCNN_BUILD_TOOLS=OFF
    "-DCMAKE_C_FLAGS=-O3 -mcpu=cortex-a72 -mtune=cortex-a72"
    "-DCMAKE_CXX_FLAGS=-O3 -mcpu=cortex-a72 -mtune=cortex-a72")
  bridge_args+=(-DLC_RPI4_ARM64=ON "-DCMAKE_CXX_FLAGS=-O3 -mcpu=cortex-a72 -mtune=cortex-a72")
  if [[ -n "${ARM64_TOOLCHAIN_FILE:-}" ]]; then
    args+=(-DCMAKE_TOOLCHAIN_FILE="$ARM64_TOOLCHAIN_FILE")
    bridge_args+=(-DCMAKE_TOOLCHAIN_FILE="$ARM64_TOOLCHAIN_FILE")
  fi
else
  args+=(-DNCNN_OPENMP=OFF -DNCNN_THREADS=OFF -DNCNN_BUILD_TOOLS=ON)
fi
cmake -S "$source_dir" -B "$build_root/ncnn-$target" "${args[@]}" \
  -DCMAKE_INSTALL_PREFIX="$build_root/install-$target"
if [[ "$target" == c906 ]] && { ! grep -q '^NCNN_XTHEADVECTOR:BOOL=ON$' "$build_root/ncnn-$target/CMakeCache.txt" || ! grep -q '^NCNN_COMPILER_SUPPORT_RISCV_XTHEADVECTOR:INTERNAL=1$' "$build_root/ncnn-$target/CMakeCache.txt"; }; then
  echo "Compiler could not enable NCNN_XTHEADVECTOR. Refusing a falsely labelled vector build." >&2
  exit 1
fi
if [[ "$target" == c906-novec ]]; then
  for feature in RUNTIME_CPU RVV XTHEADVECTOR ZVFH BF16 ZVFBFMIN ZVFBFWMA; do
    if ! grep -Eq "^NCNN_${feature}:(BOOL|UNINITIALIZED)=OFF$" "$build_root/ncnn-$target/CMakeCache.txt"; then
      echo "C906-novec build requires NCNN_${feature}=OFF." >&2
      exit 1
    fi
  done
  if ! grep -q '^NCNN_ZFH:BOOL=ON$' "$build_root/ncnn-$target/CMakeCache.txt"; then
    echo "C906-novec build requires NCNN_ZFH=ON." >&2
    exit 1
  fi
fi
if [[ "$target" == riscv64-scalar ]]; then
  for feature in RUNTIME_CPU RVV XTHEADVECTOR ZFH ZVFH BF16 ZVFBFMIN ZVFBFWMA; do
    if ! grep -Eq "^NCNN_${feature}:(BOOL|UNINITIALIZED)=OFF$" "$build_root/ncnn-$target/CMakeCache.txt"; then
      echo "Scalar build requires NCNN_${feature}=OFF." >&2
      exit 1
    fi
  done
fi
if [[ "$target" == rpi4 ]] && { ! grep -q '^NCNN_OPENMP:BOOL=ON$' "$build_root/ncnn-$target/CMakeCache.txt" || ! grep -q '^NCNN_THREADS:BOOL=ON$' "$build_root/ncnn-$target/CMakeCache.txt"; }; then
  echo "rpi4 build requires NCNN_OPENMP=ON and NCNN_THREADS=ON." >&2
  exit 1
fi
cmake --build "$build_root/ncnn-$target" -j "${BUILD_JOBS:-4}"
cmake --install "$build_root/ncnn-$target"
cmake -S "$repo_dir/native" -B "$build_root/bridge-$target" "${bridge_args[@]}" \
  -Dncnn_DIR="$build_root/install-$target/lib/cmake/ncnn"
cmake --build "$build_root/bridge-$target" -j "${BUILD_JOBS:-4}"
echo "Native bridge: $build_root/bridge-$target/liblinux_cam_ncnn.so"
echo "Native daemon: $build_root/bridge-$target/linux_cam_daemon"
if [[ "$target" == host ]]; then
  echo "Calibration tools: $build_root/ncnn-host/tools/quantize/ncnn2table and ncnn2int8"
fi
