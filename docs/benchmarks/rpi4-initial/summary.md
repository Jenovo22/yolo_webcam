# Raspberry Pi 4 ncnn Benchmark Summary

- Generated (UTC): `2026-12-06T05:17:52.224647+00:00`
- Board: `Raspberry Pi 4 Model B Rev 1.4`
- OS: `Ubuntu 24.04.5 LTS`
- Architecture: `aarch64`
- Commit: `unknown`

| Model | Threads | Precision | Input | Status | Median (ms) | p95 (ms) | FPS (median) | RSS (MB) | Temp before/after (C) | Throttled |
|---|---:|---|---|---|---:|---:|---:|---:|---|---|
| `models/best_map_ncnn_320` | 1 | fp32 | 320x320 | ok | 430.42 | 431.27 | 2.32 | 74.1 | 59.4 -> 59.4 | `-` |
| `models/best_map_ncnn_320` | 2 | fp32 | 320x320 | ok | 248.89 | 249.25 | 4.02 | 74.3 | 58.9 -> 59.9 | `-` |
| `models/best_map_ncnn_320` | 3 | fp32 | 320x320 | ok | 216.01 | 216.59 | 4.63 | 74.1 | 60.4 -> 60.4 | `-` |
| `models/best_map_ncnn_320` | 4 | fp32 | 320x320 | ok | 178.03 | 179.07 | 5.62 | 76.8 | 60.9 -> 61.8 | `-` |
| `models/best_map_ncnn_640` | 1 | fp32 | 640x640 | ok | 724.93 | 1671.29 | 1.38 | 133.5 | 61.8 -> 60.4 | `-` |
| `models/best_map_ncnn_640` | 2 | fp32 | 640x640 | ok | 931.28 | 940.72 | 1.07 | 133.7 | 60.4 -> 61.3 | `-` |
| `models/best_map_ncnn_640` | 3 | fp32 | 640x640 | ok | 807.18 | 809.19 | 1.24 | 133.5 | 60.4 -> 61.8 | `-` |
| `models/best_map_ncnn_640` | 4 | fp32 | 640x640 | ok | 645.66 | 649.56 | 1.55 | 145.4 | 61.8 -> 63.3 | `-` |
| `models/ncnn160-fp32` | 1 | fp32 | 160x160 | ok | 125.18 | 125.52 | 7.99 | 59.0 | 63.3 -> 60.9 | `-` |
| `models/ncnn160-fp32` | 2 | fp32 | 160x160 | ok | 79.80 | 80.28 | 12.53 | 58.9 | 60.9 -> 61.8 | `-` |
| `models/ncnn160-fp32` | 3 | fp32 | 160x160 | ok | 73.43 | 73.88 | 13.62 | 59.8 | 61.8 -> 60.9 | `-` |
| `models/ncnn160-fp32` | 4 | fp32 | 160x160 | ok | 64.38 | 64.87 | 15.53 | 59.5 | 60.9 -> 61.3 | `-` |
| `models/yolofastestv2_coco_352` | 1 | fp32 | 352x352 | ok | 56.01 | 109.69 | 17.85 | 17.4 | 61.3 -> 62.3 | `-` |
| `models/yolofastestv2_coco_352` | 2 | fp32 | 352x352 | ok | 83.08 | 83.29 | 12.04 | 17.5 | 62.3 -> 61.3 | `-` |
| `models/yolofastestv2_coco_352` | 3 | fp32 | 352x352 | ok | 69.50 | 69.77 | 14.39 | 17.5 | 61.3 -> 61.3 | `-` |
| `models/yolofastestv2_coco_352` | 4 | fp32 | 352x352 | ok | 68.50 | 68.77 | 14.60 | 17.5 | 61.3 -> 62.3 | `-` |
