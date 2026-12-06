#pragma once

#include <chrono>
#include <string>

namespace lc {

// Samples Linux system CPU counters and this process's per-thread CPU time.
// Percentages are normalized to one logical CPU; a multithreaded process can
// therefore exceed 100%. A thread's last_cpu is descriptive only: thread CPU
// time is not attributed to that CPU because Linux may migrate it.
class CpuMonitor {
public:
    using Clock = std::chrono::steady_clock;

    explicit CpuMonitor(std::string proc_root = "/proc");
    // Advances the baseline on each call. First/new/reset counters yield null.
    // Caller serializes access; runtime uses instrumentation_mutex_.
    std::string snapshot_json();

private:
    std::string proc_root_;
    Clock::time_point previous_sample_{};
    std::string previous_system_;
    std::string previous_threads_;
};

} // namespace lc
