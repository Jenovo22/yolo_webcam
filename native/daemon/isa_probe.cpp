#include "isa_probe.hpp"
#include "detector.hpp"

#include <sys/resource.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <vector>

namespace lc {

namespace {

std::string read_proc_file(const std::string& path, size_t limit = 8192) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) {
        return {};
    }
    std::string out(limit, '\0');
    ifs.read(&out[0], static_cast<std::streamsize>(limit));
    out.resize(static_cast<size_t>(ifs.gcount()));
    for (char& ch : out) {
        if (ch == '\0') {
            ch = '\n';
        }
    }
    return out;
}

std::string signal_name(int sig) {
    if (sig == SIGILL) return "SIGILL";
    if (sig == SIGSEGV) return "SIGSEGV";
    if (sig == SIGABRT) return "SIGABRT";
    if (sig == SIGFPE) return "SIGFPE";
    if (sig == SIGBUS) return "SIGBUS";
    if (sig == SIGALRM) return "SIGALRM";
    return "signal_" + std::to_string(sig);
}

struct ChildStatus {
    bool ok = false;
    int exit_code = -1;
    std::string signal;
    std::string payload;
    double elapsed_ms = 0.0;
};

template <typename Fn>
ChildStatus run_forked_test(Fn&& fn, unsigned timeout_sec = 15) {
    ChildStatus st;
    int pipefd[2] = {-1, -1};
    if (::pipe(pipefd) != 0) {
        st.payload = "pipe failed";
        return st;
    }

    const auto started = std::chrono::steady_clock::now();
    const pid_t pid = ::fork();
    if (pid < 0) {
        ::close(pipefd[0]);
        ::close(pipefd[1]);
        st.payload = "fork failed";
        return st;
    }

    if (pid == 0) {
        ::close(pipefd[0]);
        struct rlimit rl {0, 0};
        ::setrlimit(RLIMIT_CORE, &rl);
        ::alarm(timeout_sec);
        std::string msg;
        const bool ok = fn(msg);
        if (!msg.empty()) {
            const ssize_t ignored = ::write(pipefd[1], msg.data(), msg.size());
            (void)ignored;
        }
        ::close(pipefd[1]);
        ::_exit(ok ? 0 : 2);
    }

    ::close(pipefd[1]);
    char buf[4096];
    ssize_t n = 0;
    while ((n = ::read(pipefd[0], buf, sizeof(buf))) > 0) {
        st.payload.append(buf, static_cast<size_t>(n));
    }
    ::close(pipefd[0]);

    int status = 0;
    ::waitpid(pid, &status, 0);
    st.elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - started).count();

    if (WIFSIGNALED(status)) {
        st.signal = signal_name(WTERMSIG(status));
        st.ok = false;
    } else if (WIFEXITED(status)) {
        st.exit_code = WEXITSTATUS(status);
        st.ok = (st.exit_code == 0);
    }
    return st;
}

ChildStatus probe_baseline_op() {
    return run_forked_test([](std::string& msg) {
        volatile double acc = 1.25;
        for (int i = 1; i <= 1000; ++i) {
            acc += 0.5 / static_cast<double>(i);
        }
        msg = acc > 0.0 ? "ok" : "bad";
        return acc > 0.0;
    });
}

#if defined(__riscv)
ChildStatus probe_zfh_op() {
    return run_forked_test([](std::string& msg) {
        // Verified with Xuantie objdump: fmv.h.x ft0, zero; fadd.h ft0, ft0, ft0
        asm volatile(
            ".word 0xf4000053\n"
            ".word 0x04007053\n"
            :
            :
            : "ft0", "memory");
        msg = "ok";
        return true;
    });
}

ChildStatus probe_xtheadc_op() {
    return run_forked_test([](std::string& msg) {
        // Verified with Xuantie objdump: th.addsl t0, zero, zero, 1
        asm volatile(
            ".word 0x0200128b\n"
            :
            :
            : "t0", "memory");
        msg = "ok";
        return true;
    });
}

ChildStatus probe_xtheadvector_op() {
    return run_forked_test([](std::string& msg) {
        // Verified with Xuantie objdump: li a0, 4; th.vsetvli a0, a0, e32, m1, d1; th.vmv.v.i v0, 0
        asm volatile(
            "li a0, 4\n"
            ".word 0x00857557\n"
            ".word 0x5e003057\n"
            :
            :
            : "a0", "memory");
        msg = "ok";
        return true;
    });
}
#endif

std::string child_status_json(const ChildStatus& st) {
    std::ostringstream oss;
    oss << "{\"ok\":" << (st.ok ? "true" : "false")
        << ",\"exit_code\":" << st.exit_code
        << ",\"signal\":" << (st.signal.empty() ? "null" : ("\"" + st.signal + "\""))
        << ",\"elapsed_ms\":" << st.elapsed_ms
        << ",\"detail\":\"" << json_escape(st.payload) << "\"}";
    return oss.str();
}

}  // namespace

long read_rss_kb() {
    std::ifstream ifs("/proc/self/status");
    std::string line;
    while (std::getline(ifs, line)) {
        if (line.rfind("VmRSS:", 0) == 0) {
            long kb = 0;
            if (std::sscanf(line.c_str(), "VmRSS:%ld", &kb) == 1) {
                return kb;
            }
        }
    }
    return 0;
}

std::string json_escape(const std::string& input) {
    std::string out;
    out.reserve(input.size() + 8);
    for (unsigned char c : input) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    return out;
}

ProbeResult run_model_probe(const std::string& model_dir, int threads) {
    ChildStatus st = run_forked_test([&](std::string& msg) {
        Detector det;
        std::string err;
        if (!det.load(model_dir, threads, err)) {
            msg = err;
            return false;
        }
        const auto started = std::chrono::steady_clock::now();
        std::vector<uint8_t> frame(320 * 240 * 3, 0);
        std::vector<Detection> detections;
        if (!det.infer_bgr(frame.data(), 320, 240, 0.5f, detections, err)) {
            msg = err;
            return false;
        }
        const double ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - started).count();
        std::ostringstream payload;
        payload << "{\"target\":\"" << Detector::target_name()
                << "\",\"precision\":\"" << det.manifest().precision
                << "\",\"input_width\":" << det.manifest().input_width
                << ",\"input_height\":" << det.manifest().input_height
                << ",\"first_inference_ms\":" << ms
                << ",\"rss_kb\":" << read_rss_kb() << "}";
        msg = payload.str();
        return true;
    }, 60);

    std::ostringstream oss;
    if (st.ok && !st.payload.empty() && st.payload.front() == '{') {
        oss << "{\"ok\":true,\"target\":\"" << Detector::target_name()
            << "\",\"signal\":null,\"exit_code\":0,\"model\":" << st.payload << "}";
        return {true, oss.str()};
    }
    oss << "{\"ok\":false,\"target\":\"" << Detector::target_name()
        << "\",\"exit_code\":" << st.exit_code
        << ",\"signal\":" << (st.signal.empty() ? "null" : ("\"" + st.signal + "\""))
        << ",\"error\":\"" << json_escape(st.payload.empty() ? "Native probe failed" : st.payload)
        << "\"}";
    return {false, oss.str()};
}

ProbeResult run_isa_probe(const std::string& model_dir, int threads) {
    struct utsname uts {};
    ::uname(&uts);

    const std::string cpuinfo = read_proc_file("/proc/cpuinfo", 4096);
    const std::string compatible = read_proc_file("/proc/device-tree/compatible", 512);
    const std::string ghostwrite = read_proc_file("/sys/devices/system/cpu/vulnerabilities/ghostwrite", 512);

    const ChildStatus base = probe_baseline_op();
#if defined(__riscv)
    const ChildStatus zfh = probe_zfh_op();
    const ChildStatus xtheadc = probe_xtheadc_op();
    const ChildStatus xtheadvector = probe_xtheadvector_op();
#endif

    ProbeResult model_res;
    bool has_model = !model_dir.empty();
    if (has_model) {
        model_res = run_model_probe(model_dir, threads);
    }

    const bool ok = base.ok && (!has_model || model_res.ok);
    std::ostringstream oss;
    oss << "{"
        << "\"ok\":" << (ok ? "true" : "false")
        << ",\"target\":\"" << Detector::target_name() << "\""
        << ",\"arch\":\"" << json_escape(uts.machine) << "\""
        << ",\"kernel\":\"" << json_escape(uts.release) << "\""
        << ",\"device_tree_compatible\":\"" << json_escape(compatible) << "\""
        << ",\"ghostwrite\":\"" << json_escape(ghostwrite) << "\""
        << ",\"cpuinfo_snippet\":\"" << json_escape(cpuinfo) << "\""
        << ",\"isa_probes\":{"
        << "\"baseline\":" << child_status_json(base);
#if defined(__riscv)
    oss << ",\"zfh\":" << child_status_json(zfh)
        << ",\"xtheadc\":" << child_status_json(xtheadc)
        << ",\"xtheadvector\":" << child_status_json(xtheadvector);
#else
    oss << ",\"zfh\":null,\"xtheadc\":null,\"xtheadvector\":null";
#endif
    oss << "}";
    if (has_model) {
        oss << ",\"model_probe\":" << model_res.json;
    } else {
        oss << ",\"model_probe\":null";
    }
    oss << "}";
    return {ok, oss.str()};
}

}  // namespace lc
