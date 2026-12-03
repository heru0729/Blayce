#include "model_store.h"

#include "nexus/runtime/error.h"
#include "nexus/runtime/gguf.h"

#include <algorithm>
#include <cctype>
#include <system_error>

namespace nexus::hub {
namespace {

std::string to_utf8(const std::filesystem::path& path)
{
    const std::u8string value = path.u8string();
    return std::string(reinterpret_cast<const char*>(value.data()), value.size());
}

std::string lower_extension(const std::filesystem::path& path)
{
    std::string extension = to_utf8(path.extension());
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char value) {
                       return static_cast<char>(std::tolower(value));
                   });
    return extension;
}

std::string lower_ascii(std::string_view value)
{
    std::string result(value);
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char character) {
                       return static_cast<char>(std::tolower(character));
                   });
    return result;
}

} // namespace

std::optional<ModelEntry> inspect_model(const std::filesystem::path& path,
                                        std::string& error)
{
    try {
        const runtime::GgufFileInfo info = runtime::GgufParser::inspect(path);
        ModelEntry entry;
        entry.path = path;
        entry.name = to_utf8(path.filename());
        entry.file_size = info.file_size;
        entry.architecture =
            info.architecture.empty() ? "unknown" : info.architecture;
        entry.quantization = info.quantization_summary();
        entry.context_length = info.context_length().value_or(0);
        entry.layer_count = info.block_count().value_or(0);
        const auto status = runtime::evaluate_inference_status(info);
        entry.inference_ready = status.ready;
        entry.reason = status.reason;
        return entry;
    } catch (const runtime::Error& exception) {
        error = exception.what();
    } catch (const std::exception& exception) {
        error = exception.what();
    }
    return std::nullopt;
}

std::vector<ModelEntry> scan_models(const std::filesystem::path& directory)
{
    std::vector<ModelEntry> models;
    std::error_code ec;
    if (!std::filesystem::is_directory(directory, ec)) {
        return models;
    }
    for (const auto& item : std::filesystem::directory_iterator(directory, ec)) {
        if (ec) {
            break;
        }
        if (!item.is_regular_file(ec) || lower_extension(item.path()) != ".gguf") {
            continue;
        }
        std::string error;
        auto entry = inspect_model(item.path(), error);
        if (!entry) {
            ModelEntry failed;
            failed.path = item.path();
            failed.name = to_utf8(item.path().filename());
            failed.file_size = item.file_size(ec);
            failed.architecture = "unreadable";
            failed.quantization = "unknown";
            failed.reason = error;
            models.push_back(std::move(failed));
            continue;
        }
        models.push_back(std::move(*entry));
    }
    std::sort(models.begin(), models.end(),
              [](const ModelEntry& left, const ModelEntry& right) {
                  return left.name < right.name;
              });
    return models;
}

bool import_model(const std::filesystem::path& source,
                  const std::filesystem::path& directory,
                  std::filesystem::path& destination, std::string& error)
{
    std::error_code ec;
    if (!std::filesystem::is_regular_file(source, ec)) {
        error = "source file does not exist";
        return false;
    }
    if (lower_extension(source) != ".gguf") {
        error = "only .gguf files can be imported";
        return false;
    }
    std::filesystem::create_directories(directory, ec);
    if (ec) {
        error = "cannot create models directory: " + ec.message();
        return false;
    }
    destination = directory / source.filename();
    if (std::filesystem::exists(destination, ec)) {
        error = "destination already exists: " + to_utf8(destination.filename());
        return false;
    }
    std::filesystem::copy_file(source, destination,
                               std::filesystem::copy_options::none, ec);
    if (ec) {
        error = "copy failed: " + ec.message();
        return false;
    }
    return true;
}

bool remove_model(const std::filesystem::path& path, std::string& error)
{
    std::error_code ec;
    if (!std::filesystem::remove(path, ec) || ec) {
        error = ec ? ec.message() : "file was not removed";
        return false;
    }
    return true;
}

std::string model_display_name(const ModelEntry& entry)
{
    return entry.name.empty() ? "unnamed.gguf" : entry.name;
}

bool model_matches_query(const ModelEntry& entry, std::string_view query)
{
    const std::string trimmed = lower_ascii(query);
    if (trimmed.empty()) {
        return true;
    }
    const std::string haystack = lower_ascii(
        entry.name + " " + entry.architecture + " " + entry.quantization +
        " " + entry.reason);
    return haystack.find(trimmed) != std::string::npos;
}

} // namespace nexus::hub
