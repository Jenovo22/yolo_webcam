# YOLO-FastestV2 COCO 352

Public reference model pinned to Qengineering commit `18ffe3ad70ad45918722ec4ef9538ddb09f8e134`.

Only `knife` is available from the project target classes. **This model cannot detect `pistol`.** It has not been trained or evaluated for this project.

Weights are stored in FP16 and evaluated with FP32 computation by default. This is not INT8 quantization. Preserve the accompanying BSD-3-Clause LICENSE when redistributing.

Input: BGR resize to 352x352, normalization /255; two anchor-based heads with strides 16/32. Do not apply the YOLOv8 RGB letterbox decoder to this model.
