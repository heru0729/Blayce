#include "nexus/runtime/benchmark.h"

#include "nexus/runtime/error.h"

#include <algorithm>
#include <limits>
#include <string>
#include <utility>

namespace nexus::runtime {
namespace {

GenerationConfig greedy_config(std::uint32_t max_new_tokens)
{
    GenerationConfig config;
    config.max_new_tokens = max_new_tokens;
    config.sampling.temperature = 0.0F;
    config.sampling.top_k = 0;
    config.sampling.top_p = 1.0F;
    config.sampling.repetition_penalty = 1.0F;
    config.sampling.repetition_last_n = 0;
    config.sampling.seed = 0;
    return config;
}

void validate_options(const BenchmarkOptions& options)
{
    if (options.max_new_tokens == 0) {
        fail(ErrorCode::invalid_argument,
             "benchmark max_new_tokens must be > 0");
    }
    if (options.runs == 0) {
        fail(ErrorCode::invalid_argument, "benchmark runs must be > 0");
    }
}

void fill_engine_info(const EngineInfo& info, BenchmarkSummary& summary)
{
    summary.model_path = info.model_path;
    summary.backend_name = info.backend_name;
    summary.gpu_name = info.gpu_name;
    summary.storage_summary = info.storage_summary;
    summary.layer_count = info.layer_count;
    summary.gpu_layers = info.gpu_layers;
    summary.context_length = info.context_length;
    summary.model_file_bytes = info.model_file_bytes;
    summary.weight_bytes = info.weight_bytes;
    summary.kv_cache_bytes = info.kv_cache_bytes;
    summary.gpu_weight_bytes = info.gpu_weight_bytes;
    summary.load_ms = info.load_time_ms;
}

void summarize(BenchmarkSummary& summary)
{
    if (summary.runs.empty()) {
        return;
    }
    double ttft = 0.0;
    double prefill = 0.0;
    double decode = 0.0;
    double prompt_tps = 0.0;
    double generation_tps = 0.0;
    double min_ttft = std::numeric_limits<double>::max();
    double max_generation = 0.0;
    for (const auto& run : summary.runs) {
        ttft += run.ttft_ms;
        prefill += run.prefill_ms;
        decode += run.decode_ms;
        prompt_tps += run.prompt_tokens_per_second;
        generation_tps += run.generation_tokens_per_second;
        min_ttft = std::min(min_ttft, run.ttft_ms);
        max_generation =
            std::max(max_generation, run.generation_tokens_per_second);
    }
    const double count = static_cast<double>(summary.runs.size());
    summary.mean_ttft_ms = ttft / count;
    summary.mean_prefill_ms = prefill / count;
    summary.mean_decode_ms = decode / count;
    summary.mean_prompt_tokens_per_second = prompt_tps / count;
    summary.mean_generation_tokens_per_second = generation_tps / count;
    summary.min_ttft_ms = min_ttft;
    summary.max_generation_tokens_per_second = max_generation;
}

} // namespace

BenchmarkSummary run_benchmark(Engine& engine, const BenchmarkOptions& options,
                               const std::atomic<bool>* cancel)
{
    validate_options(options);
    BenchmarkSummary summary;
    fill_engine_info(engine.info(), summary);
    summary.runs.reserve(options.runs);

    const GenerationConfig config = greedy_config(options.max_new_tokens);
    for (std::uint32_t run_index = 0; run_index < options.runs; ++run_index) {
        if (cancel != nullptr && cancel->load()) {
            break;
        }
        const GenerationResult result =
            engine.generate(options.prompt, config, {}, cancel);
        BenchmarkRun run;
        run.prompt_tokens = result.stats.prompt_tokens;
        run.generated_tokens = result.stats.generated_tokens;
        run.finish_reason = result.finish_reason;
        run.ttft_ms = result.stats.ttft_ms;
        run.prefill_ms = result.stats.prefill_ms;
        run.decode_ms = result.stats.decode_ms;
        run.prompt_tokens_per_second = result.stats.prompt_tokens_per_second;
        run.generation_tokens_per_second =
            result.stats.generation_tokens_per_second;
        run.kv_cache_bytes = result.stats.kv_cache_bytes;
        run.cancelled = result.cancelled;
        summary.runs.push_back(std::move(run));
        if (result.cancelled) {
            break;
        }
    }
    summarize(summary);
    return summary;
}

BenchmarkSummary benchmark_model(const std::filesystem::path& model_path,
                                 const EngineOptions& engine_options,
                                 const BenchmarkOptions& options,
                                 const std::atomic<bool>* cancel)
{
    validate_options(options);
    auto engine = Engine::load(model_path, engine_options);
    return run_benchmark(*engine, options, cancel);
}

} // namespace nexus::runtime
