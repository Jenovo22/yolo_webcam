#include "detector.hpp"
#include "model_integrity.hpp"

#include <mat.h>
#include <simpleocv.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <set>
#include <limits>
#include <sstream>
#include <vector>

extern "C" int stbi_write_jpg_to_func(void (*func)(void*, void*, int), void* context,
                                      int w, int h, int comp, const void* data, int quality);

namespace lc {

namespace {

std::string read_text_file(const std::string& path, std::string& err) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) {
        err = "Failed to open file: " + path;
        return {};
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
}

bool find_json_key_pos(const std::string& json, const std::string& key, size_t& colon_pos) {
    const std::string quoted = "\"" + key + "\"";
    size_t pos = 0;
    while ((pos = json.find(quoted, pos)) != std::string::npos) {
        size_t after = pos + quoted.size();
        while (after < json.size() && std::isspace(static_cast<unsigned char>(json[after]))) {
            ++after;
        }
        if (after < json.size() && json[after] == ':') {
            colon_pos = after + 1;
            return true;
        }
        pos = after;
    }
    return false;
}

bool json_get_string(const std::string& json, const std::string& key, std::string& out) {
    size_t pos = 0;
    if (!find_json_key_pos(json, key, pos)) {
        return false;
    }
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
        ++pos;
    }
    if (pos >= json.size() || json[pos] != '"') {
        return false;
    }
    ++pos;
    std::string value;
    while (pos < json.size()) {
        char ch = json[pos++];
        if (ch == '"') {
            out = value;
            return true;
        }
        if (ch == '\\' && pos < json.size()) {
            char esc = json[pos++];
            if (esc == '"' || esc == '\\' || esc == '/') {
                value.push_back(esc);
            } else if (esc == 'n') {
                value.push_back('\n');
            } else if (esc == 't') {
                value.push_back('\t');
            } else {
                value.push_back(esc);
            }
        } else {
            value.push_back(ch);
        }
    }
    return false;
}

bool json_get_int(const std::string& json, const std::string& key, int& out) {
    size_t pos = 0;
    if (!find_json_key_pos(json, key, pos)) {
        return false;
    }
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
        ++pos;
    }
    if (pos >= json.size() || (!std::isdigit(static_cast<unsigned char>(json[pos])) && json[pos] != '-')) {
        return false;
    }
    char* endptr = nullptr;
    errno = 0;
    long val = std::strtol(json.c_str() + pos, &endptr, 10);
    if (endptr == json.c_str() + pos || errno == ERANGE || val < INT_MIN || val > INT_MAX) {
        return false;
    }
    while (std::isspace(static_cast<unsigned char>(*endptr))) ++endptr;
    if (*endptr != '\0' && *endptr != ',' && *endptr != '}' && *endptr != ']') return false;
    out = static_cast<int>(val);
    return true;
}

// Arrays are parsed as complete JSON values, rather than searching quoted names.
bool json_array(const std::string& json, const std::string& key, std::string& result) {
    size_t pos = 0;
    if (!find_json_key_pos(json, key, pos)) return false;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
    if (pos == json.size() || json[pos++] != '[') return false;
    const size_t begin = pos;
    bool quoted = false, escaped = false;
    for (; pos < json.size(); ++pos) {
        const char c = json[pos];
        if (quoted) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') quoted = false;
        } else if (c == '"') quoted = true;
        else if (c == ']') { result = json.substr(begin, pos - begin); return true; }
        else if (c == '[' || c == '{' || c == '}') return false;
    }
    return false;
}

bool json_strings(const std::string& json, const std::string& key, std::vector<std::string>& values) {
    std::string array;
    if (!json_array(json, key, array)) return false;
    std::istringstream input(array);
    values.clear();
    input >> std::ws;
    if (input.eof()) return true;
    while (input.good()) {
        std::string value;
        if (input.peek() != '"' || !(input >> std::quoted(value))) return false;
        values.push_back(value);
        input >> std::ws;
        if (input.eof()) return true;
        if (input.get() != ',') return false;
        input >> std::ws;
        if (input.eof()) return false;
    }
    return false;
}

bool json_numbers(const std::string& json, const std::string& key, std::vector<float>& values) {
    std::string array;
    if (!json_array(json, key, array)) return false;
    std::istringstream input(array);
    values.clear();
    input >> std::ws;
    if (input.eof()) return true;
    while (input.good()) {
        double value;
        if (!(input >> value) || !std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max()) return false;
        values.push_back(static_cast<float>(value));
        input >> std::ws;
        if (input.eof()) return true;
        if (input.get() != ',') return false;
        input >> std::ws;
        if (input.eof()) return false;
    }
    return false;
}

bool valid_relative_filename(const std::string& name) {
    return !name.empty() && name != "." && name != ".." &&
           std::none_of(name.begin(),name.end(),[](unsigned char c){return c<32;}) &&
           name.find('/') == std::string::npos && name.find('\\') == std::string::npos;
}

bool valid_sha256(const std::string& value) {
    return value.size() == 64 && std::all_of(value.begin(), value.end(), [](unsigned char c) {
        return std::isxdigit(c) != 0;
    });
}

bool json_get_object_array(const std::string& json, const std::string& key,
                           std::vector<std::string>& objects) {
    size_t pos = 0;
    if (!find_json_key_pos(json, key, pos)) return false;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
    if (pos >= json.size() || json[pos++] != '[') return false;
    objects.clear();
    while (pos < json.size()) {
        while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
        if (pos < json.size() && json[pos] == ']') return true;
        if (pos >= json.size() || json[pos] != '{') return false;
        const size_t start = pos;
        int depth = 0;
        bool in_string = false;
        bool escaped = false;
        for (; pos < json.size(); ++pos) {
            const char c = json[pos];
            if (in_string) {
                if (escaped) escaped = false;
                else if (c == '\\') escaped = true;
                else if (c == '"') in_string = false;
                continue;
            }
            if (c == '"') in_string = true;
            else if (c == '{') ++depth;
            else if (c == '}' && --depth == 0) {
                ++pos;
                break;
            }
        }
        if (depth != 0 || in_string) return false;
        objects.push_back(json.substr(start, pos - start));
        while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
        if (pos < json.size() && json[pos] == ',') { ++pos; continue; }
        if (pos < json.size() && json[pos] == ']') return true;
        return false;
    }
    return false;
}

bool file_is_nonempty(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    return file.is_open() && file.tellg() > 0;
}

bool inspect_quantized_convolutions(const std::string& path, int& total, int& quantized) {
    std::ifstream file(path);
    if (!file) return false;
    total = 0;
    quantized = 0;
    std::string line;
    while (std::getline(file, line)) {
        std::istringstream fields(line);
        std::string layer;
        if (!(fields >> layer) || (layer != "Convolution" && layer != "ConvolutionDepthWise")) continue;
        ++total;
        std::string field;
        while (fields >> field) {
            if (field.rfind("8=", 0) == 0 && field != "8=0") {
                ++quantized;
                break;
            }
        }
    }
    return total > 0;
}

bool valid_dim(int v) {
    return v >= 32 && v <= 2048 && (v % 32) == 0;
}

float box_iou(const Detection& a, const Detection& b) {
    const float xx1 = std::max(a.x1, b.x1);
    const float yy1 = std::max(a.y1, b.y1);
    const float xx2 = std::min(a.x2, b.x2);
    const float yy2 = std::min(a.y2, b.y2);
    const float w = std::max(0.0f, xx2 - xx1);
    const float h = std::max(0.0f, yy2 - yy1);
    const float inter = w * h;
    if (inter <= 0.0f) {
        return 0.0f;
    }
    const float area_a = std::max(0.0f, a.x2 - a.x1) * std::max(0.0f, a.y2 - a.y1);
    const float area_b = std::max(0.0f, b.x2 - b.x1) * std::max(0.0f, b.y2 - b.y1);
    const float denom = area_a + area_b - inter;
    return denom > 0.0f ? inter / denom : 0.0f;
}

void jpeg_write_callback(void* context, void* data, int size) {
    if (!context || !data || size <= 0) {
        return;
    }
    auto* out = static_cast<std::vector<uint8_t>*>(context);
    const auto* bytes = static_cast<const uint8_t*>(data);
    out->insert(out->end(), bytes, bytes + size);
}

}  // namespace

bool load_manifest(const std::string& model_dir, ModelManifest& out, std::string& err) {
    std::string dir = model_dir;
    while (dir.size() > 1 && dir.back() == '/') {
        dir.pop_back();
    }
    const std::string manifest_text = read_text_file(dir + "/manifest.json", err);
    if (manifest_text.empty()) {
        return false;
    }

    ModelManifest m;
    if (!json_get_int(manifest_text, "version", m.version) || m.version != 1) {
        err = "Unsupported manifest version";
        return false;
    }
    if (!json_get_string(manifest_text, "format", m.format) || (m.format != "yolov8-decoded-ncnn" && m.format != "yolofastestv2-ncnn")) {
        err = "Unsupported manifest format";
        return false;
    }
    if (!json_get_int(manifest_text, "input_size", m.input_size)) {
        err = "Manifest missing input_size";
        return false;
    }
    if (!json_get_int(manifest_text, "input_width", m.input_width)) {
        m.input_width = m.input_size;
    }
    if (!json_get_int(manifest_text, "input_height", m.input_height)) {
        m.input_height = m.input_size;
    }
    if (!valid_dim(m.input_size) || !valid_dim(m.input_width) || !valid_dim(m.input_height) ||
        m.input_size != std::max(m.input_width, m.input_height)) {
        err = "Invalid manifest input dimensions";
        return false;
    }
    if (!json_get_string(manifest_text, "precision", m.precision) ||
        (m.precision != "fp32" && m.precision != "fp16" && m.precision != "int8")) {
        err = "Invalid manifest precision";
        return false;
    }

    std::string param_name, bin_name;
    if (!json_get_string(manifest_text, "param", param_name) || !valid_relative_filename(param_name) ||
        !json_get_string(manifest_text, "bin", bin_name) || !valid_relative_filename(bin_name)) {
        err = "Invalid param/bin filename in manifest";
        return false;
    }
    m.param_path = dir + "/" + param_name;
    m.bin_path = dir + "/" + bin_name;

    if (!json_get_string(manifest_text, "input_blob", m.input_blob) || m.input_blob.empty()) {
        err = "Invalid input blob name in manifest";
        return false;
    }
    if (m.is_yolofastestv2()) {
        std::vector<float> strides;
        size_t nms_pos = 0;
        if (!json_strings(manifest_text, "names", m.names) || m.names.empty() || m.names.size() > 256 ||
            !json_strings(manifest_text, "output_blobs", m.output_blobs) || m.output_blobs.size() != 2 ||
            m.output_blobs[0].empty() || m.output_blobs[1].empty() || m.output_blobs[0] == m.output_blobs[1] ||
            !json_numbers(manifest_text, "anchors", m.anchors) || m.anchors.size() != 12 ||
            !json_numbers(manifest_text, "strides", strides) || strides != std::vector<float>({16, 32}) ||
            m.input_width != m.input_height || m.supported_targets().empty()) {
            err = "Invalid YOLO-FastestV2 names, heads, anchors, strides or dimensions";
            return false;
        }
        for (const auto& blob:m.output_blobs) {
            if (blob.size()>256 || std::any_of(blob.begin(),blob.end(),[](unsigned char c){return c<32;})) {
                err="Invalid YOLO-FastestV2 output blob name";return false;
            }
        }
        std::set<std::string> distinct;
        for (const auto& name : m.names) {
            if (name.empty() || name.size() > 128 || !distinct.insert(name).second ||
                std::any_of(name.begin(), name.end(), [](unsigned char c) { return c < 32; })) {
                err = "YOLO-FastestV2 class names must be unique nonempty strings";
                return false;
            }
        }
        for (const float anchor : m.anchors) {
            if (anchor <= 0 || anchor > 16384) { err = "Invalid YOLO-FastestV2 anchor dimensions"; return false; }
        }
        m.strides = {16, 32};
        m.nms_iou = 0.25f;
        if (find_json_key_pos(manifest_text, "nms_iou", nms_pos)) {
            char* end = nullptr;
            const char* begin=manifest_text.c_str()+nms_pos;
            m.nms_iou = static_cast<float>(std::strtod(begin, &end));
            if (end==begin) { err="Invalid YOLO-FastestV2 NMS IoU"; return false; }
            while (end && std::isspace(static_cast<unsigned char>(*end))) ++end;
            if (!end || (*end != ',' && *end != '}') || !std::isfinite(m.nms_iou) || m.nms_iou <= 0 || m.nms_iou > 1) {
                err = "Invalid YOLO-FastestV2 NMS IoU"; return false;
            }
        }
        if (m.precision == "int8") { err = "YOLO-FastestV2 INT8 requires a separate validated calibration contract"; return false; }
        m.weight_storage = "fp16";
        json_get_string(manifest_text, "weight_storage", m.weight_storage);
        if (m.weight_storage != "fp16" && m.weight_storage != "fp32") {
            err = "Invalid YOLO-FastestV2 weight_storage"; return false;
        }
        size_t hashes_pos=0;
        std::string param_hash,bin_hash;
        if (!find_json_key_pos(manifest_text,"sha256",hashes_pos)) {
            err="YOLO-FastestV2 manifest requires artifact SHA-256 hashes"; return false;
        }
        const std::string hashes=manifest_text.substr(hashes_pos);
        if (!json_get_string(hashes,"param",param_hash) || !json_get_string(hashes,"bin",bin_hash) ||
            !valid_sha256(param_hash) || !valid_sha256(bin_hash) ||
            detail::file_sha256(m.param_path)!=param_hash || detail::file_sha256(m.bin_path)!=bin_hash) {
            err="YOLO-FastestV2 artifact SHA-256 mismatch or missing file"; return false;
        }
    } else {
        if (!json_get_string(manifest_text, "output_blob", m.output_blob) || m.output_blob.empty()) {
            err = "Invalid output blob name in manifest"; return false;
        }
        m.weight_storage = m.precision;
        m.output_blobs = {m.output_blob};
    }

    if (m.precision == "int8") {
#if !defined(NCNN_INT8)
        err = "This ncnn runtime was built without NCNN_INT8 support";
        return false;
#else
        std::string method, preprocessing;
        int calibration_width = 0, calibration_height = 0;
        size_t calibration_pos = 0;
        const bool calibration_object = find_json_key_pos(manifest_text, "calibration", calibration_pos) &&
            calibration_pos < manifest_text.size() && manifest_text[calibration_pos] == '{';
        if (!calibration_object || !json_get_string(manifest_text, "method", method) || method != "kl" ||
            !json_get_string(manifest_text, "preprocessing", preprocessing) ||
            preprocessing != "same RGB float32 CHW letterbox114 /255 as runtime" ||
            !json_get_int(manifest_text, "input_width", calibration_width) ||
            !json_get_int(manifest_text, "input_height", calibration_height) ||
            calibration_width != m.input_width || calibration_height != m.input_height ||
            !json_get_int(manifest_text, "count", m.calibration_image_count) || m.calibration_image_count < 30 ||
            !json_get_int(manifest_text, "quantized_convolutions", m.quantized_convolutions) ||
            !json_get_int(manifest_text, "total_convolutions", m.total_convolutions) ||
            m.quantized_convolutions < 1 || m.total_convolutions < m.quantized_convolutions) {
            err = "INT8 manifest is missing valid calibration metadata";
            return false;
        }
        if (!json_get_string(manifest_text, "param", param_name) ||
            !json_get_string(manifest_text, "bin", bin_name)) {
            err = "INT8 manifest is missing param/bin metadata";
            return false;
        }
        size_t sha_pos = 0;
        const std::string sha_key = "\"sha256\"";
        sha_pos = manifest_text.find(sha_key);
        if (sha_pos == std::string::npos) {
            err = "INT8 manifest is missing artifact hashes";
            return false;
        }
        const std::string sha_section = manifest_text.substr(sha_pos);
        std::string declared_param_hash, declared_bin_hash;
        if (!json_get_string(sha_section, "param", declared_param_hash) ||
            !json_get_string(sha_section, "bin", declared_bin_hash) ||
            !valid_sha256(declared_param_hash) || !valid_sha256(declared_bin_hash) ||
            !file_is_nonempty(m.param_path) || !file_is_nonempty(m.bin_path)) {
            err = "INT8 artifact files or SHA-256 metadata are invalid";
            return false;
        }
        std::vector<std::string> image_provenance;
        if (!json_get_object_array(manifest_text, "images", image_provenance) ||
            image_provenance.size() != static_cast<size_t>(m.calibration_image_count)) {
            err = "INT8 calibration image provenance does not match the declared count";
            return false;
        }
        for (const auto& item : image_provenance) {
            std::string image_path, image_hash;
            if (!json_get_string(item, "file", image_path) || image_path.empty() ||
                !json_get_string(item, "sha256", image_hash) || !valid_sha256(image_hash)) {
                err = "INT8 calibration provenance contains an invalid image record";
                return false;
            }
        }
        int actual_total = 0, actual_quantized = 0;
        if (!inspect_quantized_convolutions(m.param_path, actual_total, actual_quantized) ||
            actual_total != m.total_convolutions || actual_quantized != m.quantized_convolutions) {
            err = "INT8 calibration metadata does not match the quantized convolution layers";
            return false;
        }
#endif
    }
    if (m.precision == "fp16") {
#if !NCNN_ZFH && !NCNN_ARM82 && !NCNN_AVX512FP16
        err = "This ncnn runtime was built without a supported FP16 backend";
        return false;
#endif
    }

    out = std::move(m);
    return true;
}

std::vector<std::string> ModelManifest::supported_targets() const {
    std::vector<std::string> result;
    for (const std::string target : {"knife", "pistol"})
        if (std::find(names.begin(), names.end(), target) != names.end()) result.push_back(target);
    return result;
}

std::vector<std::string> ModelManifest::missing_targets() const {
    std::vector<std::string> result;
    for (const std::string target : {"knife", "pistol"})
        if (std::find(names.begin(), names.end(), target) == names.end()) result.push_back(target);
    return result;
}

const char* Detector::target_name() {
#ifdef LC_TARGET_C906
    return "c906-xtheadvector-rvv0.7.1";
#elif defined(LC_TARGET_C906_NOVEC)
    return "c906-xtheadc-novec";
#elif defined(LC_TARGET_SCALAR)
    return "riscv64-scalar";
#elif defined(LC_TARGET_RPI4_ARM64)
    return "rpi4-arm64-neon-omp";
#else
    return "host-cpu";
#endif
}

bool Detector::load(const std::string& model_dir, int threads, std::string& err) {
    std::lock_guard<std::mutex> inference_lock(inference_mutex_);
    loaded_ = false;
    if (!load_manifest(model_dir, manifest_, err)) {
        return false;
    }

    const int safe_threads = std::max(1, std::min(64, threads));
    const bool use_fp16 = (manifest_.precision == "fp16");

    net_.clear();
    blob_pool_.clear();
    workspace_pool_.clear();
    blob_pool_.set_size_compare_ratio(0.f);
    workspace_pool_.set_size_compare_ratio(0.f);
    net_.opt.blob_allocator = &blob_pool_;
    net_.opt.workspace_allocator = &workspace_pool_;
    net_.opt.num_threads = safe_threads;
    net_.opt.use_vulkan_compute = false;
    net_.opt.lightmode = true;
    net_.opt.use_fp16_packed = use_fp16;
    net_.opt.use_fp16_storage = use_fp16;
    net_.opt.use_fp16_arithmetic = use_fp16;
    net_.opt.use_int8_inference = true;

    if (net_.load_param(manifest_.param_path.c_str()) != 0 ||
        net_.load_model(manifest_.bin_path.c_str()) != 0) {
        err = "ncnn failed to load param/bin";
        return false;
    }

    expected_anchors_ =
        (manifest_.input_width / 8) * (manifest_.input_height / 8) +
        (manifest_.input_width / 16) * (manifest_.input_height / 16) +
        (manifest_.input_width / 32) * (manifest_.input_height / 32);
    loaded_ = true;
    return true;
}

bool Detector::infer_bgr(const uint8_t* bgr, int src_w, int src_h, float conf_thresh,
                         std::vector<Detection>& out, std::string& err,
                         InferenceDiagnostics* diagnostics) const {
    std::lock_guard<std::mutex> inference_lock(inference_mutex_);
    const auto preprocess_started = std::chrono::steady_clock::now();
    out.clear();
    if (diagnostics) *diagnostics = InferenceDiagnostics{};
    if (!loaded_) {
        err = "Detector not loaded";
        return false;
    }
    if (!bgr || src_w <= 0 || src_h <= 0) {
        err = "Invalid input frame";
        return false;
    }

    if (!std::isfinite(conf_thresh) || conf_thresh < 0 || conf_thresh > 1) {
        err = "Invalid confidence threshold"; return false;
    }
    if (manifest_.is_yolofastestv2())
        return infer_yolofastestv2(bgr, src_w, src_h, conf_thresh, out, err, diagnostics);

    const int target_w = manifest_.input_width;
    const int target_h = manifest_.input_height;
    const double gain = std::min(static_cast<double>(target_h) / src_h,
                                 static_cast<double>(target_w) / src_w);
    const int resized_w = static_cast<int>(std::llround(src_w * gain));
    const int resized_h = static_cast<int>(std::llround(src_h * gain));
    const int left = static_cast<int>(std::llround((target_w - resized_w) / 2.0 - 0.1));
    const int top = static_cast<int>(std::llround((target_h - resized_h) / 2.0 - 0.1));
    const int right = std::max(0, target_w - resized_w - left);
    const int bottom = std::max(0, target_h - resized_h - top);

    ncnn::Mat resized = ncnn::Mat::from_pixels_resize(
        bgr, ncnn::Mat::PIXEL_BGR2RGB, src_w, src_h, resized_w, resized_h, &blob_pool_);
    if (resized.empty()) {
        err = "Failed to resize input frame";
        return false;
    }

    ncnn::Mat input;
    if (top > 0 || bottom > 0 || left > 0 || right > 0) {
        // Preserve the preprocessing options independently of network precision.
        ncnn::Option border_options;
        border_options.blob_allocator = &blob_pool_;
        border_options.workspace_allocator = &workspace_pool_;
        ncnn::copy_make_border(resized, input, top, bottom, left, right, ncnn::BORDER_CONSTANT, 114.0f, border_options);
    } else {
        input = resized;
    }

    const float norm_vals[3] = {1.0f / 255.0f, 1.0f / 255.0f, 1.0f / 255.0f};
    input.substract_mean_normalize(nullptr, norm_vals);

    const auto network_started = std::chrono::steady_clock::now();
    if (diagnostics) diagnostics->preprocess_ms = std::chrono::duration<double, std::milli>(network_started - preprocess_started).count();
    ncnn::Extractor ex = net_.create_extractor();
    if (ex.input(manifest_.input_blob.c_str(), input) != 0) {
        err = "ncnn input blob not found";
        return false;
    }

    ncnn::Mat result;
    if (ex.extract(manifest_.output_blob.c_str(), result) != 0 || result.empty()) {
        err = "ncnn output extraction failed";
        return false;
    }
    if (result.elempack != 1) {
        ncnn::Mat unpacked;
        ncnn::convert_packing(result, unpacked, 1);
        result = unpacked;
    }
    if (result.elembits() == 16) {
        ncnn::Mat cast;
        ncnn::cast_float16_to_float32(result, cast);
        result = cast;
    }
    if (result.dims != 2 || result.h != 6 || result.elembits() != 32 || result.w != expected_anchors_) {
        err = "Unexpected output tensor shape";
        return false;
    }

    const auto postprocess_started = std::chrono::steady_clock::now();
    if (diagnostics) diagnostics->network_ms = std::chrono::duration<double, std::milli>(postprocess_started - network_started).count();
    const float* row_cx = result.row(0);
    const float* row_cy = result.row(1);
    const float* row_w = result.row(2);
    const float* row_h = result.row(3);
    const float* row_s0 = result.row(4);
    const float* row_s1 = result.row(5);
    if (diagnostics) diagnostics->anchors = result.w;

    std::vector<Detection> per_class[2];
    // Most frames have few candidates; reserve once rather than grow per box.
    per_class[0].reserve(64);
    per_class[1].reserve(64);
    for (int i = 0; i < result.w; ++i) {
        const float s0 = row_s0[i];
        const float s1 = row_s1[i];
        const int cls = s1 > s0 ? 1 : 0;
        const float score = cls == 1 ? s1 : s0;
        const float bw = row_w[i];
        const float bh = row_h[i];
        if (!std::isfinite(s0) || !std::isfinite(s1) || !std::isfinite(bw) || !std::isfinite(bh) ||
            !std::isfinite(row_cx[i]) || !std::isfinite(row_cy[i])) {
            err = "Non-finite model output";
            return false;
        }
        if (diagnostics) {
            diagnostics->max_class_score[0] = std::max(diagnostics->max_class_score[0], s0);
            diagnostics->max_class_score[1] = std::max(diagnostics->max_class_score[1], s1);
            if (score >= conf_thresh) ++diagnostics->anchors_above_threshold;
        }
        if (score < conf_thresh || bw <= 0.0f || bh <= 0.0f) {
            continue;
        }
        const float x = row_cx[i] - bw * 0.5f;
        const float y = row_cy[i] - bh * 0.5f;
        const float x1 = std::max(0.0f, std::min(static_cast<float>(src_w), static_cast<float>((x - left) / gain)));
        const float y1 = std::max(0.0f, std::min(static_cast<float>(src_h), static_cast<float>((y - top) / gain)));
        const float x2 = std::max(0.0f, std::min(static_cast<float>(src_w), static_cast<float>((x + bw - left) / gain)));
        const float y2 = std::max(0.0f, std::min(static_cast<float>(src_h), static_cast<float>((y + bh - top) / gain)));
        if (x2 > x1 && y2 > y1) {
            per_class[cls].push_back({cls, cls == 0 ? "knife" : "pistol", score, x1, y1, x2, y2});
        }
    }

    constexpr float kIouThreshold = 0.7f;
    constexpr size_t kMaxDet = 300;
    for (int cls = 0; cls < 2; ++cls) {
        auto& cands = per_class[cls];
        std::sort(cands.begin(), cands.end(), [](const Detection& a, const Detection& b) {
            return a.confidence > b.confidence;
        });
        std::vector<bool> suppressed(cands.size(), false);
        for (size_t i = 0; i < cands.size(); ++i) {
            if (suppressed[i]) {
                continue;
            }
            out.push_back(cands[i]);
            for (size_t j = i + 1; j < cands.size(); ++j) {
                if (!suppressed[j] && box_iou(cands[i], cands[j]) > kIouThreshold) {
                    suppressed[j] = true;
                }
            }
        }
    }

    std::sort(out.begin(), out.end(), [](const Detection& a, const Detection& b) {
        return a.confidence > b.confidence;
    });
    if (out.size() > kMaxDet) {
        out.resize(kMaxDet);
    }
    if (diagnostics) diagnostics->postprocess_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - postprocess_started).count();
    return true;
}

void annotate_bgr(std::vector<uint8_t>& bgr, int width, int height,
                  const std::vector<Detection>& detections) {
    if (width <= 0 || height <= 0 || detections.empty() || bgr.size() < static_cast<size_t>(width) * static_cast<size_t>(height) * 3) {
        return;
    }
    cv::Mat img(height, width, CV_8UC3, bgr.data());
    for (const auto& det : detections) {
        if (!std::isfinite(det.x1) || !std::isfinite(det.y1) || !std::isfinite(det.x2) ||
            !std::isfinite(det.y2) || !std::isfinite(det.confidence) || det.x2 <= det.x1 || det.y2 <= det.y1) continue;
        const int left = std::max(0, std::min(width - 1, static_cast<int>(std::max(0.0f, std::min(static_cast<float>(width - 1), det.x1)))));
        const int top = std::max(0, std::min(height - 1, static_cast<int>(std::max(0.0f, std::min(static_cast<float>(height - 1), det.y1)))));
        const int right = std::max(0, std::min(width - 1, static_cast<int>(std::max(0.0f, std::min(static_cast<float>(width - 1), det.x2)))));
        const int bottom = std::max(0, std::min(height - 1, static_cast<int>(std::max(0.0f, std::min(static_cast<float>(height - 1), det.y2)))));
        const cv::Scalar color = det.track_predicted ? cv::Scalar(255, 170, 0)
            : det.label == "pistol" ? cv::Scalar(0, 70, 255) : cv::Scalar(0, 190, 255);
        cv::rectangle(img, cv::Point(left, top), cv::Point(right, bottom), color, 2);
        char label_buf[64];
        std::snprintf(label_buf, sizeof(label_buf), "%s %.0f%%%s",
                      det.label == "pistol" ? "pistol" : "knife", det.confidence * 100.0f,
                      det.track_predicted ? " TRACK" : "");
        cv::putText(img, label_buf, cv::Point(left, std::max(12, top - 5)),
                    cv::FONT_HERSHEY_SIMPLEX, 0.45, color, 1);
    }
}

bool encode_bgr_jpeg(const uint8_t* bgr, int width, int height, int quality,
                     std::vector<uint8_t>& rgb_scratch, std::vector<uint8_t>& out_jpeg) {
    if (!bgr || width <= 0 || height <= 0) {
        return false;
    }
    const size_t pixels = static_cast<size_t>(width) * static_cast<size_t>(height);
    rgb_scratch.resize(pixels * 3);
    uint8_t* dst = rgb_scratch.data();
    const uint8_t* src = bgr;
    for (size_t i = 0; i < pixels; ++i) {
        dst[0] = src[2];
        dst[1] = src[1];
        dst[2] = src[0];
        dst += 3;
        src += 3;
    }
    out_jpeg.clear();
    const int clamped_q = std::max(10, std::min(100, quality));
    return stbi_write_jpg_to_func(jpeg_write_callback, &out_jpeg, width, height, 3,
                                  rgb_scratch.data(), clamped_q) != 0 && !out_jpeg.empty();
}

}  // namespace lc
