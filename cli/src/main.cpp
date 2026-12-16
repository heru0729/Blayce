#include "nexus/runtime/backends.h"
#include "nexus/runtime/cpu.h"
#include "nexus/runtime/cpu_backend.h"
#include "nexus/runtime/engine.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/gguf.h"
#include "nexus/runtime/multi_gpu.h"
#include "nexus/runtime/ops.h"
#include "nexus/runtime/path.h"
#include "nexus/runtime/registry.h"
#include "nexus/runtime/system.h"
#include "nexus/runtime/version.h"
#include "nexus/runtime/vulkan.h"
#include "nexus/runtime/vulkan_compute.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#endif

namespace fs = std::filesystem;
using namespace nexus::runtime;

namespace {

#if defined(_WIN32)
std::wstring widen_utf8(std::string_view text)
{
    if (text.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
        static_cast<int>(text.size()), nullptr, 0);
    if (length <= 0) {
        throw std::invalid_argument("argument is not valid UTF-8");
    }
    std::wstring result(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                        static_cast<int>(text.size()), result.data(), length);
    return result;
}

std::string narrow_utf8(std::wstring_view text)
{
    if (text.empty()) {
        return {};
    }
    const int length = WideCharToMultiByte(
        CP_UTF8, WC_ERR_INVALID_CHARS, text.data(),
        static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    if (length <= 0) {
        return {};
    }
    std::string result(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(),
                        static_cast<int>(text.size()), result.data(), length,
                        nullptr, nullptr);
    return result;
}
#endif

constexpr std::string_view kCliVersion = nexus::runtime::kVersionString;

std::string human_bytes(std::uint64_t bytes)
{
    constexpr double kKB = 1024.0;
    constexpr double kMB = kKB * 1024.0;
    constexpr double kGB = kMB * 1024.0;
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(2);
    if (static_cast<double>(bytes) >= kGB) {
        stream << static_cast<double>(bytes) / kGB << " GiB";
    } else if (static_cast<double>(bytes) >= kMB) {
        stream << static_cast<double>(bytes) / kMB << " MiB";
    } else if (static_cast<double>(bytes) >= kKB) {
        stream << static_cast<double>(bytes) / kKB << " KiB";
    } else {
        stream << bytes << " B";
    }
    return stream.str();
}

std::string json_escape(std::string_view text)
{
    std::ostringstream output;
    for (const unsigned char character : text) {
        switch (character) {
        case '"': output << "\\\""; break;
        case '\\': output << "\\\\"; break;
        case '\b': output << "\\b"; break;
        case '\f': output << "\\f"; break;
        case '\n': output << "\\n"; break;
        case '\r': output << "\\r"; break;
        case '\t': output << "\\t"; break;
        default:
            if (character < 0x20) {
                output << "\\u" << std::hex << std::setw(4)
                       << std::setfill('0') << static_cast<int>(character)
                       << std::dec;
            } else {
                output << static_cast<char>(character);
            }
            break;
        }
    }
    return output.str();
}

BackendPreference parse_backend_preference(std::string_view value)
{
    if (value == "auto" || value == "automatic") {
        return BackendPreference::automatic;
    }
    if (value == "cpu") {
        return BackendPreference::cpu;
    }
    if (value == "vulkan" || value == "gpu") {
        return BackendPreference::vulkan;
    }
    throw std::invalid_argument("backend must be auto, cpu, or vulkan");
}

KvCacheDType parse_kv_cache_dtype(std::string_view value)
{
    if (value == "f32") {
        return KvCacheDType::f32;
    }
    if (value == "f16") {
        return KvCacheDType::f16;
    }
    throw std::invalid_argument("kv-cache-dtype must be f32 or f16");
}

fs::path default_models_directory()
{
#if defined(_WIN32)
    if (const char* local = std::getenv("LOCALAPPDATA")) {
        return fs::path(local) / "NEXUS" / "models";
    }
    return fs::path("models");
#else
    if (const char* data = std::getenv("XDG_DATA_HOME")) {
        return fs::path(data) / "nexus" / "models";
    }
    if (const char* home = std::getenv("HOME")) {
        return fs::path(home) / ".local" / "share" / "nexus" / "models";
    }
    return fs::path("models");
#endif
}

int print_usage()
{
    std::cout
        << "NEXUS " << kCliVersion << " - local LLM platform\n\n"
        << "Usage: nexus <command> [options]\n\n"
        << "Commands:\n"
        << "  info                         Alias for runtime info + backend list\n"
        << "  runtime info                 Show runtime version, CPU features and capabilities\n"
        << "  runtime selftest [--threads N]\n"
        << "                               Run real tensor-op correctness and throughput test\n"
        << "  runtime memory               Show process and system memory counters\n"
        << "  models list [directory]      Inspect GGUF files in a directory\n"
        << "  models                       Alias for models list\n"
        << "  models import <file> [dir]   Copy a GGUF file into the models directory\n"
        << "  models info <file.gguf> [--tensors]\n"
        << "                               Show GGUF metadata, tensor types and support status\n"
        << "  models inspect <file.gguf>   Alias for models info\n"
        << "  models verify <file.gguf> [--checksum]\n"
        << "                               Open every tensor read-only and validate storage\n"
        << "  generate <file.gguf> --prompt TEXT [options]\n"
        << "                               Generate text (--chat/--system/--chat-template)\n"
        << "  run <file.gguf> --prompt TEXT [options]\n"
        << "                               Alias for generate (non-interactive)\n"
        << "                               --prefill-batch N (0=sequential, default 32)\n"
        << "                               --kv-page-size N (KV positions per page, default 16)\n"
        << "                               --kv-cache-dtype f32|f16 (CPU KV storage, default f32)\n"
        << "                               --draft-model FILE --draft-tokens N\n"
        << "                               (speculative decoding, greedy+CPU only)\n"
        << "                               --gpu-kv-paging 0|1 (Vulkan paged KV, default 1)\n"
        << "                               --gpu-kv-page-size N (Vulkan KV page size, default 128)\n"
        << "                               --gpu-kv-trim 0|1 (compact GPU KV after generation)\n"
        << "                               --vram-budget-mib N (cap Vulkan placement)\n"
        << "                               --ram-budget-mib N (enforce estimated RAM use)\n"
        << "                               --json prints one JSON result object\n"
        << "                               --prompt - or --stdin reads the prompt from stdin\n"
        << "  benchmark <file.gguf> [options]\n"
        << "                               Measure load, TTFT, prompt/generation speed, RAM, CPU\n"
        << "                               --runs N --warmup N --prompt-tokens N (ppN style)\n"
        << "                               prefix cache is off unless --prefix-cache\n"
        << "  hardware                     Show real CPU and memory information\n"
        << "  gpu info                     Show Vulkan device and compute status\n"
        << "  gpu plan [options]           Simulate multi-GPU layer/tensor placement\n"
        << "  gpu selftest                 Run a real GPU matrix multiply against CPU\n"
        << "  gpu benchmark [options]      Measure GPU matmul time (--size N --runs N)\n"
        << "  backend list                 Show compiled/available inference backends\n"
        << "  backend test [--threads N]    Run CPU and available GPU self-tests\n"
        << "  server [options]              Launch nexus-server with the same options\n"
        << "                               (serves the Web GUI at http://127.0.0.1:8080/\n"
        << "                                when a gui/ directory is present;\n"
        << "                                --model is optional and --open opens\n"
        << "                                the GUI in the default browser)\n"
        << "  status                        Show version, directories, backends and GPU budget\n"
        << "  doctor                        Check the local runtime and environment\n"
        << "  update [options]               Start update.ps1 in a new PowerShell window\n"
        << "  uninstall [--purge-user-data] [--yes] [--install-dir PATH]\n"
        << "                               Remove NEXUS; user data is kept by default\n"
        << "  config                       Show local paths and backend defaults\n"
        << "  sessions                     List saved CLI conversation files\n"
        << "  version                      Show version (also --version)\n"
        << "  --version                    Show version\n"
        << "  --help                       Show this help\n\n"
        << "Implemented now: Runtime core, CPU tensor ops, GGUF inspection, F32 and\n"
        << "Q8_0/Q4_0/Q4_1/Q5_0/Q5_1/Q4_K/Q5_K/Q6_K Llama inference, Qwen2\n"
        << "inference (GPT-2 BPE, attention bias, NeoX RoPE), streaming,\n"
        << "tokenizer, chat templates, sampling, paged KV cache, a single-run CLI\n"
        << "benchmark, Vulkan compute self-test, and full-GPU/hybrid Llama and\n"
        << "Qwen2 inference (attention bias, NeoX RoPE).\n"
        << "API Server is the separate nexus-server executable. Model\n"
        << "downloads happen in the Web GUI catalog, not in this CLI.\n\n"
        << "The general-user interface is the Web GUI: start it with\n"
        << "  nexus server --open\n"
        << "No model argument is needed: the last used model is reopened,\n"
        << "or the GUI starts unloaded so a model can be downloaded or\n"
        << "picked from the installed list. This CLI keeps\n"
        << "developer/administrator commands only (diagnostics, models,\n"
        << "benchmarks, server).\n\n"
        << "Models directory: " << default_models_directory().string() << '\n';
    return 0;
}

fs::path data_directory()
{
    if (const char* local = std::getenv("LOCALAPPDATA")) {
        return fs::path(local) / "NEXUS";
    }
    return fs::path("NEXUS");
}

int print_status()
{
    std::cout << version_line() << '\n'
              << "models directory: " << default_models_directory().string()
              << '\n'
              << "data directory: " << data_directory().string() << '\n';
    for (const auto& backend : enumerate_backends()) {
        std::cout << "backend " << to_string(backend.kind)
                  << ": compiled=" << (backend.compiled ? "yes" : "no")
                  << " available=" << (backend.available ? "yes" : "no")
                  << " | " << backend.reason << '\n';
    }
    const GpuMemoryBudgetInfo budget = query_gpu_memory_budget();
    if (!budget.available) {
        std::cout << "gpu memory budget: unavailable (CPU fallback remains usable)\n";
        return 0;
    }
    std::cout << "gpu: " << budget.adapter_name << '\n'
              << "gpu local budget: "
              << human_bytes(budget.local_budget_bytes)
              << " (segment=" << (budget.local_segment_available ? "yes" : "no")
              << ")\n"
              << "gpu non-local budget: "
              << human_bytes(budget.non_local_budget_bytes)
              << " (segment="
              << (budget.non_local_segment_available ? "yes" : "no") << ")\n";
    return 0;
}

int print_sessions()
{
    const fs::path directory = data_directory() / "conversations";
    std::cout << "Conversations: " << directory.string() << '\n';
    std::error_code ec;
    if (!fs::is_directory(directory, ec)) {
        std::cout << "No saved sessions yet.\n";
        return 0;
    }
    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(directory, ec)) {
        if (ec || !entry.is_regular_file(ec)) {
            continue;
        }
        std::string extension = entry.path().extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](unsigned char ch) {
                           return static_cast<char>(std::tolower(ch));
                       });
        if (extension == ".txt") {
            files.push_back(entry.path());
        }
    }
    if (files.empty()) {
        std::cout << "No saved sessions yet.\n";
        return 0;
    }
    std::sort(files.begin(), files.end());
    std::cout << files.size() << " saved session(s):\n";
    for (const fs::path& file : files) {
        const auto size = fs::file_size(file, ec);
        std::cout << "  " << file.filename().string() << " | "
                  << human_bytes(ec ? 0 : size) << '\n';
    }
    return 0;
}

int run_doctor()
{
    int failures = 0;
    int warnings = 0;
    const auto report = [&](bool ok, std::string_view name,
                            const std::string& detail, bool warning) {
        if (ok) {
            std::cout << "PASS  " << name << " | " << detail << '\n';
        } else if (warning) {
            std::cout << "WARN  " << name << " | " << detail << '\n';
            ++warnings;
        } else {
            std::cout << "FAIL  " << name << " | " << detail << '\n';
            ++failures;
        }
    };

    report(true, "version", std::string(version_line()), false);

    const CpuInfo cpu = CpuInfo::query();
    report(!cpu.brand.empty(), "cpu", cpu.brand, false);

    const auto backends = enumerate_backends();
    const auto cpu_backend = std::find_if(
        backends.begin(), backends.end(), [](const BackendInfo& info) {
            return info.kind == InferenceBackendKind::cpu;
        });
    report(cpu_backend != backends.end() && cpu_backend->available,
           "cpu backend",
           cpu_backend != backends.end() ? cpu_backend->reason
                                         : "CPU backend not enumerated",
           false);

    const fs::path models = default_models_directory();
    std::error_code ec;
    const bool models_ok = fs::is_directory(models, ec);
    report(models_ok, "models directory",
           models.string() +
               (models_ok ? "" : " (missing; use 'nexus models import')"),
           true);

    const fs::path data = data_directory();
    const bool data_ok = fs::exists(data, ec);
    report(data_ok, "data directory",
           data.string() + (data_ok ? "" : " (created on first use)"), true);

    std::string vulkan_detail = "not compiled in this build; CPU fallback";
    bool vulkan_ok = false;
    if (vulkan_backend_compiled()) {
        const auto devices = enumerate_vulkan_devices();
        for (const auto& device : devices) {
            if (device.available) {
                vulkan_ok = true;
                vulkan_detail = device.name + " | " + device.driver;
                break;
            }
            if (vulkan_detail ==
                "not compiled in this build; CPU fallback") {
                vulkan_detail = device.error;
            }
        }
        if (!vulkan_ok && vulkan_detail ==
                              "not compiled in this build; CPU fallback") {
            vulkan_detail = "no Vulkan compute device; CPU fallback";
        }
    }
    report(vulkan_ok, "vulkan", vulkan_detail, true);

    std::cout << "doctor: " << (failures == 0 ? "PASS" : "FAIL")
              << " (" << failures << " failures, " << warnings
              << " warnings)\n";
    return failures == 0 ? 0 : 1;
}

void print_runtime_info()
{
    const CpuInfo cpu = CpuInfo::query();
    const MemoryInfo memory = query_memory_info();
    CpuBackend backend;

    std::cout << version_line() << '\n'
              << "Backend: " << backend.info().name << '\n'
              << "  SIMD dispatch: " << to_string(backend.simd()) << '\n'
              << "  Threads: " << backend.thread_pool().size() << '\n'
              << "  CPU: " << cpu.brand << '\n'
              << "  Cores: " << cpu.logical_cores << " logical";
    if (cpu.physical_cores != 0) {
        std::cout << " / " << cpu.physical_cores << " physical";
    }
    std::cout << '\n'
              << "  Features: " << cpu.features.to_string() << '\n'
              << "  RAM: " << human_bytes(memory.total_physical_bytes) << " total, "
              << human_bytes(memory.available_physical_bytes) << " available\n\n";

    std::cout << "Tensor storage formats (decode -> F32):\n";
    for (const auto& entry : quantization_registry()) {
        std::cout << "  " << std::left << std::setw(8) << entry.name << " "
                  << (entry.native_compute ? "native compute" : "dequantize")
                  << " - " << entry.notes << '\n';
    }

    std::cout << "\nArchitectures:\n";
    for (const auto& entry : architecture_registry()) {
        std::cout << "  " << std::left << std::setw(10) << entry.name
                  << " inspect: yes"
                  << " | inference: " << (entry.inference_implemented ? "yes" : "no")
                  << '\n';
    }
    const VulkanDeviceInfo gpu = query_preferred_vulkan_device();
    if (gpu.available) {
        std::cout << "\nVulkan device detected: " << gpu.name << " (VRAM "
                  << human_bytes(gpu.device_local_memory_bytes)
                  << ", compute queue " << (gpu.compute_queue ? "yes" : "no")
                  << ")\n"
                  << "GPU inference: full/hybrid through Engine (--backend vulkan).\n";
    } else {
        std::cout << "\nVulkan device unavailable: " << gpu.error
                  << "\nCPU fallback active.\n";
    }
}

void print_hardware()
{
    const CpuInfo cpu = CpuInfo::query();
    const MemoryInfo memory = query_memory_info();
    CpuBackend backend;

    std::cout << "CPU: " << cpu.brand << '\n'
              << "  Logical cores: " << cpu.logical_cores << '\n'
              << "  Physical cores: ";
    if (cpu.physical_cores == 0) {
        std::cout << "unavailable\n";
    } else {
        std::cout << cpu.physical_cores << '\n';
    }
    std::cout << "  SIMD features: " << cpu.features.to_string() << '\n'
              << "  Runtime dispatch: " << to_string(backend.simd()) << '\n'
              << "RAM total: " << human_bytes(memory.total_physical_bytes) << '\n'
              << "RAM available: " << human_bytes(memory.available_physical_bytes) << '\n';

    const VulkanDeviceInfo gpu = query_preferred_vulkan_device();
    if (gpu.available) {
        const std::uint32_t major = gpu.api_version >> 22U;
        const std::uint32_t minor = (gpu.api_version >> 12U) & 0x3FFU;
        std::cout << "GPU: " << gpu.name << '\n'
                  << "  Vulkan API: " << major << '.' << minor << '\n'
                  << "  Driver: " << gpu.driver << '\n'
                  << "  Device-local VRAM: "
                  << human_bytes(gpu.device_local_memory_bytes) << '\n'
                  << "  Compute queue: " << (gpu.compute_queue ? "yes" : "no")
                  << '\n'
                  << "  NEXUS GPU inference: full/hybrid through Engine (--backend vulkan)\n";
    } else {
        std::cout << "GPU: unavailable (" << gpu.error << ")\n"
                  << "CPU fallback: active\n";
    }
    std::cout << "CPU temperature: unavailable (no supported sensor API wired).\n";
}

void print_process_memory()
{
    const MemoryInfo system = query_memory_info();
    const ProcessMemoryInfo process = query_process_memory();
    std::cout << "system RAM total/available: "
              << human_bytes(system.total_physical_bytes) << " / "
              << human_bytes(system.available_physical_bytes) << '\n'
              << "process working set: "
              << human_bytes(process.working_set_bytes) << '\n'
              << "process peak working set: "
              << human_bytes(process.peak_working_set_bytes) << '\n'
              << "process private bytes: "
              << human_bytes(process.private_bytes) << '\n'
              << "process commit: " << human_bytes(process.commit_bytes)
              << '\n'
              << "process page faults: " << process.page_fault_count << '\n';
}

void print_gpu_info()
{
    const VulkanDeviceInfo device = query_preferred_vulkan_device();
    const GpuMemoryBudgetInfo budget = query_gpu_memory_budget();
    VulkanCompute compute;
    if (!compute.available()) {
        std::cout << "Vulkan compute: unavailable\n"
                  << "  Reason: " << compute.info().error << '\n'
                  << "  CPU fallback: active\n";
        if (budget.available) {
            std::cout << "  DXGI adapter: " << budget.adapter_name << '\n'
                      << "  OS VRAM budget: "
                      << human_bytes(budget.local_budget_bytes)
                      << " (process usage "
                      << human_bytes(budget.local_usage_bytes) << ")\n"
                      << "  Shared GPU budget: "
                      << human_bytes(budget.non_local_budget_bytes)
                      << " (process usage "
                      << human_bytes(budget.non_local_usage_bytes) << ")\n";
        }
        return;
    }
    const VulkanComputeInfo& info = compute.info();
    const std::uint32_t major = info.api_version >> 22U;
    const std::uint32_t minor = (info.api_version >> 12U) & 0x3FFU;
    std::cout << "Vulkan compute: available\n"
              << "  Device: " << info.device << '\n'
              << "  Driver: " << info.driver << '\n'
              << "  Vulkan API: " << major << '.' << minor << '\n'
              << "  Device-local VRAM: " << human_bytes(info.device_local_bytes)
              << '\n'
              << "  Compute queue: yes\n"
              << "  Timestamp queries: "
              << (info.timestamp_queries ? "yes" : "no") << '\n'
              << "  GPU inference: full/hybrid through Engine (--backend vulkan)\n";
    if (device.available) {
        std::cout << "  Enumerated device: " << device.name << '\n';
    }
    if (budget.available) {
        std::cout << "  DXGI adapter: " << budget.adapter_name << '\n'
                  << "  OS VRAM budget: "
                  << human_bytes(budget.local_budget_bytes)
                  << " (process usage "
                  << human_bytes(budget.local_usage_bytes) << ")\n"
                  << "  Shared GPU budget: "
                  << human_bytes(budget.non_local_budget_bytes)
                  << " (process usage "
                  << human_bytes(budget.non_local_usage_bytes) << ")\n";
    }
    const std::vector<VulkanDeviceInfo> devices = enumerate_vulkan_devices();
    std::cout << "  Vulkan devices: " << devices.size() << '\n';
    for (std::size_t i = 0; i < devices.size(); ++i) {
        const auto& entry = devices[i];
        const std::uint32_t device_major = entry.api_version >> 22U;
        const std::uint32_t device_minor = (entry.api_version >> 12U) & 0x3FFU;
        std::cout << "    [" << i << "] " << entry.name << " | "
                  << entry.device_type << " | vendor=0x" << std::hex
                  << entry.vendor_id << std::dec << " device=0x" << std::hex
                  << entry.device_id << std::dec << " | Vulkan "
                  << device_major << '.' << device_minor << " | VRAM "
                  << human_bytes(entry.device_local_memory_bytes)
                  << " | queues " << entry.queue_family_count
                  << " | compute " << (entry.compute_queue ? "yes" : "no")
                  << '\n';
    }
}

struct GpuTestShape {
    std::uint32_t m;
    std::uint32_t n;
    std::uint32_t k;
};

std::vector<float> gpu_test_values(std::size_t count, std::uint32_t seed)
{
    std::vector<float> values(count);
    std::uint32_t state = seed;
    for (float& value : values) {
        state = state * 1664525U + 1013904223U;
        value = static_cast<float>(static_cast<int>(state >> 8U) % 2001 - 1000) /
                1000.0F;
    }
    return values;
}

std::vector<float> gpu_cpu_matmul(const std::vector<float>& a,
                                  const std::vector<float>& b,
                                  const GpuTestShape& shape)
{
    std::vector<float> c(static_cast<std::size_t>(shape.m) * shape.n, 0.0F);
    for (std::uint32_t row = 0; row < shape.m; ++row) {
        for (std::uint32_t col = 0; col < shape.n; ++col) {
            double sum = 0.0;
            for (std::uint32_t inner = 0; inner < shape.k; ++inner) {
                sum += static_cast<double>(a[row * shape.k + inner]) *
                       static_cast<double>(b[inner * shape.n + col]);
            }
            c[static_cast<std::size_t>(row) * shape.n + col] =
                static_cast<float>(sum);
        }
    }
    return c;
}

float gpu_max_error(const std::vector<float>& actual,
                    const std::vector<float>& expected)
{
    float max_error = 0.0F;
    for (std::size_t i = 0; i < actual.size(); ++i) {
        max_error = std::max(max_error, std::fabs(actual[i] - expected[i]));
    }
    return max_error;
}

int gpu_selftest()
{
    VulkanCompute compute;
    if (!compute.available()) {
        std::cerr << "Vulkan compute unavailable: " << compute.info().error
                  << '\n';
        return 1;
    }
    const GpuTestShape shapes[] = {{37, 53, 29}, {64, 48, 96}, {128, 128, 128}};
    bool ok = true;
    for (const GpuTestShape& shape : shapes) {
        const auto a =
            gpu_test_values(static_cast<std::size_t>(shape.m) * shape.k, 17U);
        const auto b =
            gpu_test_values(static_cast<std::size_t>(shape.k) * shape.n, 29U);
        std::vector<float> gpu(static_cast<std::size_t>(shape.m) * shape.n, 0.0F);
        const auto reference = gpu_cpu_matmul(a, b, shape);
        const VulkanMatmulResult result = compute.matmul_f32(
            a.data(), b.data(), gpu.data(), shape.m, shape.n, shape.k);
        if (!result.ok) {
            std::cerr << "  " << shape.m << 'x' << shape.n << 'x' << shape.k
                      << " FAILED: " << result.error << '\n';
            ok = false;
            continue;
        }
        const float error = gpu_max_error(gpu, reference);
        std::cout << "  " << shape.m << 'x' << shape.n << 'x' << shape.k
                  << " max_abs_error=" << error
                  << " gpu_ms=" << result.gpu_ms
                  << " upload_ms=" << result.upload_ms
                  << " download_ms=" << result.download_ms << '\n';
        if (error > 2.0e-4F) {
            std::cerr << "  error exceeds tolerance\n";
            ok = false;
        }
    }
    std::cout << (ok ? "GPU selftest: PASS\n" : "GPU selftest: FAIL\n");
    return ok ? 0 : 1;
}

int gpu_benchmark(int argc, char** argv)
{
    std::uint32_t size = 512;
    int runs = 5;
    for (int i = 0; i < argc; ++i) {
        const std::string option = argv[i];
        if (option == "--size" && i + 1 < argc) {
            size = static_cast<std::uint32_t>(std::stoul(argv[++i]));
        } else if (option == "--runs" && i + 1 < argc) {
            runs = std::stoi(argv[++i]);
        } else {
            std::cerr << "Unknown gpu benchmark option: " << option << '\n';
            return 2;
        }
    }
    if (size == 0 || runs <= 0) {
        std::cerr << "Invalid size or run count\n";
        return 2;
    }

    VulkanCompute compute;
    if (!compute.available()) {
        std::cerr << "Vulkan compute unavailable: " << compute.info().error
                  << '\n';
        return 1;
    }
    const GpuTestShape shape{size, size, size};
    const auto a =
        gpu_test_values(static_cast<std::size_t>(shape.m) * shape.k, 41U);
    const auto b =
        gpu_test_values(static_cast<std::size_t>(shape.k) * shape.n, 43U);
    std::vector<float> c(static_cast<std::size_t>(shape.m) * shape.n, 0.0F);

    // Warm-up initializes buffers and the command path before measuring.
    VulkanMatmulResult result =
        compute.matmul_f32(a.data(), b.data(), c.data(), size, size, size);
    if (!result.ok) {
        std::cerr << "GPU matmul failed: " << result.error << '\n';
        return 1;
    }
    const auto reference = gpu_cpu_matmul(a, b, shape);
    const float max_error = gpu_max_error(c, reference);

    std::vector<double> timings;
    timings.reserve(static_cast<std::size_t>(runs));
    for (int run = 0; run < runs; ++run) {
        result = compute.matmul_f32(a.data(), b.data(), c.data(), size, size,
                                    size);
        if (!result.ok) {
            std::cerr << "GPU matmul failed: " << result.error << '\n';
            return 1;
        }
        timings.push_back(result.gpu_ms);
    }
    std::sort(timings.begin(), timings.end());
    double total = 0.0;
    for (const double timing : timings) {
        total += timing;
    }
    const double mean = total / static_cast<double>(timings.size());
    const double gflops =
        (2.0 * static_cast<double>(size) * size * size) /
        (mean * 1.0e-3) / 1.0e9;
    std::cout << "NEXUS Vulkan matmul benchmark (measured, not estimated)\n"
              << "  device: " << compute.info().device << '\n'
              << "  shape: " << size << 'x' << size << 'x' << size << '\n'
              << std::fixed << std::setprecision(3)
              << "  runs: " << runs << '\n'
              << "  gpu_ms min/mean: " << timings.front() << " / " << mean
              << '\n'
              << "  throughput: " << gflops << " GFLOP/s (timestamp-derived)\n"
              << std::setprecision(6)
              << "  max_abs_error vs CPU: " << max_error << '\n'
              << "  note: this measures the reference compute shader, not a\n"
              << "        GPU transformer; token generation still runs on CPU.\n";
    return 0;
}

int gpu_plan(int argc, char** argv)
{
    std::uint32_t layers = 32;
    double layer_mib = 128.0;
    double kv_mib = 32.0;
    double reserve_mib = 512.0;
    for (int i = 0; i < argc; ++i) {
        const std::string option = argv[i];
        auto value = [&]() -> std::string {
            if (i + 1 >= argc) {
                throw std::runtime_error("missing value for " + option);
            }
            return argv[++i];
        };
        if (option == "--layers") {
            layers = static_cast<std::uint32_t>(std::stoul(value()));
        } else if (option == "--layer-mib") {
            layer_mib = std::stod(value());
        } else if (option == "--kv-mib") {
            kv_mib = std::stod(value());
        } else if (option == "--reserve-mib") {
            reserve_mib = std::stod(value());
        } else {
            throw std::runtime_error("unknown gpu plan option " + option);
        }
    }
    if (layers == 0 || layer_mib <= 0.0 || kv_mib < 0.0 ||
        reserve_mib < 0.0) {
        std::cerr << "gpu plan values must be positive\n";
        return 2;
    }
    const std::uint64_t mib = 1024ULL * 1024ULL;
    std::vector<std::uint64_t> layer_bytes(layers,
                                          static_cast<std::uint64_t>(
                                              layer_mib * mib));
    const auto devices = enumerate_vulkan_devices();
    const auto pipeline = plan_pipeline_parallelism(
        devices, layer_bytes, static_cast<std::uint64_t>(kv_mib * mib),
        static_cast<std::uint64_t>(reserve_mib * mib));
    const auto tensor = plan_tensor_parallelism(
        devices, layer_bytes, static_cast<std::uint64_t>(kv_mib * mib),
        static_cast<std::uint64_t>(reserve_mib * mib));
    const auto hybrid = plan_hybrid(
        devices, layer_bytes, static_cast<std::uint64_t>(kv_mib * mib),
        static_cast<std::uint64_t>(reserve_mib * mib),
        query_memory_info().available_physical_bytes);
    std::cout << "NEXUS multi-GPU placement plan (simulation; no multi-device execution)\n"
              << "  layers=" << layers << " layer_mib=" << layer_mib
              << " kv_mib=" << kv_mib << " reserve_mib=" << reserve_mib
              << '\n'
              << "  detected devices=" << devices.size() << '\n'
              << "  pipeline: " << describe_plan(pipeline) << '\n'
              << "  tensor:   " << describe_plan(tensor) << '\n'
              << "  hybrid:   " << describe_plan(hybrid) << '\n'
              << "  note: only placement arithmetic is simulated; inference uses one GPU today.\n";
    return 0;
}

int gpu_command(int argc, char** argv)
{
    if (argc < 1) {
        std::cerr << "gpu requires a subcommand: info, plan, selftest, benchmark\n";
        return 2;
    }
    const std::string subcommand = argv[0];
    if (subcommand == "info") {
        print_gpu_info();
        return 0;
    }
    if (subcommand == "plan") {
        return gpu_plan(argc - 1, argv + 1);
    }
    if (subcommand == "selftest") {
        return gpu_selftest();
    }
    if (subcommand == "benchmark") {
        return gpu_benchmark(argc - 1, argv + 1);
    }
    std::cerr << "Unknown gpu subcommand: " << subcommand << '\n';
    return 2;
}

void print_model_line(const fs::path& path, const GgufFileInfo& info)
{
    const auto& arch = info.architecture.empty() ? std::string("unknown")
                                                 : info.architecture;
    std::cout << path.filename().string() << '\n'
              << "  path: " << path.string() << '\n'
              << "  GGUF v" << info.version << ", " << info.tensors.size()
              << " tensors, " << human_bytes(info.file_size) << '\n'
              << "  architecture: " << arch;
    const auto* support = find_architecture(arch);
    if (support == nullptr) {
        std::cout << " (not recognised)";
    }
    const auto status = evaluate_inference_status(info);
    std::cout << '\n'
              << "  storage: " << info.quantization_summary() << '\n'
              << "  inference: "
              << (status.ready
                      ? std::string("ready (F32/quantized ") + arch + " CPU)"
                      : std::string("unavailable"))
              << '\n';
    if (!status.ready) {
        std::cout << "  inference reason: " << status.reason << '\n';
    }
    if (info.unsupported_tensor_count() != 0) {
        std::cout << "  unsupported tensors: " << info.unsupported_tensor_count() << '\n';
    }
}

int models_list(int argc, char** argv)
{
    fs::path directory = default_models_directory();
    if (argc >= 1) {
        directory = path_from_utf8(argv[0]);
    }
    if (!fs::exists(directory)) {
        std::cerr << "Models directory does not exist: " << directory.string() << '\n'
                  << "Create it or pass a directory containing .gguf files.\n";
        return 1;
    }
    if (!fs::is_directory(directory)) {
        std::cerr << "Not a directory: " << directory.string() << '\n';
        return 1;
    }

    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(directory)) {
        if (!entry.is_regular_file()) {
            continue;
        }
        std::string extension = entry.path().extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        if (extension == ".gguf") {
            files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end());

    if (files.empty()) {
        std::cout << "No .gguf files found in " << directory.string() << '\n';
        return 0;
    }

    std::cout << "Found " << files.size() << " GGUF file(s) in " << directory.string()
              << "\n\n";
    for (const auto& file : files) {
        try {
            const GgufFileInfo info = GgufParser::inspect(file);
            print_model_line(file, info);
        } catch (const Error& error) {
            std::cout << file.filename().string() << "\n  unreadable: " << error.what()
                      << '\n';
        }
        std::cout << '\n';
    }
    return 0;
}

int models_info(const std::string& file_argument, bool show_tensors)
{
    const fs::path path = path_from_utf8(file_argument);
    const GgufFileInfo info = GgufParser::inspect(path);

    std::cout << "File: " << path_to_utf8(path) << '\n'
              << "GGUF version: " << info.version << '\n'
              << "File size: " << human_bytes(info.file_size) << '\n'
              << "Alignment: " << info.alignment << '\n'
              << "Data offset: " << info.data_offset << '\n'
              << "Tensors: " << info.tensors.size() << '\n'
              << "Unsupported tensors: " << info.unsupported_tensor_count() << '\n'
              << "Architecture: "
              << (info.architecture.empty() ? "unknown" : info.architecture) << '\n'
              << "Storage formats: " << info.quantization_summary() << '\n';

    if (const auto context = info.context_length()) {
        std::cout << "Context length: " << *context << '\n';
    } else {
        std::cout << "Context length: unavailable\n";
    }
    if (const auto embedding = info.embedding_length()) {
        std::cout << "Embedding length: " << *embedding << '\n';
    }
    if (const auto blocks = info.block_count()) {
        std::cout << "Layer count: " << *blocks << '\n';
    }
    if (info.token_count() != 0) {
        std::cout << "Vocabulary tokens: " << info.token_count() << '\n';
    }

    if (const auto name = info.metadata_string("general.name")) {
        std::cout << "Model name: " << *name << '\n';
    }
    if (const auto file_type = info.metadata_uint("general.file_type")) {
        std::cout << "GGUF file type: " << *file_type << '\n';
    }

    const auto* support = find_architecture(info.architecture);
    const auto status = evaluate_inference_status(info);
    std::cout << "\nSupport status:\n"
              << "  GGUF inspection: yes\n"
              << "  Quantization decodable: "
              << (info.all_tensors_supported() ? "yes" : "no") << '\n'
              << "  Architecture recognised: "
              << (support != nullptr ? "yes" : "no") << '\n'
              << "  Transformer inference: "
              << (status.ready
                      ? std::string("ready (F32/quantized ") +
                            info.architecture + " CPU)"
                      : std::string("unavailable"))
              << '\n'
              << "  Reason: " << status.reason << '\n';
    if (support != nullptr) {
        std::cout << "  Architecture notes: " << support->notes << '\n';
    }

    if (show_tensors) {
        std::cout << "\nTensors:\n";
        for (const auto& tensor : info.tensors) {
            std::cout << "  " << tensor.name << "  " << tensor.shape.to_string() << "  "
                      << (tensor.dtype ? std::string(to_string(*tensor.dtype))
                                       : std::string(ggml_type_name(tensor.ggml_type)))
                      << "  " << human_bytes(tensor.size_bytes) << '\n';
        }
    }
    return 0;
}

int models_verify(const std::string& file_argument, bool checksum)
{
    const fs::path path = path_from_utf8(file_argument);
    auto model = GgufModel::open(path);

    std::uint64_t storage_bytes = 0;
    std::map<std::string, std::pair<std::size_t, std::uint64_t>> types;
    double sum = 0.0;

    for (const auto& name : model->tensor_names()) {
        Tensor view = model->tensor(name);
        storage_bytes += view.storage_bytes();
        auto& entry = types[std::string(to_string(view.dtype()))];
        ++entry.first;
        entry.second += view.storage_bytes();

        if (checksum) {
            Tensor f32 = model->tensor_f32(name, MemoryPool::default_pool());
            const Tensor& values = f32;
            const float* data = values.f32_data();
            for (std::size_t i = 0; i < f32.numel(); ++i) {
                sum += static_cast<double>(data[i]);
            }
        }
    }

    std::cout << "Model: " << path.string() << '\n'
              << "Architecture: " << model->architecture() << '\n'
              << "Tensors opened: " << model->info().tensors.size() << '\n'
              << "Mapped tensor bytes: " << human_bytes(storage_bytes) << '\n';
    for (const auto& [dtype, entry] : types) {
        std::cout << "  " << dtype << ": " << entry.first << " tensor(s), "
                  << human_bytes(entry.second) << '\n';
    }
    if (checksum) {
        std::cout << "F32 value checksum: " << std::setprecision(10) << sum << '\n';
    } else {
        std::cout << "Checksum: not requested (pass --checksum)\n";
    }
    std::cout << "Result: PASS (all tensor views validated; no inference performed)\n";
    return 0;
}

int generate_command(int argc, char** argv)
{
    if (argc < 1) {
        std::cerr << "generate requires a model path\n";
        return 2;
    }
    const fs::path model_path = path_from_utf8(argv[0]);
    std::string prompt;
    bool prompt_set = false;
    bool stream_output = true;
    bool json_output = false;
    EngineOptions engine_options;
    GenerationConfig config;
    bool chat_mode = false;
    std::string system_prompt;
    std::string template_name = "auto";

    for (int i = 1; i < argc; ++i) {
        const std::string_view option = argv[i];
        const auto require_value = [&](const char* name) -> const char* {
            if (i + 1 >= argc) {
                throw std::invalid_argument(std::string(name) + " requires a value");
            }
            return argv[++i];
        };
        if (option == "--prompt") {
            prompt = require_value("--prompt");
            if (prompt == "-") {
                std::ostringstream input;
                input << std::cin.rdbuf();
                prompt = input.str();
            }
            prompt_set = true;
        } else if (option == "--stdin") {
            std::ostringstream input;
            input << std::cin.rdbuf();
            prompt = input.str();
            prompt_set = true;
        } else if (option == "--json") {
            json_output = true;
            stream_output = false;
        } else if (option == "--max-new-tokens") {
            config.max_new_tokens =
                static_cast<std::uint32_t>(std::stoul(require_value("--max-new-tokens")));
        } else if (option == "--threads") {
            engine_options.threads =
                static_cast<std::size_t>(std::stoul(require_value("--threads")));
        } else if (option == "--context") {
            engine_options.context_length =
                static_cast<std::uint32_t>(std::stoul(require_value("--context")));
        } else if (option == "--backend") {
            engine_options.backend =
                parse_backend_preference(require_value("--backend"));
        } else if (option == "--gpu-layers") {
            engine_options.gpu_layers =
                static_cast<std::uint32_t>(std::stoul(require_value("--gpu-layers")));
        } else if (option == "--prefill-batch") {
            engine_options.prefill_batch_size =
                static_cast<std::uint32_t>(std::stoul(require_value("--prefill-batch")));
        } else if (option == "--kv-page-size") {
            engine_options.kv_page_size =
                static_cast<std::uint32_t>(std::stoul(require_value("--kv-page-size")));
        } else if (option == "--kv-cache-dtype") {
            engine_options.kv_cache_dtype =
                parse_kv_cache_dtype(require_value("--kv-cache-dtype"));
        } else if (option == "--draft-model") {
            engine_options.speculative_draft_model_path =
                path_from_utf8(require_value("--draft-model"));
        } else if (option == "--draft-tokens") {
            engine_options.speculative_draft_tokens =
                static_cast<std::uint32_t>(std::stoul(require_value("--draft-tokens")));
        } else if (option == "--gpu-kv-paging") {
            engine_options.gpu_kv_paging =
                std::stoul(require_value("--gpu-kv-paging")) != 0;
        } else if (option == "--gpu-kv-page-size") {
            engine_options.gpu_kv_page_size =
                static_cast<std::uint32_t>(std::stoul(require_value("--gpu-kv-page-size")));
        } else if (option == "--gpu-kv-trim") {
            engine_options.gpu_kv_trim_after_generation =
                std::stoul(require_value("--gpu-kv-trim")) != 0;
        } else if (option == "--vram-budget-mib") {
            engine_options.memory_budget.vram_bytes =
                std::stoull(require_value("--vram-budget-mib")) * 1024ULL * 1024ULL;
        } else if (option == "--ram-budget-mib") {
            engine_options.memory_budget.ram_bytes =
                std::stoull(require_value("--ram-budget-mib")) * 1024ULL * 1024ULL;
        } else if (option == "--temperature") {
            config.sampling.temperature =
                std::stof(require_value("--temperature"));
        } else if (option == "--top-k") {
            config.sampling.top_k =
                std::stoi(require_value("--top-k"));
        } else if (option == "--top-p") {
            config.sampling.top_p = std::stof(require_value("--top-p"));
        } else if (option == "--repeat-penalty") {
            config.sampling.repetition_penalty =
                std::stof(require_value("--repeat-penalty"));
        } else if (option == "--seed") {
            config.sampling.seed =
                std::stoull(require_value("--seed"));
        } else if (option == "--reasoning-effort") {
            const std::string effort = require_value("--reasoning-effort");
            if (effort == "auto" || effort == "automatic") {
                config.reasoning_effort = ReasoningEffort::automatic;
            } else if (effort == "none") {
                config.reasoning_effort = ReasoningEffort::none;
            } else if (effort == "low" || effort == "minimal") {
                config.reasoning_effort = ReasoningEffort::low;
            } else if (effort == "medium") {
                config.reasoning_effort = ReasoningEffort::medium;
            } else if (effort == "high") {
                config.reasoning_effort = ReasoningEffort::high;
            } else {
                std::cerr << "Unknown reasoning effort: " << effort
                          << " (auto/none/low/medium/high)\n";
                return 2;
            }
        } else if (option == "--stop") {
            config.stop_sequences.emplace_back(require_value("--stop"));
        } else if (option == "--no-bos") {
            engine_options.add_bos = false;
        } else if (option == "--no-parse-special") {
            engine_options.parse_special_tokens = false;
        } else if (option == "--chat") {
            chat_mode = true;
        } else if (option == "--system") {
            system_prompt = require_value("--system");
            chat_mode = true;
        } else if (option == "--chat-template") {
            template_name = require_value("--chat-template");
            chat_mode = true;
        } else if (option == "--no-stream") {
            stream_output = false;
        } else if (option == "--ignore-eos") {
            config.ignore_eos = true;
        } else {
            std::cerr << "Unknown generate option: " << option << '\n';
            return 2;
        }
    }
    if (!prompt_set) {
        std::cerr << "generate requires --prompt\n";
        return 2;
    }

    auto engine = Engine::load(model_path, engine_options);
    const auto& info = engine->info();
    std::cerr << "model: " << info.model_path << '\n'
              << "architecture: " << info.architecture
              << " | storage: " << info.storage_summary
              << " | context: " << info.context_length
              << " | chat template: " << info.chat_template_name << '\n'
              << "backend: " << info.backend_name << " (" << info.simd << ")"
              << " | threads: " << engine_options.threads << '\n'
              << "load: " << std::fixed << std::setprecision(3)
              << info.load_time_ms << " ms | kv cache: "
              << human_bytes(info.kv_cache_bytes) << " capacity"
              << " | paged " << info.kv_page_size << " pos/page, resident "
              << human_bytes(info.kv_cache_allocated_bytes) << '\n'
              << "RAM estimate: " << human_bytes(info.estimated_ram_bytes)
              << " (budget "
              << (info.memory_budget_ram_bytes == 0
                      ? std::string("none")
                      : human_bytes(info.memory_budget_ram_bytes))
              << ")\n";
    if (!info.gpu_name.empty()) {
        std::cerr << "GPU: " << info.gpu_name
                  << " | layers: " << info.gpu_layers << "/" << info.layer_count
                  << " | GPU weights: " << human_bytes(info.gpu_weight_bytes)
                  << " | GPU KV: " << human_bytes(info.gpu_kv_cache_bytes)
                  << (info.gpu_kv_paged ? " (paged " + std::to_string(info.gpu_kv_page_size) + " pos/page, " + std::to_string(info.gpu_kv_pages_used) + "/" + std::to_string(info.gpu_kv_pages_allocated) + " pages, alloc " + std::to_string(info.gpu_kv_page_allocations) + ", reuse " + std::to_string(info.gpu_kv_page_reuses) + ")" : " (flat)")
                  << '\n'
                  << "GPU reservation: " << human_bytes(info.gpu_reserved_bytes)
                  << " this engine | "
                  << human_bytes(info.process_gpu_reserved_bytes)
                  << " process\n";
    }

    std::string generation_prompt = prompt;
    if (chat_mode) {
        ChatTemplateKind kind = info.chat_template;
        if (template_name == "raw") {
            kind = ChatTemplateKind::none;
        } else if (template_name == "mistral") {
            kind = ChatTemplateKind::mistral;
        } else if (template_name == "chatml") {
            kind = ChatTemplateKind::chatml;
        } else if (template_name == "llama3") {
            kind = ChatTemplateKind::llama3;
        } else if (template_name == "gemma") {
            kind = ChatTemplateKind::gemma;
        } else if (template_name == "phi3") {
            kind = ChatTemplateKind::phi3;
        } else if (template_name == "deepseek") {
            kind = ChatTemplateKind::deepseek;
        } else if (template_name != "auto") {
            std::cerr << "Unknown chat template: " << template_name << '\n';
            return 2;
        }
        generation_prompt = format_chat_prompt(kind, system_prompt, prompt);
    }
    const auto result = engine->generate(
        generation_prompt, config,
        [&](const GeneratedToken& token) {
            if (stream_output && !token.reasoning_text.empty()) {
                std::cerr.write(
                    token.reasoning_text.data(),
                    static_cast<std::streamsize>(token.reasoning_text.size()));
                std::cerr.flush();
            }
            if (stream_output && !token.text.empty()) {
                std::cout.write(token.text.data(),
                                static_cast<std::streamsize>(token.text.size()));
                std::cout.flush();
            }
            return true;
        });
    if (json_output) {
        std::cout << "{"
                  << "\"model\":\"" << json_escape(info.model_path) << "\","
                  << "\"text\":\"" << json_escape(result.text) << "\","
                  << "\"reasoning_text\":\""
                  << json_escape(result.reasoning_text) << "\","
                  << "\"finish_reason\":\""
                  << to_string(result.finish_reason) << "\","
                  << "\"cancelled\":" << (result.cancelled ? "true" : "false")
                  << ",\"prompt_tokens\":" << result.stats.prompt_tokens
                  << ",\"generated_tokens\":" << result.stats.generated_tokens
                  << ",\"ttft_ms\":" << result.stats.ttft_ms
                  << ",\"prefill_ms\":" << result.stats.prefill_ms
                  << ",\"decode_ms\":" << result.stats.decode_ms
                  << ",\"generation_tokens_per_second\":"
                  << result.stats.generation_tokens_per_second
                  << ",\"kv_cache_bytes\":" << result.stats.kv_cache_bytes
                  << "}\n";
        return 0;
    }
    if (stream_output) {
        std::cout << '\n';
    } else {
        if (!result.reasoning_text.empty()) {
            std::cerr << result.reasoning_text << '\n';
        }
        std::cout << result.text << '\n';
    }
    std::cerr << "finish: " << to_string(result.finish_reason)
              << " | prompt tokens: " << result.stats.prompt_tokens
              << " | generated: " << result.stats.generated_tokens << '\n'
              << "tokenization: " << result.stats.tokenization_ms << " ms"
              << " | prefill: " << result.stats.prefill_ms << " ms"
              << " | TTFT: " << result.stats.ttft_ms << " ms"
              << " | decode: " << result.stats.decode_ms << " ms\n"
              << "prompt speed: " << result.stats.prompt_tokens_per_second
              << " tok/s | generation speed: "
              << result.stats.generation_tokens_per_second << " tok/s\n"
              << "kv cache: " << human_bytes(result.stats.kv_cache_bytes) << '\n';
    if (!info.gpu_name.empty()) {
        std::cerr << "host->GPU / GPU->host token traffic: "
                  << human_bytes(info.gpu_uploaded_bytes) << " / "
                  << human_bytes(info.gpu_downloaded_bytes) << '\n';
    }
    return 0;
}

int benchmark_command(int argc, char** argv)
{
    if (argc < 1) {
        std::cerr << "benchmark requires a model path\n";
        return 2;
    }
    const fs::path model_path = path_from_utf8(argv[0]);
    std::string prompt = "Once upon a time";
    bool prompt_explicit = false;
    EngineOptions engine_options;
    std::uint32_t max_new_tokens = 64;
    std::uint32_t runs = 1;
    // -1: default (1 warmup when runs > 1, otherwise none).
    std::int64_t warmup_runs = -1;
    std::uint32_t prompt_tokens_target = 0;
    // Benchmarks measure cold prefill by default; prefix-cache hits would
    // make repeated runs incomparable. --prefix-cache opts back in.
    bool prefix_cache = false;

    for (int i = 1; i < argc; ++i) {
        const std::string_view option = argv[i];
        const auto require_value = [&](const char* name) -> const char* {
            if (i + 1 >= argc) {
                throw std::invalid_argument(std::string(name) + " requires a value");
            }
            return argv[++i];
        };
        if (option == "--prompt") {
            prompt = require_value("--prompt");
            prompt_explicit = true;
        } else if (option == "--runs") {
            runs = static_cast<std::uint32_t>(
                std::stoul(require_value("--runs")));
        } else if (option == "--warmup") {
            warmup_runs = static_cast<std::int64_t>(
                std::stoll(require_value("--warmup")));
        } else if (option == "--prompt-tokens") {
            prompt_tokens_target = static_cast<std::uint32_t>(
                std::stoul(require_value("--prompt-tokens")));
        } else if (option == "--prefix-cache") {
            prefix_cache = true;
        } else if (option == "--no-prefix-cache") {
            prefix_cache = false;
        } else if (option == "--max-new-tokens") {
            max_new_tokens =
                static_cast<std::uint32_t>(std::stoul(require_value("--max-new-tokens")));
        } else if (option == "--threads") {
            engine_options.threads =
                static_cast<std::size_t>(std::stoul(require_value("--threads")));
        } else if (option == "--context") {
            engine_options.context_length =
                static_cast<std::uint32_t>(std::stoul(require_value("--context")));
        } else if (option == "--backend") {
            engine_options.backend =
                parse_backend_preference(require_value("--backend"));
        } else if (option == "--gpu-layers") {
            engine_options.gpu_layers =
                static_cast<std::uint32_t>(std::stoul(require_value("--gpu-layers")));
        } else if (option == "--prefill-batch") {
            engine_options.prefill_batch_size =
                static_cast<std::uint32_t>(std::stoul(require_value("--prefill-batch")));
        } else if (option == "--kv-page-size") {
            engine_options.kv_page_size =
                static_cast<std::uint32_t>(std::stoul(require_value("--kv-page-size")));
        } else if (option == "--kv-cache-dtype") {
            engine_options.kv_cache_dtype =
                parse_kv_cache_dtype(require_value("--kv-cache-dtype"));
        } else if (option == "--draft-model") {
            engine_options.speculative_draft_model_path =
                path_from_utf8(require_value("--draft-model"));
        } else if (option == "--draft-tokens") {
            engine_options.speculative_draft_tokens =
                static_cast<std::uint32_t>(std::stoul(require_value("--draft-tokens")));
        } else if (option == "--gpu-kv-paging") {
            engine_options.gpu_kv_paging =
                std::stoul(require_value("--gpu-kv-paging")) != 0;
        } else if (option == "--gpu-kv-page-size") {
            engine_options.gpu_kv_page_size =
                static_cast<std::uint32_t>(std::stoul(require_value("--gpu-kv-page-size")));
        } else if (option == "--gpu-kv-trim") {
            engine_options.gpu_kv_trim_after_generation =
                std::stoul(require_value("--gpu-kv-trim")) != 0;
        } else if (option == "--vram-budget-mib") {
            engine_options.memory_budget.vram_bytes =
                std::stoull(require_value("--vram-budget-mib")) * 1024ULL * 1024ULL;
        } else if (option == "--ram-budget-mib") {
            engine_options.memory_budget.ram_bytes =
                std::stoull(require_value("--ram-budget-mib")) * 1024ULL * 1024ULL;
        } else {
            std::cerr << "Unknown benchmark option: " << option << '\n';
            return 2;
        }
    }
    if (max_new_tokens == 0) {
        std::cerr << "--max-new-tokens must be > 0\n";
        return 2;
    }
    if (runs == 0) {
        std::cerr << "--runs must be > 0\n";
        return 2;
    }
    if (warmup_runs < -1) {
        std::cerr << "--warmup must be >= 0\n";
        return 2;
    }
    if (prompt_explicit && prompt_tokens_target != 0) {
        std::cerr << "--prompt and --prompt-tokens are mutually exclusive\n";
        return 2;
    }
    const std::uint32_t warmups =
        warmup_runs >= 0 ? static_cast<std::uint32_t>(warmup_runs)
                         : (runs > 1 ? 1U : 0U);
    engine_options.prefix_cache = prefix_cache;

    const auto wall_start = std::chrono::steady_clock::now();
    const ProcessMemoryInfo memory_before = query_process_memory();
    const ProcessCpuTime cpu_before = query_process_cpu_time();

    auto engine = Engine::load(model_path, engine_options);
    const ProcessMemoryInfo memory_loaded = query_process_memory();

    GenerationConfig config;
    config.max_new_tokens = max_new_tokens;
    config.sampling.temperature = 0.0F;
    config.sampling.top_k = 0;
    config.sampling.top_p = 1.0F;
    config.sampling.repetition_penalty = 1.0F;
    config.sampling.repetition_last_n = 0;
    config.sampling.seed = 0;

    if (prompt_tokens_target != 0) {
        // Build a synthetic prompt with (as close as the tokenizer allows)
        // exactly prompt_tokens_target tokens, llama-bench ppN style.
        // Pick a repeat unit this tokenizer can represent (" the" is one
        // token in BPE/SentencePiece vocabularies; tiny test vocabularies
        // may only cover single letters).
        std::string unit = " the";
        for (const char* candidate :
             {" the", " a", "a ", "x ", "1 ", "a"}) {
            try {
                // Test the repeated form: some vocabularies encode a
                // single unit but not its repetition.
                std::string probe;
                for (int i = 0; i < 4; ++i) {
                    probe += candidate;
                }
                if (!probe.empty() && probe.back() == ' ') {
                    probe.pop_back();
                }
                (void)engine->tokenizer().encode(
                    probe, EncodeOptions{false, false});
                unit = candidate;
                break;
            } catch (const std::exception&) {
                continue;
            }
        }
        std::size_t repeats = prompt_tokens_target;
        for (int attempt = 0; attempt < 16; ++attempt) {
            prompt.clear();
            prompt.reserve(repeats * unit.size());
            for (std::size_t i = 0; i < repeats; ++i) {
                prompt += unit;
            }
            if (!prompt.empty() && prompt.back() == ' ') {
                prompt.pop_back();
            }
            const auto encoded = engine->tokenizer().encode(
                prompt, EncodeOptions{engine->info().add_bos, false});
            if (encoded.size() == prompt_tokens_target) {
                break;
            }
            if (encoded.size() < prompt_tokens_target) {
                repeats += prompt_tokens_target - encoded.size();
            } else {
                const std::size_t excess = encoded.size() - prompt_tokens_target;
                if (excess >= repeats) {
                    break;
                }
                repeats -= excess;
            }
        }
    }

    for (std::uint32_t i = 0; i < warmups; ++i) {
        (void)engine->generate(prompt, config);
    }
    std::vector<GenerationResult> results;
    results.reserve(runs);
    for (std::uint32_t i = 0; i < runs; ++i) {
        results.push_back(engine->generate(prompt, config));
    }
    const auto median_of = [](std::vector<double> values) {
        std::sort(values.begin(), values.end());
        const std::size_t mid = values.size() / 2;
        return values.size() % 2 != 0
                   ? values[mid]
                   : (values[mid - 1] + values[mid]) / 2.0;
    };
    std::vector<double> prefill_rates;
    std::vector<double> decode_rates;
    std::vector<double> ttft_values;
    for (const auto& entry : results) {
        prefill_rates.push_back(entry.stats.prompt_tokens_per_second);
        decode_rates.push_back(entry.stats.generation_tokens_per_second);
        ttft_values.push_back(entry.stats.ttft_ms);
    }
    const double median_prefill_rate = median_of(prefill_rates);
    const double median_decode_rate = median_of(decode_rates);
    const double median_ttft_ms = median_of(ttft_values);
    // Detailed section below describes the run closest to median decode.
    const GenerationResult& result = *std::min_element(
        results.begin(), results.end(),
        [&](const GenerationResult& a, const GenerationResult& b) {
            return std::abs(a.stats.generation_tokens_per_second -
                            median_decode_rate) <
                   std::abs(b.stats.generation_tokens_per_second -
                            median_decode_rate);
        });
    const auto wall_end = std::chrono::steady_clock::now();
    const ProcessMemoryInfo memory_after = query_process_memory();
    const ProcessCpuTime cpu_after = query_process_cpu_time();
    const MemoryInfo system_memory = query_memory_info();

    const double wall_seconds =
        std::chrono::duration<double>(wall_end - wall_start).count();
    const double cpu_seconds =
        (cpu_after.user_seconds + cpu_after.kernel_seconds) -
        (cpu_before.user_seconds + cpu_before.kernel_seconds);

    const auto& info = engine->info();
    if (runs == 1 && warmups == 0) {
        std::cout << "NEXUS benchmark (measured once; no estimated values)\n";
    } else {
        std::cout << "NEXUS benchmark (measured " << runs << " runs after "
                  << warmups << " warmup; median reported)\n";
    }
    std::cout << "model: " << info.model_path << '\n'
              << "architecture: " << info.architecture
              << " | storage: " << info.storage_summary << '\n'
              << "backend: " << info.backend_name << " (" << info.simd << ")\n"
              << "threads: " << (engine_options.threads == 0
                                     ? std::thread::hardware_concurrency()
                                     : engine_options.threads)
              << " | context: " << info.context_length
              << " | prefill batch: " << info.prefill_batch_size
              << " | prompt tokens: " << result.stats.prompt_tokens
              << " | max new tokens: " << max_new_tokens << '\n';
    if (!info.gpu_name.empty()) {
        std::cout << "GPU: " << info.gpu_name
                  << " | layers: " << info.gpu_layers << "/" << info.layer_count
                  << " | GPU weights: " << human_bytes(info.gpu_weight_bytes)
                  << " | GPU KV: " << human_bytes(info.gpu_kv_cache_bytes)
                  << (info.gpu_kv_paged ? " (paged " + std::to_string(info.gpu_kv_page_size) + " pos/page, " + std::to_string(info.gpu_kv_pages_used) + "/" + std::to_string(info.gpu_kv_pages_allocated) + " pages, alloc " + std::to_string(info.gpu_kv_page_allocations) + ", reuse " + std::to_string(info.gpu_kv_page_reuses) + ")" : " (flat)")
                  << '\n'
                  << "GPU reservation: " << human_bytes(info.gpu_reserved_bytes)
                  << " this engine | "
                  << human_bytes(info.process_gpu_reserved_bytes)
                  << " process\n";
    }
    std::cout << "RAM estimate: " << human_bytes(info.estimated_ram_bytes)
              << " (budget "
              << (info.memory_budget_ram_bytes == 0
                      ? std::string("none")
                      : human_bytes(info.memory_budget_ram_bytes))
              << ")\n";
    if (prompt_tokens_target != 0) {
        std::cout << "prompt: <synthetic " << result.stats.prompt_tokens
                  << " tokens>\n";
    } else {
        std::cout << "prompt: \"" << prompt << "\"\n";
    }
    std::cout << "runs: " << runs << " | warmup: " << warmups
              << " | prefix cache: " << (prefix_cache ? "on" : "off")
              << " | cached prompt tokens: "
              << result.stats.cached_prompt_tokens << '\n';
    if (runs > 1) {
        for (std::size_t i = 0; i < results.size(); ++i) {
            std::cout << "run " << (i + 1) << ": pp"
                      << results[i].stats.prompt_tokens << ' '
                      << std::fixed << std::setprecision(3)
                      << results[i].stats.prompt_tokens_per_second
                      << " tokens/s | tg"
                      << results[i].stats.generated_tokens << ' '
                      << results[i].stats.generation_tokens_per_second
                      << " tokens/s | TTFT " << results[i].stats.ttft_ms
                      << " ms\n";
        }
        std::cout << "median: pp" << result.stats.prompt_tokens << ' '
                  << median_prefill_rate << " tokens/s | tg"
                  << result.stats.generated_tokens << ' '
                  << median_decode_rate << " tokens/s | TTFT "
                  << median_ttft_ms << " ms\n\n";
    }
    std::cout
              << "sampling: greedy (temperature 0)\n\n"
              << std::fixed << std::setprecision(3)
              << "model load time: " << info.load_time_ms << " ms\n"
              << "tokenization: " << result.stats.tokenization_ms << " ms\n"
              << "prefill: " << result.stats.prefill_ms << " ms\n"
              << "TTFT: " << result.stats.ttft_ms << " ms\n"
              << "decode: " << result.stats.decode_ms << " ms\n"
              << "total generation: " << result.stats.total_ms << " ms\n"
              << "prompt processing: " << result.stats.prompt_tokens_per_second
              << " tokens/s\n"
              << "generation: " << result.stats.generation_tokens_per_second
              << " tokens/s\n"
              << "generated tokens: " << result.stats.generated_tokens
              << " (finish: " << to_string(result.finish_reason) << ")\n";
    if (!info.speculative_draft_model_path.empty()) {
        const double acceptance =
            result.stats.speculative_drafted_tokens == 0
                ? 0.0
                : static_cast<double>(
                      result.stats.speculative_accepted_tokens) /
                      result.stats.speculative_drafted_tokens;
        std::cout << "speculative: draft " << info.speculative_draft_model_path
                  << " | " << info.speculative_draft_tokens
                  << " tokens/round | rounds "
                  << result.stats.speculative_rounds << " | drafted "
                  << result.stats.speculative_drafted_tokens
                  << " | accepted "
                  << result.stats.speculative_accepted_tokens
                  << " | acceptance " << acceptance << "\n";
    }
    std::cout << "\n"
              << "KV cache: " << human_bytes(result.stats.kv_cache_bytes) << " capacity\n"
              << "KV cache dtype: " << to_string(info.kv_cache_dtype)
              << " (CPU storage; GPU KV is f32)\n"
              << "KV cache pages: " << info.kv_page_size
              << " positions/page, " << info.kv_page_allocations
              << " allocations, " << info.kv_page_reuses << " reuses\n"
              << "KV cache resident/peak: "
              << human_bytes(info.kv_cache_allocated_bytes) << " / "
              << human_bytes(info.kv_cache_peak_bytes)
              << " | internal fragmentation slots: "
              << info.kv_internal_fragmentation_slots << '\n'
              << "host->GPU / GPU->host token traffic: "
              << human_bytes(info.gpu_uploaded_bytes) << " / "
              << human_bytes(info.gpu_downloaded_bytes) << '\n'
              << "weight bytes: " << human_bytes(info.weight_bytes) << '\n'
              << "process working set before load: "
              << human_bytes(memory_before.working_set_bytes) << '\n'
              << "process working set after load: "
              << human_bytes(memory_loaded.working_set_bytes) << '\n'
              << "process working set after generation: "
              << human_bytes(memory_after.working_set_bytes) << '\n'
              << "process peak working set: "
              << human_bytes(memory_after.peak_working_set_bytes) << '\n'
              << "process private/commit: "
              << human_bytes(memory_after.private_bytes) << " / "
              << human_bytes(memory_after.commit_bytes) << '\n'
              << "process page faults: " << memory_after.page_fault_count << '\n'
              << "system RAM total/available: "
              << human_bytes(system_memory.total_physical_bytes) << " / "
              << human_bytes(system_memory.available_physical_bytes) << '\n'
              << "CPU time (user/kernel): " << cpu_after.user_seconds
              << " s / " << cpu_after.kernel_seconds << " s\n"
              << "process CPU utilization (one core = 100%): "
              << (wall_seconds > 0.0 ? 100.0 * cpu_seconds / wall_seconds : 0.0)
              << " %\n"
              << "wall time including load: " << wall_seconds * 1000.0 << " ms\n";
    return 0;
}

int runtime_selftest(std::size_t threads);

int backend_command(int argc, char** argv)
{
    if (argc < 1) {
        std::cerr << "backend requires a subcommand: list, test\n";
        return 2;
    }
    const std::string subcommand = argv[0];
    if (subcommand == "list") {
        const auto backends = enumerate_backends();
        std::cout << "NEXUS backends (compiled/available are separate states)\n";
        for (const auto& backend : backends) {
            std::cout << "  " << std::left << std::setw(10)
                      << to_string(backend.kind) << " compiled="
                      << (backend.compiled ? "yes" : "no")
                      << " available=" << (backend.available ? "yes" : "no")
                      << " devices=" << backend.device_count << " | "
                      << backend.reason << '\n';
        }
        return 0;
    }
    if (subcommand == "test") {
        std::size_t threads = 0;
        for (int i = 1; i < argc; ++i) {
            if (std::string_view(argv[i]) == "--threads" && i + 1 < argc) {
                threads = static_cast<std::size_t>(std::stoul(argv[++i]));
            }
        }
        const int cpu_result = runtime_selftest(threads);
        int gpu_result = 0;
        const VulkanDeviceInfo gpu = query_preferred_vulkan_device();
        if (gpu.available) {
            gpu_result = gpu_selftest();
        } else {
            std::cout << "GPU backend unavailable: " << gpu.error << '\n';
        }
        return cpu_result == 0 ? gpu_result : 1;
    }
    std::cerr << "Unknown backend subcommand: " << subcommand << '\n';
    return 2;
}
int runtime_selftest(std::size_t threads)
{
    CpuBackend backend(threads);
    const auto ctx = backend.context();

    std::mt19937 rng(0x4E455855U);
    std::uniform_real_distribution<float> distribution(-0.5F, 0.5F);

    constexpr std::int64_t kM = 64;
    constexpr std::int64_t kK = 48;
    constexpr std::int64_t kN = 40;

    Tensor a = Tensor::allocate(Shape::matrix(kM, kK), DType::f32);
    Tensor b = Tensor::allocate(Shape::matrix(kK, kN), DType::f32);
    Tensor out = Tensor::allocate(Shape::matrix(kM, kN), DType::f32);
    for (std::size_t i = 0; i < a.numel(); ++i) {
        a.f32_data()[i] = distribution(rng);
    }
    for (std::size_t i = 0; i < b.numel(); ++i) {
        b.f32_data()[i] = distribution(rng);
    }

    cpu::matmul(a, b, out, MatmulLayout::nn, ctx);

    double max_error = 0.0;
    for (std::int64_t row = 0; row < kM; ++row) {
        for (std::int64_t col = 0; col < kN; ++col) {
            double reference = 0.0;
            for (std::int64_t k = 0; k < kK; ++k) {
                reference += static_cast<double>(a.f32_data()[row * kK + k]) *
                             static_cast<double>(b.f32_data()[k * kN + col]);
            }
            max_error =
                std::max(max_error, std::abs(reference - out.f32_data()[row * kN + col]));
        }
    }

    std::cout << "Matmul correctness (64x48 * 48x40) max abs error vs double: "
              << std::scientific << max_error << std::defaultfloat << '\n';
    if (!(max_error < 1.0e-3)) {
        std::cerr << "FAILED: matmul correctness exceeded tolerance\n";
        return 1;
    }

    constexpr std::int64_t kSize = 512;
    constexpr int kIterations = 10;
    Tensor big_a = Tensor::allocate(Shape::matrix(kSize, kSize), DType::f32);
    Tensor big_b = Tensor::allocate(Shape::matrix(kSize, kSize), DType::f32);
    Tensor big_out = Tensor::allocate(Shape::matrix(kSize, kSize), DType::f32);
    for (std::size_t i = 0; i < big_a.numel(); ++i) {
        big_a.f32_data()[i] = distribution(rng);
        big_b.f32_data()[i] = distribution(rng);
    }

    cpu::matmul(big_a, big_b, big_out, MatmulLayout::nn, ctx);
    const auto start = std::chrono::steady_clock::now();
    for (int iteration = 0; iteration < kIterations; ++iteration) {
        cpu::matmul(big_a, big_b, big_out, MatmulLayout::nn, ctx);
    }
    const auto elapsed = std::chrono::duration<double>(
        std::chrono::steady_clock::now() - start);
    const double operations = 2.0 * static_cast<double>(kSize) * kSize * kSize *
                              static_cast<double>(kIterations);
    const double gflops = operations / elapsed.count() / 1.0e9;

    double checksum = 0.0;
    for (std::size_t i = 0; i < big_out.numel(); i += 997) {
        checksum += big_out.f32_data()[i];
    }

    std::cout << "CPU matmul 512x512x512 x " << kIterations
              << " (threads=" << backend.thread_pool().size()
              << ", simd=" << to_string(backend.simd()) << ")\n"
              << "  measured: " << std::fixed << std::setprecision(3)
              << elapsed.count() << " s, " << std::setprecision(2) << gflops
              << " GFLOP/s\n"
              << "  checksum: " << checksum << "\n"
              << "This is a single-machine measurement of this build, not a comparison "
                 "against other engines.\n";
    return 0;
}

int server_command(int argc, char** argv)
{
#if defined(_WIN32)
    wchar_t module[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, module, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        std::cerr << "cannot resolve the nexus executable path\n";
        return 1;
    }
    fs::path server =
        fs::path(std::wstring(module, length)).parent_path() /
        L"nexus-server.exe";
    if (!fs::exists(server)) {
        const fs::path build_server =
            fs::path(std::wstring(module, length)).parent_path().parent_path() /
            L"server" / L"nexus-server.exe";
        if (fs::exists(build_server)) {
            server = build_server;
        }
    }
    if (!fs::exists(server)) {
        std::cerr << "nexus-server.exe was not found next to nexus.exe\n";
        return 1;
    }
    const auto quote = [](const std::wstring& value) {
        std::wstring result = L"\"";
        std::size_t backslashes = 0;
        for (wchar_t character : value) {
            if (character == L'\\') {
                ++backslashes;
                continue;
            }
            if (character == L'"') {
                result.append(backslashes * 2 + 1, L'\\');
                result.push_back(L'"');
                backslashes = 0;
                continue;
            }
            result.append(backslashes, L'\\');
            backslashes = 0;
            result.push_back(character);
        }
        result.append(backslashes * 2, L'\\');
        result.push_back(L'"');
        return result;
    };
    std::wstring command = quote(server.wstring());
    for (int i = 0; i < argc; ++i) {
        command += L" ";
        command += quote(widen_utf8(argv[i]));
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(server.c_str(), command.data(), nullptr, nullptr,
                        FALSE, 0, nullptr, nullptr, &startup, &process)) {
        std::cerr << "failed to start nexus-server.exe (error "
                  << GetLastError() << ")\n";
        return 1;
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD exit_code = 1;
    GetExitCodeProcess(process.hProcess, &exit_code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return static_cast<int>(exit_code);
#else
    (void)argc;
    (void)argv;
    std::cerr << "nexus-server is available on Windows builds only\n";
    return 1;
#endif
}

#if defined(_WIN32)
fs::path current_executable_directory()
{
    wchar_t module[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, module, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        return {};
    }
    return fs::path(std::wstring(module, length)).parent_path();
}

fs::path find_installed_script(const char* name)
{
    const fs::path exe_dir = current_executable_directory();
    if (exe_dir.empty()) {
        return {};
    }
    const fs::path candidates[] = {
        exe_dir / name,
        exe_dir.parent_path() / name,
        exe_dir / "scripts" / name,
        exe_dir.parent_path() / "scripts" / name,
        exe_dir.parent_path().parent_path() / "scripts" / name,
    };
    std::error_code ec;
    for (const fs::path& candidate : candidates) {
        if (fs::is_regular_file(candidate, ec)) {
            return candidate;
        }
    }
    return {};
}

int run_powershell_script(const char* script_name,
                          const std::vector<std::string>& arguments)
{
    const fs::path script = find_installed_script(script_name);
    if (script.empty()) {
        std::cerr << script_name
                  << " was not found next to the NEXUS installation.\n"
                  << "Reinstall NEXUS with the PowerShell installer.\n";
        return 2;
    }
    const auto quote = [](const std::wstring& value) {
        std::wstring result = L"\"";
        std::size_t backslashes = 0;
        for (wchar_t character : value) {
            if (character == L'\\') {
                ++backslashes;
                continue;
            }
            if (character == L'"') {
                result.append(backslashes * 2 + 1, L'\\');
                result.push_back(L'"');
                backslashes = 0;
                continue;
            }
            result.append(backslashes, L'\\');
            backslashes = 0;
            result.push_back(character);
        }
        result.append(backslashes * 2, L'\\');
        result.push_back(L'"');
        return result;
    };
    const fs::path powershellFallback =
        fs::path(std::getenv("SystemRoot") ? std::getenv("SystemRoot") : "C:\\Windows") /
        L"System32" / L"WindowsPowerShell" / L"v1.0" / L"powershell.exe";
    fs::path powershell = powershellFallback;
    wchar_t discovered[MAX_PATH]{};
    const DWORD discoveredLength = SearchPathW(
        nullptr, L"pwsh.exe", nullptr, MAX_PATH, discovered, nullptr);
    if (discoveredLength > 0 && discoveredLength < MAX_PATH) {
        powershell = fs::path(std::wstring(discovered, discoveredLength));
    }
    if (!fs::exists(powershell)) {
        std::cerr << "PowerShell was not found: "
                  << path_to_utf8(powershell) << '\n';
        return 1;
    }
    const bool uninstall = std::string_view(script_name) == "uninstall.ps1";
    std::wstring command = quote(powershell.wstring()) +
                           L" -NoProfile -ExecutionPolicy Bypass -File " +
                           quote(script.wstring());
    for (const std::string& argument : arguments) {
        command += L" ";
        command += quote(widen_utf8(argument));
    }
    command += L" -WaitForPid " + std::to_wstring(GetCurrentProcessId());

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(powershell.c_str(), command.data(), nullptr, nullptr,
                        FALSE, CREATE_NEW_CONSOLE, nullptr, nullptr,
                        &startup, &process)) {
        std::cerr << "failed to start " << script_name << " (error "
                  << GetLastError() << ")\n";
        return 1;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    std::cout << (uninstall ? "Uninstall" : "Update")
              << " started in a new PowerShell window.\n";
    return 0;
}
#endif

struct UninstallOptions {
    bool help = false;
    bool purge_user_data = false;
    bool yes = false;
    std::string install_dir;
};

bool parse_uninstall_options(int argc, char** argv, UninstallOptions& options,
                             std::string& error)
{
    for (int i = 0; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--help" || argument == "-h") {
            options.help = true;
        } else if (argument == "--purge-user-data") {
            options.purge_user_data = true;
        } else if (argument == "--yes" || argument == "-y") {
            options.yes = true;
        } else if (argument == "--install-dir") {
            if (i + 1 >= argc) {
                error = "--install-dir requires a path";
                return false;
            }
            options.install_dir = argv[++i];
        } else {
            error = "unknown uninstall option: " + argument;
            return false;
        }
    }
    return true;
}

int uninstall_command(int argc, char** argv)
{
    UninstallOptions options;
    std::string error;
    if (!parse_uninstall_options(argc, argv, options, error)) {
        std::cerr << "nexus uninstall: " << error << "\n"
                  << "Run 'nexus uninstall --help' for usage.\n";
        return 2;
    }
    if (options.help) {
        std::cout
            << "Usage: nexus uninstall [options]\n\n"
            << "Removes the NEXUS application, its user PATH entry, its\n"
            << "shortcuts, and its uninstall registry entry.\n\n"
            << "Options:\n"
            << "  --purge-user-data   Also remove models, conversations and\n"
            << "                      settings under %LOCALAPPDATA%\\NEXUS\n"
            << "  --yes               Skip the purge confirmation prompt\n"
            << "  --install-dir PATH  Uninstall from a custom install directory\n"
            << "  --help              Show this help\n\n"
            << "User data is preserved unless --purge-user-data is used.\n"
            << "The script runs in a new PowerShell window after this CLI exits.\n";
        return 0;
    }
#if defined(_WIN32)
    if (!options.install_dir.empty()) {
        std::error_code ec;
        fs::path requested = path_from_utf8(options.install_dir);
        fs::path root = fs::weakly_canonical(requested, ec);
        if (ec) {
            std::cerr << "nexus uninstall: invalid install directory: "
                      << options.install_dir << " (" << ec.message() << ")\n";
            return 2;
        }
        if (root == root.root_path()) {
            std::cerr << "nexus uninstall: refusing a drive root: "
                      << path_to_utf8(root) << '\n';
            return 2;
        }
        if (!fs::is_directory(root, ec)) {
            std::cerr << "nexus uninstall: NEXUS is not installed at "
                      << path_to_utf8(root) << "; nothing was removed.\n";
            return 1;
        }
        const fs::path markers[] = {
            root / "bin" / "nexus.exe",
            root / "nexus.exe",
            root / "VERSION",
        };
        bool is_nexus = false;
        for (const fs::path& marker : markers) {
            if (fs::is_regular_file(marker, ec)) {
                is_nexus = true;
                break;
            }
        }
        if (!is_nexus) {
            std::cerr << "nexus uninstall: refusing to remove a directory that "
                         "does not look like a NEXUS installation: "
                      << path_to_utf8(root) << '\n';
            return 2;
        }
        options.install_dir = path_to_utf8(root);
    }
    std::vector<std::string> arguments;
    if (options.purge_user_data) {
        arguments.push_back("-PurgeUserData");
    }
    if (options.yes) {
        arguments.push_back("-Yes");
    }
    if (!options.install_dir.empty()) {
        arguments.push_back("-InstallDir");
        arguments.push_back(options.install_dir);
    }
    return run_powershell_script("uninstall.ps1", arguments);
#else
    (void)options;
    std::cerr
        << "nexus uninstall: automatic uninstall is available for Windows\n"
        << "PowerShell installations only.\n"
        << "NEXUS did not install files through a Linux/macOS package, so this\n"
        << "command will not delete anything here.\n"
        << "If you installed from a source build, remove that build directory\n"
        << "manually and delete only the NEXUS data directory you created.\n";
    return 1;
#endif
}

int run(int argc, char** argv)
{
    if (argc <= 1) {
        return print_usage();
    }

    std::string command = argv[1];
    if (command == "--help" || command == "-h" || command == "help") {
        return print_usage();
    }
    if (command == "--version" || command == "-V" || command == "version") {
        std::cout << "nexus " << kCliVersion << '\n' << version_line() << '\n';
        return 0;
    }

    if (command == "info") {
        print_runtime_info();
        char list[] = "list";
        char* backend_args[] = {list};
        return backend_command(1, backend_args);
    }
    if (command == "status") {
        return print_status();
    }
    if (command == "sessions") {
        return print_sessions();
    }
    if (command == "doctor") {
        return run_doctor();
    }
    if (command == "uninstall") {
        return uninstall_command(argc - 2, argv + 2);
    }
    if (command == "update") {
#if defined(_WIN32)
        std::vector<std::string> arguments;
        for (int i = 2; i < argc; ++i) {
            arguments.emplace_back(argv[i]);
        }
        return run_powershell_script("update.ps1", arguments);
#else
        std::cerr << "update is available on Windows builds only\n";
        return 1;
#endif
    }
    if (command == "config") {
        std::cout << version_line() << '\n'
                  << "models directory: " << default_models_directory().string()
                  << '\n'
                  << "data directory: "
                  << (std::getenv("LOCALAPPDATA") != nullptr
                          ? (fs::path(std::getenv("LOCALAPPDATA")) / "NEXUS")
                                .string()
                          : std::string("NEXUS"))
                  << '\n';
        for (const auto& backend : enumerate_backends()) {
            std::cout << "backend " << to_string(backend.kind)
                      << ": compiled=" << (backend.compiled ? "yes" : "no")
                      << " available=" << (backend.available ? "yes" : "no")
                      << " | " << backend.reason << '\n';
        }
        return 0;
    }

    if (command == "runtime" && argc >= 3) {
        const std::string subcommand = argv[2];
        if (subcommand == "info") {
            print_runtime_info();
            return 0;
        }
        if (subcommand == "selftest") {
            std::size_t threads = 0;
            for (int i = 3; i < argc; ++i) {
                if (std::string_view(argv[i]) == "--threads" && i + 1 < argc) {
                    threads = static_cast<std::size_t>(std::stoul(argv[++i]));
                }
            }
            return runtime_selftest(threads);
        }
        if (subcommand == "memory") {
            print_process_memory();
            return 0;
        }
    }

    if (command == "models" && argc < 3) {
        return models_list(0, nullptr);
    }
    if (command == "models" && argc >= 3) {
        const std::string subcommand = argv[2];
        if (subcommand == "import") {
            if (argc < 4) {
                std::cerr << "models import requires a source .gguf path\n";
                return 2;
            }
            const fs::path source = path_from_utf8(argv[3]);
            const fs::path directory = argc >= 5
                                           ? path_from_utf8(argv[4])
                                           : default_models_directory();
            std::error_code ec;
            fs::create_directories(directory, ec);
            if (ec) {
                std::cerr << "cannot create models directory: " << ec.message()
                          << '\n';
                return 1;
            }
            const fs::path destination = directory / source.filename();
            if (fs::exists(destination, ec)) {
                std::cerr << "destination already exists: " << destination
                          << '\n';
                return 1;
            }
            fs::copy_file(source, destination, fs::copy_options::none, ec);
            if (ec) {
                std::cerr << "import failed: " << ec.message() << '\n';
                return 1;
            }
            std::cout << "imported: " << destination << '\n';
            return 0;
        }
        if (subcommand == "list") {
            return models_list(argc - 3, argv + 3);
        }
        if (subcommand == "info" || subcommand == "inspect") {
            if (argc < 4) {
                std::cerr << "models info requires a .gguf file path\n";
                return 2;
            }
            bool show_tensors = false;
            for (int i = 4; i < argc; ++i) {
                if (std::string_view(argv[i]) == "--tensors") {
                    show_tensors = true;
                }
            }
            return models_info(argv[3], show_tensors);
        }
        if (subcommand == "verify") {
            if (argc < 4) {
                std::cerr << "models verify requires a .gguf file path\n";
                return 2;
            }
            bool checksum = false;
            for (int i = 4; i < argc; ++i) {
                if (std::string_view(argv[i]) == "--checksum") {
                    checksum = true;
                }
            }
            return models_verify(argv[3], checksum);
        }
    }

    if (command == "generate" || command == "run") {
        return generate_command(argc - 2, argv + 2);
    }

    if (command == "benchmark") {
        return benchmark_command(argc - 2, argv + 2);
    }

    if (command == "hardware") {
        print_hardware();
        return 0;
    }
    if (command == "gpu") {
        return gpu_command(argc - 2, argv + 2);
    }
    if (command == "backend") {
        return backend_command(argc - 2, argv + 2);
    }
    if (command == "server") {
        return server_command(argc - 2, argv + 2);
    }

    std::cerr << "Unknown or incomplete command: " << command << '\n'
              << "Run 'nexus --help' for available commands.\n";
    return 2;
}

int run_guarded(int argc, char** argv)
{
    try {
        return run(argc, argv);
    } catch (const Error& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "unexpected error: " << error.what() << '\n';
        return 1;
    }
}

} // namespace

int main(int argc, char** argv)
{
#if defined(_WIN32)
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    int wide_argc = 0;
    LPWSTR* wide_argv = CommandLineToArgvW(GetCommandLineW(), &wide_argc);
    if (wide_argv != nullptr) {
        std::vector<std::string> storage;
        storage.reserve(static_cast<std::size_t>(wide_argc));
        for (int i = 0; i < wide_argc; ++i) {
            storage.push_back(narrow_utf8(wide_argv[i]));
        }
        LocalFree(wide_argv);
        std::vector<char*> pointers;
        pointers.reserve(storage.size());
        for (auto& argument : storage) {
            pointers.push_back(argument.data());
        }
        return run_guarded(static_cast<int>(pointers.size()),
                           pointers.data());
    }
#endif
    return run_guarded(argc, argv);
}
