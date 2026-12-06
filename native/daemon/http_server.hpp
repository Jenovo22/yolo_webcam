#pragma once

#include "detector.hpp"
#include "runtime.hpp"

#include <atomic>
#include <cstddef>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace lc {

struct EventItem {
    uint64_t seq = 0;
    std::string id;
    std::string kind;
    std::string time;
    std::string data_json;
};

struct SharedState {
    std::mutex mu;
    std::condition_variable frame_cv;
    std::condition_variable event_cv;
    std::atomic<bool> stop{false};
    std::atomic<int> mjpeg_clients{0};

    std::string state = "starting";
    std::string last_error;
    std::string runtime_id;
    std::string source_status = "offline";
    std::string last_frame_at;
    std::string inference_captured_at;
    std::string inference_status = "idle";
    std::string detection_mode = "manual";
    std::string source_kind = "camera";
    std::string source_value = "/dev/video0";
    bool configured = false;
    bool worker_alive = false;
    std::string backend_target;
    std::string backend_precision;
    std::string model_metadata_json;
    std::string model_warning;
    bool model_loaded = false;
    int calibration_image_count = 0;
    int quantized_convolutions = 0;
    int total_convolutions = 0;
    int input_width = 0;
    int input_height = 0;
    int dim_width = 0;
    int dim_height = 0;
    std::string source_desc;

    double fps = 0.0;
    double display_fps = 0.0;
    uint64_t frames_published = 0;
    uint64_t jpeg_encodes = 0;
    std::string stream_captured_at;
    double inference_fps = 0.0;
    double processing_ms = 0.0;
    double inference_latency_ms = 0.0;
    double latency_ms = 0.0;
    double process_cpu_percent_one_core = 0.0;
    uint64_t frames_processed = 0;
    uint64_t frames_captured = 0;
    uint64_t frames_inferred = 0;
    uint64_t frames_skipped_motion = 0;
    long rss_kb = 0;
    int video_delay_target_ms = 0;
    double video_delay_actual_ms = 0.0;
    size_t video_buffered_frames = 0;
    uint64_t video_frames_dropped = 0;
    uint64_t active_tracks = 0;
    uint64_t predicted_boxes = 0;
    uint64_t frames_with_tracks = 0;

    std::vector<uint8_t> jpeg;
    uint64_t frame_seq = 0;
    uint64_t inference_frame_seq = 0;
    std::vector<Detection> detections;
    std::string manual_state = "idle";
    std::string manual_id;
    std::string manual_error;
    std::string manual_captured_at;
    std::string manual_completed_at;
    std::vector<Detection> manual_detections;
    std::vector<uint8_t> manual_result_jpeg;
    double manual_inference_ms = 0.0;
    double manual_total_ms = 0.0;
    double manual_model_load_ms = 0.0;
    uint64_t manual_capture_sequence = 0;
    bool manual_busy = false;

    std::string epoch;
    uint64_t event_seq = 0;
    std::deque<EventItem> events;

    void push_event(const std::string& kind, const std::string& data_json);
    std::string status_json();
};

class HttpServer {
public:
    explicit HttpServer(RuntimeController& runtime);
    ~HttpServer();

    HttpServer(const HttpServer&) = delete;
    HttpServer& operator=(const HttpServer&) = delete;

    bool start(const std::string& host, int port, std::string& err);
    void stop();
    SharedState& shared_state() { return state_; }

private:
    void accept_loop();
    void handle_client(int client_fd, const std::string& peer_ip);
    void handle_mjpeg(int client_fd);
    void handle_sse(int client_fd, const std::string& last_event_id);

    RuntimeController& runtime_;
    SharedState& state_;
    int listen_fd_ = -1;
    std::thread accept_thread_;
    std::atomic<int> active_clients_{0};
};

}  // namespace lc
