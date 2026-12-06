#pragma once

#include "detector.hpp"
#include "cpu_monitor.hpp"
#include "tracker.hpp"
#include "v4l2_camera.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace lc {

struct SharedState;

struct HttpRequest {
    std::string method;
    std::string target;
    std::string path;
    std::string query;
    std::string body;
    std::string peer_ip;
    std::map<std::string, std::string> headers;
};

struct HttpResponse {
    int status = 200;
    std::string content_type = "application/json; charset=utf-8";
    std::string body;
    std::string extra_headers;
};

struct RuntimeSettings {
    std::string source_kind = "camera";
    std::string source = "/dev/video0";
    std::string model_path = "models/best_map_ncnn_320";
    double confidence = 0.5;
    int image_size = 320;
    int width = 320;
    int height = 240;
    int fps = 5;
    int output_fps = 15;
    int video_delay_ms = 1500;
    int inference_fps = 5;
    int jpeg_quality = 55;
    bool loop_video = false;
    int inference_threads = 1;
    std::string detection_mode = "manual";
    bool draw_boxes = true;
    std::string stream_mode = "continuous";

    bool analysed_stream() const { return detection_mode == "continuous" && stream_mode == "inference"; }
};

class RuntimeController {
public:
    RuntimeController(SharedState& state, std::string root_dir, std::string state_dir,
                      std::string host, std::string username, std::string password,
                      std::string model_dir, bool synthetic = false, int synthetic_oscillate = 0,
                      bool inference_only = false, int default_threads = 0);
    ~RuntimeController();

    // Load persisted settings and start camera workers only when bring-up is complete.
    bool initialize(std::string& error);
    // Retained entry-point name; delegates to initialize().
    bool start(std::string& error);
    // Stop and join workers before releasing the controller's runtime resources.
    void stop();
    // Enforce listener/peer policy before any request reaches the route handler.
    HttpResponse authorize(const HttpRequest& request) const;
    // Dispatch an already-authorized HTTP request to its runtime operation.
    HttpResponse handle(const HttpRequest& request);

    bool local_listener() const { return local_listener_; }
    bool shutting_down() const { return shutdown_.load(); }
    bool configured() const;
    bool stream_available() const;
    SharedState& shared_state() { return state_; }
    const std::string& setup_token() const { return setup_token_; }
    const std::string& root_dir() const { return root_dir_; }
    const RuntimeSettings& settings() const { return settings_; }

private:
    bool load_config(std::string& error);
    bool save_config(bool configured, const RuntimeSettings& settings, std::string& error);
    bool start_worker(std::string& error);
    void stop_worker();
    // Own the V4L2 source and publish a one-frame latest snapshot for consumers.
    void capture_loop(uint64_t generation);
    // Analyze selected snapshots separately so slow inference does not stall capture.
    void inference_loop(uint64_t generation);
    // Validate the submitted model/source, persist settings, then start workers.
    HttpResponse configure(const HttpRequest& request);
    // Stop workers and return persistent/runtime state to the bring-up defaults.
    HttpResponse factory_reset(const HttpRequest& request);
    // Open and sample a temporary source without saving it as the active camera.
    HttpResponse camera_test(const HttpRequest& request);
    // Queue asynchronous analysis of an immutable latest-frame snapshot.
    HttpResponse detect(const HttpRequest& request);
    HttpResponse cameras() const;
    HttpResponse document(const HttpRequest& request) const;
    HttpResponse diagram(const HttpRequest& request) const;
    HttpResponse verification_view(const HttpRequest& request) const;
    HttpResponse static_asset(const HttpRequest& request) const;
    HttpResponse dashboard(bool project) const;
    HttpResponse inference_view() const;
    HttpResponse status() const;
    HttpResponse detection_result(const HttpRequest& request) const;
    std::string status_json() const;
    std::string settings_json() const;
    std::string manual_json() const;
    std::string instrumentation_json();
    std::string source_device(const RuntimeSettings& settings) const;
    bool validate_settings(const RuntimeSettings& settings, std::string& error) const;
    bool start_manual_job(std::string& error);
    void manual_job(uint64_t generation, std::string id, CapturedFrame frame,
                    uint64_t frame_sequence, std::string captured_at);
    void add_event(const std::string& kind, const std::string& message,
                   const std::string& payload_fields = "");
    std::string absolute_from_root(const std::string& path) const;

    SharedState& state_;
    std::string root_dir_;
    std::string state_dir_;
    std::string config_path_;
    std::string host_;
    std::string username_;
    std::string password_;
    std::string model_dir_;
    std::string setup_token_;
    std::string runtime_id_;
    bool local_listener_ = true;
    bool synthetic_ = false;
    bool inference_only_ = false;
    int synthetic_oscillate_ = 0;
    bool configured_ = false;
    bool initialized_ = false;
    std::atomic<bool> shutdown_{false};
    RuntimeSettings defaults_;
    RuntimeSettings settings_;

    // Lifecycle/configuration operations serialize here before stopping workers.
    // Workers own a settings snapshot; changes become visible after restart.
    mutable std::mutex operation_mutex_;
    std::mutex worker_mutex_;
    // frame_mutex_: latest_frame_ and its capture metadata form one atomic slot.
    // Copy under this lock, then release it before decode/inference/encoding.
    std::mutex frame_mutex_;
    std::condition_variable inference_cv_;
    // Serialize model loading/manual/continuous use of the shared detector.
    std::mutex detector_mutex_;
    // Capture queries historical tracks while inference appends new snapshots.
    std::mutex tracker_mutex_;
    BoxTracker tracker_;
    // Sampling advances CPU/network baselines, so concurrent HTTP readers serialize.
    std::mutex instrumentation_mutex_;
    CpuMonitor cpu_monitor_;
    std::thread worker_thread_;
    std::thread inference_thread_;
    std::thread manual_thread_;
    std::atomic<bool> worker_stop_{false};
    std::atomic<bool> capture_finished_{false};
    std::atomic<uint64_t> generation_{0};
    std::unique_ptr<Detector> detector_;
    CapturedFrame latest_frame_;
    std::chrono::steady_clock::time_point latest_frame_time_{};
    uint64_t latest_frame_sequence_ = 0;
    std::string latest_frame_at_;
    std::string last_camera_test_json_ = "null";
    std::chrono::steady_clock::time_point last_camera_test_time_{};
    bool camera_test_active_ = false;

    uint64_t previous_cpu_ticks_ = 0;
    std::chrono::steady_clock::time_point previous_cpu_sample_{};
    uint64_t previous_network_rx_ = 0;
    uint64_t previous_network_tx_ = 0;
};

}  // namespace lc
