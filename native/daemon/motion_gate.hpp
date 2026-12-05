#pragma once

#include <chrono>
#include <cmath>
#include <cstdint>
#include <vector>

namespace lc {

class MotionGate {
public:
    static constexpr int kGridW = 80;
    static constexpr int kGridH = 60;

    MotionGate(double threshold, double heartbeat_sec)
        : threshold_(threshold), heartbeat_sec_(heartbeat_sec) {}

    bool should_infer(const uint8_t* bgr, int width, int height,
                      std::chrono::steady_clock::time_point now, double* out_mad = nullptr) {
        if (threshold_ <= 0.0 || !bgr || width <= 0 || height <= 0) {
            if (out_mad) {
                *out_mad = 0.0;
            }
            return true;
        }

        curr_.resize(static_cast<size_t>(kGridW) * kGridH);
        for (int gy = 0; gy < kGridH; ++gy) {
            const int sy = (gy * height) / kGridH;
            const uint8_t* row = bgr + static_cast<size_t>(sy) * width * 3;
            uint8_t* dst = curr_.data() + static_cast<size_t>(gy) * kGridW;
            for (int gx = 0; gx < kGridW; ++gx) {
                const int sx = (gx * width) / kGridW;
                const uint8_t* px = row + static_cast<size_t>(sx) * 3;
                dst[gx] = static_cast<uint8_t>((px[0] + (2 * px[1]) + px[2]) >> 2);
            }
        }

        if (!has_prev_) {
            prev_.swap(curr_);
            has_prev_ = true;
            last_infer_ = now;
            if (out_mad) {
                *out_mad = 255.0;
            }
            return true;
        }

        uint64_t diff_sum = 0;
        const size_t n = curr_.size();
        for (size_t i = 0; i < n; ++i) {
            const int d = static_cast<int>(curr_[i]) - static_cast<int>(prev_[i]);
            diff_sum += static_cast<uint64_t>(d < 0 ? -d : d);
        }
        const double mad = static_cast<double>(diff_sum) / static_cast<double>(n);
        if (out_mad) {
            *out_mad = mad;
        }

        const double elapsed = std::chrono::duration<double>(now - last_infer_).count();
        if (mad >= threshold_ || (heartbeat_sec_ > 0.0 && elapsed >= heartbeat_sec_)) {
            prev_.swap(curr_);
            last_infer_ = now;
            return true;
        }
        return false;
    }

private:
    double threshold_ = 0.0;
    double heartbeat_sec_ = 5.0;
    bool has_prev_ = false;
    std::vector<uint8_t> prev_;
    std::vector<uint8_t> curr_;
    std::chrono::steady_clock::time_point last_infer_{};
};

}  // namespace lc
