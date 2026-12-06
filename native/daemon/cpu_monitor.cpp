#include "cpu_monitor.hpp"

#include <dirent.h>
#include <unistd.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace lc {
namespace {
struct CpuTicks { std::string name; uint64_t idle = 0, total = 0, iowait = 0; };
struct ThreadTicks { int tid = 0, last_cpu = -1; std::string name; uint64_t ticks = 0; };

// cpuN rows describe the whole system, including other processes. iowait is
// reported separately and excluded from busy time along with idle.
std::vector<CpuTicks> read_system(const std::string& root) {
    std::ifstream input(root + "/stat");
    std::vector<CpuTicks> cpus;
    std::string line;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        CpuTicks cpu;
        row >> cpu.name;
        if (cpu.name.size() < 4 || cpu.name.compare(0, 3, "cpu") != 0 || cpu.name[3] < '0' || cpu.name[3] > '9') continue;
        uint64_t value = 0, idle = 0, iowait = 0;
        size_t column = 0;
        while (row >> value) {
            // user,nice,system,idle,iowait,irq,softirq,steal. Guest fields
            // are already included in user/nice and must not be counted twice.
            if (column == 3) idle = value;
            if (column == 4) iowait = value;
            if (column < 8) cpu.total += value;
            ++column;
        }
        if (column >= 4) { cpu.idle = idle + iowait; cpu.iowait = iowait; cpus.push_back(cpu); }
    }
    return cpus;
}

bool parse_thread(const std::string& path, int tid, ThreadTicks& out) {
    std::ifstream input(path);
    std::string line;
    if (!std::getline(input, line)) return false;
    const size_t close = line.rfind(')');
    if (close == std::string::npos || close + 2 >= line.size()) return false;
    out.tid = tid;
    out.name = line.substr(line.find('(') + 1, close - line.find('(') - 1);
    std::istringstream fields(line.substr(close + 2));
    // Remaining fields begin at stat field 3: state, ppid, ... utime(14),
    // stime(15), ... processor(39). Parsing by index tolerates spaces in comm.
    std::string token;
    uint64_t utime = 0, stime = 0;
    int processor = -1;
    for (int field = 3; fields >> token; ++field) {
        try {
            if (field == 14) utime = std::stoull(token);
            else if (field == 15) stime = std::stoull(token);
            else if (field == 39) processor = std::stoi(token);
        } catch (...) { return false; }
    }
    out.ticks = utime + stime;
    out.last_cpu = processor;
    return true;
}

// Threads may exit while /proc is read; skip those entries and treat new TIDs
// as unmeasured until a later sample provides a delta.
std::map<int, ThreadTicks> read_threads(const std::string& root) {
    std::map<int, ThreadTicks> threads;
    DIR* dir = ::opendir((root + "/self/task").c_str());
    if (!dir) return threads;
    while (dirent* entry = ::readdir(dir)) {
        char* end = nullptr;
        const long tid = std::strtol(entry->d_name, &end, 10);
        if (!end || *end || tid <= 0 || tid > 2147483647L) continue;
        ThreadTicks thread;
        if (parse_thread(root + "/self/task/" + entry->d_name + "/stat", static_cast<int>(tid), thread))
            threads.emplace(thread.tid, std::move(thread));
    }
    ::closedir(dir);
    return threads;
}

std::string escape_json(const std::string& value) {
    std::string out;
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') { out.push_back('\\'); out.push_back(static_cast<char>(c)); }
        else if (c >= 0x20) out.push_back(static_cast<char>(c));
    }
    return out;
}

double percent(uint64_t used, uint64_t total) {
    return total ? std::clamp(100.0 * static_cast<double>(used) / static_cast<double>(total), 0.0, 100.0) : 0.0;
}
}

CpuMonitor::CpuMonitor(std::string proc_root) : proc_root_(std::move(proc_root)) {}

std::string CpuMonitor::snapshot_json() {
    const auto now = Clock::now();
    const double elapsed = previous_sample_.time_since_epoch().count()
        ? std::chrono::duration<double>(now - previous_sample_).count() : 0.0;
    const auto system = read_system(proc_root_);
    const auto threads = read_threads(proc_root_);
    const long hz = ::sysconf(_SC_CLK_TCK);

    std::map<std::string, CpuTicks> old_system;
    std::istringstream old_lines(previous_system_);
    CpuTicks old_cpu;
    while (old_lines >> old_cpu.name >> old_cpu.idle >> old_cpu.total >> old_cpu.iowait)
        old_system[old_cpu.name] = old_cpu;
    std::ostringstream current_system;
    std::ostringstream cpu_json;
    cpu_json << '[';
    bool first = true;
    for (const auto& cpu : system) {
        if (!first) cpu_json << ',';
        first = false;
        const auto old = old_system.find(cpu.name);
        double usage = -1.0, iowait = -1.0;
        if (old != old_system.end() && cpu.total >= old->second.total && cpu.idle >= old->second.idle) {
            const uint64_t total_delta = cpu.total - old->second.total;
            const uint64_t idle_delta = cpu.idle - old->second.idle;
            const uint64_t non_idle = total_delta > idle_delta ? total_delta - idle_delta : 0;
            usage = percent(non_idle, total_delta);
            if (cpu.iowait >= old->second.iowait)
                iowait = percent(cpu.iowait - old->second.iowait, total_delta);
        }
        const int index = cpu.name == "cpu" ? -1 : std::atoi(cpu.name.c_str() + 3);
        cpu_json << "{\"cpu\":" << index << ",\"system_usage_percent\":";
        if (usage < 0) cpu_json << "null"; else cpu_json << usage;
        cpu_json << ",\"iowait_percent\":";
        if (iowait < 0) cpu_json << "null"; else cpu_json << iowait;
        cpu_json << '}';
        current_system << cpu.name << ' ' << cpu.idle << ' ' << cpu.total << ' ' << cpu.iowait << '\n';
    }
    cpu_json << ']';

    std::map<int, ThreadTicks> old_threads;
    std::istringstream old_thread_lines(previous_threads_);
    ThreadTicks old_thread;
    while (old_thread_lines >> old_thread.tid >> old_thread.ticks >> old_thread.last_cpu >> std::quoted(old_thread.name))
        old_threads[old_thread.tid] = old_thread;
    std::ostringstream current_threads;
    std::ostringstream thread_json;
    thread_json << '[';
    first = true;
    for (const auto& item : threads) {
        const auto& thread = item.second;
        if (!first) thread_json << ',';
        first = false;
        double cpu_percent = -1.0;
        const auto old = old_threads.find(thread.tid);
        if (hz > 0 && elapsed > 0 && old != old_threads.end() && thread.ticks >= old->second.ticks)
            cpu_percent = std::max(0.0, 100.0 * static_cast<double>(thread.ticks - old->second.ticks) / hz / elapsed);
        thread_json << "{\"tid\":" << thread.tid << ",\"name\":\"" << escape_json(thread.name)
                    << "\",\"cpu_percent_one_core\":";
        if (cpu_percent < 0) thread_json << "null"; else thread_json << std::min(100.0, cpu_percent);
        thread_json << ",\"last_cpu\":" << thread.last_cpu << '}';
        current_threads << thread.tid << ' ' << thread.ticks << ' ' << thread.last_cpu << ' ' << std::quoted(thread.name) << '\n';
    }
    thread_json << ']';

    previous_sample_ = now;
    previous_system_ = current_system.str();
    previous_threads_ = current_threads.str();
    std::ostringstream out;
    out << "{\"cores\":" << cpu_json.str() << ",\"threads\":" << thread_json.str()
        << ",\"sample_interval_seconds\":" << elapsed << "}";
    return out.str();
}

} // namespace lc
