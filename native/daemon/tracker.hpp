#pragma once

#include "detector.hpp"

#include <chrono>
#include <cstdint>
#include <deque>
#include <vector>

namespace lc {

// Box-only temporal filter for display. Raw detector results and alerts remain
// independent. The caller serializes access (RuntimeController::tracker_mutex_).
class BoxTracker {
public:
    using Clock = std::chrono::steady_clock;

    // Change the confirmation/lifetime policy and discard previous identities.
    void configure(int confirmation_hits = 2, int max_age_ms = 1200);
    void reset();
    // Accept monotonically increasing source-frame sequences. All timestamps
    // refer to capture on the same steady clock, never inference completion.
    void update(const std::vector<Detection>& detections, uint64_t sequence,
                Clock::time_point captured_at);
    // Query historical state for the frame being shown, then extrapolate and
    // clip confirmed tracks. A future detection is never applied backwards.
    std::vector<Detection> boxes_at(uint64_t sequence, Clock::time_point captured_at,
                                    int width, int height) const;
    size_t active_count(Clock::time_point captured_at) const;

private:
    struct Track {
        Detection box;
        uint64_t id = 0, sequence = 0;
        Clock::time_point seen{}, state_time{};
        float vx = 0, vy = 0;  // Pixels per second on the source image.
        int hits = 1;
        bool confirmed = false;
    };
    struct Snapshot { Clock::time_point time{}; std::vector<Track> tracks; };
    static Detection predict(const Track&, uint64_t, Clock::time_point, int, int);
    std::vector<Track> tracks_;
    std::deque<Snapshot> history_;
    uint64_t next_id_ = 1, last_sequence_ = 0;
    int confirmation_hits_ = 2, max_age_ms_ = 1200;
};

}  // namespace lc
