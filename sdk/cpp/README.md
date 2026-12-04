# NEXUS C++ SDK (development)

Windows C++20 client for the local NEXUS API Server. It uses WinHTTP and a
self-contained JSON parser; no external SDK dependency is required.

## Build

The SDK is built by the repository CMake build when tests/hub/server are
enabled:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target nexus_sdk_cpp nexus_sdk_cpp_example
```

Public include:

```cpp
#include "nexus/sdk/client.hpp"
```

CMake target: `NEXUS::CppSdk`

## Usage

```cpp
#include "nexus/sdk/client.hpp"

nexus::sdk::Client client("http://127.0.0.1:8080", "secret");
nexus::sdk::ChatMessage message;
message.role = "user";
message.content = "Hello";

nexus::sdk::ChatOptions options;
options.max_tokens = 64;
const auto result = client.chat({message}, options);
```

Streaming:

```cpp
client.chat_stream({message}, options, [](std::string_view delta) {
    std::cout << delta;
    return true; // false stops reading
});
```

Async:

```cpp
auto future = client.chat_async({message}, options);
const auto result = future.get();
```

## Features

| Feature | Status |
|---|---|
| Health/models/model status | Available |
| Chat completions | Available |
| Streaming callbacks | Available |
| Async chat | `std::async` wrapper |
| Embeddings | Available only with server `--embeddings pooled` |
| Sessions | In-memory server sessions; persistence is configured server-side |
| REST model load/unload/cancel | Available with the owning server |
| Tool calls | Raw `tools_json`, typed `ToolCall` results, history helpers |
| Tool execution | Caller-controlled; no auto execution |
| CMake target | `NEXUS::CppSdk` |
| Typed errors | `nexus::sdk::NexusError` with status/type/body |
| Timeout | Per-client WinHTTP timeout |

## Tool calls

```cpp
nexus::sdk::ChatOptions options;
options.tools_json = R"([{"type":"function","function":{
    "name":"clock",
    "parameters":{"type":"object","properties":{}}}}])";
const auto result = client.chat({message}, options);
for (const auto& call : result.tool_calls) {
    // Approve and execute in the application, then append:
    // assistant_tool_message(result)
    // tool_result_message(call, real_result_json)
}
```

The SDK never executes a tool call.

## Limits

- Windows-only in this build; WinHTTP is the transport.
- No TLS certificate pinning; use a trusted local endpoint or a proper HTTPS
  reverse proxy for remote exposure.
- No automatic retry (POST generation must not be silently duplicated).
- No MCP client implementation in the C++ SDK.

## Test

```powershell
ctest --test-dir build -R CppSdk --output-on-failure
```

The test starts a native loopback WinSock stub server; no model is required.
