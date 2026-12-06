#pragma once

#include "detector.hpp"

#include <chrono>
#include <cstdint>
#include <vector>

namespace lc {

// Lightweight class-aware box tracker. It associates detector results using
// predicted IoU/center distance and extrapolates boxes with a smoothed velocity.
// It deliberately performs no image inference or feature extraction.
class BoxTracker {
public:
    using Clock = std::chrono::steady_clock;

    void reset();
    void update(const std::vector<Detection>& detections, uint64_t frame_sequence,
                Clock::time_point captured_at);
    std::vector<Detection> boxes_at(uint64_t frame_sequence, Clock::time_point captured_at,
                                    int frame_width, int frame_height) const;
    size_t active_count(Clock::time_point captured_at) const;

private:
    struct Track {
        Detection detection;
        uint64_t id = 0;
        uint64_t frame_sequence = 0;
        Clock::time_point captured_at{};
        float velocity_x = 0.0f;
        float velocity_y = 0.0f;
        float velocity_width = 0.0f;
        float velocity_height = 0.0f;
        bool velocity_valid = false;
    };

    static Detection predict(const Track& track, uint64_t frame_sequence,
                             Clock::time_point captured_at, int frame_width,
                             int frame_height);
    std::vector<Track> tracks_;
    uint64_t next_id_ = 1;
    uint64_t last_update_sequence_ = 0;
};

}  // namespace lc
