#include "http_server.hpp"

#include "nexus/runtime/engine.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/version.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <string>
#include <thread>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace {

std::atomic<bool> g_stop{false};

#if defined(_WIN32)
BOOL WINAPI console_handler(DWORD type)
{
    if (type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT ||
        type == CTRL_CLOSE_EVENT) {
        g_stop.store(true);
        return TRUE;
    }
    return FALSE;
}
#endif

std::string require_value(int argc, char** argv, int& index,
                          const std::string& option)
{
    if (index + 1 >= argc) {
        throw std::runtime_error("missing value for " + option);
    }
    return argv[++index];
}

} // namespace

int main(int argc, char** argv)
{
    try {
        std::string model;
        std::string host = "127.0.0.1";
        std::uint16_t port = 8080;
        std::string api_key;
        bool allow_insecure_lan = false;
        nexus::runtime::EngineOptions options;
        options.threads = 8;
        options.context_length = 0;
        options.backend = nexus::runtime::BackendPreference::automatic;

        for (int i = 1; i < argc; ++i) {
            const std::string option = argv[i];
            if (option == "--model") {
                model = require_value(argc, argv, i, option);
            } else if (option == "--host") {
                host = require_value(argc, argv, i, option);
            } else if (option == "--port") {
                port = static_cast<std::uint16_t>(
                    std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--api-key") {
                api_key = require_value(argc, argv, i, option);
            } else if (option == "--allow-insecure-lan") {
                allow_insecure_lan = true;
            } else if (option == "--context") {
                options.context_length = static_cast<std::uint32_t>(
                    std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--threads") {
                options.threads = static_cast<std::size_t>(
                    std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--gpu-layers") {
                options.gpu_layers = static_cast<std::uint32_t>(
                    std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--prefill-batch") {
                options.prefill_batch_size = static_cast<std::uint32_t>(
                    std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--backend") {
                const std::string backend =
                    require_value(argc, argv, i, option);
                if (backend == "cpu") {
                    options.backend = nexus::runtime::BackendPreference::cpu;
                } else if (backend == "vulkan") {
                    options.backend = nexus::runtime::BackendPreference::vulkan;
                } else if (backend == "auto") {
                    options.backend =
                        nexus::runtime::BackendPreference::automatic;
                } else {
                    throw std::runtime_error("unknown backend " + backend);
                }
            } else if (option == "--version") {
                std::cout << "NEXUS API Server "
                          << nexus::runtime::kVersionString << '\n';
                return 0;
            } else if (option == "--help") {
                std::cout
                    << "NEXUS API Server " << nexus::runtime::kVersionString
                    << "\n\n"
                    << "Usage: nexus-server --model <file.gguf> [options]\n"
                    << "  --host ADDR              default 127.0.0.1\n"
                    << "  --port N                 default 8080 (0 = ephemeral)\n"
                    << "  --api-key TOKEN          require Authorization: Bearer\n"
                    << "  --allow-insecure-lan     allow LAN bind without a key\n"
                    << "  --context N              context length\n"
                    << "  --threads N              CPU threads\n"
                    << "  --gpu-layers N           0=auto\n"
                    << "  --prefill-batch N        default Runtime value\n"
                    << "  --backend cpu|vulkan|auto\n\n"
                    << "Endpoints: GET /health, GET /v1/models, GET /v1/node,\n"
                    << "POST /v1/completions, POST /v1/chat/completions.\n"
                    << "Streaming responses are not implemented (stream=false).\n";
                return 0;
            } else {
                throw std::runtime_error("unknown option " + option);
            }
        }
        if (model.empty()) {
            std::cerr << "nexus-server requires --model <file.gguf>\n";
            return 2;
        }

        std::cout << "Loading model: " << model << '\n';
        auto engine = nexus::runtime::Engine::load(model, options);
        nexus::runtime::EngineInfo info = engine->info();
        std::cout << "Backend: " << info.backend_name << '\n';
        if (!info.gpu_name.empty()) {
            std::cout << "GPU: " << info.gpu_name << " | layers: "
                      << info.gpu_layers << "/" << info.layer_count << '\n';
        }

        nexus::server::ApiServer::Config config;
        config.host = host;
        config.port = port;
        config.api_key = api_key;
        config.allow_insecure_lan = allow_insecure_lan;
        nexus::server::ApiServer server(*engine, model, config);
        std::string error;
        if (!server.start(error)) {
            std::cerr << "server start failed: " << error << '\n';
            return 1;
        }
        std::cout << "NEXUS API Server listening on http://" << host << ":"
                  << server.port() << '\n';
        if (host != "127.0.0.1" && host != "localhost") {
            std::cout << "Warning: LAN bind active. "
                      << (api_key.empty() ? "No API key is configured."
                                          : "API key required.")
                      << '\n';
        }
#if defined(_WIN32)
        SetConsoleCtrlHandler(console_handler, TRUE);
#endif
        while (!g_stop.load() && server.running()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
        }
        server.stop();
        std::cout << "NEXUS API Server stopped\n";
        return 0;
    } catch (const nexus::runtime::Error& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    }
}
