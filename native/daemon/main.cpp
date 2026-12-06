#include "detector.hpp"
#include "http_server.hpp"
#include "isa_probe.hpp"
#include "motion_gate.hpp"
#include "runtime.hpp"
#include "v4l2_camera.hpp"

#include <simpleocv.h>
#include <sys/stat.h>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

volatile std::sig_atomic_t g_signal_stop = 0;

void on_stop_signal(int) {
    g_signal_stop = 1;
}

std::string class_set_key(const std::vector<lc::Detection>& detections) {
    std::set<std::string> classes;
    for (const auto& d : detections) {
        classes.insert(d.label);
    }
    std::string out;
    for (const auto& c : classes) {
        if (!out.empty()) out += ',';
        out += c;
    }
    return out;
}

std::string make_detection_event_json(const std::vector<lc::Detection>& detections,
                                      uint64_t frame_seq, const std::string& source) {
    std::set<std::string> classes;
    for (const auto& d : detections) {
        classes.insert(d.label);
    }
    std::ostringstream oss;
    oss << "{\"kind\":\"" << (classes.empty() ? "detection_clear" : "detection") << "\""
        << ",\"frame_sequence\":" << frame_seq
        << ",\"source\":\"" << lc::json_escape(source) << "\""
        << ",\"classes\":[";
    bool first = true;
    for (const auto& c : classes) {
        if (!first) oss << ",";
        first = false;
        oss << "\"" << lc::json_escape(c) << "\"";
    }
    oss << "],\"detections\":[";
    for (size_t i = 0; i < detections.size(); ++i) {
        const auto& d = detections[i];
        if (i > 0) oss << ",";
        oss << "{\"class_id\":" << d.class_id
            << ",\"label\":\"" << lc::json_escape(d.label) << "\""
            << ",\"confidence\":" << d.confidence
            << ",\"xyxy\":[" << d.x1 << "," << d.y1 << "," << d.x2 << "," << d.y2 << "]}";
    }
    oss << "]}";
    return oss.str();
}

void print_usage() {
    std::cerr << "Usage:\n"
              << "  linux_cam_daemon serve --model-dir <dir> [--device /dev/video0 | --synthetic]\n"
              << "      [--synthetic-oscillate N] [--width 320] [--height 240] [--fps 5]\n"
              << "      [--conf 0.5] [--threads N] [--motion-threshold 0] [--heartbeat-sec 5]\n"
              << "      [--jpeg-quality 55] [--host 127.0.0.1] [--port 3001] [--inference-only]\n"
              << "  linux_cam_daemon benchmark --model-dir <dir> [--image <path>] [--runs 10] [--warmup 2] [--threads 1] [--conf 0.5]\n"
              << "  linux_cam_daemon detect-once --model-dir <dir> [--device /dev/video0 | --synthetic] [--width 320] [--height 240] [--fps 5] [--threads 1] [--conf 0.5]\n"
              << "  linux_cam_daemon probe --model-dir <dir> [--threads 1]\n"
              << "  linux_cam_daemon probe-isa [--model-dir <dir>] [--threads 1]\n"
              << "  linux_cam_daemon capture --device /dev/video0 --output <dir> [--width 640] [--height 480] [--count 100] [--interval 1.0]\n";
}

bool next_arg(int& i, int argc, char** argv, std::string& val) {
    if (i + 1 >= argc) {
        return false;
    }
    val = argv[++i];
    return true;
}

int cmd_probe(int argc, char** argv) {
    std::string model_dir;
    int threads = 1;
    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        std::string val;
        if (arg == "--model-dir" && next_arg(i, argc, argv, val)) model_dir = val;
        else if (arg == "--threads" && next_arg(i, argc, argv, val)) threads = std::atoi(val.c_str());
        else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            return 2;
        }
    }
    if (model_dir.empty()) {
        std::cerr << "--model-dir is required\n";
        return 2;
    }
    const lc::ProbeResult res = lc::run_model_probe(model_dir, threads);
    std::cout << res.json << "\n";
    return res.ok ? 0 : 1;
}

int cmd_probe_isa(int argc, char** argv) {
    std::string model_dir;
    int threads = 1;
    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        std::string val;
        if (arg == "--model-dir" && next_arg(i, argc, argv, val)) model_dir = val;
        else if (arg == "--threads" && next_arg(i, argc, argv, val)) threads = std::atoi(val.c_str());
        else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            return 2;
        }
    }
    const lc::ProbeResult res = lc::run_isa_probe(model_dir, threads);
    std::cout << res.json << "\n";
    return res.ok ? 0 : 1;
}

int cmd_benchmark(int argc, char** argv) {
    std::string model_dir;
    std::string image_path;
    int runs = 10;
    int warmup = 2;
    int threads = 1;
    float conf = 0.5f;

    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        std::string val;
        if (arg == "--model-dir" && next_arg(i, argc, argv, val)) model_dir = val;
        else if (arg == "--image" && next_arg(i, argc, argv, val)) image_path = val;
        else if (arg == "--runs" && next_arg(i, argc, argv, val)) runs = std::atoi(val.c_str());
        else if (arg == "--warmup" && next_arg(i, argc, argv, val)) warmup = std::atoi(val.c_str());
        else if (arg == "--threads" && next_arg(i, argc, argv, val)) threads = std::atoi(val.c_str());
        else if (arg == "--conf" && next_arg(i, argc, argv, val)) conf = std::strtof(val.c_str(), nullptr);
        else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            return 2;
        }
    }
    if (model_dir.empty() || runs < 1 || warmup < 0) {
        std::cerr << "--model-dir required, runs >= 1, warmup >= 0\n";
        return 2;
    }

    int img_w = 320;
    int img_h = 240;
    std::vector<uint8_t> frame;
    if (!image_path.empty()) {
        lc::CapturedFrame image;
        std::string image_error;
        if (!lc::load_image_bgr(image_path, image, image_error)) {
            std::cerr << "Failed to load image: " << image_error << "\n";
            return 1;
        }
        img_w = image.width;
        img_h = image.height;
        frame = std::move(image.bgr);
    } else {
        frame.assign(static_cast<size_t>(img_w) * img_h * 3, 0);
    }

    lc::Detector detector;
    std::string err;
    const auto load_t0 = std::chrono::steady_clock::now();
    if (!detector.load(model_dir, threads, err)) {
        std::cerr << "Model load failed: " << err << "\n";
        return 1;
    }
    const double load_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - load_t0).count();

    double first_ms = 0.0;
    std::vector<double> samples, preprocess_samples, network_samples, postprocess_samples;
    samples.reserve(static_cast<size_t>(runs));
    std::vector<lc::Detection> detections;
    lc::InferenceDiagnostics diagnostics;
    const int total = 1 + warmup + runs;
    for (int i = 0; i < total; ++i) {
        const auto t0 = std::chrono::steady_clock::now();
        if (!detector.infer_bgr(frame.data(), img_w, img_h, conf, detections, err, &diagnostics)) {
            std::cerr << "Inference failed: " << err << "\n";
            return 1;
        }
        const double ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - t0).count();
        if (i == 0) {
            first_ms = ms;
        } else if (i > warmup) {
            samples.push_back(ms);
            preprocess_samples.push_back(diagnostics.preprocess_ms);
            network_samples.push_back(diagnostics.network_ms);
            postprocess_samples.push_back(diagnostics.postprocess_ms);
        }
    }

    std::vector<double> sorted = samples;
    std::sort(sorted.begin(), sorted.end());
    const double median_ms = sorted.size() % 2 == 1
        ? sorted[sorted.size() / 2]
        : 0.5 * (sorted[sorted.size() / 2 - 1] + sorted[sorted.size() / 2]);
    const size_t p95_idx = sorted.empty()
        ? 0
        : std::min(sorted.size() - 1,
                   static_cast<size_t>(std::ceil(0.95 * static_cast<double>(sorted.size()))) - 1);
    const double p95_ms = sorted.empty() ? 0.0 : sorted[p95_idx];
    const double mean_ms = std::accumulate(samples.begin(), samples.end(), 0.0) /
                           static_cast<double>(samples.size());
    const double fps = median_ms > 0.0 ? 1000.0 / median_ms : 0.0;
    const long rss_kb = lc::read_rss_kb();
    const auto stage_json = [](std::vector<double> values) {
        const double mean = std::accumulate(values.begin(), values.end(), 0.0) / values.size();
        std::sort(values.begin(), values.end());
        const size_t n = values.size();
        const double median = n % 2 ? values[n/2] : (values[n/2-1]+values[n/2])*0.5;
        std::ostringstream out; out << "{\"mean\":" << mean << ",\"median\":" << median << "}";
        return out.str();
    };

    std::ostringstream oss;
    oss << "{"
        << "\"target\":\"" << lc::Detector::target_name() << "\""
        << ",\"precision\":\"" << detector.manifest().precision << "\""
        << ",\"input_width\":" << detector.manifest().input_width
        << ",\"input_height\":" << detector.manifest().input_height
        << ",\"image_width\":" << img_w
        << ",\"image_height\":" << img_h
        << ",\"input\":\"" << lc::json_escape(image_path.empty() ? "synthetic_black_320x240" : image_path) << "\""
        << ",\"threads\":" << std::max(1, threads)
        << ",\"load_ms\":" << load_ms
        << ",\"first_prediction_ms\":" << first_ms
        << ",\"median_ms\":" << median_ms
        << ",\"p95_ms\":" << p95_ms
        << ",\"mean_ms\":" << mean_ms
        << ",\"inference_fps_from_median\":" << fps
        << ",\"stages_ms\":{\"preprocess\":" << stage_json(preprocess_samples)
        << ",\"network\":" << stage_json(network_samples) << ",\"postprocess\":" << stage_json(postprocess_samples) << "}"
        << ",\"rss_kb\":" << rss_kb
        << ",\"detection_count\":" << detections.size()
        << ",\"confidence_threshold\":" << conf
        << ",\"diagnostics\":{\"anchors\":" << diagnostics.anchors
        << ",\"max_class_score\":{\"knife\":" << diagnostics.max_class_score[0]
        << ",\"pistol\":" << diagnostics.max_class_score[1] << "}"
        << ",\"anchors_above_threshold\":" << diagnostics.anchors_above_threshold << "}"
        << ",\"detections\":[";
    for (size_t i = 0; i < detections.size(); ++i) {
        if (i) oss << ',';
        const auto& detection = detections[i];
        oss << "{\"class_id\":" << detection.class_id
            << ",\"label\":\"" << lc::json_escape(detection.label)
            << "\",\"confidence\":" << detection.confidence
            << ",\"xyxy\":[" << detection.x1 << ',' << detection.y1 << ','
            << detection.x2 << ',' << detection.y2 << "]}";
    }
    oss << "],\"samples_ms\":[";
    for (size_t i = 0; i < samples.size(); ++i) {
        if (i > 0) oss << ",";
        oss << samples[i];
    }
    oss << "]}";
    std::cout << oss.str() << "\n";
    return 0;
}

int cmd_detect_once(int argc, char** argv) {
    std::string model_dir;
    std::string device = "/dev/video0";
    int width = 320;
    int height = 240;
    int fps = 5;
    int threads = 1;
    float conf = 0.5f;
    bool synthetic = false;

    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        std::string val;
        if (arg == "--model-dir" && next_arg(i, argc, argv, val)) model_dir = val;
        else if (arg == "--device" && next_arg(i, argc, argv, val)) device = val;
        else if (arg == "--synthetic") synthetic = true;
        else if (arg == "--width" && next_arg(i, argc, argv, val)) width = std::atoi(val.c_str());
        else if (arg == "--height" && next_arg(i, argc, argv, val)) height = std::atoi(val.c_str());
        else if (arg == "--fps" && next_arg(i, argc, argv, val)) fps = std::atoi(val.c_str());
        else if (arg == "--threads" && next_arg(i, argc, argv, val)) threads = std::atoi(val.c_str());
        else if (arg == "--conf" && next_arg(i, argc, argv, val)) conf = std::strtof(val.c_str(), nullptr);
        else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            return 2;
        }
    }

    if (model_dir.empty() || width < 16 || width > 4096 || height < 16 || height > 4096 ||
        fps < 1 || fps > 60 || threads < 1 || threads > 64 || !std::isfinite(conf) ||
        conf < 0.0f || conf > 1.0f) {
        std::cerr << "Require --model-dir; dimensions 16..4096, fps 1..60, threads 1..64, conf 0..1\n";
        return 2;
    }

    lc::ModelManifest manifest;
    std::string err;
    if (!lc::load_manifest(model_dir, manifest, err)) {
        std::cerr << "Model manifest failed: " << err << "\n";
        return 1;
    }
    if (!manifest.is_yolofastestv2() && (manifest.input_size != 320 || manifest.input_width != 320 ||
        manifest.input_height != 320 || manifest.precision != "fp32")) {
        std::cerr << "detect-once requires the project's 320x320 FP32 export; got "
                  << manifest.input_width << "x" << manifest.input_height << " "
                  << manifest.precision << "\n";
        return 1;
    }

    lc::Detector detector;
    const auto load_start = std::chrono::steady_clock::now();
    if (!detector.load(model_dir, threads, err)) {
        std::cerr << "Model load failed: " << err << "\n";
        return 1;
    }
    const double load_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - load_start).count();

    lc::Camera camera;
    const auto camera_start = std::chrono::steady_clock::now();
    const bool opened = synthetic
        ? camera.open_synthetic(width, height, 0, err)
        : camera.open_device(device, width, height, fps, err);
    const double camera_open_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - camera_start).count();
    if (!opened) {
        std::cerr << "Camera open failed: " << err << "\n";
        return 1;
    }

    lc::CapturedFrame frame;
    const auto capture_start = std::chrono::steady_clock::now();
    if (!camera.read(frame, err)) {
        std::cerr << "Camera capture failed: " << err << "\n";
        return 1;
    }
    const double capture_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - capture_start).count();
    const auto decode_start = std::chrono::steady_clock::now();
    if (!lc::ensure_captured_frame_bgr(frame, err)) {
        std::cerr << "Camera frame decode failed: " << err << "\n";
        return 1;
    }
    const double decode_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - decode_start).count();
    if (frame.bgr.size() != static_cast<size_t>(frame.width) * frame.height * 3) {
        std::cerr << "Camera returned an invalid BGR frame\n";
        return 1;
    }

    std::vector<lc::Detection> detections;
    lc::InferenceDiagnostics diagnostics;
    const auto inference_start = std::chrono::steady_clock::now();
    if (!detector.infer_bgr(frame.bgr.data(), frame.width, frame.height, conf, detections, err, &diagnostics)) {
        std::cerr << "Native inference failed: " << err << "\n";
        return 1;
    }
    const double inference_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - inference_start).count();

    std::ostringstream out;
    out << std::fixed << std::setprecision(4)
        << "{\"ok\":true"
        << ",\"target\":\"" << lc::json_escape(lc::Detector::target_name()) << "\""
        << ",\"source\":\"" << lc::json_escape(synthetic ? "synthetic" : device) << "\""
        << ",\"pixel_format\":\"" << lc::json_escape(camera.pixel_format()) << "\""
        << ",\"model_dir\":\"" << lc::json_escape(model_dir) << "\""
        << ",\"precision\":\"" << lc::json_escape(manifest.precision) << "\""
        << ",\"input_width\":" << manifest.input_width
        << ",\"input_height\":" << manifest.input_height
        << ",\"frame_width\":" << frame.width
        << ",\"frame_height\":" << frame.height
        << ",\"threads\":" << threads
        << ",\"confidence_threshold\":" << conf
        << ",\"camera_open_ms\":" << camera_open_ms
        << ",\"capture_ms\":" << capture_ms
        << ",\"decode_ms\":" << decode_ms
        << ",\"model_load_ms\":" << load_ms
        << ",\"inference_ms\":" << inference_ms
        << ",\"rss_kb\":" << lc::read_rss_kb()
        << ",\"diagnostics\":{\"anchors\":" << diagnostics.anchors
        << ",\"max_class_score\":{\"knife\":" << diagnostics.max_class_score[0]
        << ",\"pistol\":" << diagnostics.max_class_score[1] << "}"
        << ",\"anchors_above_threshold\":" << diagnostics.anchors_above_threshold << "}"
        << ",\"detections\":[";
    for (size_t i = 0; i < detections.size(); ++i) {
        const auto& d = detections[i];
        if (i) out << ",";
        out << "{\"class_id\":" << d.class_id
            << ",\"label\":\"" << lc::json_escape(d.label) << "\""
            << ",\"confidence\":" << d.confidence
            << ",\"xyxy\":[" << d.x1 << "," << d.y1 << "," << d.x2 << "," << d.y2 << "]}";
    }
    out << "]}";
    std::cout << out.str() << "\n";
    return 0;
}

int cmd_capture(int argc, char** argv) {
    std::string device = "/dev/video0";
    std::string output_dir;
    int width = 640;
    int height = 480;
    int count = 100;
    double interval = 1.0;

    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        std::string val;
        if (arg == "--device" && next_arg(i, argc, argv, val)) device = val;
        else if (arg == "--output" && next_arg(i, argc, argv, val)) output_dir = val;
        else if (arg == "--width" && next_arg(i, argc, argv, val)) width = std::atoi(val.c_str());
        else if (arg == "--height" && next_arg(i, argc, argv, val)) height = std::atoi(val.c_str());
        else if (arg == "--count" && next_arg(i, argc, argv, val)) count = std::atoi(val.c_str());
        else if (arg == "--interval" && next_arg(i, argc, argv, val)) interval = std::strtod(val.c_str(), nullptr);
        else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            return 2;
        }
    }
    if (output_dir.empty() || count < 30 || interval < 0.2) {
        std::cerr << "--output required, count >= 30, interval >= 0.2\n";
        return 2;
    }
    if (::mkdir(output_dir.c_str(), 0755) != 0) {
        std::cerr << "Failed to create output directory (must not already exist): " << output_dir << "\n";
        return 1;
    }

    lc::Camera cam;
    std::string err;
    if (!cam.open_device(device, width, height, 10, err)) {
        std::cerr << err << "\n";
        return 1;
    }

    int saved = 0;
    auto last_save = std::chrono::steady_clock::now() - std::chrono::seconds(60);
    lc::CapturedFrame frame;
    std::vector<uint8_t> rgb_scratch;
    std::vector<uint8_t> jpg_scratch;

    while (saved < count && !g_signal_stop) {
        if (!cam.read(frame, err)) {
            std::cerr << "Capture failed: " << err << "\n";
            return 1;
        }
        const auto now = std::chrono::steady_clock::now();
        const double dt = std::chrono::duration<double>(now - last_save).count();
        if (dt < interval) {
            continue;
        }
        char filename[512];
        std::snprintf(filename, sizeof(filename), "%s/scene-%05d.jpg", output_dir.c_str(), saved);
        const std::vector<uint8_t>* to_write = nullptr;
        // Keep a camera-provided MJPEG payload byte-for-byte. Only BGR sources
        // need a JPEG encode for the calibration-image file.
        if (frame.has_mjpeg && !frame.raw_mjpeg.empty()) {
            to_write = &frame.raw_mjpeg;
        } else {
            if (!lc::encode_bgr_jpeg(frame.bgr.data(), frame.width, frame.height, 90, rgb_scratch, jpg_scratch)) {
                std::cerr << "JPEG encode failed\n";
                return 1;
            }
            to_write = &jpg_scratch;
        }
        std::ofstream ofs(filename, std::ios::binary);
        if (!ofs.is_open()) {
            std::cerr << "Failed writing " << filename << "\n";
            return 1;
        }
        ofs.write(reinterpret_cast<const char*>(to_write->data()),
                  static_cast<std::streamsize>(to_write->size()));
        ofs.close();
        ++saved;
        last_save = now;
        std::cerr << "Captured " << saved << "/" << count << " (" << cam.pixel_format() << ")\n";
    }

    std::cout << "{\"saved\":" << saved << ",\"directory\":\"" << lc::json_escape(output_dir)
              << "\",\"format\":\"" << lc::json_escape(cam.pixel_format()) << "\"}\n";
    return 0;
}

int cmd_serve(int argc, char** argv) {
    std::string model_dir;
    std::string device = "/dev/video0";
    std::string root_dir = std::filesystem::current_path().string();
    std::string state_dir;
    std::string host = "127.0.0.1";
    std::string username = std::getenv("DASHBOARD_USERNAME") ? std::getenv("DASHBOARD_USERNAME") : "";
    std::string password = std::getenv("DASHBOARD_PASSWORD") ? std::getenv("DASHBOARD_PASSWORD") : "";
    bool synthetic = false;
    int synthetic_oscillate = 0;
    bool inference_only = false;
    int port = 3001;
    int threads = 0;
    bool threads_set = false;
    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        std::string value;
        if (arg == "--model-dir" && next_arg(i, argc, argv, value)) model_dir = value;
        else if (arg == "--root" && next_arg(i, argc, argv, value)) root_dir = value;
        else if (arg == "--state-dir" && next_arg(i, argc, argv, value)) state_dir = value;
        else if (arg == "--device" && next_arg(i, argc, argv, value)) device = value;
        else if (arg == "--host" && next_arg(i, argc, argv, value)) host = value;
        else if (arg == "--port" && next_arg(i, argc, argv, value)) port = std::atoi(value.c_str());
        else if (arg == "--threads" && next_arg(i, argc, argv, value)) {
            threads = std::atoi(value.c_str());
            threads_set = true;
        }
        else if (arg == "--synthetic") synthetic = true;
        else if (arg == "--inference-only") inference_only = true;
        else if (arg == "--synthetic-oscillate" && next_arg(i, argc, argv, value)) synthetic_oscillate = std::atoi(value.c_str());
        else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            return 2;
        }
    }
    if (port < 1 || port > 65535) {
        std::cerr << "--port must be between 1 and 65535\n";
        return 2;
    }
    if (threads_set && (threads < 1 || threads > 64)) {
        std::cerr << "--threads must be between 1 and 64\n";
        return 2;
    }
    if (model_dir.empty()) model_dir = (std::filesystem::path(root_dir) / "models/best_map_ncnn_320x256").string();
    if (state_dir.empty()) {
        const char* override_dir = std::getenv("APP_STATE_DIR");
        state_dir = override_dir ? override_dir : (std::filesystem::path(root_dir) / ".runtime").string();
    }

    lc::SharedState state;
    lc::RuntimeController runtime(state, root_dir, state_dir, host, username, password,
                                  model_dir, synthetic, synthetic_oscillate, inference_only, threads);
    std::string error;
    if (!runtime.initialize(error)) {
        std::cerr << "Runtime initialization failed: " << error << "\n";
        return 1;
    }
    lc::HttpServer server(runtime);
    if (!server.start(host, port, error)) {
        std::cerr << "Failed to bind HTTP server: " << error << "\n";
        runtime.stop();
        return 1;
    }
    std::cerr << "linux_cam_daemon listening on http://" << host << ':' << port
              << " (" << lc::Detector::target_name() << ", setup="
              << (runtime.configured() ? "configured" : "bring-up") << ")\n";
    while (!g_signal_stop && !state.stop.load()) std::this_thread::sleep_for(std::chrono::milliseconds(200));
    server.stop();
    runtime.stop();
    return 0;
}
}  // namespace

int main(int argc, char** argv) {
    std::signal(SIGINT, on_stop_signal);
    std::signal(SIGTERM, on_stop_signal);

    if (argc < 2) {
        print_usage();
        return 2;
    }
    const std::string cmd = argv[1];
    if (cmd == "serve") return cmd_serve(argc, argv);
    if (cmd == "benchmark") return cmd_benchmark(argc, argv);
    if (cmd == "detect-once") return cmd_detect_once(argc, argv);
    if (cmd == "probe") return cmd_probe(argc, argv);
    if (cmd == "probe-isa") return cmd_probe_isa(argc, argv);
    if (cmd == "capture") return cmd_capture(argc, argv);

    print_usage();
    return 2;
}
