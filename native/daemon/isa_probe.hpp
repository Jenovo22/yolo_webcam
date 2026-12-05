#pragma once

#include <string>

namespace lc {

long read_rss_kb();
std::string json_escape(const std::string& input);

struct ProbeResult {
    bool ok = false;
    std::string json;
};

ProbeResult run_model_probe(const std::string& model_dir, int threads);
ProbeResult run_isa_probe(const std::string& model_dir, int threads);

}  // namespace lc
