# Native dependencies and redistribution

The optional native bridge links Tencent/ncnn, pinned to commit
`b764ebb660a108562bd2754911c0b76a607ac91b` under its BSD 3-Clause license.
The complete required copyright/license notice is preserved in
[NCNN_LICENSE.txt](NCNN_LICENSE.txt), and must accompany redistributed bridge binaries.
Source: https://github.com/Tencent/ncnn/tree/b764ebb660a108562bd2754911c0b76a607ac91b

The complete GCC runtime license texts accompanying the cross-compiled binary are
[GCC Runtime Library Exception 3.1](GCC_RUNTIME_EXCEPTION.txt) and
[GNU GPL version 3](GCC_COPYING3.txt). These are verbatim copies from GCC's
`releases/gcc-14` branch, respectively `COPYING.RUNTIME` and `COPYING3`:
https://github.com/gcc-mirror/gcc/blob/releases/gcc-14/COPYING.RUNTIME
https://github.com/gcc-mirror/gcc/blob/releases/gcc-14/COPYING3

Cross-compiled bridge binaries can statically incorporate the Xuantie GNU toolchain's
libstdc++/libgcc runtime libraries. Their GCC Runtime Library Exception permits this
use subject to the applicable terms. Distributions must preserve the compiler version,
link options and runtime-license references in binary provenance. Toolchain source and
runtime license texts are provided by the XuanTie/GNU distribution:
https://github.com/XUANTIE-RV/xuantie-gnu-toolchain
https://gcc.gnu.org/onlinedocs/libstdc++/manual/license.html
https://www.gnu.org/licenses/gcc-exception-3.1.html

YOLO model weights and the original Ultralytics software retain their original licensing.
Exporting a model to ncnn does not change those terms or create a new accuracy claim.
The project-owned C ABI wrapper, scripts and Python adapter do not vendor ncnn source.

The additional `riscv64-scalar` bridge links the target system's libstdc++ and
libgcc dynamically. It deliberately avoids static vendor runtime archives and
uses only `-march=rv64gc -mabi=lp64d`; it is not labelled as vector accelerated.
The same ncnn BSD notices still accompany it.
