#include "runtime.hpp"

#include "http_server.hpp"
#include "isa_probe.hpp"

#include <arpa/inet.h>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <random>
#include <regex>
#include <set>
#include <sstream>
#include <string_view>
#include <sys/types.h>
#include <pthread.h>

namespace lc {
namespace {

struct JsonField {
    bool is_string = false;
    std::string value;
};

bool parse_json_string(const std::string& input, size_t& pos, std::string& out) {
    if (pos >= input.size() || input[pos++] != '"') return false;
    out.clear();
    while (pos < input.size()) {
        const char c = input[pos++];
        if (c == '"') return true;
        if (static_cast<unsigned char>(c) < 0x20) return false;
        if (c != '\\') { out.push_back(c); continue; }
        if (pos >= input.size()) return false;
        const char esc = input[pos++];
        switch (esc) {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/': out.push_back('/'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            default: return false;
        }
    }
    return false;
}

void skip_ws(const std::string& input, size_t& pos) {
    while (pos < input.size() && (input[pos] == ' ' || input[pos] == '\t' || input[pos] == '\r' || input[pos] == '\n')) ++pos;
}

bool parse_flat_object(const std::string& input, std::map<std::string, JsonField>& out) {
    size_t pos = 0;
    skip_ws(input, pos);
    if (pos >= input.size() || input[pos++] != '{') return false;
    skip_ws(input, pos);
    if (pos < input.size() && input[pos] == '}') { ++pos; skip_ws(input, pos); return pos == input.size(); }
    while (pos < input.size()) {
        std::string key;
        if (!parse_json_string(input, pos, key)) return false;
        skip_ws(input, pos);
        if (pos >= input.size() || input[pos++] != ':') return false;
        skip_ws(input, pos);
        JsonField value;
        if (pos < input.size() && input[pos] == '"') {
            value.is_string = true;
            if (!parse_json_string(input, pos, value.value)) return false;
        } else {
            const size_t start = pos;
            while (pos < input.size() && input[pos] != ',' && input[pos] != '}' && input[pos] != ' ' && input[pos] != '\t' && input[pos] != '\r' && input[pos] != '\n') ++pos;
            if (start == pos) return false;
            value.value = input.substr(start, pos - start);
            if (value.value == "null" || value.value.front() == '[' || value.value.front() == '{') return false;
        }
        if (!out.emplace(key, value).second) return false;
        skip_ws(input, pos);
        if (pos >= input.size()) return false;
        if (input[pos] == '}') { ++pos; skip_ws(input, pos); return pos == input.size(); }
        if (input[pos++] != ',') return false;
        skip_ws(input, pos);
    }
    return false;
}

bool get_string(const std::map<std::string, JsonField>& fields, const std::string& key, std::string& value) {
    const auto it = fields.find(key);
    if (it == fields.end() || !it->second.is_string) return false;
    value = it->second.value;
    return true;
}

bool get_number(const std::map<std::string, JsonField>& fields, const std::string& key, double& value) {
    const auto it = fields.find(key);
    if (it == fields.end() || it->second.is_string) return false;
    char* end = nullptr;
    errno = 0;
    value = std::strtod(it->second.value.c_str(), &end);
    return errno == 0 && end && *end == '\0' && std::isfinite(value);
}

bool get_int(const std::map<std::string, JsonField>& fields, const std::string& key, int& value) {
    double number = 0.0;
    if (!get_number(fields, key, number) || std::floor(number) != number ||
        number < static_cast<double>(std::numeric_limits<int>::min()) || number > static_cast<double>(std::numeric_limits<int>::max())) return false;
    value = static_cast<int>(number);
    return true;
}

bool get_bool(const std::map<std::string, JsonField>& fields, const std::string& key, bool& value) {
    const auto it = fields.find(key);
    if (it == fields.end() || it->second.is_string) return false;
    if (it->second.value == "true") { value = true; return true; }
    if (it->second.value == "false") { value = false; return true; }
    return false;
}

std::string random_hex(size_t bytes) {
    std::random_device random;
    std::ostringstream out;
    for (size_t i = 0; i < bytes; ++i) out << std::hex << std::setw(2) << std::setfill('0') << (random() & 0xff);
    return out.str();
}

std::string utc_now() {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
    gmtime_r(&now, &tm);
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buffer;
}

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

bool is_loopback_ip(const std::string& value) {
    in_addr v4{};
    if (::inet_pton(AF_INET, value.c_str(), &v4) == 1) return (ntohl(v4.s_addr) >> 24) == 127;
    in6_addr v6{};
    if (::inet_pton(AF_INET6, value.c_str(), &v6) == 1) return IN6_IS_ADDR_LOOPBACK(&v6);
    return false;
}

bool is_loopback_host(const std::string& value) {
    return value == "localhost" || is_loopback_ip(value);
}

std::string host_only(std::string value) {
    value = lower(value);
    if (!value.empty() && value.front() == '[') {
        const size_t end = value.find(']');
        if (end != std::string::npos) return value.substr(1, end - 1);
    }
    const size_t colon = value.find(':');
    if (colon != std::string::npos) value.resize(colon);
    return value;
}

std::string basic_decode(const std::string& input) {
    static const std::string chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    int val = 0, bits = -8;
    for (unsigned char c : input) {
        if (c == '=') break;
        const size_t idx = chars.find(static_cast<char>(c));
        if (idx == std::string::npos) return {};
        val = (val << 6) + static_cast<int>(idx);
        bits += 6;
        if (bits >= 0) { out.push_back(static_cast<char>((val >> bits) & 0xff)); bits -= 8; }
    }
    return out;
}

bool constant_time_equal(const std::string& a, const std::string& b) {
    size_t diff = a.size() ^ b.size();
    const size_t n = std::max(a.size(), b.size());
    for (size_t i = 0; i < n; ++i) {
        const unsigned char ac = i < a.size() ? static_cast<unsigned char>(a[i]) : 0;
        const unsigned char bc = i < b.size() ? static_cast<unsigned char>(b[i]) : 0;
        diff |= ac ^ bc;
    }
    return diff == 0;
}

std::string json_number(double value) {
    if (!std::isfinite(value)) return "null";
    std::ostringstream out;
    out << std::fixed << std::setprecision(3) << value;
    return out.str();
}

std::string detections_json(const std::vector<Detection>& detections) {
    std::ostringstream out;
    out << '[';
    for (size_t i = 0; i < detections.size(); ++i) {
        const Detection& d = detections[i];
        if (i) out << ',';
        out << "{\"class_id\":" << d.class_id << ",\"label\":\"" << json_escape(d.label)
            << "\",\"confidence\":" << json_number(d.confidence)
            << ",\"xyxy\":[" << json_number(d.x1) << ',' << json_number(d.y1) << ','
            << json_number(d.x2) << ',' << json_number(d.y2) << "]}";
    }
    out << ']';
    return out.str();
}

std::string read_text(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return {};
    std::ostringstream out;
    out << file.rdbuf();
    return out.str();
}

bool write_all(int fd, const char* data, size_t size) {
    size_t offset = 0;
    while (offset < size) {
        const ssize_t n = ::write(fd, data + offset, size - offset);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        offset += static_cast<size_t>(n);
    }
    return true;
}

std::string file_mime(const std::string& name) {
    if (name.size() >= 4 && name.substr(name.size() - 4) == ".css") return "text/css; charset=utf-8";
    if (name.size() >= 3 && name.substr(name.size() - 3) == ".js") return "text/javascript; charset=utf-8";
    if (name.size() >= 5 && name.substr(name.size() - 5) == ".html") return "text/html; charset=utf-8";
    return "application/octet-stream";
}

std::string trim(std::string s) {
    const size_t first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const size_t last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

std::string render_local_conditionals(const std::string& input, bool local_setup) {
    struct Branch { bool parent = false; bool condition = false; bool in_else = false; };
    std::vector<Branch> stack;
    std::string output;
    size_t pos = 0;
    auto active = [&]() {
        if (stack.empty()) return true;
        const Branch& branch = stack.back();
        return branch.parent && (branch.in_else ? !branch.condition : branch.condition);
    };
    while (pos < input.size()) {
        const size_t if_pos = input.find("{% if local_setup %}", pos);
        const size_t else_pos = input.find("{% else %}", pos);
        const size_t end_pos = input.find("{% endif %}", pos);
        size_t next = std::string::npos;
        enum class Tag { If, Else, End } tag = Tag::If;
        if (if_pos != std::string::npos && if_pos < next) { next = if_pos; tag = Tag::If; }
        if (else_pos != std::string::npos && else_pos < next) { next = else_pos; tag = Tag::Else; }
        if (end_pos != std::string::npos && end_pos < next) { next = end_pos; tag = Tag::End; }
        if (next == std::string::npos) {
            if (active()) output.append(input, pos, std::string::npos);
            break;
        }
        if (active()) output.append(input, pos, next - pos);
        if (tag == Tag::If) {
            const bool parent = active();
            stack.push_back({parent, local_setup, false});
            pos = next + std::strlen("{% if local_setup %}");
        } else if (tag == Tag::Else) {
            if (!stack.empty()) stack.back().in_else = true;
            pos = next + std::strlen("{% else %}");
        } else {
            if (!stack.empty()) stack.pop_back();
            pos = next + std::strlen("{% endif %}");
        }
    }
    return output;
}

uint64_t read_proc_ticks() {
    std::ifstream file("/proc/self/stat");
    std::string line;
    if (!std::getline(file, line)) return 0;
    const size_t end_name = line.rfind(')');
    if (end_name == std::string::npos || end_name + 2 >= line.size()) return 0;
    std::istringstream fields(line.substr(end_name + 2));
    std::string value;
    uint64_t user = 0;
    uint64_t system = 0;
    // Fields after comm begin at field 3; utime/stime are fields 14 and 15.
    for (int field = 3; field <= 15; ++field) {
        if (!(fields >> value)) return 0;
        if (field == 14 || field == 15) {
            char* end = nullptr;
            const unsigned long long ticks = std::strtoull(value.c_str(), &end, 10);
            if (!end || *end) return 0;
            if (field == 14) user = ticks;
            else system = ticks;
        }
    }
    return user + system;
}

uint64_t network_bytes(bool receive) {
    std::ifstream file("/proc/net/dev");
    std::string line;
    std::getline(file, line); std::getline(file, line);
    uint64_t total = 0;
    while (std::getline(file, line)) {
        const size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::istringstream values(line.substr(colon + 1));
        uint64_t rx = 0, tx = 0, drop = 0, packets = 0;
        values >> rx >> packets >> drop >> drop >> drop >> drop >> drop >> drop >> tx;
        total += receive ? rx : tx;
    }
    return total;
}

std::string url_decode(const std::string& input) {
    std::string out;
    for (size_t i = 0; i < input.size(); ++i) {
        if (input[i] == '%' && i + 2 < input.size()) {
            char hex[3] = {input[i + 1], input[i + 2], 0};
            char* end = nullptr;
            const long c = std::strtol(hex, &end, 16);
            if (end && *end == 0) { out.push_back(static_cast<char>(c)); i += 2; continue; }
        }
        out.push_back(input[i] == '+' ? ' ' : input[i]);
    }
    return out;
}

std::string get_query_value(const std::string& query, const std::string& wanted, bool& duplicate) {
    std::string result;
    duplicate = false;
    bool found = false;
    size_t start = 0;
    while (start <= query.size()) {
        const size_t amp = query.find('&', start);
        const std::string pair = query.substr(start, amp == std::string::npos ? std::string::npos : amp - start);
        const size_t equal = pair.find('=');
        const std::string key = url_decode(pair.substr(0, equal));
        if (key == wanted) {
            if (found) duplicate = true;
            result = equal == std::string::npos ? std::string() : url_decode(pair.substr(equal + 1));
            found = true;
        }
        if (amp == std::string::npos) break;
        start = amp + 1;
    }
    return result;
}

std::string string_array_json(const std::vector<std::string>& values) {
    std::ostringstream out;
    out << '[';
    for (size_t i=0; i<values.size(); ++i) { if (i) out << ','; out << '"' << json_escape(values[i]) << '"'; }
    out << ']';
    return out.str();
}

// Caller holds state.mu, except during construction before workers exist.
void set_model_metadata(SharedState& state, const ModelManifest& manifest) {
    const auto missing=manifest.missing_targets();
    state.model_warning.clear();
    if (!missing.empty()) {
        state.model_warning="Modelo experimental: no detecta ";
        for (size_t i=0; i<missing.size(); ++i) {
            if (i) state.model_warning += ", ";
            state.model_warning += missing[i]=="pistol" ? "pistolas" : "cuchillos";
        }
        state.model_warning += ".";
    }
    state.model_metadata_json=",\"architecture\":\"" + std::string(manifest.is_yolofastestv2()?"yolofastestv2":"yolov8") +
        "\",\"format\":\"" + json_escape(manifest.format) + "\",\"weight_storage\":\"" +
        json_escape(manifest.weight_storage) + "\",\"compute_precision\":\"" + json_escape(manifest.precision) +
        "\",\"model_names\":" + string_array_json(manifest.names) + ",\"supported_targets\":" +
        string_array_json(manifest.supported_targets()) + ",\"missing_targets\":" + string_array_json(missing) +
        ",\"warning\":\"" + json_escape(state.model_warning) + "\"";
    state.input_width=manifest.input_width;
    state.input_height=manifest.input_height;
}

}  // namespace

RuntimeController::RuntimeController(SharedState& state, std::string root_dir, std::string state_dir,
                                     std::string host, std::string username, std::string password,
                                     std::string model_dir, bool synthetic, int synthetic_oscillate, bool inference_only,
                                     int default_threads)
    : state_(state), root_dir_(std::filesystem::absolute(root_dir).lexically_normal().string()),
      state_dir_(std::filesystem::absolute(state_dir).lexically_normal().string()),
      config_path_((std::filesystem::absolute(state_dir_).lexically_normal() / "config.json").string()),
      host_(std::move(host)), username_(std::move(username)), password_(std::move(password)),
      model_dir_(std::move(model_dir)), setup_token_(random_hex(32)), runtime_id_(random_hex(12)),
      local_listener_(is_loopback_host(host_)), synthetic_(synthetic), inference_only_(inference_only), synthetic_oscillate_(synthetic_oscillate) {
    defaults_.source_kind = "camera";
    defaults_.source = "/dev/video0";
    defaults_.model_path = model_dir_.empty() ? "models/best_map_ncnn_320x256" : model_dir_;
    defaults_.confidence = 0.5;
    defaults_.image_size = 320;
    ModelManifest initial_manifest;
    std::string manifest_error;
    const bool initial_model_valid=load_manifest(absolute_from_root(defaults_.model_path),initial_manifest,manifest_error);
    if (initial_model_valid) defaults_.image_size=initial_manifest.input_size;
    defaults_.width = 320;
    defaults_.height = 240;
    defaults_.fps = 30;
    defaults_.output_fps = 15;
    defaults_.video_delay_ms = 1500;
    defaults_.inference_fps = 5;
    defaults_.jpeg_quality = 55;
    defaults_.loop_video = false;
    if (default_threads >= 1 && default_threads <= 64) {
        defaults_.inference_threads = default_threads;
    } else {
#ifdef LC_TARGET_RPI4_ARM64
        // Use all four Cortex-A72 cores for ncnn inference on the Pi 4 profile.
        defaults_.inference_threads = 4;
#else
        defaults_.inference_threads = 1;
#endif
    }
    defaults_.detection_mode = inference_only_ ? "continuous" : "manual";
    defaults_.stream_mode = inference_only_ ? "inference" : "continuous";
    settings_ = defaults_;
    state_.epoch = random_hex(8);
    state_.runtime_id = runtime_id_;
    state_.backend_target = Detector::target_name();
    state_.backend_precision = "fp32";
    state_.input_width = 320;
    state_.input_height = 320;
    state_.state = "needs_setup";
    state_.source_status = "offline";
    if (initial_model_valid) set_model_metadata(state_,initial_manifest);
}

RuntimeController::~RuntimeController() { stop(); }

bool RuntimeController::initialize(std::string& error) {
    if (initialized_) return true;
    initialized_ = true;
    if (!local_listener_ && (username_.empty() || password_.empty() || username_.find_first_of(":\r\n") != std::string::npos ||
                             username_.find('\0') != std::string::npos || password_.find('\0') != std::string::npos)) {
        error = "HOST externo requiere usuario y contraseña HTTP Basic.";
        return false;
    }
    std::string config_error;
    if (!load_config(config_error)) {
        error = config_error;
        std::lock_guard<std::mutex> lock(state_.mu);
        state_.state = "needs_setup";
        state_.last_error = config_error;
        state_.configured = false;
        return true;
    }
    if (configured_) {
        std::string worker_error;
        if (!start_worker(worker_error)) {
            error = worker_error;
            return false;
        }
    }
    return true;
}

bool RuntimeController::start(std::string& error) { return initialize(error); }

bool RuntimeController::load_config(std::string& error) {
    std::ifstream file(config_path_, std::ios::binary);
    if (!file) {
        settings_ = defaults_;
        configured_ = false;
        std::lock_guard<std::mutex> lock(state_.mu);
        state_.configured = false;
        state_.state = "needs_setup";
        state_.source_kind = settings_.source_kind;
        state_.source_value = settings_.source;
        state_.detection_mode = settings_.detection_mode;
        return true;
    }
    std::ostringstream data;
    data << file.rdbuf();
    std::map<std::string, JsonField> top;
    if (!parse_flat_object(data.str(), top)) {
        // Version 1 nests settings; parse only the fixed fields from the original bytes.
        const std::string raw = data.str();
        auto string_value = [&](const std::string& key, std::string& out) {
            const std::string needle = "\"" + key + "\"";
            size_t pos = raw.find(needle);
            if (pos == std::string::npos) return false;
            pos = raw.find(':', pos + needle.size());
            if (pos == std::string::npos) return false;
            ++pos; skip_ws(raw, pos);
            return parse_json_string(raw, pos, out);
        };
        auto primitive = [&](const std::string& key, std::string& out) {
            const std::string needle = "\"" + key + "\"";
            size_t pos = raw.find(needle);
            if (pos == std::string::npos) return false;
            pos = raw.find(':', pos + needle.size());
            if (pos == std::string::npos) return false;
            ++pos; skip_ws(raw, pos);
            const size_t start = pos;
            while (pos < raw.size() && raw[pos] != ',' && raw[pos] != '}' && !std::isspace(static_cast<unsigned char>(raw[pos]))) ++pos;
            if (start == pos) return false;
            out = raw.substr(start, pos - start);
            return true;
        };
        std::string version, configured, text;
        if (!primitive("version", version) || version != "1" || !primitive("configured", configured) ||
            (configured != "true" && configured != "false")) {
            error = "Configuración dañada: se requiere JSON de versión 1.";
            return false;
        }
        RuntimeSettings candidate = defaults_;
        string_value("source_kind", candidate.source_kind);
        string_value("source", candidate.source);
        if (string_value("model_path", text)) {
            candidate.model_path = text;
            // The Python runtime stored a .pt path. C++ only loads the repository's ncnn export.
            if (text.size() >= 3 && text.substr(text.size() - 3) == ".pt") candidate.model_path = defaults_.model_path;
        }
        string_value("detection_mode", candidate.detection_mode);
        string_value("stream_mode", candidate.stream_mode);
        if (primitive("draw_boxes", text)) {
            if (text != "true" && text != "false") { error = "draw_boxes debe ser booleano."; return false; }
            candidate.draw_boxes = text == "true";
        }
        // Launch flags provide fresh defaults; saved operator modes remain authoritative.
        if (primitive("confidence", text)) candidate.confidence = std::strtod(text.c_str(), nullptr);
        auto int_field = [&](const std::string& key, int& value) { if (primitive(key, text)) value = std::atoi(text.c_str()); };
        int_field("image_size", candidate.image_size);
        int_field("width", candidate.width);
        int_field("height", candidate.height);
        int_field("fps", candidate.fps);
        int_field("output_fps", candidate.output_fps);
        int_field("video_delay_ms", candidate.video_delay_ms);
        if (primitive("inference_fps", text)) candidate.inference_fps = std::atoi(text.c_str());
        else candidate.inference_fps = candidate.fps;  // v1 configs without this key keep their legacy cadence.
        int_field("jpeg_quality", candidate.jpeg_quality);
        int_field("inference_threads", candidate.inference_threads);
        if (primitive("loop_video", text)) candidate.loop_video = text == "true";
        // Input geometry belongs to the exported model, including older saved profiles.
        // A stale UI size must never prevent a valid 320/352/640 model from starting.
        ModelManifest saved_manifest;
        std::string saved_manifest_error;
        if (load_manifest(absolute_from_root(candidate.model_path), saved_manifest, saved_manifest_error))
            candidate.image_size = saved_manifest.input_size;
        if (!validate_settings(candidate, error)) {
            // Preserve setup as usable when a legacy/PyTorch config cannot run in native C++.
            settings_ = defaults_;
            configured_ = false;
            error = "La configuración guardada requiere adaptación al runtime ncnn: " + error;
            std::lock_guard<std::mutex> lock(state_.mu);
            state_.configured = false;
            state_.state = "needs_setup";
            state_.last_error = error;
            state_.source_kind = settings_.source_kind;
            state_.source_value = settings_.source;
            return false;
        }
        settings_ = candidate;
        configured_ = configured == "true";
    } else {
        error = "Configuración dañada: campos inválidos.";
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(state_.mu);
        state_.configured = configured_;
        state_.source_kind = settings_.source_kind;
        state_.source_value = settings_.source;
        state_.detection_mode = settings_.detection_mode;
        ModelManifest selected_manifest;
        std::string manifest_error;
        if (load_manifest(absolute_from_root(settings_.model_path), selected_manifest, manifest_error)) {
            state_.backend_precision = selected_manifest.precision;
            set_model_metadata(state_, selected_manifest);
            state_.calibration_image_count = selected_manifest.calibration_image_count;
            state_.quantized_convolutions = selected_manifest.quantized_convolutions;
            state_.total_convolutions = selected_manifest.total_convolutions;
        }
        state_.state = configured_ ? "starting" : "needs_setup";
        state_.last_error.clear();
    }
    return true;
}

bool RuntimeController::save_config(bool configured, const RuntimeSettings& settings, std::string& error) {
    std::error_code ec;
    std::filesystem::create_directories(state_dir_, ec);
    if (ec) { error = "No se pudo crear APP_STATE_DIR: " + ec.message(); return false; }
    ::chmod(state_dir_.c_str(), 0700);
    std::ostringstream json;
    json << "{\n  \"version\": 1,\n  \"configured\": " << (configured ? "true" : "false") << ",\n  \"settings\": {\n"
         << "    \"source_kind\": \"" << json_escape(settings.source_kind) << "\",\n"
         << "    \"source\": \"" << json_escape(settings.source) << "\",\n"
         << "    \"model_path\": \"" << json_escape(settings.model_path) << "\",\n"
         << "    \"confidence\": " << json_number(settings.confidence) << ",\n"
         << "    \"image_size\": " << settings.image_size << ",\n"
         << "    \"width\": " << settings.width << ",\n"
         << "    \"height\": " << settings.height << ",\n"
         << "    \"fps\": " << settings.fps << ",\n"
         << "    \"output_fps\": " << settings.output_fps << ",\n"
         << "    \"video_delay_ms\": " << settings.video_delay_ms << ",\n"
         << "    \"inference_fps\": " << settings.inference_fps << ",\n"
         << "    \"jpeg_quality\": " << settings.jpeg_quality << ",\n"
         << "    \"loop_video\": " << (settings.loop_video ? "true" : "false") << ",\n"
         << "    \"inference_threads\": " << settings.inference_threads << ",\n"
         << "    \"stream_mode\": \"" << json_escape(settings.stream_mode) << "\",\n"
         << "    \"draw_boxes\": " << (settings.draw_boxes ? "true" : "false") << ",\n"
         << "    \"detection_mode\": \"" << json_escape(settings.detection_mode) << "\"\n  }\n}\n";
    const std::string temporary = config_path_ + ".tmp." + random_hex(6);
    const int fd = ::open(temporary.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0) { error = "No se pudo crear configuración temporal: " + std::string(std::strerror(errno)); return false; }
    const std::string bytes = json.str();
    const bool ok = write_all(fd, bytes.data(), bytes.size()) && ::fsync(fd) == 0;
    const int saved_errno = errno;
    ::close(fd);
    if (!ok) {
        ::unlink(temporary.c_str());
        error = "No se pudo escribir configuración: " + std::string(std::strerror(saved_errno));
        return false;
    }
    if (::rename(temporary.c_str(), config_path_.c_str()) != 0) {
        error = "No se pudo activar configuración: " + std::string(std::strerror(errno));
        ::unlink(temporary.c_str());
        return false;
    }
    const int dirfd = ::open(state_dir_.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dirfd >= 0) { ::fsync(dirfd); ::close(dirfd); }
    return true;
}

std::string RuntimeController::source_device(const RuntimeSettings& settings) const {
    if (!settings.source.empty() && std::all_of(settings.source.begin(), settings.source.end(), [](unsigned char c) { return std::isdigit(c); }))
        return "/dev/video" + settings.source;
    return settings.source;
}

std::string RuntimeController::absolute_from_root(const std::string& path) const {
    const std::filesystem::path candidate(path);
    return (candidate.is_absolute() ? candidate : std::filesystem::path(root_dir_) / candidate).lexically_normal().string();
}

bool RuntimeController::validate_settings(const RuntimeSettings& s, std::string& error) const {
    if (s.source_kind != "camera") {
        error = "El runtime C++ actual requiere cámara USB; source_kind=video no está implementado.";
        return false;
    }
    const std::string dev = source_device(s);
    if (dev.rfind("/dev/video", 0) != 0 || dev.size() <= 10 ||
        !std::all_of(dev.begin() + 10, dev.end(), [](unsigned char c) { return std::isdigit(c); })) {
        error = "La cámara debe ser un índice o una ruta /dev/videoN.";
        return false;
    }
    if (s.detection_mode != "manual" && s.detection_mode != "continuous") {
        error = "detection_mode debe ser manual o continuous.";
        return false;
    }
    if (s.stream_mode != "continuous" && s.stream_mode != "inference") {
        error = "stream_mode debe ser continuous o inference."; return false;
    }
    if (!std::isfinite(s.confidence) || s.confidence < 0 || s.confidence > 1) {
        error = "confidence debe estar entre 0 y 1.";
        return false;
    }

    if (s.width < 16 || s.width > 4096 || s.height < 16 || s.height > 4096 ||
        s.fps < 1 || s.fps > 60 || s.output_fps < 1 || s.output_fps > 60 ||
        s.video_delay_ms < 0 || s.video_delay_ms > 3000 || s.inference_fps < 1 || s.inference_fps > 60 ||
        s.jpeg_quality < 1 || s.jpeg_quality > 100 || s.inference_threads < 1 || s.inference_threads > 64) {
        error = "Resolución, FPS de captura/salida/inferencia, retardo (0–3000 ms), calidad JPEG o hilos fuera de rango (hilos: 1–64).";
        return false;
    }
    const std::string model = absolute_from_root(s.model_path);
    std::error_code ec;
    const auto root = std::filesystem::weakly_canonical(root_dir_, ec);
    const auto model_path = std::filesystem::weakly_canonical(model, ec);
    const auto relative_model = model_path.lexically_relative(root);
    if (ec || relative_model.empty() || *relative_model.begin() == "..") {
        error = "El modelo debe estar dentro del repositorio de la aplicación.";
        return false;
    }
    ModelManifest manifest;
    if (!load_manifest(model, manifest, error)) return false;
    if (s.image_size != manifest.input_size) {
        error = "El tamaño de entrada debe coincidir con el manifest del modelo seleccionado.";
        return false;
    }
    return true;
}

bool RuntimeController::start_worker(std::string& error) {
    if (shutdown_.load()) { error = "El servicio está cerrando."; return false; }
    if (worker_thread_.joinable()) return true;
    if (settings_.source_kind != "camera") { error = "El runtime actual requiere cámara USB."; return false; }
    { std::lock_guard<std::mutex> track_lock(tracker_mutex_); tracker_.reset(); }
    worker_stop_.store(false);
    capture_finished_.store(false);
    const uint64_t generation = ++generation_;
    {
        std::lock_guard<std::mutex> frame_lock(frame_mutex_);
        latest_frame_ = CapturedFrame();
        latest_frame_time_ = std::chrono::steady_clock::time_point();
        latest_frame_sequence_ = 0;
        latest_frame_at_.clear();
    }
    {
        std::lock_guard<std::mutex> lock(state_.mu);
        state_.runtime_id = runtime_id_ = random_hex(12);
        state_.configured = configured_;
        state_.state = "starting";
        state_.source_status = "opening";
        state_.source_kind = settings_.source_kind;
        state_.source_value = settings_.source;
        state_.detection_mode = settings_.detection_mode;
        state_.worker_alive = true;
        state_.last_error.clear();
        state_.jpeg.clear();
        state_.detections.clear();
        state_.frame_seq = 0;
        state_.display_fps = 0;
        state_.frames_published = 0;
        state_.jpeg_encodes = 0;
        state_.video_encode_errors = 0;
        state_.stream_captured_at.clear();
        state_.frames_processed = 0;
        state_.frames_captured = 0;
        state_.frames_inferred = 0;
        state_.fps = 0;
        state_.inference_fps = 0;
        state_.processing_ms = 0;
        state_.inference_latency_ms = 0;
        state_.latency_ms = 0;
        state_.inference_frame_seq = 0;
        state_.inference_captured_at.clear();
        state_.inference_status = settings_.detection_mode == "continuous" ? "pending" : "idle";
    }
    try {
        worker_thread_ = std::thread(&RuntimeController::capture_loop, this, generation);
        if (settings_.detection_mode == "continuous") {
            inference_thread_ = std::thread([this, generation] {
                try { inference_loop(generation); }
                catch (const std::exception& error) {
                    { std::lock_guard<std::mutex> lock(tracker_mutex_); tracker_.reset(); }
                    std::lock_guard<std::mutex> lock(state_.mu);
                    state_.inference_status = "error";
                    state_.last_error = std::string("Falló worker de inferencia: ") + error.what();
                    state_.model_loaded = false;
                    state_.detections.clear();
                }
            });
        }
    }
    catch (const std::exception& e) {
        worker_stop_.store(true);
        inference_cv_.notify_all();
        state_.frame_cv.notify_all();
        if (worker_thread_.joinable()) worker_thread_.join();
        if (inference_thread_.joinable()) inference_thread_.join();
        std::lock_guard<std::mutex> lock(state_.mu);
        state_.worker_alive = false;
        state_.state = "error";
        state_.source_status = "offline";
        state_.last_error = e.what();
        error = e.what();
        return false;
    }
    return true;
}

void RuntimeController::stop_worker() {
    worker_stop_.store(true);
    ++generation_;
    inference_cv_.notify_all();
    state_.frame_cv.notify_all();
    if (worker_thread_.joinable()) worker_thread_.join();
    if (inference_thread_.joinable()) inference_thread_.join();
    if (manual_thread_.joinable()) manual_thread_.join();
    {
        std::lock_guard<std::mutex> lock(state_.mu);
        state_.worker_alive = false;
        if (state_.manual_busy) {
            state_.manual_busy = false;
            state_.manual_state = "cancelled";
        }
    }
}

void RuntimeController::stop() {
    if (shutdown_.exchange(true)) return;
    stop_worker();
    state_.stop.store(true);
    state_.frame_cv.notify_all();
    state_.event_cv.notify_all();
    std::lock_guard<std::mutex> lock(state_.mu);
    state_.worker_alive = false;
    if (state_.state != "needs_setup") state_.state = "stopped";
    state_.source_status = "offline";
}

bool RuntimeController::configured() const {
    std::lock_guard<std::mutex> lock(state_.mu);
    return configured_;
}

bool RuntimeController::stream_available() const {
    std::lock_guard<std::mutex> lock(state_.mu);
    // A subscriber may attach before the first encoded preview; the HTTP
    // stream handler waits for the next frame while capture sees its client.
    return configured_ && state_.worker_alive;
}

void RuntimeController::capture_loop(uint64_t generation) {
    ::pthread_setname_np(::pthread_self(), "cam-capture");
    RuntimeSettings settings = settings_;
    Camera camera;
    CapturedFrame frame;
    std::vector<uint8_t> rgb_scratch, jpeg;
    struct BufferedPreview {
        CapturedFrame frame;
        std::chrono::steady_clock::time_point captured;
        std::string captured_at;
        uint64_t sequence = 0;
        size_t bytes = 0;
    };
    // Owned only by capture: no inference work queue is created here. MJPEG
    // sources retain compressed bytes; YUYV/synthetic sources retain owned BGR.
    std::deque<BufferedPreview> delayed_preview;
    size_t delayed_bytes = 0;
    auto previous_frame = std::chrono::steady_clock::now();
    auto previous_publish = std::chrono::steady_clock::time_point{};
    int backoff_ms = 250;
    auto next_frame = std::chrono::steady_clock::now();
    while (!shutdown_.load() && !worker_stop_.load() && generation == generation_.load()) {
        if (!camera.is_open()) {
            std::string error;
            const bool opened = synthetic_
                ? camera.open_synthetic(settings.width, settings.height, synthetic_oscillate_, error)
                : camera.open_device(source_device(settings), settings.width, settings.height, settings.fps, error);
            if (!opened) {
                {
                    std::lock_guard<std::mutex> lock(state_.mu);
                    state_.state = "reconnecting";
                    state_.source_status = "offline";
                    state_.last_error = error;
                    state_.worker_alive = true;
                    state_.rss_kb = read_rss_kb();
                }
                add_event("runtime_state", "No se pudo abrir la cámara; reintentando.",
                          "\"state\":\"reconnecting\",\"source_status\":\"offline\"");
                std::this_thread::sleep_for(std::chrono::milliseconds(backoff_ms));
                backoff_ms = std::min(backoff_ms * 2, 5000);
                continue;
            }
            backoff_ms = 250;
            std::lock_guard<std::mutex> lock(state_.mu);
            state_.state = "running";
            state_.source_status = "streaming";
            if (state_.inference_status != "error") state_.last_error.clear();
            state_.dim_width = camera.actual_width();
            state_.dim_height = camera.actual_height();
            state_.source_desc = synthetic_ ? "synthetic" : source_device(settings);
            state_.backend_target = Detector::target_name();
        }

        const auto iteration_start = std::chrono::steady_clock::now();
        std::string error;
        if (!camera.read(frame, error)) {
            camera.close();
            { std::lock_guard<std::mutex> tracker_lock(tracker_mutex_); tracker_.reset(); }
            {
                std::lock_guard<std::mutex> lock(state_.mu);
                state_.state = "reconnecting";
                state_.source_status = "offline";
                state_.last_error = error;
            }
            add_event("runtime_state", "Se perdió la cámara; reintentando.",
                      "\"state\":\"reconnecting\",\"source_status\":\"offline\"");
            std::this_thread::sleep_for(std::chrono::milliseconds(backoff_ms));
            backoff_ms = std::min(backoff_ms * 2, 5000);
            continue;
        }
        const auto frame_captured = std::chrono::steady_clock::now();
        // Wall time includes V4L2 poll/read and is not a CPU-time measurement.
        const double camera_read_ms = std::chrono::duration<double, std::milli>(frame_captured - iteration_start).count();
        const std::string captured_at = utc_now();
        uint64_t sequence = 0;
        {
            std::lock_guard<std::mutex> lock(frame_mutex_);
            latest_frame_.width = frame.width;
            latest_frame_.height = frame.height;
            if (settings.analysed_stream()) {
                // Reuse the slot's prior buffers instead of copying each unused preview.
                latest_frame_.bgr.swap(frame.bgr);
                latest_frame_.raw_mjpeg.swap(frame.raw_mjpeg);
            } else {
                latest_frame_.bgr = frame.bgr;
                latest_frame_.raw_mjpeg = frame.raw_mjpeg;
            }
            latest_frame_.has_mjpeg = frame.has_mjpeg;
            latest_frame_time_ = frame_captured;
            latest_frame_at_ = captured_at;
            sequence = ++latest_frame_sequence_;
        }
        if (settings.detection_mode == "continuous") inference_cv_.notify_one();

        // Preview work is demand-driven. Existing MJPEG input is forwarded as
        // captured; BGR sources are encoded only while at least one client waits.
        const bool preview_requested = !settings.analysed_stream() && state_.mjpeg_clients.load(std::memory_order_relaxed) > 0;
        const bool delayed_mode = preview_requested && settings.detection_mode == "continuous" &&
                                  settings.stream_mode == "continuous" && settings.video_delay_ms > 0;
        bool preview_due = preview_requested;
        if (preview_due && previous_publish.time_since_epoch().count())
            preview_due = frame_captured - previous_publish >= std::chrono::milliseconds(1000 / settings.output_fps);
        if (delayed_mode) {
            BufferedPreview buffered;
            buffered.frame = frame;
            buffered.captured = frame_captured;
            buffered.captured_at = captured_at;
            buffered.sequence = sequence;
            buffered.bytes = buffered.frame.bgr.size() + buffered.frame.raw_mjpeg.size();
            delayed_bytes += buffered.bytes;
            delayed_preview.push_back(std::move(buffered));
            // Bound both age and memory. Large uncompressed sources may retain
            // less than the requested delay rather than grow without limit.
            while (!delayed_preview.empty() && (delayed_bytes > 32U * 1024U * 1024U ||
                   delayed_preview.size() > 160 ||
                   frame_captured - delayed_preview.front().captured > std::chrono::milliseconds(settings.video_delay_ms + 1000))) {
                delayed_bytes -= std::min(delayed_bytes, delayed_preview.front().bytes);
                delayed_preview.pop_front();
            }
        }
        CapturedFrame delayed_frame;
        CapturedFrame* preview_frame = &frame;
        auto preview_time = frame_captured;
        std::string preview_captured_at = captured_at;
        uint64_t preview_sequence = sequence;
        if (delayed_mode) {
            preview_due = preview_due && !delayed_preview.empty();
            if (preview_due) {
                const auto ready_before = frame_captured - std::chrono::milliseconds(settings.video_delay_ms);
                bool selected = false;
                // Consume all eligible frames and publish the newest one. This
                // drops intermediate output instead of replaying a growing backlog.
                while (!delayed_preview.empty() && delayed_preview.front().captured <= ready_before) {
                    delayed_frame = std::move(delayed_preview.front().frame);
                    preview_time = delayed_preview.front().captured;
                    preview_captured_at = delayed_preview.front().captured_at;
                    preview_sequence = delayed_preview.front().sequence;
                    delayed_bytes -= std::min(delayed_bytes, delayed_preview.front().bytes);
                    delayed_preview.pop_front();
                    selected = true;
                }
                preview_due = selected;
                if (selected) preview_frame = &delayed_frame;
            }
        } else if (!delayed_preview.empty()) {
            delayed_preview.clear();
            delayed_bytes = 0;
        }
        bool preview_encoded = false;
        double encode_ms = 0.0;
        if (preview_due) {
            CapturedFrame& output = *preview_frame;
            std::vector<Detection> boxes;
            if (settings.draw_boxes && settings.detection_mode == "continuous") {
                std::lock_guard<std::mutex> track_lock(tracker_mutex_);
                boxes = tracker_.boxes_at(preview_sequence, preview_time, output.width, output.height);
            }
            if (!boxes.empty() && ensure_captured_frame_bgr(output, error)) {
                annotate_bgr(output.bgr, output.width, output.height, boxes);
                const auto encode_start = std::chrono::steady_clock::now();
                preview_encoded = encode_bgr_jpeg(output.bgr.data(), output.width, output.height,
                                                  settings.jpeg_quality, rgb_scratch, jpeg);
                encode_ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - encode_start).count();
                if (!preview_encoded) {
                    jpeg.clear();
                    std::lock_guard<std::mutex> lock(state_.mu);
                    ++state_.video_encode_errors;
                }
            } else if (output.has_mjpeg && !output.raw_mjpeg.empty()) {
                jpeg = output.raw_mjpeg;
            } else {
                const auto encode_start = std::chrono::steady_clock::now();
                const bool encoded = encode_bgr_jpeg(output.bgr.data(), output.width, output.height,
                                                      settings.jpeg_quality, rgb_scratch, jpeg);
                encode_ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - encode_start).count();
                if (!encoded) {
                    std::lock_guard<std::mutex> lock(state_.mu);
                    ++state_.video_encode_errors;
                    jpeg.clear();
                }
            }
        } else if (!preview_requested && jpeg.capacity() > 0) {
            // Drop the reusable preview copy after the last subscriber leaves.
            std::vector<uint8_t>().swap(jpeg);
        }
        const auto completed = std::chrono::steady_clock::now();
        const double total_ms = std::chrono::duration<double, std::milli>(completed - iteration_start).count();
        const double fps = std::chrono::duration<double>(completed - previous_frame).count() > 0
            ? 1.0 / std::chrono::duration<double>(completed - previous_frame).count() : 0.0;
        previous_frame = completed;
        bool published_frame = false;
        {
            std::lock_guard<std::mutex> lock(state_.mu);
            state_.state = "running";
            state_.source_status = "streaming";
            if (state_.inference_status != "error") state_.last_error.clear();
            state_.dim_width = frame.width;
            state_.dim_height = frame.height;
            state_.last_frame_at = captured_at;
            state_.fps = fps;
            state_.latency_ms = total_ms;
            state_.camera_wait_ms = camera_read_ms;
            state_.video_encode_ms = encode_ms;
            state_.rss_kb = read_rss_kb();
            ++state_.frames_captured;
            if (settings.detection_mode == "manual") ++state_.frames_processed;
            if (!settings.analysed_stream()) {
                if (preview_due && !jpeg.empty()) {
                    state_.jpeg.swap(jpeg);
                    published_frame = true;
                    ++state_.frames_published;
                    if (preview_encoded || !preview_frame->has_mjpeg) ++state_.jpeg_encodes;
                    const double display_elapsed = previous_publish.time_since_epoch().count()
                        ? std::chrono::duration<double>(frame_captured - previous_publish).count() : 0.0;
                    state_.display_fps = display_elapsed > 0 ? 1.0 / display_elapsed : 0.0;
                    state_.stream_captured_at = preview_captured_at;
                    state_.frame_seq = preview_sequence;
                    previous_publish = frame_captured;
                } else if (!preview_requested && state_.jpeg.capacity() > 0) std::vector<uint8_t>().swap(state_.jpeg);
            }
        }
        // Wake all MJPEG subscribers only after the shared bytes and sequence
        // are visible; jpeg now contains the previous buffer after swap().
        if (!settings.analysed_stream() && published_frame) state_.frame_cv.notify_all();
        const auto period = std::chrono::milliseconds(1000 / std::max(1, settings.fps));
        next_frame += period;
        const auto now = std::chrono::steady_clock::now();
        if (next_frame < now) next_frame = now;
        std::this_thread::sleep_until(next_frame);
    }
    camera.close();
    capture_finished_.store(true);
    inference_cv_.notify_all();
    {
        std::lock_guard<std::mutex> lock(state_.mu);
        state_.worker_alive = false;
        if (!shutdown_.load() && !worker_stop_.load() && state_.state != "error") state_.state = "stopped";
        state_.source_status = "offline";
    }
    state_.frame_cv.notify_all();
}

void RuntimeController::inference_loop(uint64_t generation) {
    ::pthread_setname_np(::pthread_self(), "cam-infer");
    const RuntimeSettings settings = settings_;
    uint64_t last_selected_sequence = 0;
    auto next_inference = std::chrono::steady_clock::time_point{};
    auto previous_completed = std::chrono::steady_clock::time_point{};
    std::vector<uint8_t> rgb_scratch, annotated_jpeg;
    bool detector_ready = false;
    std::string previous_classes;

    while (!shutdown_.load() && !worker_stop_.load() && generation == generation_.load()) {
        {
            std::unique_lock<std::mutex> frame_lock(frame_mutex_);
            inference_cv_.wait(frame_lock, [&] {
                return shutdown_.load() || worker_stop_.load() || generation != generation_.load() ||
                       capture_finished_.load() || latest_frame_sequence_ > last_selected_sequence;
            });
            if (shutdown_.load() || worker_stop_.load() || generation != generation_.load() || capture_finished_.load()) break;
        }

        if (!detector_ready) {
            std::string error;
            {
                std::lock_guard<std::mutex> detector_lock(detector_mutex_);
                if (!detector_) detector_.reset(new Detector());
                if (!detector_->load(absolute_from_root(settings.model_path), settings.inference_threads, error)) {
                    detector_.reset();
                } else {
                    detector_ready = true;
                    std::lock_guard<std::mutex> state_lock(state_.mu);
                    state_.backend_precision = detector_->manifest().precision;
                    set_model_metadata(state_, detector_->manifest());
                    state_.input_width = detector_->manifest().input_width;
                    state_.input_height = detector_->manifest().input_height;
                    state_.model_loaded = true;
                    state_.calibration_image_count = detector_->manifest().calibration_image_count;
                    state_.quantized_convolutions = detector_->manifest().quantized_convolutions;
                    state_.total_convolutions = detector_->manifest().total_convolutions;
                    state_.inference_status = "waiting";
                }
            }
            if (!detector_ready) {
                std::lock_guard<std::mutex> state_lock(state_.mu);
                state_.inference_status = "error";
                state_.model_loaded = false;
                state_.last_error = "No se pudo cargar el modelo ncnn: " + error;
                state_.detections.clear();
                return;
            }
            // Loading can take seconds. Re-enter the one-slot wait and copy the
            // newest frame only after it has finished, dropping the old sample.
            continue;
        }

        CapturedFrame frame;
        std::string captured_at;
        std::chrono::steady_clock::time_point captured_time;
        uint64_t sequence = 0;
        {
            std::unique_lock<std::mutex> frame_lock(frame_mutex_);
            const auto allowed = next_inference;
            while (allowed.time_since_epoch().count() && std::chrono::steady_clock::now() < allowed &&
                   !shutdown_.load() && !worker_stop_.load() && generation == generation_.load() &&
                   !capture_finished_.load()) {
                inference_cv_.wait_until(frame_lock, allowed);
            }
            if (shutdown_.load() || worker_stop_.load() || generation != generation_.load() || capture_finished_.load()) break;
            const bool has_image = !latest_frame_.bgr.empty() ||
                (latest_frame_.has_mjpeg && !latest_frame_.raw_mjpeg.empty());
            if (latest_frame_sequence_ <= last_selected_sequence || !has_image) continue;
            // Copy only the newest one-slot snapshot under the frame lock.
            // MJPEG decoding happens below, after selection, so slow inference
            // never builds a queue of stale compressed frames.
            frame = latest_frame_;
            captured_time = latest_frame_time_;
            captured_at = latest_frame_at_;
            sequence = latest_frame_sequence_;
            last_selected_sequence = sequence;
        }

        const auto processing_start = std::chrono::steady_clock::now();
        const auto interval = std::chrono::microseconds(1000000 / std::max(1, settings.inference_fps));
        next_inference = processing_start + interval;
        {
            std::lock_guard<std::mutex> state_lock(state_.mu);
            state_.inference_status = "running";
        }
        std::vector<Detection> detections;
        std::string error;
        if (!ensure_captured_frame_bgr(frame, error)) {
            { std::lock_guard<std::mutex> tracker_lock(tracker_mutex_); tracker_.reset(); }
            const double processing_ms = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - processing_start).count();
            std::lock_guard<std::mutex> state_lock(state_.mu);
            state_.inference_status = "error";
            state_.inference_frame_seq = sequence;
            state_.inference_captured_at = captured_at;
            state_.processing_ms = processing_ms;
            state_.inference_latency_ms = processing_ms;
            state_.last_error = "Falló decodificación de fotograma: " + error;
            state_.detections.clear();
            continue;
        }
        // The selected BGR buffer is now sufficient for inference; release
        // this worker's compressed snapshot instead of retaining both copies.
        std::vector<uint8_t>().swap(frame.raw_mjpeg);
        frame.has_mjpeg = false;
        bool inferred = false;
        {
            std::lock_guard<std::mutex> detector_lock(detector_mutex_);
            inferred = detector_ && detector_->infer_bgr(frame.bgr.data(), frame.width, frame.height,
                                                          static_cast<float>(settings.confidence), detections, error);
        }
        // Encode only the frame that produced these boxes. Capture never publishes
        // an unanalysed JPEG in this profile; slow inference cannot draw stale boxes.
        bool encoded_result = false;
        if (inferred && settings.analysed_stream() && state_.mjpeg_clients.load(std::memory_order_relaxed) > 0) {
            if (settings.draw_boxes) annotate_bgr(frame.bgr, frame.width, frame.height, detections);
            encoded_result = encode_bgr_jpeg(frame.bgr.data(), frame.width, frame.height,
                                              settings.jpeg_quality, rgb_scratch, annotated_jpeg);
            if (!encoded_result) {
                std::lock_guard<std::mutex> state_lock(state_.mu);
                ++state_.video_encode_errors;
            }
        }
        const auto completed = std::chrono::steady_clock::now();
        // processing_ms deliberately includes selected-frame MJPEG decode plus
        // NCNN inference; inference_latency_ms below also includes capture age.
        const double processing_ms = std::chrono::duration<double, std::milli>(completed - processing_start).count();
        if (!inferred) {
            { std::lock_guard<std::mutex> tracker_lock(tracker_mutex_); tracker_.reset(); }
            std::lock_guard<std::mutex> state_lock(state_.mu);
            state_.inference_status = "error";
            state_.inference_frame_seq = sequence;
            state_.inference_captured_at = captured_at;
            state_.model_loaded = false;
            state_.last_error = "Falló inferencia ncnn: " + error;
            state_.detections.clear();
            return;
        }

        {
            std::lock_guard<std::mutex> track_lock(tracker_mutex_);
            tracker_.update(detections, sequence, captured_time);
        }

        const double completed_fps = previous_completed.time_since_epoch().count() &&
            completed > previous_completed
                ? 1.0 / std::chrono::duration<double>(completed - previous_completed).count()
                : 0.0;
        previous_completed = completed;
        const double age_ms = captured_time.time_since_epoch().count()
            ? std::chrono::duration<double, std::milli>(completed - captured_time).count()
            : processing_ms;
        {
            std::lock_guard<std::mutex> state_lock(state_.mu);
            state_.inference_status = "ready";
            state_.inference_frame_seq = sequence;
            state_.inference_captured_at = captured_at;
            state_.inference_fps = completed_fps;
            state_.processing_ms = processing_ms;
            state_.inference_latency_ms = age_ms;
            // Dashboard signals use raw YOLO results; confirmation/prediction
            // affects the displayed continuous boxes only.
            state_.detections = detections;
            ++state_.frames_inferred;
            ++state_.frames_processed;
            state_.model_loaded = true;
            if (settings.analysed_stream()) {
                if (encoded_result) {
                    state_.jpeg.swap(annotated_jpeg);
                    state_.frame_seq = sequence;
                    state_.stream_captured_at = captured_at;
                    state_.display_fps = completed_fps;
                    ++state_.frames_published;
                    ++state_.jpeg_encodes;
                } else if (state_.mjpeg_clients.load(std::memory_order_relaxed) == 0) {
                    state_.jpeg.clear();
                    state_.display_fps = 0;
                }
            }
            if (state_.last_error.rfind("Falló inferencia ncnn:", 0) == 0 ||
                state_.last_error.rfind("Falló decodificación de fotograma:", 0) == 0 ||
                state_.last_error.rfind("No se pudo cargar el modelo ncnn:", 0) == 0)
                state_.last_error.clear();
        }

        if (settings.analysed_stream() && encoded_result) state_.frame_cv.notify_all();

        std::set<std::string> classes;
        for (const auto& item : detections) classes.insert(item.label);
        std::ostringstream key;
        for (const auto& label : classes) key << label << ',';
        const std::string class_key = key.str();
        if (class_key != previous_classes) {
            std::ostringstream fields;
            fields << "\"runtime_id\":\"" << json_escape(runtime_id_) << "\",\"frame_sequence\":" << sequence
                   << ",\"captured_at\":\"" << captured_at << "\",\"detection_mode\":\"continuous\",\"detections\":"
                   << detections_json(detections);
            add_event(classes.empty() ? "detection_clear" : "detection",
                      classes.empty() ? "No hay objetos en el conjunto actual." : "Se detectaron objetos supervisados.", fields.str());
            previous_classes = class_key;
        }
    }
}

HttpResponse RuntimeController::authorize(const HttpRequest& request) const {
    HttpResponse ok;
    ok.status = 200;
    ok.body.clear();
    const auto host_it = request.headers.find("host");
    if (host_it == request.headers.end() || host_it->second.empty()) {
        return {400, "application/json; charset=utf-8", "{\"error\":\"Host requerido.\"}", {}};
    }
    const std::string host = host_only(host_it->second);
    if (local_listener_) {
        if (!is_loopback_host(host) || !is_loopback_ip(request.peer_ip))
            return {403, "application/json; charset=utf-8", "{\"error\":\"Acceso local únicamente.\"}", {}};
        const auto origin = request.headers.find("origin");
        if (origin != request.headers.end()) {
            const size_t scheme = origin->second.find("://");
            if (scheme == std::string::npos || host_only(origin->second.substr(scheme + 3)) != host || !is_loopback_host(host))
                return {403, "application/json; charset=utf-8", "{\"error\":\"Origen local no permitido.\"}", {}};
        }
    } else {
        const auto auth = request.headers.find("authorization");
        if (auth == request.headers.end() || auth->second.rfind("Basic ", 0) != 0) {
            return {401, "text/plain; charset=utf-8", "Autenticación requerida.", "WWW-Authenticate: Basic realm=\"Linux Cam\"\r\n"};
        }
        const std::string credentials = basic_decode(auth->second.substr(6));
        const std::string expected = username_ + ":" + password_;
        if (!constant_time_equal(credentials, expected))
            return {401, "text/plain; charset=utf-8", "Credenciales inválidas.", "WWW-Authenticate: Basic realm=\"Linux Cam\"\r\n"};
        const auto origin = request.headers.find("origin");
        if (origin != request.headers.end()) {
            const size_t scheme = origin->second.find("://");
            if (scheme == std::string::npos || host_only(origin->second.substr(scheme + 3)) != host)
                return {403, "application/json; charset=utf-8", "{\"error\":\"Origen no permitido.\"}", {}};
        }
        if (request.method != "GET")
            return {403, "application/json; charset=utf-8", "{\"error\":\"Configuración solo desde loopback.\"}", {}};
    }
    return ok;
}

HttpResponse RuntimeController::handle(const HttpRequest& request) {
    const bool mutation = request.method == "POST";
    if (mutation) {
        if (!local_listener_ || !is_loopback_ip(request.peer_ip))
            return {403, "application/json; charset=utf-8", "{\"error\":\"Configuración y reset solo desde loopback.\"}", {}};
        const auto token = request.headers.find("x-setup-token");
        if (token == request.headers.end() || !constant_time_equal(token->second, setup_token_))
            return {403, "application/json; charset=utf-8", "{\"error\":\"Token inválido; recargue la página.\"}", {}};
        const auto content_type = request.headers.find("content-type");
        if (content_type == request.headers.end() || content_type->second.find("application/json") != 0)
            return {415, "application/json; charset=utf-8", "{\"error\":\"Se requiere JSON.\"}", {}};
    }
    if (request.method == "GET") {
        if (request.path == "/" && inference_only_) {
            bool manual;
            { std::lock_guard<std::mutex> lock(state_.mu); manual = settings_.detection_mode == "manual"; }
            // A manual session needs its capture button and separate result image.
            return manual ? dashboard(false) : inference_view();
        }
        if (request.path == "/" || request.path == "/project" || request.path == "/control") return dashboard(request.path == "/project");
        if (request.path == "/health") return {200, "application/json; charset=utf-8", "{\"ok\":true}", {}};
        if (request.path == "/status") return status();
        if (request.path == "/cameras") return cameras();
        if (request.path == "/documents/index" || request.path.rfind("/documents/", 0) == 0) return document(request);
        if (request.path.rfind("/static/", 0) == 0) return static_asset(request);
        if (request.path.rfind("/diagrams/", 0) == 0) return diagram(request);
        if (request.path == "/verification.html") return verification_view(request);
        if (request.path == "/detection-result.jpg") return detection_result(request);
        if (request.path == "/video_feed") return {501, "application/json; charset=utf-8", "{\"error\":\"El servidor administra la secuencia MJPEG.\"}", {}};
        if (request.path == "/events") return {501, "application/json; charset=utf-8", "{\"error\":\"El servidor administra SSE.\"}", {}};
        return {404, "application/json; charset=utf-8", "{\"error\":\"not found\"}", {}};
    }
    if (request.method != "POST") return {405, "application/json; charset=utf-8", "{\"error\":\"method not allowed\"}", "Allow: GET, POST\r\n"};
    if (request.path == "/configure") return configure(request);
    if (request.path == "/factory-reset") return factory_reset(request);
    if (request.path == "/camera-test") return camera_test(request);
    if (request.path == "/detect") return detect(request);
    return {404, "application/json; charset=utf-8", "{\"error\":\"not found\"}", {}};
}

HttpResponse RuntimeController::configure(const HttpRequest& request) {
    // Serialize mutations instead of rejecting a submitted save while another one is stopping workers.
    std::unique_lock<std::mutex> operation(operation_mutex_);
    if (shutdown_.load()) return {409, "application/json; charset=utf-8", "{\"error\":\"El servicio está cerrando.\"}", {}};
    std::map<std::string, JsonField> fields;
    if (!parse_flat_object(request.body, fields)) return {400, "application/json; charset=utf-8", "{\"error\":\"JSON de configuración inválido.\"}", {}};
    static const std::set<std::string> accepted = {"source_kind","source","model_path","confidence","image_size","width","height","fps","output_fps","video_delay_ms","inference_fps","jpeg_quality","loop_video","inference_threads","detection_mode","draw_boxes","stream_mode"};
    for (const auto& field : fields) if (!accepted.count(field.first))
        return {400, "application/json; charset=utf-8", "{\"error\":\"Campo de configuración desconocido.\"}", {}};
    RuntimeSettings next = configured_ ? settings_ : defaults_;
    auto optional_string = [&](const std::string& key, std::string& value) {
        if (!fields.count(key)) return true;
        return get_string(fields, key, value);
    };
    auto optional_number = [&](const std::string& key, int& value) {
        if (!fields.count(key)) return true;
        return get_int(fields, key, value);
    };
    if (!optional_string("source_kind", next.source_kind) || !optional_string("source", next.source) ||
        !optional_string("model_path", next.model_path) || !optional_string("detection_mode", next.detection_mode) ||
        !optional_string("stream_mode", next.stream_mode) ||
        (fields.count("draw_boxes") && !get_bool(fields, "draw_boxes", next.draw_boxes)) ||
        (fields.count("confidence") && !get_number(fields, "confidence", next.confidence)) ||
        !optional_number("image_size", next.image_size) || !optional_number("width", next.width) ||
        !optional_number("height", next.height) || !optional_number("fps", next.fps) ||
        !optional_number("output_fps", next.output_fps) || !optional_number("video_delay_ms", next.video_delay_ms) ||
        !optional_number("inference_fps", next.inference_fps) ||
        !optional_number("jpeg_quality", next.jpeg_quality) || !optional_number("inference_threads", next.inference_threads) ||
        (fields.count("loop_video") && !get_bool(fields, "loop_video", next.loop_video)))
        return {400, "application/json; charset=utf-8", "{\"error\":\"Tipo o valor inválido en configuración.\"}", {}};
    if (!fields.count("inference_fps") && fields.count("fps")) next.inference_fps = next.fps;
    std::string error;
    ModelManifest next_manifest;
    if (!load_manifest(absolute_from_root(next.model_path), next_manifest, error))
        return {422, "application/json; charset=utf-8", "{\"error\":\"" + json_escape(error) + "\"}", {}};
    // The manifest is authoritative: model changes can arrive with a stale form size.
    next.image_size = next_manifest.input_size;
    if (!validate_settings(next, error)) return {422, "application/json; charset=utf-8", "{\"error\":\"" + json_escape(error) + "\"}", {}};

    const RuntimeSettings previous = settings_;
    const bool was_configured = configured_;
    stop_worker();
    {
        std::lock_guard<std::mutex> lock(state_.mu);
        state_.state = "testing_camera";
        state_.source_status = "testing";
        state_.worker_alive = false;
    }
    // Validate the selected USB path before committing settings; model stays lazy-loaded.
    Camera probe;
    const bool camera_ok = synthetic_ ? probe.open_synthetic(next.width, next.height, 0, error)
                                      : probe.open_device(source_device(next), next.width, next.height, next.fps, error);
    bool camera_ready = camera_ok;
    if (camera_ok) {
        CapturedFrame frame;
        if (!probe.read(frame, error) || !ensure_captured_frame_bgr(frame, error)) {
            camera_ready = false;
            probe.close();
        }
    }
    probe.close();
    if (!camera_ready || !error.empty()) {
        if (was_configured) {
            { std::lock_guard<std::mutex> lock(state_.mu); configured_ = true; settings_ = previous; }
            std::string ignored; start_worker(ignored);
        }
        return {409, "application/json; charset=utf-8", "{\"error\":\"No se pudo probar la cámara seleccionada: " + json_escape(error) + "\"}", {}};
    }
    if (!save_config(true, next, error)) {
        if (was_configured) {
            { std::lock_guard<std::mutex> lock(state_.mu); configured_ = true; settings_ = previous; }
            std::string ignored; start_worker(ignored);
        }
        return {500, "application/json; charset=utf-8", "{\"error\":\"" + json_escape(error) + "\"}", {}};
    }
    detector_.reset();
    {
        std::lock_guard<std::mutex> frame_lock(frame_mutex_);
        latest_frame_ = CapturedFrame();
        latest_frame_time_ = std::chrono::steady_clock::time_point();
        latest_frame_sequence_ = 0;
        latest_frame_at_.clear();
        latest_frame_at_.clear();
    }
    {
        std::lock_guard<std::mutex> lock(state_.mu);
        settings_ = next;
        configured_ = true;
        state_.configured = true;
        state_.source_kind = next.source_kind;
        state_.source_value = next.source;
        state_.detection_mode = next.detection_mode;
        state_.backend_precision = next_manifest.precision;
        set_model_metadata(state_, next_manifest);
        state_.model_loaded = false;
        state_.calibration_image_count = next_manifest.calibration_image_count;
        state_.quantized_convolutions = next_manifest.quantized_convolutions;
        state_.total_convolutions = next_manifest.total_convolutions;
        state_.manual_state = "idle";
        state_.manual_id.clear();
        state_.manual_detections.clear();
        state_.manual_error.clear();
        state_.manual_busy = false;
    }
    std::string worker_error;
    if (!start_worker(worker_error)) {
        std::string rollback_error;
        if (!save_config(was_configured, was_configured ? previous : defaults_, rollback_error))
            worker_error += "; también falló restaurar el archivo de configuración: " + rollback_error;
        ModelManifest restored_manifest;
        std::string restored_manifest_error;
        const bool have_restored_manifest = load_manifest(
            absolute_from_root(was_configured ? previous.model_path : defaults_.model_path),
            restored_manifest, restored_manifest_error);
        {
            std::lock_guard<std::mutex> lock(state_.mu);
            settings_ = was_configured ? previous : defaults_;
            configured_ = was_configured;
            state_.configured = was_configured;
            state_.source_kind = settings_.source_kind;
            state_.source_value = settings_.source;
            state_.detection_mode = settings_.detection_mode;
            state_.model_loaded = false;
            if (have_restored_manifest) {
                state_.backend_precision = restored_manifest.precision;
                set_model_metadata(state_, restored_manifest);
                state_.calibration_image_count = restored_manifest.calibration_image_count;
                state_.quantized_convolutions = restored_manifest.quantized_convolutions;
                state_.total_convolutions = restored_manifest.total_convolutions;
            }
        }
        if (was_configured) { std::string ignored; start_worker(ignored); }
        return {409, "application/json; charset=utf-8", "{\"error\":\"No se inició el worker; se restauró la configuración anterior: " + json_escape(worker_error) + "\"}", {}};
    }
    add_event("configuration", "Configuración guardada; iniciando procesamiento.");
    return {200, "application/json; charset=utf-8", "{\"ok\":true}", {}};
}

HttpResponse RuntimeController::factory_reset(const HttpRequest& request) {
    std::map<std::string, JsonField> fields;
    std::string confirm;
    if (!parse_flat_object(request.body, fields) || fields.size() != 1 || !get_string(fields, "confirm", confirm) || confirm != "RESET")
        return {400, "application/json; charset=utf-8", "{\"error\":\"Confirmación RESET requerida.\"}", {}};
    std::unique_lock<std::mutex> operation(operation_mutex_);
    const RuntimeSettings previous = settings_;
    const bool was_configured = configured_;
    stop_worker();
    std::string error;
    ModelManifest default_manifest;
    if (load_manifest(absolute_from_root(defaults_.model_path), default_manifest, error))
        defaults_.image_size = default_manifest.input_size;
    error.clear();
    if (!save_config(false, defaults_, error)) {
        if (was_configured) {
            { std::lock_guard<std::mutex> lock(state_.mu); settings_ = previous; configured_ = true; }
            std::string ignored; start_worker(ignored);
        }
        return {500, "application/json; charset=utf-8", "{\"error\":\"" + json_escape(error) + "\"}", {}};
    }
    detector_.reset();
    {
        std::lock_guard<std::mutex> frame_lock(frame_mutex_);
        latest_frame_ = CapturedFrame();
        latest_frame_time_ = std::chrono::steady_clock::time_point();
        latest_frame_sequence_ = 0;
        latest_frame_at_.clear();
    }
    {
        std::lock_guard<std::mutex> lock(state_.mu);
        settings_ = defaults_;
        configured_ = false;
        state_.configured = false;
        state_.state = "needs_setup";
        state_.source_status = "offline";
        state_.source_kind = defaults_.source_kind;
        state_.source_value = defaults_.source;
        state_.detection_mode = defaults_.detection_mode;
        state_.last_error.clear();
        state_.jpeg.clear();
        state_.detections.clear();
        state_.frame_seq = 0;
        state_.display_fps = 0;
        state_.frames_published = 0;
        state_.jpeg_encodes = 0;
        state_.video_encode_errors = 0;
        state_.stream_captured_at.clear();
        state_.frames_processed = 0;
        state_.frames_captured = 0;
        state_.frames_inferred = 0;
        state_.frames_skipped_motion = 0;
        state_.fps = 0;
        state_.inference_fps = 0;
        state_.processing_ms = 0;
        state_.inference_latency_ms = 0;
        state_.latency_ms = 0;
        state_.inference_frame_seq = 0;
        state_.inference_captured_at.clear();
        state_.inference_status = "idle";
        state_.backend_precision = "fp32";
        ModelManifest reset_manifest;
        std::string manifest_error;
        if (load_manifest(absolute_from_root(defaults_.model_path),reset_manifest,manifest_error))
            set_model_metadata(state_,reset_manifest);
        else { state_.model_metadata_json.clear(); state_.model_warning.clear(); }
        state_.model_loaded = false;
        state_.calibration_image_count = 0;
        state_.quantized_convolutions = 0;
        state_.total_convolutions = 0;
        state_.dim_width = 0;
        state_.dim_height = 0;
        state_.last_frame_at.clear();
        state_.manual_result_jpeg.clear();
        state_.events.clear();
        state_.event_seq = 0;
        state_.epoch = random_hex(8);
        state_.manual_state = "idle";
        state_.manual_id.clear();
        state_.manual_error.clear();
        state_.manual_captured_at.clear();
        state_.manual_completed_at.clear();
        state_.manual_capture_sequence = 0;
        state_.manual_inference_ms = 0;
        state_.manual_total_ms = 0;
        state_.manual_model_load_ms = 0;
        state_.manual_detections.clear();
        state_.manual_busy = false;
        last_camera_test_json_ = "null";
    }
    add_event("factory_reset", "Configuración restaurada. Complete el bring-up.");
    return {200, "application/json; charset=utf-8", "{\"ok\":true}", {}};
}

HttpResponse RuntimeController::camera_test(const HttpRequest& request) {
    std::map<std::string, JsonField> fields;
    if (!parse_flat_object(request.body, fields) || !fields.count("source") || fields.size() > 3)
        return {400, "application/json; charset=utf-8", "{\"error\":\"Indique source y opcionalmente width/height.\"}", {}};
    for (const auto& field : fields) if (field.first != "source" && field.first != "width" && field.first != "height")
        return {400, "application/json; charset=utf-8", "{\"error\":\"Campo desconocido en prueba de cámara.\"}", {}};
    RuntimeSettings probe_settings = defaults_;
    if (!get_string(fields, "source", probe_settings.source)) return {400, "application/json; charset=utf-8", "{\"error\":\"source debe ser texto.\"}", {}};
    if (fields.count("width") && !get_int(fields, "width", probe_settings.width)) return {400, "application/json; charset=utf-8", "{\"error\":\"width inválido.\"}", {}};
    if (fields.count("height") && !get_int(fields, "height", probe_settings.height)) return {400, "application/json; charset=utf-8", "{\"error\":\"height inválido.\"}", {}};
    probe_settings.source_kind = "camera";
    if (probe_settings.width < 16 || probe_settings.width > 4096 || probe_settings.height < 16 || probe_settings.height > 4096)
        return {400, "application/json; charset=utf-8", "{\"error\":\"Resolución de prueba fuera de rango.\"}", {}};
    std::unique_lock<std::mutex> operation(operation_mutex_);
    const auto now = std::chrono::steady_clock::now();
    if (last_camera_test_time_.time_since_epoch().count() && now - last_camera_test_time_ < std::chrono::seconds(2))
        return {409, "application/json; charset=utf-8", "{\"error\":\"Espere dos segundos antes de repetir la prueba.\"}", {}};
    last_camera_test_time_ = now;
    const bool was_configured = configured_;
    const RuntimeSettings old = settings_;
    stop_worker();
    {
        std::lock_guard<std::mutex> lock(state_.mu);
        state_.state = "testing_camera";
        state_.source_status = "testing";
        state_.worker_alive = false;
    }
    Camera camera;
    std::string error;
    bool ok = synthetic_ ? camera.open_synthetic(probe_settings.width, probe_settings.height, 0, error)
                         : camera.open_device(source_device(probe_settings), probe_settings.width, probe_settings.height, 5, error);
    CapturedFrame frame;
    if (ok) ok = camera.read(frame, error);
    if (ok) ok = ensure_captured_frame_bgr(frame, error);
    camera.close();
    std::string restore_error;
    if (was_configured && !shutdown_.load()) {
        { std::lock_guard<std::mutex> lock(state_.mu); settings_ = old; configured_ = true; }
        if (!start_worker(restore_error)) error += (error.empty() ? "" : "; ") + std::string("restauración: ") + restore_error;
    } else {
        std::lock_guard<std::mutex> lock(state_.mu);
        state_.state = "needs_setup";
        state_.source_status = "offline";
    }
    const std::string state = ok ? "ok" : "error";
    std::ostringstream body;
    body << "{\"ok\":" << (ok ? "true" : "false")
         << ",\"device\":\"" << json_escape(source_device(probe_settings)) << "\""
         << ",\"name\":\"" << json_escape(source_device(probe_settings)) << "\""
         << ",\"state\":\"" << state << "\""
         << ",\"resolution\":" << (ok ? ("{\"width\":" + std::to_string(frame.width) + ",\"height\":" + std::to_string(frame.height) + "}") : "null")
         << ",\"error\":" << (error.empty() ? "null" : ("\"" + json_escape(error) + "\""))
         << ",\"runtime_restored\":" << (was_configured && restore_error.empty() ? "true" : "false")
         << ",\"restore_error\":" << (restore_error.empty() ? "null" : ("\"" + json_escape(restore_error) + "\""))
         << ",\"selection_saved\":false}";
    const std::string payload = body.str();
    { std::lock_guard<std::mutex> lock(state_.mu); last_camera_test_json_ = payload; }
    add_event("camera_test", "Prueba temporal de cámara finalizada; selección no guardada.",
              "\"ok\":" + std::string(ok ? "true" : "false") + ",\"device\":\"" + json_escape(source_device(probe_settings)) + "\"");
    return {restore_error.empty() ? (ok ? 200 : 422) : 409, "application/json; charset=utf-8", payload, {}};
}

bool RuntimeController::start_manual_job(std::string& error) {
    if (!configured_ || shutdown_.load()) { error = "Complete la configuración antes de detectar."; return false; }
    if (settings_.detection_mode != "manual") { error = "La detección puntual requiere modo manual."; return false; }
    {
        std::lock_guard<std::mutex> lock(state_.mu);
        if (state_.manual_busy) { error = "Ya hay una captura en análisis."; return false; }
    }
    // A completed job is joined before reusing the thread object. An active job
    // returns 409 above and never blocks a new HTTP request on inference.
    if (manual_thread_.joinable()) manual_thread_.join();
    CapturedFrame image;
    uint64_t sequence = 0;
    {
        std::lock_guard<std::mutex> lock(frame_mutex_);
        if (latest_frame_.bgr.empty() &&
            (!latest_frame_.has_mjpeg || latest_frame_.raw_mjpeg.empty())) {
            error = "La cámara aún no entregó un fotograma.";
            return false;
        }
        image = latest_frame_;
        sequence = latest_frame_sequence_;
    }
    const std::string id = random_hex(10);
    const std::string captured_at = utc_now();
    const uint64_t gen = generation_.load();
    {
        std::lock_guard<std::mutex> lock(state_.mu);
        if (state_.manual_busy) { error = "Ya hay una captura en análisis."; return false; }
        state_.manual_state = "loading";
        state_.manual_id = id;
        state_.manual_error.clear();
        state_.manual_captured_at = captured_at;
        state_.manual_completed_at.clear();
        state_.manual_detections.clear();
        state_.manual_busy = true;
        state_.manual_capture_sequence = sequence;
        state_.manual_inference_ms = 0;
        state_.manual_total_ms = 0;
        state_.manual_model_load_ms = 0;
    }
    try {
        manual_thread_ = std::thread(&RuntimeController::manual_job, this, gen, id,
                                     std::move(image), sequence, captured_at);
    } catch (const std::exception& e) {
        std::lock_guard<std::mutex> lock(state_.mu);
        state_.manual_busy = false;
        state_.manual_state = "error";
        state_.manual_error = e.what();
        error = e.what();
        return false;
    }
    return true;
}

HttpResponse RuntimeController::detect(const HttpRequest& request) {
    std::map<std::string, JsonField> fields;
    if (!parse_flat_object(request.body, fields) || !fields.empty()) return {400, "application/json; charset=utf-8", "{\"error\":\"La solicitud de captura debe ser un objeto vacío.\"}", {}};
    std::unique_lock<std::mutex> operation(operation_mutex_, std::try_to_lock);
    if (!operation.owns_lock()) return {409, "application/json; charset=utf-8", "{\"error\":\"Hay una operación de cámara/configuración en curso.\"}", {}};
    std::string error;
    if (!start_manual_job(error)) return {409, "application/json; charset=utf-8", "{\"error\":\"" + json_escape(error) + "\"}", {}};
    std::string id;
    { std::lock_guard<std::mutex> lock(state_.mu); id = state_.manual_id; }
    return {202, "application/json; charset=utf-8", "{\"accepted\":true,\"id\":\"" + json_escape(id) + "\"}", {}};
}

void RuntimeController::manual_job(uint64_t generation, std::string id, CapturedFrame frame,
                                   uint64_t frame_sequence, std::string captured_at) {
    const auto total_start = std::chrono::steady_clock::now();
    std::string error;
    double load_ms = 0.0;
    {
        std::lock_guard<std::mutex> lock(state_.mu);
        if (state_.manual_id == id) state_.manual_state = "processing";
    }
    // Manual mode snapshots the compressed bytes at the button press and
    // decodes that immutable snapshot here, never a later camera frame.
    if (!ensure_captured_frame_bgr(frame, error)) {
        const double total = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - total_start).count();
        std::lock_guard<std::mutex> lock(state_.mu);
        if (generation == generation_.load() && state_.manual_id == id) {
            state_.manual_state = "error";
            state_.manual_busy = false;
            state_.manual_error = error;
            state_.manual_total_ms = total;
            state_.manual_completed_at = utc_now();
        }
        return;
    }
    std::vector<uint8_t>().swap(frame.raw_mjpeg);
    frame.has_mjpeg = false;
    // Serialize model access and any cleanup. Reconfiguration joins this worker
    // before replacing the detector, so it cannot destroy a model in use.
    std::lock_guard<std::mutex> detector_lock(detector_mutex_);
    if (!detector_) detector_.reset(new Detector());
    bool loaded_before = !detector_->manifest().param_path.empty();
    if (!loaded_before) {
        const auto load_start = std::chrono::steady_clock::now();
        if (!detector_->load(absolute_from_root(settings_.model_path), settings_.inference_threads, error)) {
            // Detector::load may have populated its manifest before failing.
            // Drop that partial object so a later request retries from a clean state.
            detector_.reset();
            const auto total = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - total_start).count();
            std::lock_guard<std::mutex> lock(state_.mu);
            if (generation == generation_.load() && state_.manual_id == id) {
                state_.manual_state = "error"; state_.manual_busy = false; state_.manual_error = error;
                state_.manual_total_ms = total; state_.manual_completed_at = utc_now();
                state_.model_loaded = false;
            }
            return;
        }
        load_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - load_start).count();
        {
            std::lock_guard<std::mutex> state_lock(state_.mu);
            if (generation == generation_.load()) {
                state_.model_loaded = true;
                state_.backend_precision = detector_->manifest().precision;
                set_model_metadata(state_, detector_->manifest());
                state_.input_width = detector_->manifest().input_width;
                state_.input_height = detector_->manifest().input_height;
                state_.calibration_image_count = detector_->manifest().calibration_image_count;
                state_.quantized_convolutions = detector_->manifest().quantized_convolutions;
                state_.total_convolutions = detector_->manifest().total_convolutions;
            }
        }
    }
    std::vector<Detection> detections;
    const auto infer_start = std::chrono::steady_clock::now();
    if (!detector_->infer_bgr(frame.bgr.data(), frame.width, frame.height,
                              static_cast<float>(settings_.confidence), detections, error)) {
        const auto total = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - total_start).count();
        std::lock_guard<std::mutex> lock(state_.mu);
        if (generation == generation_.load() && state_.manual_id == id) {
            state_.manual_state = "error"; state_.manual_busy = false; state_.manual_error = error;
            state_.manual_total_ms = total; state_.manual_completed_at = utc_now();
        }
        return;
    }
    const double inference_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - infer_start).count();
    std::vector<uint8_t> rgb_scratch, jpeg;
    if (settings_.draw_boxes) annotate_bgr(frame.bgr, frame.width, frame.height, detections);
    if (!encode_bgr_jpeg(frame.bgr.data(), frame.width, frame.height,
                         settings_.jpeg_quality, rgb_scratch, jpeg)) {
        error = "No se pudo codificar el resultado JPEG.";
        std::lock_guard<std::mutex> lock(state_.mu);
        if (generation == generation_.load() && state_.manual_id == id) {
            state_.manual_state = "error"; state_.manual_busy = false; state_.manual_error = error;
        }
        return;
    }
    const double total_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - total_start).count();
    const std::string completed_at = utc_now();
    {
        std::lock_guard<std::mutex> lock(state_.mu);
        if (generation != generation_.load() || state_.manual_id != id) return;
        state_.manual_state = "completed";
        state_.manual_busy = false;
        state_.manual_error.clear();
        state_.manual_captured_at = captured_at;
        state_.manual_completed_at = completed_at;
        state_.manual_detections = detections;
        state_.manual_result_jpeg = std::move(jpeg);
        state_.manual_inference_ms = inference_ms;
        state_.manual_total_ms = total_ms;
        state_.manual_model_load_ms = load_ms;
        state_.model_loaded = true;
        state_.backend_precision = detector_->manifest().precision;
        set_model_metadata(state_, detector_->manifest());
        state_.input_width = detector_->manifest().input_width;
        state_.input_height = detector_->manifest().input_height;
        state_.calibration_image_count = detector_->manifest().calibration_image_count;
        state_.quantized_convolutions = detector_->manifest().quantized_convolutions;
        state_.total_convolutions = detector_->manifest().total_convolutions;
    }
    std::ostringstream fields;
    fields << "\"runtime_id\":\"" << json_escape(runtime_id_) << "\",\"frame_sequence\":" << frame_sequence
           << ",\"captured_at\":\"" << captured_at << "\",\"detection_mode\":\"manual\",\"detections\":"
           << detections_json(detections);
    add_event(detections.empty() ? "detection_clear" : "detection",
              detections.empty() ? "Captura analizada sin detecciones." : "Detección en captura solicitada.", fields.str());
}

HttpResponse RuntimeController::detection_result(const HttpRequest& request) const {
    if (request.query.empty()) return {404, "application/json; charset=utf-8", "{\"error\":\"not found\"}", {}};
    bool duplicate = false;
    const std::string id = get_query_value(request.query, "id", duplicate);
    if (duplicate || id.empty()) return {404, "application/json; charset=utf-8", "{\"error\":\"not found\"}", {}};
    std::lock_guard<std::mutex> lock(state_.mu);
    if (id != state_.manual_id || state_.manual_state != "completed" || state_.manual_result_jpeg.empty())
        return {404, "application/json; charset=utf-8", "{\"error\":\"not found\"}", {}};
    HttpResponse response;
    response.content_type = "image/jpeg";
    response.body.assign(reinterpret_cast<const char*>(state_.manual_result_jpeg.data()), state_.manual_result_jpeg.size());
    return response;
}

HttpResponse RuntimeController::cameras() const {
    std::vector<std::pair<std::string, std::string>> devices;
    const std::string sys = "/sys/class/video4linux";
    DIR* dir = ::opendir(sys.c_str());
    if (dir) {
        struct dirent* entry = nullptr;
        while ((entry = ::readdir(dir)) != nullptr) {
            const std::string name = entry->d_name;
            if (name.rfind("video", 0) != 0 || name.size() <= 5 ||
                !std::all_of(name.begin() + 5, name.end(), [](unsigned char c) { return std::isdigit(c); })) continue;
            const std::string dev = "/dev/" + name;
            if (!std::filesystem::exists(dev)) continue;
            std::ifstream nfile(sys + "/" + name + "/name");
            std::string label; std::getline(nfile, label);
            if (label.empty()) label = name;
            devices.emplace_back(dev, label);
        }
        ::closedir(dir);
    }
    std::sort(devices.begin(), devices.end());
    std::ostringstream out;
    out << "{\"opens_devices\":false,\"cameras\":[";
    for (size_t i = 0; i < devices.size(); ++i) {
        if (i) out << ',';
        const bool readable = ::access(devices[i].first.c_str(), R_OK) == 0;
        const bool writable = ::access(devices[i].first.c_str(), W_OK) == 0;
        out << "{\"device\":\"" << json_escape(devices[i].first) << "\",\"index\":" << devices[i].first.substr(10)
            << ",\"name\":\"" << json_escape(devices[i].second) << "\",\"readable\":" << (readable ? "true" : "false")
            << ",\"writable\":" << (writable ? "true" : "false") << '}';
    }
    out << "]}";
    return {200, "application/json; charset=utf-8", out.str(), {}};
}

std::string RuntimeController::settings_json() const {
    std::lock_guard<std::mutex> lock(state_.mu);
    const RuntimeSettings& s = settings_;
    std::ostringstream out;
    out << "{\"source_kind\":\"" << json_escape(s.source_kind) << "\",\"source\":\"" << json_escape(s.source)
        << "\",\"model_path\":\"" << json_escape(s.model_path) << "\",\"confidence\":" << json_number(s.confidence)
        << ",\"image_size\":" << s.image_size << ",\"width\":" << s.width << ",\"height\":" << s.height
        << ",\"fps\":" << s.fps << ",\"inference_fps\":" << s.inference_fps
        << ",\"jpeg_quality\":" << s.jpeg_quality << ",\"loop_video\":" << (s.loop_video ? "true" : "false")
        << ",\"output_fps\":" << s.output_fps << ",\"video_delay_ms\":" << s.video_delay_ms
        << ",\"draw_boxes\":" << (s.draw_boxes ? "true" : "false")
        << ",\"stream_mode\":\"" << json_escape(s.stream_mode) << "\""
        << ",\"inference_threads\":" << s.inference_threads << ",\"detection_mode\":\"" << json_escape(s.detection_mode) << "\"}";
    return out.str();
}

std::string RuntimeController::manual_json() const {
    std::lock_guard<std::mutex> lock(state_.mu);
    std::ostringstream out;
    out << "{\"state\":\"" << json_escape(state_.manual_state) << "\",\"busy\":" << (state_.manual_busy ? "true" : "false")
        << ",\"id\":" << (state_.manual_id.empty() ? "null" : ("\"" + json_escape(state_.manual_id) + "\""))
        << ",\"error\":" << (state_.manual_error.empty() ? "null" : ("\"" + json_escape(state_.manual_error) + "\""))
        << ",\"captured_at\":" << (state_.manual_captured_at.empty() ? "null" : ("\"" + json_escape(state_.manual_captured_at) + "\""))
        << ",\"completed_at\":" << (state_.manual_completed_at.empty() ? "null" : ("\"" + json_escape(state_.manual_completed_at) + "\""))
        << ",\"inference_ms\":" << (state_.manual_state == "completed" ? json_number(state_.manual_inference_ms) : "null")
        << ",\"total_ms\":" << (state_.manual_state == "completed" ? json_number(state_.manual_total_ms) : "null")
        << ",\"model_load_ms\":" << (state_.manual_state == "completed" ? json_number(state_.manual_model_load_ms) : "null")
        << ",\"frame_sequence\":" << state_.manual_capture_sequence << ",\"detections\":"
        << detections_json(state_.manual_state == "completed" ? state_.manual_detections : std::vector<Detection>()) << '}';
    return out.str();
}

std::string RuntimeController::instrumentation_json() {
    std::lock_guard<std::mutex> sample_lock(instrumentation_mutex_);
    const auto now = std::chrono::steady_clock::now();
    const uint64_t ticks = read_proc_ticks();
    double cpu = 0.0;
    double cpu_interval = 0.0;
    if (previous_cpu_sample_.time_since_epoch().count()) {
        const double elapsed = std::chrono::duration<double>(now - previous_cpu_sample_).count();
        cpu_interval = elapsed;
        const long hz = ::sysconf(_SC_CLK_TCK);
        if (elapsed > 0 && hz > 0 && ticks >= previous_cpu_ticks_) cpu = 100.0 * static_cast<double>(ticks - previous_cpu_ticks_) / hz / elapsed;
    }
    previous_cpu_sample_ = now;
    previous_cpu_ticks_ = ticks;
    const uint64_t rx = network_bytes(true), tx = network_bytes(false);
    uint64_t rx_delta = previous_network_rx_ && rx >= previous_network_rx_ ? rx - previous_network_rx_ : 0;
    uint64_t tx_delta = previous_network_tx_ && tx >= previous_network_tx_ ? tx - previous_network_tx_ : 0;
    previous_network_rx_ = rx; previous_network_tx_ = tx;
    uint64_t available = 0;
    std::ifstream meminfo("/proc/meminfo");
    std::string key; uint64_t amount = 0; std::string unit;
    while (meminfo >> key >> amount >> unit) {
        if (key == "MemAvailable:") { available = amount * 1024; break; }
    }
    int open_video = 0;
    std::set<std::string> process_socket_inodes;
    DIR* fds = ::opendir("/proc/self/fd");
    if (fds) {
        struct dirent* item = nullptr;
        while ((item = ::readdir(fds)) != nullptr) {
            if (item->d_name[0] == '.') continue;
            char link[256];
            const std::string path = std::string("/proc/self/fd/") + item->d_name;
            const ssize_t n = ::readlink(path.c_str(), link, sizeof(link) - 1);
            if (n <= 0) continue;
            link[n] = '\0';
            const std::string target(link);
            if (target.rfind("/dev/video", 0) == 0) ++open_video;
            else if (target.rfind("socket:[", 0) == 0 && target.back() == ']')
                process_socket_inodes.insert(target.substr(8, target.size() - 9));
        }
        ::closedir(fds);
    }
    std::vector<std::string> ports;
    auto read_ports = [&](const std::string& path, const std::string& protocol) {
        std::ifstream file(path);
        std::string line;
        std::getline(file, line);
        while (std::getline(file, line)) {
            std::istringstream fields(line);
            std::string slot, local, remote, socket_state, queues, timer, retransmits, uid, timeout, inode;
            if (!(fields >> slot >> local >> remote >> socket_state >> queues >> timer >> retransmits >> uid >> timeout >> inode)) continue;
            if (!process_socket_inodes.count(inode)) continue;
            const size_t local_colon = local.rfind(':');
            const size_t remote_colon = remote.rfind(':');
            if (local_colon == std::string::npos || remote_colon == std::string::npos) continue;
            char* end = nullptr;
            const std::string local_port_text = local.substr(local_colon + 1);
            const std::string remote_port_text = remote.substr(remote_colon + 1);
            const long local_port = std::strtol(local_port_text.c_str(), &end, 16);
            if (!end || *end) continue;
            const long remote_port = std::strtol(remote_port_text.c_str(), &end, 16);
            if (!end || *end) continue;
            std::ostringstream item;
            item << "{\"protocol\":\"" << protocol << "\",\"local_address\":\"" << local.substr(0, local_colon)
                 << "\",\"local_port\":" << local_port << ",\"remote_address\":\"" << remote.substr(0, remote_colon)
                 << "\",\"remote_port\":" << remote_port << ",\"state\":\"" << socket_state << "\"}";
            ports.push_back(item.str());
        }
    };
    read_ports("/proc/self/net/tcp", "tcp");
    read_ports("/proc/self/net/tcp6", "tcp6");
    const long rss = read_rss_kb();
    std::ostringstream out;
    out << "{\"process_cpu_percent_one_core\":" << json_number(cpu)
        << ",\"process_rss_bytes\":" << (rss > 0 ? static_cast<unsigned long long>(rss) * 1024ULL : 0ULL)
        << ",\"cpu_detail\":" << cpu_monitor_.snapshot_json()
        << ",\"sampled_at_unix\":" << static_cast<long long>(std::time(nullptr))
        << ",\"cpu_interval_seconds\":" << json_number(cpu_interval) << ",\"system_available_bytes\":" << available
        << ",\"network\":{\"rx_bytes_total\":" << rx << ",\"tx_bytes_total\":" << tx
        << ",\"rx_bytes_interval\":" << rx_delta << ",\"tx_bytes_interval\":" << tx_delta << "}"
        << ",\"process_ports\":[";
    for (size_t i = 0; i < ports.size(); ++i) { if (i) out << ','; out << ports[i]; }
    out << "],\"video_devices\":";
    const HttpResponse cameras_response = cameras();
    const std::string cameras_body = cameras_response.body;
    const size_t start = cameras_body.find("[", cameras_body.find("\"cameras\""));
    const size_t end = cameras_body.rfind(']');
    out << (start != std::string::npos && end != std::string::npos && end >= start ? cameras_body.substr(start, end - start + 1) : "[]")
        << ",\"open_video_descriptors\":" << open_video << ",\"unavailable\":[]}";
    return out.str();
}

std::string RuntimeController::status_json() const {
    const std::string instruments = const_cast<RuntimeController*>(this)->instrumentation_json();
    const std::string settings_payload = settings_json();
    const std::string manual_payload = manual_json();
    std::lock_guard<std::mutex> lock(state_.mu);
    std::ostringstream out;
    out << "{\"state\":\"" << json_escape(state_.state) << "\",\"last_error\":"
        << (state_.last_error.empty() ? "null" : ("\"" + json_escape(state_.last_error) + "\""))
        << ",\"sequence\":" << state_.frame_seq
        << ",\"runtime_id\":\"" << json_escape(state_.runtime_id) << "\",\"worker_alive\":" << (state_.worker_alive ? "true" : "false")
        << ",\"source_status\":\"" << json_escape(state_.source_status) << "\",\"backend\":{\"name\":\"ncnn\",\"target\":\""
        << json_escape(state_.backend_target) << "\",\"precision\":\"" << json_escape(state_.backend_precision) << "\",\"input_width\":"
        << state_.input_width << ",\"input_height\":" << state_.input_height << ",\"model_loaded\":"
        << (state_.model_loaded ? "true" : "false") << ",\"calibration\":"
        << (state_.backend_precision == "int8"
            ? ("{\"images\":" + std::to_string(state_.calibration_image_count) +
               ",\"quantized_convolutions\":" + std::to_string(state_.quantized_convolutions) +
               ",\"total_convolutions\":" + std::to_string(state_.total_convolutions) + "}")
            : "null") << state_.model_metadata_json << "}"
        << ",\"detections\":" << detections_json(state_.detections)
        << ",\"metrics\":{\"fps\":" << json_number(state_.fps)
        << ",\"preview_fps\":" << json_number(state_.display_fps)
        << ",\"captured_fps\":" << json_number(state_.fps)
        << ",\"inference_fps\":" << json_number(state_.inference_fps)
        << ",\"processing_ms\":" << json_number(state_.processing_ms)
        << ",\"inference_latency_ms\":" << json_number(state_.inference_latency_ms)
        << ",\"latency_ms\":" << json_number(state_.latency_ms)
        << ",\"camera_read_ms\":" << json_number(state_.camera_wait_ms)
        << ",\"video_encode_ms\":" << json_number(state_.video_encode_ms)
        << ",\"frames_processed\":" << state_.frames_processed
        << ",\"frames_captured\":" << state_.frames_captured << ",\"frames_inferred\":" << state_.frames_inferred
        << ",\"frames_published\":" << state_.frames_published << ",\"jpeg_encodes\":" << state_.jpeg_encodes
        << ",\"video_encode_errors\":" << state_.video_encode_errors
        << ",\"rss_kb\":" << state_.rss_kb << ",\"mjpeg_clients\":" << state_.mjpeg_clients.load() << '}'
        << ",\"stream\":{\"kind\":\"" << (settings_.analysed_stream() ? "inference" : "continuous")
        << "\",\"draw_boxes\":" << (settings_.draw_boxes ? "true" : "false")
        << ",\"frame_sequence\":" << state_.frame_seq << ",\"captured_at\":\"" << json_escape(state_.stream_captured_at) << "\"}"
        << ",\"detection_mode\":\"" << json_escape(state_.detection_mode) << "\",\"dimensions\":"
        << (state_.dim_width > 0 ? "{\"width\":" + std::to_string(state_.dim_width) + ",\"height\":" + std::to_string(state_.dim_height) + "}" : "null")
        << ",\"last_frame_at\":" << (state_.last_frame_at.empty() ? "null" : ("\"" + json_escape(state_.last_frame_at) + "\""))
        << ",\"inference\":{\"state\":\"" << json_escape(state_.inference_status) << "\",\"frame_sequence\":"
        << state_.inference_frame_seq << ",\"captured_at\":"
        << (state_.inference_captured_at.empty() ? "null" : ("\"" + json_escape(state_.inference_captured_at) + "\""))
        << ",\"fresh\":" << (state_.inference_frame_seq > 0 && state_.inference_frame_seq == state_.frame_seq ? "true" : "false") << "}"
        << ",\"source\":{\"kind\":\"" << json_escape(state_.source_kind) << "\",\"value\":\"" << json_escape(state_.source_value) << "\"}"
        << ",\"configured\":" << (state_.configured ? "true" : "false")
        << ",\"settings\":" << settings_payload << ",\"manual\":" << manual_payload << ",\"events\":[";
    for (size_t i = 0; i < state_.events.size(); ++i) {
        if (i) out << ',';
        const auto& e = state_.events[i];
        out << "{\"id\":\"" << json_escape(e.id) << "\",";
        if (e.data_json.size() >= 2 && e.data_json.front() == '{' && e.data_json.back() == '}')
            out << e.data_json.substr(1, e.data_json.size() - 2) << '}';
        else out << ",\"time\":\"" << json_escape(e.time) << "\",\"kind\":\"" << json_escape(e.kind) << "\"}";
    }
    out << "],\"camera_test\":" << last_camera_test_json_
        << ",\"instrumentation\":" << instruments << '}';
    return out.str();
}

HttpResponse RuntimeController::status() const { return {200, "application/json; charset=utf-8", status_json(), {}}; }

void RuntimeController::add_event(const std::string& kind, const std::string& message, const std::string& payload_fields) {
    const std::string json = "{\"kind\":\"" + json_escape(kind) + "\",\"message\":\"" + json_escape(message) + "\",\"time\":\"" + utc_now() + "\"" +
        (payload_fields.empty() ? "" : "," + payload_fields) + '}';
    state_.push_event(kind, json);
}

HttpResponse RuntimeController::document(const HttpRequest& request) const {
    if (!request.query.empty()) return {404, "application/json; charset=utf-8", "{\"error\":\"not found\"}", {}};
    static const std::map<std::string, std::string> files = {
        {"index", "README.md"}, {"manual", "user_manual.md"}, {"requirements", "requirements.md"},
        {"verification", "verification_matrix.md"}, {"system", "system_description.md"},
        {"architecture", "architecture.md"}, {"team", "team_contributions.md"},
        {"ai", "ai_usage.md"}, {"history", "history/documentacion-inicial.md"},
        {"native-runtime", "native_runtime.md"}, {"yolofastestv2", "yolofastestv2.md"},
        {"functions", "functional_catalog.md"}, {"metrics", "dashboard_metrics.md"},
        {"interaction", "user_interaction.md"}
    };
    const std::string key = request.path.substr(std::string("/documents/").size());
    const auto it = files.find(key);
    if (it == files.end()) return {404, "application/json; charset=utf-8", "{\"error\":\"not found\"}", {}};
    const std::string body = read_text((std::filesystem::path(root_dir_) / "docs" / it->second).string());
    if (body.empty()) return {404, "application/json; charset=utf-8", "{\"error\":\"document not found\"}", {}};
    return {200, "text/plain; charset=utf-8", body, {"Content-Disposition: inline; filename=\"" + std::filesystem::path(it->second).filename().string() + "\"\r\n"}};
}

// Diagrams are checked standalone HTML artifacts, not a general file server.
// Exact names and canonical containment keep query/path/symlink traversal out.
HttpResponse RuntimeController::diagram(const HttpRequest& request) const {
    const HttpResponse missing{404, "application/json; charset=utf-8", "{\"error\":\"not found\"}", {}};
    if (!request.query.empty()) return missing;
    static const std::set<std::string> allow = {
        "software.html", "vision.html", "video.html", "optimizations.html",
        "functional.html", "code-graph.html", "user-interaction.html", "interaction.html"
    };
    const std::string name = request.path.substr(std::string("/diagrams/").size());
    if (!allow.count(name)) return missing;
    std::error_code error;
    const auto directory = std::filesystem::canonical(std::filesystem::path(root_dir_) / "docs" / "diagrams", error);
    if (error) return missing;
    const auto file = std::filesystem::canonical(directory / name, error);
    if (error || file.parent_path() != directory) return missing;
    const std::string body = read_text(file.string());
    if (body.empty()) return missing;
    return {200, "text/html; charset=utf-8", body, {}};
}

// One fixed standalone matrix artifact. This never exposes its data directory
// as a general file server, and canonical containment rejects external symlinks.
HttpResponse RuntimeController::verification_view(const HttpRequest& request) const {
    const HttpResponse missing{404, "application/json; charset=utf-8", "{\"error\":\"not found\"}", {}};
    if (!request.query.empty()) return missing;
    std::error_code error;
    const auto directory = std::filesystem::canonical(std::filesystem::path(root_dir_) / "docs" / "verification", error);
    if (error) return missing;
    const auto file = std::filesystem::canonical(directory / "index.html", error);
    if (error || file.parent_path() != directory) return missing;
    const std::string body = read_text(file.string());
    if (body.empty()) return missing;
    return {200, "text/html; charset=utf-8", body, {}};
}

HttpResponse RuntimeController::static_asset(const HttpRequest& request) const {
    if (!request.query.empty()) return {404, "application/json; charset=utf-8", "{\"error\":\"not found\"}", {}};
    static const std::set<std::string> allow = {"alerts.js", "dashboard.css", "mutation_queue.js", "operation.js"};
    const std::string name = request.path.substr(std::string("/static/").size());
    if (!allow.count(name)) return {404, "application/json; charset=utf-8", "{\"error\":\"not found\"}", {}};
    const std::string body = read_text((std::filesystem::path(root_dir_) / "static" / name).string());
    if (body.empty()) return {404, "application/json; charset=utf-8", "{\"error\":\"asset not found\"}", {}};
    return {200, file_mime(name), body, {}};
}

HttpResponse RuntimeController::inference_view() const {
    if (!configured()) {
        return {200, "text/html; charset=utf-8",
                "<!doctype html><html lang=\"es\"><meta charset=\"utf-8\"><title>Linux Cam</title><p>Complete la configuración inicial en <a href=\"/control\">Configuración</a>.</p></html>", {}};
    }
    std::string html = R"HTML(<!doctype html><html lang="es"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Linux Cam · Inferencia</title><style>html,body{margin:0;width:100%;height:100%;background:#080d13}body{display:grid;place-items:center}main{width:min(100%,960px);border:1px solid #263343;background:#000;aspect-ratio:4/3;display:grid;place-items:center}img{display:block;width:100%;height:100%;object-fit:contain;color:#cbd5e1}</style></head><body><main><img id="inference-video" src="/video_feed" alt="Esperando el primer fotograma analizado…"></main><script>const video=document.getElementById('inference-video');video.addEventListener('error',()=>setTimeout(()=>{video.src='/video_feed?t='+Date.now()},3000));</script></body></html>)HTML";
    std::string warning;
    { std::lock_guard<std::mutex> lock(state_.mu); warning=state_.model_warning; }
    if (!warning.empty()) {
        const std::string notice="<p role=\"status\" style=\"position:fixed;top:0;margin:0;padding:6px 10px;background:#332900;color:#ffe49b;font:13px sans-serif\">"+warning+"</p>";
        const auto body=html.find("<body>");
        if (body!=std::string::npos) html.insert(body+6,notice);
    }
    return {200, "text/html; charset=utf-8", html, {}};
}

HttpResponse RuntimeController::dashboard(bool project) const {
    if (project) {
        const std::string html = R"HTML(<!doctype html><html lang="es"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Linux Cam · Proyecto</title><link rel="stylesheet" href="/static/dashboard.css"></head><body><a class="skip-link" href="#main">Saltar al contenido</a><header class="app-header"><a class="brand" href="/"><span class="brand-mark">LC</span><span>LINUX CAM<small>Supervisión visual local</small></span></a><nav class="tabs"><a href="/">Cámara</a><a href="/project" aria-current="page">Proyecto</a></nav><span class="header-context">Runtime ncnn en C++</span></header><main id="main"><div class="page-heading"><div><p class="eyebrow">DOCUMENTACIÓN Y ENTREGA</p><h1>Proyecto</h1><p class="muted">Manual, requisitos y evidencias del equipo.</p></div></div><section class="panel operator-guide"><h2>Inicio rápido</h2><ol><li>Abra Cámara y complete la configuración inicial desde el equipo local.</li><li>Elija una cámara USB y use Probar cámara antes de guardar.</li><li>Seleccione el detector y su tamaño desde Configuración: YOLOv8 propio 320×256 por defecto o YOLO-FastestV2 352. Los pesos COCO públicos no detectan pistolas.</li><li>Use Detectar ahora para una captura puntual; el modo continuo analiza el fotograma más reciente al ritmo configurado y mantiene el video con seguimiento temporal.</li><li>Consulte las métricas, alertas e historial en la pestaña Cámara.</li></ol><h2>Diagramas interactivos</h2><ul class="source-list"><li><a href="/diagrams/user-interaction.html">Interacción usuario–programa</a></li><li><a href="/diagrams/interaction.html">Interacción interna del sistema</a></li><li><a href="/diagrams/functional.html">Diagrama funcional</a></li><li><a href="/diagrams/code-graph.html">Grafo del código</a></li><li><a href="/diagrams/software.html">Arquitectura del software</a></li><li><a href="/diagrams/vision.html">Arquitectura de visión</a></li><li><a href="/diagrams/video.html">Flujo de video y seguimiento</a></li><li><a href="/diagrams/optimizations.html">Optimizaciones y límites</a></li></ul><h2>Documentos del proyecto</h2><ul class="source-list"><li><a href="/documents/manual">Manual de usuario</a></li><li><a href="/documents/interaction">Guía de interacción y respuestas</a></li><li><a href="/documents/requirements">Requisitos</a></li><li><a href="/verification.html">Matriz visual de verificación</a></li><li><a href="/documents/verification">Matriz de verificación y registros</a></li><li><a href="/documents/functions">Catálogo de funcionalidades</a></li><li><a href="/documents/metrics">Origen de las métricas del dashboard</a></li><li><a href="/documents/system">Descripción del sistema</a></li><li><a href="/documents/architecture">Arquitectura</a></li><li><a href="/documents/team">Roles y aportes</a></li><li><a href="/documents/ai">Uso de IA</a></li><li><a href="/documents/native-runtime">Runtime C++ nativo</a></li><li><a href="/documents/yolofastestv2">YOLO-FastestV2: capacidades y entrenamiento</a></li><li><a href="/documents/history">Historial documental</a></li><li><a href="/documents/index">Índice documental</a></li></ul><p class="muted">Los documentos se sirven como texto de solo lectura mediante una lista fija de rutas.</p></section></main><footer class="app-footer">Linux Cam · Prototipo de supervisión. Las detecciones requieren verificación.</footer></body></html>)HTML";
        return {200, "text/html; charset=utf-8", html, {}};
    }
    std::string page = read_text((std::filesystem::path(root_dir_) / "templates" / "index.html").string());
    std::string base = read_text((std::filesystem::path(root_dir_) / "templates" / "base.html").string());
    if (page.empty() || base.empty()) return {500, "text/plain; charset=utf-8", "No se pudieron leer las plantillas del dashboard.", {}};
    auto extract = [](const std::string& text, const std::string& start, const std::string& end) {
        const size_t a = text.find(start);
        if (a == std::string::npos) return std::string();
        const size_t b = text.find(end, a + start.size());
        return b == std::string::npos ? std::string() : text.substr(a + start.size(), b - a - start.size());
    };
    const std::string title = trim(extract(page, "{% block title %}", "{% endblock %}"));
    std::string content = extract(page, "{% block content %}", "{% endblock %}");
    std::string scripts = extract(page, "{% block scripts %}", "{% endblock %}");
    content = render_local_conditionals(content, local_listener_);
    const std::regex aria_dashboard(R"(\{% if request\.endpoint == 'dashboard' %\}aria-current="page"\{% endif %\})");
    const std::regex aria_project(R"(\{% if request\.endpoint == 'project' %\}aria-current="page"\{% endif %\})");
    base = std::regex_replace(base, aria_dashboard, "aria-current=\"page\"");
    base = std::regex_replace(base, aria_project, "");
    const std::string css = "{{ url_for('static', filename='dashboard.css') }}";
    const std::string placeholder_content = "{% block content %}{% endblock %}";
    const std::string placeholder_scripts = "{% block scripts %}{% endblock %}";
    const std::string title_block = "{% block title %}Linux Cam{% endblock %}";
    const size_t css_pos = base.find(css);
    if (css_pos != std::string::npos) base.replace(css_pos, css.size(), "/static/dashboard.css");
    size_t pos = base.find(title_block);
    if (pos != std::string::npos) base.replace(pos, title_block.size(), title);
    pos = base.find(placeholder_content);
    if (pos != std::string::npos) base.replace(pos, placeholder_content.size(), content);
    pos = base.find(placeholder_scripts);
    if (pos != std::string::npos) base.replace(pos, placeholder_scripts.size(), scripts);
    const std::regex static_url(R"(\{\{ url_for\('static', filename='([^']+)'\) \}\})");
    base = std::regex_replace(base, static_url, "/static/$1");
    const std::map<std::string,std::string> route_names = {
        {"{{ url_for('dashboard') }}", "/"}, {"{{ url_for('project') }}", "/project"},
        {"{{ url_for('doc_manual') }}", "/documents/manual"}, {"{{ url_for('doc_index') }}", "/documents/index"},
        {"{{ url_for('doc_requirements') }}", "/documents/requirements"}, {"{{ url_for('doc_verification') }}", "/documents/verification"},
        {"{{ url_for('doc_system') }}", "/documents/system"}, {"{{ url_for('doc_architecture') }}", "/documents/architecture"},
        {"{{ url_for('doc_team') }}", "/documents/team"}, {"{{ url_for('doc_ai') }}", "/documents/ai"}
    };
    for (const auto& route : route_names) {
        pos = 0;
        while ((pos = base.find(route.first, pos)) != std::string::npos) { base.replace(pos, route.first.size(), route.second); pos += route.second.size(); }
    }
    const std::string token_expr = "{{ setup_token|tojson }}";
    pos = base.find(token_expr);
    if (pos != std::string::npos) base.replace(pos, token_expr.size(), "\"" + (local_listener_ ? setup_token_ : std::string()) + "\"");
    const std::string video_text = "<option value=\"video\">Archivo de vídeo local</option>";
    pos = base.find(video_text);
    if (pos != std::string::npos) base.replace(pos, video_text.size(), "<option value=\"video\">Archivo de vídeo local (no disponible en runtime C++)</option>");
    const std::string model_label = "Archivo local del modelo";
    pos = base.find(model_label);
    if (pos != std::string::npos) base.replace(pos, model_label.size(), "Directorio del modelo ncnn (.param/.bin)");
    const std::string size_help = "En manual, 416 ofrece más detalle que 160; 640 puede tardar más. Ningún tamaño garantiza precisión.";
    pos = base.find(size_help);
    if (pos != std::string::npos) base.replace(pos, size_help.size(), "La entrada se ajusta automáticamente al manifest del modelo seleccionado. La precisión requiere evaluación.");
    const std::string thread_input = "<input id=\"inference_threads\" name=\"inference_threads\" type=\"number\" min=\"1\" max=\"64\" value=\"4\" required>";
    pos = base.find(thread_input);
    if (pos != std::string::npos) {
#ifdef LC_TARGET_RPI4_ARM64
        const std::string thread_default = "<input id=\"inference_threads\" name=\"inference_threads\" type=\"number\" min=\"1\" max=\"64\" value=\"4\" required>";
#else
        const std::string thread_default = "<input id=\"inference_threads\" name=\"inference_threads\" type=\"number\" min=\"1\" max=\"64\" value=\"1\" required>";
#endif
        base.replace(pos, thread_input.size(), thread_default);
    }
    return {200, "text/html; charset=utf-8", base, {}};
}

}  // namespace lc
