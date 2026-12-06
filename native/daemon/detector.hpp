#pragma once

#include <net.h>
#include <allocator.h>

#include <cstdint>
#include <string>
#include <mutex>
#include <vector>

namespace lc {

struct ModelManifest {
    int version = 0;
    std::string format;
    int input_size = 0;
    int input_width = 0;
    int input_height = 0;
    std::string precision;
    std::string param_path;
    std::string bin_path;
    std::string input_blob;
    std::string output_blob;
    std::vector<std::string> output_blobs;
    std::vector<std::string> names = {"knife", "pistol"};
    std::vector<float> anchors;
    std::vector<int> strides;
    std::string weight_storage = "fp32";
    float nms_iou = 0.7f;

    bool is_yolofastestv2() const { return format == "yolofastestv2-ncnn"; }
    std::vector<std::string> supported_targets() const;
    std::vector<std::string> missing_targets() const;
    int calibration_image_count = 0;
    int quantized_convolutions = 0;
    int total_convolutions = 0;
};

struct Detection {
    int class_id = 0;
    std::string label;
    float confidence = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
    float x2 = 0.0f;
    float y2 = 0.0f;
    uint64_t track_id = 0;
    bool track_predicted = false;
};

// Measurements before confidence filtering and NMS; these do not change selection.
struct InferenceDiagnostics {
    int anchors = 0;
    float max_class_score[2] = {0.0f, 0.0f};
    int anchors_above_threshold = 0;
    double preprocess_ms = 0.0;
    double network_ms = 0.0;
    double postprocess_ms = 0.0;
};

bool load_manifest(const std::string& model_dir, ModelManifest& out, std::string& err);

// Decode the model-specific two-head layout; labels keep their original class IDs.
bool decode_yolofastestv2(const std::vector<ncnn::Mat>& heads, const ModelManifest& manifest,
                         int source_width, int source_height, float confidence,
                         std::vector<Detection>& detections, std::string& error,
                         InferenceDiagnostics* diagnostics = nullptr);

class Detector {
public:
    Detector() = default;
    ~Detector() = default;

    Detector(const Detector&) = delete;
    Detector& operator=(const Detector&) = delete;

    bool load(const std::string& model_dir, int threads, std::string& err);
    bool infer_bgr(const uint8_t* bgr, int src_w, int src_h, float conf_thresh,
                   std::vector<Detection>& out, std::string& err,
                   InferenceDiagnostics* diagnostics = nullptr) const;

    const ModelManifest& manifest() const { return manifest_; }
    static const char* target_name();

private:
    bool infer_yolofastestv2(const uint8_t* bgr, int width, int height, float confidence,
                            std::vector<Detection>& detections, std::string& error,
                            InferenceDiagnostics* diagnostics) const;
    ModelManifest manifest_;
    // Declared before net_: reverse destruction destroys the network first.
    // PoolAllocator is locked for allocations made inside multithreaded ncnn layers.
    mutable std::mutex inference_mutex_;
    mutable ncnn::PoolAllocator blob_pool_;
    mutable ncnn::PoolAllocator workspace_pool_;
    ncnn::Net net_;
    int expected_anchors_ = 0;
    bool loaded_ = false;
};

void annotate_bgr(std::vector<uint8_t>& bgr, int width, int height,
                  const std::vector<Detection>& detections);

bool encode_bgr_jpeg(const uint8_t* bgr, int width, int height, int quality,
                     std::vector<uint8_t>& rgb_scratch, std::vector<uint8_t>& out_jpeg);

}  // namespace lc
