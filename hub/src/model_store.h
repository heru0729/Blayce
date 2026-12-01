#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace nexus::hub {

struct ModelEntry {
    std::filesystem::path path;
    std::string name;
    std::uint64_t file_size = 0;
    std::string architecture;
    std::string quantization;
    bool inference_ready = false;
    std::string reason;
    std::uint32_t context_length = 0;
    std::uint32_t layer_count = 0;
};

std::vector<ModelEntry> scan_models(const std::filesystem::path& directory);

std::optional<ModelEntry> inspect_model(const std::filesystem::path& path,
                                        std::string& error);

bool import_model(const std::filesystem::path& source,
                  const std::filesystem::path& directory,
                  std::filesystem::path& destination, std::string& error);

bool remove_model(const std::filesystem::path& path, std::string& error);

std::string model_display_name(const ModelEntry& entry);

} // namespace nexus::hub
