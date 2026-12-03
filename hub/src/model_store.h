#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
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

// Shared by the Chat model filter and the Models list. Case-insensitive for
// ASCII; UTF-8 substrings (for example Japanese model names) are matched
// byte-for-byte. An empty query matches everything.
bool model_matches_query(const ModelEntry& entry, std::string_view query);

} // namespace nexus::hub
