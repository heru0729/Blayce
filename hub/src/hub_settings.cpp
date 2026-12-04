#include "hub_settings.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <string_view>
#include <system_error>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace nexus::hub {
namespace {

std::string to_utf8(const std::filesystem::path& path)
{
    const std::u8string value = path.u8string();
    return std::string(reinterpret_cast<const char*>(value.data()), value.size());
}

std::filesystem::path from_utf8(std::string_view value)
{
    return std::filesystem::path(std::u8string(
        reinterpret_cast<const char8_t*>(value.data()), value.size()));
}

std::filesystem::path environment_path(const wchar_t* name)
{
#if defined(_WIN32)
    const DWORD length = GetEnvironmentVariableW(name, nullptr, 0);
    if (length == 0) {
        return {};
    }
    std::wstring value(length, L'\0');
    const DWORD written = GetEnvironmentVariableW(name, value.data(), length);
    if (written == 0 || written >= length) {
        return {};
    }
    value.resize(written);
    return std::filesystem::path(value);
#else
    (void)name;
    return {};
#endif
}

std::string trim(std::string value)
{
    while (!value.empty() &&
           (value.back() == '\r' || value.back() == '\n' ||
            value.back() == ' ' || value.back() == '\t')) {
        value.pop_back();
    }
    std::size_t start = 0;
    while (start < value.size() &&
           (value[start] == ' ' || value[start] == '\t')) {
        ++start;
    }
    return value.substr(start);
}

} // namespace

std::filesystem::path app_data_directory()
{
    if (const auto custom = environment_path(L"NEXUS_HUB_DATA_DIR");
        !custom.empty()) {
        return custom;
    }
    if (const auto local = environment_path(L"LOCALAPPDATA"); !local.empty()) {
        return local / "NEXUS";
    }
    return std::filesystem::current_path() / "NEXUS";
}

std::filesystem::path default_models_directory()
{
    return app_data_directory() / "models";
}

std::filesystem::path settings_file_path()
{
    return app_data_directory() / "settings.ini";
}

std::string backend_to_string(runtime::BackendPreference backend)
{
    switch (backend) {
    case runtime::BackendPreference::automatic: return "auto";
    case runtime::BackendPreference::cpu: return "cpu";
    case runtime::BackendPreference::vulkan: return "vulkan";
    }
    return "auto";
}

runtime::BackendPreference backend_from_string(const std::string& value)
{
    if (value == "cpu") {
        return runtime::BackendPreference::cpu;
    }
    if (value == "vulkan" || value == "gpu") {
        return runtime::BackendPreference::vulkan;
    }
    return runtime::BackendPreference::automatic;
}

Settings load_settings()
{
    return load_settings_from(settings_file_path());
}

Settings load_settings_from(const std::filesystem::path& file)
{
    Settings settings;
    settings.models_directory = default_models_directory();
    settings.download_directory = settings.models_directory;
    std::ifstream input(file, std::ios::binary);
    if (!input) {
        return settings;
    }
    std::string line;
    while (std::getline(input, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') {
            continue;
        }
        const std::size_t separator = line.find('=');
        if (separator == std::string::npos) {
            continue;
        }
        const std::string key = line.substr(0, separator);
        const std::string value = line.substr(separator + 1);
        if (key == "models_dir" && !value.empty()) {
            settings.models_directory = from_utf8(value);
        } else if (key == "last_model" && !value.empty()) {
            settings.last_model = from_utf8(value);
        } else if (key == "download_dir" && !value.empty()) {
            settings.download_directory = from_utf8(value);
        } else if (key == "backend") {
            settings.default_backend = backend_from_string(value);
        } else if (key == "threads") {
            settings.threads = std::atoi(value.c_str());
        } else if (key == "context") {
            settings.context_length = std::atoi(value.c_str());
        } else if (key == "theme") {
            settings.dark_theme = value != "light";
        } else if (key == "language") {
            if (value == "en" || value == "ja" || value == "auto") {
                settings.language = value;
            }
        } else if (key == "first_run") {
            settings.first_run_complete = value == "1";
        } else if (key == "tools_enabled") {
            settings.tools_enabled = value == "1";
        } else if (key == "tool_clock") {
            settings.allow_clock_tool = value == "1";
        } else if (key == "tool_echo") {
            settings.allow_echo_tool = value == "1";
        } else if (key == "tool_system") {
            settings.allow_system_tool = value == "1";
        } else if (key == "tool_max_rounds") {
            settings.tool_max_rounds = std::atoi(value.c_str());
        } else if (key == "tool_timeout_seconds") {
            settings.tool_timeout_seconds = std::atoi(value.c_str());
        }
    }
    if (settings.models_directory.empty()) {
        settings.models_directory = default_models_directory();
    }
    if (settings.download_directory.empty()) {
        settings.download_directory = settings.models_directory;
    }
    settings.tool_max_rounds = std::clamp(settings.tool_max_rounds, 1, 10);
    settings.tool_timeout_seconds =
        std::clamp(settings.tool_timeout_seconds, 1, 60);
    return settings;
}

bool save_settings(const Settings& settings, std::string& error)
{
    return save_settings_to(settings_file_path(), settings, error);
}

bool save_settings_to(const std::filesystem::path& file,
                      const Settings& settings, std::string& error)
{
    try {
        std::filesystem::create_directories(file.parent_path());
        const std::filesystem::path temporary = file.string() + ".tmp";
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output) {
            error = "cannot open settings file for writing";
            return false;
        }
        output << "# NEXUS Hub settings v1\n"
               << "models_dir=" << to_utf8(settings.models_directory) << '\n'
               << "download_dir=" << to_utf8(settings.download_directory) << '\n'
               << "last_model=" << to_utf8(settings.last_model) << '\n'
               << "backend=" << backend_to_string(settings.default_backend)
               << '\n'
               << "threads=" << settings.threads << '\n'
               << "context=" << settings.context_length << '\n'
               << "theme=" << (settings.dark_theme ? "dark" : "light") << '\n'
               << "language=" << settings.language << '\n'
               << "first_run=" << (settings.first_run_complete ? 1 : 0) << '\n'
               << "tools_enabled=" << (settings.tools_enabled ? 1 : 0) << '\n'
               << "tool_clock=" << (settings.allow_clock_tool ? 1 : 0) << '\n'
               << "tool_echo=" << (settings.allow_echo_tool ? 1 : 0) << '\n'
               << "tool_system=" << (settings.allow_system_tool ? 1 : 0) << '\n'
               << "tool_max_rounds=" << settings.tool_max_rounds << '\n'
               << "tool_timeout_seconds=" << settings.tool_timeout_seconds
               << '\n';
        output.flush();
        if (!output) {
            error = "failed to write settings";
            return false;
        }
        output.close();
        std::error_code ec;
        std::filesystem::remove(file, ec);
        std::filesystem::rename(temporary, file, ec);
        if (ec) {
            error = "failed to replace settings file: " + ec.message();
            return false;
        }
        return true;
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    }
}

} // namespace nexus::hub
