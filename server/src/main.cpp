#include "http_server.hpp"
#include "server_settings.hpp"

#include "nexus/runtime/engine.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/path.h"
#include "nexus/runtime/version.h"
#include "nexus/shared/preferences.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#endif

namespace {

std::atomic<bool> g_stop{false};

#if defined(_WIN32)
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

// Default GUI location: a "gui" directory next to the executable, or in the
// current working directory, when it contains index.html. Empty when no
// such directory exists (GUI serving stays disabled).
std::string default_gui_dir()
{
    std::error_code error_code;
    std::vector<std::filesystem::path> candidates;
#if defined(_WIN32)
    std::wstring module_path(MAX_PATH, L'\0');
    const DWORD length = GetModuleFileNameW(
        nullptr, module_path.data(),
        static_cast<DWORD>(module_path.size()));
    if (length > 0 && length < module_path.size()) {
        module_path.resize(length);
        candidates.push_back(
            std::filesystem::path(module_path).parent_path() / "gui");
    }
#endif
    candidates.push_back(std::filesystem::current_path(error_code) / "gui");
    for (const auto& candidate : candidates) {
        if (std::filesystem::is_regular_file(candidate / "index.html",
                                             error_code)) {
            return nexus::runtime::path_to_utf8(candidate);
        }
    }
    return {};
}

// Opens `url` in the default browser (Windows ShellExecute). Returns
// false when the platform has no opener here or the shell refused; the
// caller still prints the URL so it can be opened manually.
bool open_in_browser(const std::string& url)
{
#if defined(_WIN32)
    const std::wstring wide_url(url.begin(), url.end());
    const HINSTANCE result = ShellExecuteW(nullptr, L"open", wide_url.c_str(),
                                           nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(result) > 32;
#else
    (void)url;
    return false;
#endif
}

// Records a successfully loaded model as preferences.ini last_model
// through the shared writer (unrelated lines preserved). Best-effort.
void remember_last_model(const std::string& model)
{
    try {
        nexus::shared::Preferences preferences =
            nexus::shared::load_preferences();
        if (preferences.last_model == model) {
            return;
        }
        preferences.last_model = model;
        std::string error;
        if (!nexus::shared::save_preferences(preferences, error)) {
            std::cerr << "warning: could not remember last model: " << error
                      << '\n';
        }
    } catch (const std::exception& exception) {
        std::cerr << "warning: could not remember last model: "
                  << exception.what() << '\n';
    }
}

} // namespace

int server_main(int argc, char** argv)
{
    // The tray redirects stdout/stderr to nexus-server.log. Without
    // unit-buffering, std::cout lines (including "listening") sit in the
    // CRT buffer when redirected to a file and the log looks like the
    // server stopped right after the engine logger's last line.
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;
    try {
        std::string model;
        std::string host = "127.0.0.1";
        bool host_explicit = false;
        bool context_explicit = false;
        std::uint16_t port = 8080;
        std::string api_key;
        std::string api_key_file;
        bool allow_insecure_lan = false; // deprecated; retained for source compatibility
        std::size_t config_workers = 4;
        std::size_t config_max_queue = 16;
        std::size_t config_max_generation_inflight = 1;
        std::size_t config_generation_queue = 1;
        std::uint32_t config_generation_queue_timeout_ms = 2000;
        std::string config_cors_origin;
        std::size_t config_rate_limit = 100;
        std::uint32_t config_timeout_ms = 120000;
        std::string embeddings = "off";
        bool prefix_cache = true;
        std::string session_dir;
        std::size_t session_max_count = 128;
        std::size_t session_max_messages = 512;
        std::size_t session_max_file_bytes = 8 * 1024 * 1024;
        std::string gui_dir;
        bool gui_dir_set = false;
        bool no_gui = false;
        bool open_browser = false;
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
                host_explicit = true;
            } else if (option == "--port") {
                port = static_cast<std::uint16_t>(
                    std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--api-key") {
                api_key = require_value(argc, argv, i, option);
            } else if (option == "--api-key-file") {
                api_key_file = require_value(argc, argv, i, option);
            } else if (option == "--allow-insecure-lan") {
                allow_insecure_lan = true;
                std::cerr << "warning: --allow-insecure-lan is deprecated; "
                             "LAN binds always require an API key\n";
            } else if (option == "--context") {
                options.context_length = static_cast<std::uint32_t>(
                    std::stoul(require_value(argc, argv, i, option)));
                context_explicit = true;
            } else if (option == "--threads") {
                options.threads = static_cast<std::size_t>(
                    std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--gpu-layers") {
                options.gpu_layers = static_cast<std::uint32_t>(
                    std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--prefill-batch") {
                options.prefill_batch_size = static_cast<std::uint32_t>(
                    std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--workers") {
                config_workers = static_cast<std::size_t>(
                    std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--max-queue") {
                config_max_queue = static_cast<std::size_t>(
                    std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--max-generation-inflight") {
                config_max_generation_inflight = static_cast<std::size_t>(
                    std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--generation-queue") {
                config_generation_queue = static_cast<std::size_t>(
                    std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--generation-queue-timeout-ms") {
                config_generation_queue_timeout_ms =
                    static_cast<std::uint32_t>(
                        std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--cors-origin") {
                config_cors_origin = require_value(argc, argv, i, option);
            } else if (option == "--rate-limit") {
                config_rate_limit = static_cast<std::size_t>(
                    std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--request-timeout-ms") {
                config_timeout_ms = static_cast<std::uint32_t>(
                    std::stoul(require_value(argc, argv, i, option)));
            } else if (option == "--embeddings") {
                embeddings = require_value(argc, argv, i, option);
                if (embeddings != "off" && embeddings != "pooled") {
                    throw std::runtime_error(
                        "embeddings must be off or pooled");
                }
            } else if (option == "--no-prefix-cache") {
                prefix_cache = false;
            } else if (option == "--session-dir") {
                session_dir = require_value(argc, argv, i, option);
            } else if (option == "--session-max-count") {
                session_max_count = static_cast<std::size_t>(
                    std::stoull(require_value(argc, argv, i, option)));
            } else if (option == "--session-max-messages") {
                session_max_messages = static_cast<std::size_t>(
                    std::stoull(require_value(argc, argv, i, option)));
            } else if (option == "--session-max-bytes") {
                session_max_file_bytes = static_cast<std::size_t>(
                    std::stoull(require_value(argc, argv, i, option)));
            } else if (option == "--gui-dir") {
                gui_dir = require_value(argc, argv, i, option);
                gui_dir_set = true;
            } else if (option == "--no-gui") {
                no_gui = true;
            } else if (option == "--open") {
                open_browser = true;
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
                    << "Usage: nexus-server [--model <file.gguf>] [options]\n"
                    << "  --model PATH             model to load at startup (optional;\n"
                    << "                           without it the last used model is\n"
                    << "                           reopened, or the GUI starts with no\n"
                    << "                           model loaded)\n"
                    << "  --open                   open the Web GUI in the default\n"
                    << "                           browser after startup\n"
                    << "  --host ADDR              default 127.0.0.1 (0.0.0.0 when LAN\n"
                    << "                           access is enabled in GUI settings)\n"
                    << "  --port N                 default 8080 (0 = ephemeral)\n"
                    << "  --api-key TOKEN          require Authorization: Bearer\n"
                    << "  --api-key-file PATH      read the API key from a file\n"
                    << "  --allow-insecure-lan     deprecated; LAN still requires a key\n"
                    << "  --context N              context length\n"
                    << "  --threads N              CPU threads\n"
                    << "  --gpu-layers N           0=auto\n"
                    << "  --prefill-batch N        default Runtime value\n"
                    << "  --workers N              client worker threads (default 4)\n"
                    << "  --max-queue N            queued clients per pool (default 16)\n"
                    << "  --max-generation-inflight N concurrent generation slots (default 1)\n"
                    << "  --generation-queue N     bounded generation wait queue (default 1)\n"
                    << "  --generation-queue-timeout-ms N wait limit before 503 (default 2000)\n"
                    << "  --cors-origin URL        exact browser origin for API Explorer (default off)\n"
                    << "  --rate-limit N           requests/second, 0 disables (default 100)\n"
                    << "  --request-timeout-ms N   socket read/write timeout (default 120000)\n"
                    << "  --embeddings off|pooled experimental pooled token embeddings\n"
                    << "  --no-prefix-cache        disable prefix-cache reuse (measurement)\n"
                    << "  --session-dir PATH       persist sessions as JSON files\n"
                    << "  --session-max-count N    default 128\n"
                    << "  --session-max-messages N default 512\n"
                    << "  --session-max-bytes N    per-session file limit (default 8 MiB)\n"
                    << "  --backend cpu|vulkan|auto\n"
                    << "  --gui-dir PATH           serve the Web GUI from PATH at / and /gui/\n"
                    << "                           (default: ./gui or exe-dir/gui when present)\n"
                    << "  --no-gui                 disable Web GUI serving\n\n"
                    << "Endpoints: GET /health, GET /v1/models, GET /v1/node,\n"
                    << "GET/POST /v1/lan, GET /v1/stats, POST /v1/backup/create,\n"
                    << "GET /v1/backup/list, POST /v1/backup/config,\n"
                    << "GET /v1/mcp/status, POST /v1/mcp/config,\n"
                    << "GET/POST /v1/model-settings,\n"
                    << "GET /v1/catalog, POST/GET/DELETE /v1/catalog/{id}/download,\n"
                    << "GET /v1/installed-models,\n"
                    << "POST /v1/completions, POST /v1/chat/completions,\n"
                    << "POST /v1/embeddings (only with --embeddings pooled).\n"
                    << "Streaming: set stream=true for text/event-stream SSE.\n";
                return 0;
            } else {
                throw std::runtime_error("unknown option " + option);
            }
        }
        options.prefix_cache = prefix_cache;
        if (!api_key_file.empty()) {
            if (!api_key.empty()) {
                throw std::runtime_error(
                    "use either --api-key or --api-key-file, not both");
            }
            std::ifstream file(nexus::runtime::path_from_utf8(api_key_file));
            if (!file) {
                throw std::runtime_error("cannot open API key file");
            }
            std::getline(file, api_key);
            while (!api_key.empty() &&
                   (api_key.back() == '\r' || api_key.back() == '\n' ||
                    api_key.back() == ' ' || api_key.back() == '\t')) {
                api_key.pop_back();
            }
            if (api_key.empty()) {
                throw std::runtime_error("API key file is empty");
            }
        } else if (api_key.empty()) {
            const char* environment_key = std::getenv("NEXUS_API_KEY");
            if (environment_key != nullptr) {
                api_key = environment_key;
            }
        }

        // --model is optional: without it, reopen the last successfully
        // loaded model (preferences.ini last_model) when that file still
        // exists; otherwise start with no model loaded and let the GUI
        // guide the user to the catalog / installed models. An explicit
        // --model that fails to load is still a hard startup error.
        //
        // The remembered model is loaded asynchronously AFTER the HTTP
        // listener is up: loading it before listen meant a slow, hanging
        // or crashing load (e.g. GPU OOM on a 7B model) left the whole
        // server offline and the GUI stuck on "未接続" with no way to
        // see what happened. Now /health and the GUI answer immediately
        // and the load progress/failure shows in the model status.
        const bool explicit_model = !model.empty();
        std::string remembered_model;
        if (!explicit_model) {
            const nexus::shared::Preferences preferences =
                nexus::shared::load_preferences();
            if (!preferences.last_model.empty()) {
                std::error_code error_code;
                if (std::filesystem::is_regular_file(
                        nexus::runtime::path_from_utf8(
                            preferences.last_model),
                        error_code)) {
                    remembered_model = preferences.last_model;
                    std::cout << "Reopening last used model after startup: "
                              << remembered_model << '\n';
                } else {
                    std::cout << "Last used model no longer exists: "
                              << preferences.last_model
                              << " (starting with no model loaded)\n";
                }
            }
        }
        // LAN access opt-in (GUI settings, preferences.ini lan_enabled).
        // An explicit --host always wins; otherwise LAN binds 0.0.0.0
        // and non-loopback clients must present the generated LAN API
        // key (shown in the GUI). The default stays loopback-only.
        {
            const std::filesystem::path preferences_file =
                nexus::shared::preferences_file_path();
            nexus::server::ServerSettings server_settings =
                nexus::server::load_server_settings(preferences_file);
            if (server_settings.lan_enabled && !host_explicit) {
                host = "0.0.0.0";
                if (api_key.empty() &&
                    server_settings.lan_api_key.empty()) {
                    server_settings.lan_api_key =
                        nexus::server::generate_api_key();
                    std::string save_error;
                    if (!nexus::server::save_server_settings(
                            preferences_file, server_settings, save_error)) {
                        std::cerr << "warning: could not save LAN API key: "
                                  << save_error << '\n';
                    }
                }
                std::cout << "LAN access is enabled: binding 0.0.0.0; "
                             "other devices need the LAN API key from "
                             "the GUI settings.\n";
            }
            // Stored per-model context for an explicit --model (the
            // remembered-model path applies it inside the server).
            if (explicit_model && !context_explicit) {
                const std::string file_name = nexus::runtime::path_to_utf8(
                    nexus::runtime::path_from_utf8(model).filename());
                const auto contexts =
                    nexus::server::load_model_contexts(preferences_file);
                if (const auto found = contexts.find(file_name);
                    found != contexts.end()) {
                    options.context_length = found->second;
                    std::cout << "Using stored context length "
                              << found->second << " for " << file_name
                              << '\n';
                }
            }
        }
        std::unique_ptr<nexus::runtime::Engine> engine;
        if (explicit_model) {
            std::cout << "Loading model: " << model << '\n';
            engine = nexus::runtime::Engine::load(
                nexus::runtime::path_from_utf8(model), options);
        }
        if (engine) {
            const nexus::runtime::EngineInfo info = engine->info();
            std::cout << "Backend: " << info.backend_name << '\n';
            if (!info.gpu_name.empty()) {
                std::cout << "GPU: " << info.gpu_name << " | layers: "
                          << info.gpu_layers << "/" << info.layer_count
                          << '\n';
            }
            remember_last_model(model);
        } else {
            std::cout << "No model loaded. Open the Web GUI and pick a "
                         "model from the catalog or the installed list.\n";
        }

        nexus::server::ApiServer::Config config;
        config.host = host;
        config.port = port;
        config.api_key = api_key;
        config.allow_insecure_lan = allow_insecure_lan;
        config.worker_threads = config_workers;
        config.max_queue = config_max_queue;
        config.max_generation_inflight = config_max_generation_inflight;
        config.generation_queue_capacity = config_generation_queue;
        config.generation_queue_timeout_ms =
            config_generation_queue_timeout_ms;
        config.cors_origin = config_cors_origin;
        config.max_requests_per_second = config_rate_limit;
        config.request_timeout_ms = config_timeout_ms;
        config.embeddings = embeddings;
        config.session_dir = session_dir;
        config.session_max_count = session_max_count;
        config.session_max_messages = session_max_messages;
        config.session_max_file_bytes = session_max_file_bytes;
        // In-app update: once the silent installer is running, exit so
        // file replacement is unobstructed. The installer also stops
        // the resident tray/server itself and relaunches tray + GUI.
        config.on_update_installer_launched = [] {
            std::cout << "Update installer launched; exiting for the "
                         "in-place update\n";
            g_stop.store(true);
        };
        if (no_gui) {
            config.gui_dir.clear();
        } else if (gui_dir_set) {
            config.gui_dir = gui_dir;
        } else {
            config.gui_dir = default_gui_dir();
        }
        nexus::server::ApiServer server(std::move(engine), model, config,
                                        options);
        std::string error;
        if (!server.start(error)) {
            std::cerr << "server start failed: " << error << '\n';
            return 1;
        }
        std::cout << "NEXUS API Server listening on http://" << host << ":"
                  << server.port() << '\n';
        if (!remembered_model.empty()) {
            std::string load_error;
            if (server.load_model_async(remembered_model, load_error)) {
                std::cout << "Loading last used model in background: "
                          << remembered_model << '\n';
            } else {
                std::cerr << "warning: could not start loading last used "
                             "model ("
                          << load_error
                          << "); starting with no model loaded\n";
            }
        }
        const std::string gui_host =
            (host == "0.0.0.0" || host == "::" || host == "[::]")
                ? "127.0.0.1"
                : host;
        const std::string gui_url = "http://" + gui_host + ":" +
                                    std::to_string(server.port()) + "/";
        if (!config.gui_dir.empty()) {
            std::cout << "Web GUI: " << gui_url << " (serving "
                      << config.gui_dir << ")\n";
        }
        if (open_browser) {
            // Only reached after a successful start, so a failed bind
            // never opens a browser tab.
            if (config.gui_dir.empty()) {
                std::cerr << "warning: --open given but the Web GUI is "
                             "disabled; not opening a browser\n";
            } else if (!open_in_browser(gui_url)) {
                std::cout << "Open this URL in your browser: " << gui_url
                          << '\n';
            }
        }
        if (host != "127.0.0.1" && host != "localhost") {
            std::cout << "Warning: plaintext HTTP is exposed beyond loopback. "
                      << "Use a TLS reverse proxy for untrusted networks. "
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
        return server_main(static_cast<int>(pointers.size()),
                           pointers.data());
    }
#endif
    return server_main(argc, argv);
}
