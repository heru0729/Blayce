# NEXUS Runtime SDK

The SDK is a static C++20 library with public headers. It contains no external
inference runtime and no model files.

## Contents

```text
include/nexus/runtime/*.h
lib/libnexus_runtime.a
lib/libnexus_volk.a       # Vulkan-enabled builds
LICENSE
LICENSES.md
```

Windows MinGW link:

```powershell
g++ -std=c++20 -I sdk\include app.cpp `
  sdk\lib\libnexus_runtime.a sdk\lib\libnexus_volk.a `
  -lpsapi -ldxgi -lole32
```

CPU-only builds omit `libnexus_volk.a`; build the Runtime with
`-DNEXUS_ENABLE_VULKAN=OFF`. `dxgi`/`ole32` are Windows system libraries used
by `query_gpu_memory_budget`; CMake consumers inherit them from the static
target.

## Minimal generation

```cpp
#include "nexus/runtime/engine.h"
#include "nexus/runtime/path.h"

#include <atomic>
#include <iostream>

int main(int argc, char** argv)
{
    using namespace nexus::runtime;
    EngineOptions options;
    options.threads = 8;
    options.backend = BackendPreference::automatic;

    auto engine = Engine::load(path_from_utf8(argv[1]), options);
    GenerationConfig config;
    config.max_new_tokens = 64;
    config.sampling.temperature = 0.7F;

    std::atomic<bool> cancel{false};
    const auto result = engine->generate(
        "Once upon a time", config,
        [](const GeneratedToken& token) {
            std::cout << token.text << std::flush;
            return true;
        },
        &cancel);
    std::cout << "\nfinish=" << to_string(result.finish_reason) << "\n";
}
```

`path_from_utf8` is required on Windows when a path comes from UTF-8 text
(configuration, CLI, network). `std::filesystem::path` already holds wide paths
when constructed by the Hub.

## Cancellation

The callback returns `false`, or another thread sets the `std::atomic<bool>`
passed as `cancel`. `GenerationResult.cancelled` becomes true and partial text
is preserved. A cancelled generation resets KV state for the next run.

## Streaming and stop handling

The callback receives `GeneratedToken` values with text, id, and index fields.
UTF-8 sequences and stop sequences are held back until complete. Return `false`
to stop without throwing.

## Memory and placement

```cpp
EngineOptions options;
options.memory_budget.vram_bytes = 8ULL * 1024 * 1024 * 1024;
options.memory_budget.ram_bytes  = 16ULL * 1024 * 1024 * 1024;
options.gpu_kv_paging = true;
options.gpu_kv_trim_after_generation = true;
auto engine = Engine::load(path, options);
const auto& info = engine->info();
std::cout << info.backend_name << " layers=" << info.gpu_layers
          << " ram=" << info.estimated_ram_bytes
          << " reserved=" << info.gpu_reserved_bytes << "\n";
```

Budgets are enforced at load/placement. `automatic` falls back to CPU when GPU
memory cannot fit; `BackendPreference::vulkan` returns a typed error instead.

## API Server

`nexus-server` is a separate executable and is not part of the static SDK.
See `docs/API_SERVER.md` and `docs/API_SERVER_SECURITY.md`.

## ABI/API compatibility

- Public structs are additive; new fields are appended.
- `chat_template.h` exposes `format_chat_prompt` and the additive
  `format_chat_messages` helper for multi-turn clients.
- `Engine::load`, `generate`, tokenizer, sampling, GGUF, and memory APIs remain
  source-compatible with RC.4.
- The library is static; rebuild consumers when changing compiler ABI.
- Version is reported by `runtime::kVersionString` and `version_line()`.
