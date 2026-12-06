#include "../daemon/cpu_monitor.hpp"

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

int main() {
    try {
        lc::CpuMonitor monitor;
        const std::string first = monitor.snapshot_json();
        if (first.find("\"cores\":[") == std::string::npos ||
            first.find("\"threads\":[") == std::string::npos)
            throw std::runtime_error("CPU snapshot must include core and thread arrays");
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
        const std::string second = monitor.snapshot_json();
        if (second.find("\"cpu\":0") == std::string::npos)
            throw std::runtime_error("CPU snapshot must identify logical CPU indices");
        if (second.find("\"cpu_percent_one_core\":") == std::string::npos ||
            second.find("\"last_cpu\":") == std::string::npos)
            throw std::runtime_error("thread snapshot must include utilization and last observed CPU");
        if (second.find("\"system_usage_percent\":null") != std::string::npos)
            throw std::runtime_error("second sample should have a usable system delta");
        std::cout << "cpu monitor passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
