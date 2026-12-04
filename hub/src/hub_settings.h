#pragma once

#include "nexus/runtime/engine.h"

#include <filesystem>
#include <string>

namespace nexus::hub {

struct Settings {
    std::filesystem::path models_directory;
    std::filesystem::path download_directory;
    std::filesystem::path last_model;
    runtime::BackendPreference default_backend =
        runtime::BackendPreference::automatic;
    int threads = 0;
    int context_length = 0;
    bool dark_theme = true;
    std::string language = "auto";
    bool first_run_complete = false;
    bool tools_enabled = false;
    bool allow_clock_tool = false;
    bool allow_echo_tool = false;
    bool allow_system_tool = false;
    int tool_max_rounds = 3;
    int tool_timeout_seconds = 5;
};

std::filesystem::path app_data_directory();
std::filesystem::path default_models_directory();
std::filesystem::path settings_file_path();

Settings load_settings();
Settings load_settings_from(const std::filesystem::path& file);
bool save_settings(const Settings& settings, std::string& error);
bool save_settings_to(const std::filesystem::path& file,
                      const Settings& settings, std::string& error);

std::string backend_to_string(runtime::BackendPreference backend);
runtime::BackendPreference backend_from_string(const std::string& value);

} // namespace nexus::hub
