#pragma once

#include "nexus/runtime/engine.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace nexus::runtime {

struct BenchmarkOptions {
    std::string prompt = "Once upon a time";
    std::uint32_t max_new_tokens = 64;
    std::uint32_t runs = 3;
};

struct BenchmarkRun {
    std::uint32_t prompt_tokens = 0;
    std::uint32_t generated_tokens = 0;
    FinishReason finish_reason = FinishReason::max_tokens;
    double ttft_ms = 0.0;
    double prefill_ms = 0.0;
    double decode_ms = 0.0;
    double prompt_tokens_per_second = 0.0;
    double generation_tokens_per_second = 0.0;
    std::uint64_t kv_cache_bytes = 0;
    bool cancelled = false;
};

struct BenchmarkSummary {
    std::string model_path;
    std::string backend_name;
    std::string gpu_name;
    std::string storage_summary;
    std::uint32_t layer_count = 0;
    std::uint32_t gpu_layers = 0;
    std::uint32_t context_length = 0;
    std::uint64_t model_file_bytes = 0;
    std::uint64_t weight_bytes = 0;
    std::uint64_t kv_cache_bytes = 0;
    std::uint64_t gpu_weight_bytes = 0;
    double load_ms = 0.0;
    std::vector<BenchmarkRun> runs;
    double mean_ttft_ms = 0.0;
    double mean_prefill_ms = 0.0;
    double mean_decode_ms = 0.0;
    double mean_prompt_tokens_per_second = 0.0;
    double mean_generation_tokens_per_second = 0.0;
    double min_ttft_ms = 0.0;
    double max_generation_tokens_per_second = 0.0;
};

// Runs greedy generation repeatedly and reports measured values only. The KV
// cache is reset by Engine::generate before every run. Throws Error for invalid
// options. Cancellation stops after the current run and keeps completed runs.
BenchmarkSummary run_benchmark(Engine& engine, const BenchmarkOptions& options,
                               const std::atomic<bool>* cancel = nullptr);

// Loads a model with the supplied options and benchmarks it. The reported
// load_ms is the Engine load time, not an estimate.
BenchmarkSummary benchmark_model(const std::filesystem::path& model_path,
                                 const EngineOptions& engine_options,
                                 const BenchmarkOptions& options,
                                 const std::atomic<bool>* cancel = nullptr);

} // namespace nexus::runtime
