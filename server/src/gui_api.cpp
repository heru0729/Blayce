#include "gui_api.hpp"

#include "nexus/runtime/path.h"
#include "nexus/shared/model_catalog.h"
#include "nexus/shared/preferences.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <sstream>

namespace nexus::server {
namespace {

namespace fs = std::filesystem;

// Same cap as the static GUI file serving; saved session files are plain
// text transcripts and anything larger is not something to load into RAM.
constexpr std::uintmax_t kMaxSavedFileBytes = 8 * 1024 * 1024;

// Default system prompt for GUI chats. Replies stay in the user's
// language only, with no translations or glosses (a small model once
// answered a Japanese greeting with a Chinese gloss appended). The
// prompt itself stays language-neutral for global users; the GUI
// appends a Japanese-only instruction when the browser language is
// Japanese, and an explicit response-language setting takes precedence.
constexpr const char* kDefaultSystemPrompt =
    "You are NEXUS, a local AI assistant. Follow the user's request "
    "exactly and answer concisely. For greetings or very short inputs, "
    "give one short sentence or the conventional result; do not add "
    "examples, list multiple programming languages, or explain things "
    "the user did not ask for. When the user asks for code, return one "
    "correct fenced code block in the requested language. Always reply "
    "in the same language as the user's latest message, and in that "
    "language only, unless the user explicitly asks for another "
    "language or a later instruction specifies a different response "
    "language. Never add translations or glosses in other languages, "
    "including in parentheses. Never claim to have run code or accessed "
    "the network.";

std::string trim_copy(std::string_view text)
{
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end &&
           std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
        ++begin;
    }
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }
    return std::string(text.substr(begin, end - begin));
}

bool starts_with(std::string_view text, std::string_view prefix)
{
    return text.size() >= prefix.size() &&
           text.compare(0, prefix.size(), prefix) == 0;
}

// Returns the role for a saved role line ("You: ", "NEXUS: ",
// "Assistant: ") or an empty view when the line is a continuation line.
// `content_begin` receives the offset just past the prefix.
std::string_view saved_role(std::string_view line, std::size_t& content_begin)
{
    struct Prefix {
        std::string_view text;
        std::string_view role;
    };
    constexpr Prefix prefixes[] = {
        {"You: ", "user"},
        {"You:", "user"},
        {"NEXUS: ", "assistant"},
        {"NEXUS:", "assistant"},
        {"Assistant: ", "assistant"},
        {"Assistant:", "assistant"},
    };
    for (const Prefix& prefix : prefixes) {
        if (starts_with(line, prefix.text)) {
            content_begin = prefix.text.size();
            return prefix.role;
        }
    }
    return {};
}

bool is_escaped_continuation(std::string_view line)
{
    if (line.empty() || line[0] != '\\') {
        return false;
    }
    const std::string_view rest = line.substr(1);
    std::size_t ignored = 0;
    return !saved_role(rest, ignored).empty() || starts_with(rest, "\\");
}

void append_line(std::string& content, std::string_view line)
{
    if (!content.empty()) {
        content += '\n';
    }
    content += line;
}

std::string trim_trailing_blank_lines(std::string content)
{
    while (!content.empty() &&
           (content.back() == '\n' || content.back() == '\r' ||
            content.back() == ' ' || content.back() == '\t')) {
        content.pop_back();
    }
    return content;
}

bool has_txt_extension(const fs::path& path)
{
    std::string extension = nexus::runtime::path_to_utf8(path.extension());
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char character) {
                       return static_cast<char>(std::tolower(character));
                   });
    return extension == ".txt";
}

bool read_file_capped(const fs::path& path, std::string& contents)
{
    std::error_code error_code;
    const std::uintmax_t size = fs::file_size(path, error_code);
    if (error_code || size > kMaxSavedFileBytes) {
        return false;
    }
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    if (file.bad()) {
        return false;
    }
    contents = buffer.str();
    return true;
}

fs::path resolve_preferences_file(const fs::path& preferences_file)
{
    return preferences_file.empty()
               ? nexus::shared::preferences_file_path()
               : preferences_file;
}

} // namespace

fs::path gui_data_directory()
{
    return nexus::shared::preferences_file_path().parent_path();
}

SavedConversation parse_saved_conversation(const std::string& text,
                                             const std::string& fallback_name)
{
    SavedConversation conversation;
    conversation.name = fallback_name;

    std::istringstream input(text);
    std::string line;
    bool seen_message = false;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (!seen_message && starts_with(line, "#")) {
            const std::string_view view(line);
            if (starts_with(view, "# name:")) {
                const std::string name =
                    trim_copy(view.substr(std::string_view("# name:").size()));
                if (!name.empty()) {
                    conversation.name = name;
                }
            } else if (starts_with(view, "# created:")) {
                conversation.created = trim_copy(
                    view.substr(std::string_view("# created:").size()));
            }
            continue;
        }
        if (is_escaped_continuation(line)) {
            const std::string_view content =
                std::string_view(line).substr(1);
            if (conversation.messages.empty()) {
                conversation.messages.push_back(
                    {"info", std::string(content)});
                seen_message = true;
            } else {
                append_line(conversation.messages.back().content, content);
            }
            continue;
        }
        std::size_t content_begin = 0;
        const std::string_view role = saved_role(line, content_begin);
        if (!role.empty()) {
            conversation.messages.push_back(
                {std::string(role),
                 std::string(std::string_view(line).substr(content_begin))});
            seen_message = true;
            continue;
        }
        if (conversation.messages.empty()) {
            if (trim_copy(line).empty()) {
                continue;
            }
            // Saved loader: leading non-role lines become an info message.
            conversation.messages.push_back({"info", line});
            seen_message = true;
        } else {
            append_line(conversation.messages.back().content, line);
        }
    }
    for (SavedMessage& message : conversation.messages) {
        message.content = trim_trailing_blank_lines(message.content);
    }
    return conversation;
}

JsonValue saved_conversations_list(const fs::path& directory)
{
    JsonValue data = JsonValue::make_array();
    std::error_code error_code;
    if (fs::is_directory(directory, error_code)) {
        std::vector<fs::path> files;
        for (const auto& entry : fs::directory_iterator(directory, error_code)) {
            if (error_code) {
                break;
            }
            std::error_code entry_error;
            if (entry.is_regular_file(entry_error) &&
                has_txt_extension(entry.path())) {
                files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end());
        for (const fs::path& file : files) {
            JsonValue item = JsonValue::make_object();
            const std::string file_name =
                nexus::runtime::path_to_utf8(file.filename());
            item.object["file"] = JsonValue::make_string(file_name);
            item.object["name"] = JsonValue::make_string(
                nexus::runtime::path_to_utf8(file.stem()));
            item.object["is_last_chat"] =
                JsonValue::make_bool(file_name == "last-chat.txt");
            const std::uintmax_t size = fs::file_size(file, error_code);
            item.object["size_bytes"] = JsonValue::make_number(
                static_cast<double>(error_code ? 0 : size));
            std::string contents;
            if (!error_code && read_file_capped(file, contents)) {
                const SavedConversation parsed = parse_saved_conversation(
                    contents, nexus::runtime::path_to_utf8(file.stem()));
                item.object["name"] = JsonValue::make_string(parsed.name);
                item.object["created"] =
                    JsonValue::make_string(parsed.created);
                item.object["message_count"] = JsonValue::make_number(
                    static_cast<double>(parsed.messages.size()));
                item.object["too_large"] = JsonValue::make_bool(false);
            } else {
                item.object["created"] = JsonValue::make_string("");
                item.object["too_large"] = JsonValue::make_bool(true);
            }
            data.array.push_back(std::move(item));
        }
    }
    JsonValue root = JsonValue::make_object();
    root.object["object"] = JsonValue::make_string("list");
    root.object["data"] = std::move(data);
    return root;
}

JsonValue saved_conversations_delete_all(const fs::path& directory)
{
    std::size_t deleted = 0;
    std::size_t failed = 0;
    std::error_code error_code;
    if (fs::is_directory(directory, error_code)) {
        std::vector<fs::path> files;
        for (const auto& entry :
             fs::directory_iterator(directory, error_code)) {
            if (error_code) {
                break;
            }
            std::error_code entry_error;
            const bool is_link = entry.is_symlink(entry_error);
            entry_error.clear();
            if (!is_link && entry.is_regular_file(entry_error) &&
                has_txt_extension(entry.path())) {
                files.push_back(entry.path());
            }
        }
        for (const fs::path& file : files) {
            std::error_code remove_error;
            if (fs::remove(file, remove_error)) {
                ++deleted;
            } else {
                ++failed;
            }
        }
    }
    JsonValue root = JsonValue::make_object();
    root.object["object"] =
        JsonValue::make_string("saved_conversations_deleted");
    root.object["deleted"] =
        JsonValue::make_number(static_cast<double>(deleted));
    root.object["failed"] =
        JsonValue::make_number(static_cast<double>(failed));
    return root;
}

bool saved_conversation_read(const fs::path& directory,
                              const std::string& file_name,
                              JsonValue& result, int& status,
                              std::string& error)
{
    // Single .txt file name only; reject separators and Windows drive or
    // alternate-stream syntax before any filesystem access.
    if (file_name.empty() ||
        file_name.find('/') != std::string::npos ||
        file_name.find('\\') != std::string::npos ||
        file_name.find(':') != std::string::npos ||
        file_name == "." || file_name == "..") {
        status = 400;
        error = "file must be a single saved conversation .txt file name";
        return false;
    }
    std::error_code error_code;
    fs::path root;
    fs::path target;
    try {
        if (!has_txt_extension(
                nexus::runtime::path_from_utf8(file_name))) {
            status = 400;
            error =
                "file must be a single saved conversation .txt file name";
            return false;
        }
        root = fs::canonical(directory, error_code);
        if (error_code) {
            status = 404;
            error = "saved conversation not found";
            return false;
        }
        target = fs::canonical(
            root / nexus::runtime::path_from_utf8(file_name), error_code);
        if (error_code) {
            status = 404;
            error = "saved conversation not found";
            return false;
        }
    } catch (const std::exception&) {
        status = 400;
        error = "malformed saved conversation file name";
        return false;
    }
    const fs::path inside = fs::relative(target, root, error_code);
    if (error_code || inside.empty() ||
        *inside.begin() == fs::path("..") ||
        inside.has_parent_path()) {
        status = 404;
        error = "saved conversation not found";
        return false;
    }
    if (!fs::is_regular_file(target, error_code)) {
        status = 404;
        error = "saved conversation not found";
        return false;
    }
    const std::uintmax_t size = fs::file_size(target, error_code);
    if (error_code || size > kMaxSavedFileBytes) {
        status = 413;
        error = "saved conversation file too large";
        return false;
    }
    std::string contents;
    if (!read_file_capped(target, contents)) {
        status = 500;
        error = "failed to read saved conversation file";
        return false;
    }
    const SavedConversation parsed = parse_saved_conversation(
        contents, nexus::runtime::path_to_utf8(target.stem()));
    JsonValue messages = JsonValue::make_array();
    for (const SavedMessage& message : parsed.messages) {
        JsonValue item = JsonValue::make_object();
        item.object["role"] = JsonValue::make_string(message.role);
        item.object["content"] = JsonValue::make_string(message.content);
        messages.array.push_back(std::move(item));
    }
    result = JsonValue::make_object();
    result.object["file"] = JsonValue::make_string(file_name);
    result.object["name"] = JsonValue::make_string(parsed.name);
    result.object["created"] = JsonValue::make_string(parsed.created);
    result.object["messages"] = std::move(messages);
    return true;
}

JsonValue catalog_list(const fs::path& models_directory)
{
    JsonValue data = JsonValue::make_array();
    for (const nexus::shared::CatalogModel& model :
         nexus::shared::builtin_catalog()) {
        JsonValue item = JsonValue::make_object();
        item.object["id"] = JsonValue::make_string(model.id);
        item.object["name"] = JsonValue::make_string(model.name);
        item.object["developer"] = JsonValue::make_string(model.developer);
        item.object["family"] = JsonValue::make_string(model.family);
        item.object["parameters_billion"] =
            JsonValue::make_number(model.parameters_billion);
        item.object["quantization"] =
            JsonValue::make_string(model.quantization);
        item.object["file_size_bytes"] = JsonValue::make_number(
            static_cast<double>(model.file_size_bytes));
        item.object["context_length"] =
            JsonValue::make_number(model.context_length);
        item.object["license"] = JsonValue::make_string(model.license);
        item.object["source_url"] = JsonValue::make_string(model.source_url);
        item.object["runtime_status"] =
            JsonValue::make_string(model.runtime_status);
        item.object["japanese_status"] =
            JsonValue::make_string(model.japanese_status);
        // runtime_supported comes from the catalog definition. Gemma2
        // and Phi-3 run on the CPU graph (Vulkan falls back to CPU);
        // their real catalog files are not yet verified on hardware.
        item.object["runtime_supported"] =
            JsonValue::make_bool(model.runtime_supported);
        item.object["file_name"] = JsonValue::make_string(model.file_name);
        item.object["download_url"] =
            JsonValue::make_string(model.download_url);
        item.object["sha256"] = JsonValue::make_string(model.sha256);
        // The one entry the GUI highlights as the default pick.
        item.object["recommended"] =
            JsonValue::make_bool(model.id == "qwen2.5-7b-instruct-q4km");
        bool installed = false;
        if (!models_directory.empty() && !model.file_name.empty()) {
            std::error_code error_code;
            const fs::path path =
                models_directory /
                nexus::runtime::path_from_utf8(model.file_name);
            installed = fs::is_regular_file(path, error_code);
            if (installed) {
                item.object["installed_path"] = JsonValue::make_string(
                    nexus::runtime::path_to_utf8(path));
            }
        }
        item.object["installed"] = JsonValue::make_bool(installed);
        data.array.push_back(std::move(item));
    }
    JsonValue root = JsonValue::make_object();
    root.object["object"] = JsonValue::make_string("list");
    root.object["data"] = std::move(data);
#if defined(_WIN32)
    root.object["download_supported"] = JsonValue::make_bool(true);
#else
    root.object["download_supported"] = JsonValue::make_bool(false);
#endif
    return root;
}

namespace {

// Bounded little-endian reader over a GGUF header. Every read/skip is
// checked against the real file size so a malformed header can only
// produce "unknown", never a huge allocation or an endless loop.
class GgufHeaderReader {
public:
    explicit GgufHeaderReader(const fs::path& path)
    {
        std::error_code error_code;
        const std::uintmax_t size = fs::file_size(path, error_code);
        if (error_code) {
            return;
        }
        size_ = static_cast<std::uint64_t>(size);
        input_.open(path, std::ios::binary);
    }

    bool ok() const { return input_.is_open() && !failed_; }

    bool read_bytes(void* destination, std::uint64_t count)
    {
        if (failed_ || count > size_ - position_) {
            failed_ = true;
            return false;
        }
        input_.read(static_cast<char*>(destination),
                    static_cast<std::streamsize>(count));
        if (!input_) {
            failed_ = true;
            return false;
        }
        position_ += count;
        return true;
    }

    bool skip(std::uint64_t count)
    {
        if (failed_ || count > size_ - position_) {
            failed_ = true;
            return false;
        }
        input_.seekg(static_cast<std::streamoff>(count), std::ios::cur);
        if (!input_) {
            failed_ = true;
            return false;
        }
        position_ += count;
        return true;
    }

    template <typename T>
    bool read_int(T& value)
    {
        std::array<std::uint8_t, sizeof(T)> bytes{};
        if (!read_bytes(bytes.data(), bytes.size())) {
            return false;
        }
        std::uint64_t raw = 0;
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            raw |= static_cast<std::uint64_t>(bytes[i]) << (i * 8);
        }
        value = static_cast<T>(raw);
        return true;
    }

    // GGUF string: u64 length followed by that many bytes (no NUL).
    bool read_string(std::string& value, std::uint64_t max_length)
    {
        std::uint64_t length = 0;
        if (!read_int(length) || length > max_length) {
            failed_ = true;
            return false;
        }
        value.assign(static_cast<std::size_t>(length), '\0');
        return length == 0 || read_bytes(value.data(), length);
    }

    bool skip_string()
    {
        std::uint64_t length = 0;
        return read_int(length) && skip(length);
    }

    // Skips one metadata value of the given GGUF type. Returns false on
    // an unknown type or any truncated/oversized structure.
    bool skip_value(std::uint32_t type)
    {
        switch (type) {
        case 0:  // u8
        case 1:  // i8
        case 7:  // bool
            return skip(1);
        case 2:  // u16
        case 3:  // i16
            return skip(2);
        case 4:  // u32
        case 5:  // i32
        case 6:  // f32
            return skip(4);
        case 8:  // string
            return skip_string();
        case 9: {  // array
            std::uint32_t element_type = 0;
            std::uint64_t count = 0;
            if (!read_int(element_type) || !read_int(count) ||
                count > 64 * 1024 * 1024) {
                failed_ = true;
                return false;
            }
            if (element_type == 8) {
                for (std::uint64_t i = 0; i < count; ++i) {
                    if (!skip_string()) {
                        return false;
                    }
                }
                return true;
            }
            const std::uint64_t element_size =
                element_type == 0 || element_type == 1 || element_type == 7
                    ? 1
                    : element_type == 2 || element_type == 3
                          ? 2
                          : element_type == 4 || element_type == 5 ||
                                    element_type == 6
                                ? 4
                                : element_type == 10 || element_type == 11 ||
                                          element_type == 12
                                      ? 8
                                      : 0;
            if (element_size == 0 || count > size_ / element_size) {
                failed_ = true;
                return false;
            }
            return skip(count * element_size);
        }
        case 10:  // u64
        case 11:  // i64
        case 12:  // f64
            return skip(8);
        default:
            failed_ = true;
            return false;
        }
    }

private:
    std::ifstream input_;
    std::uint64_t size_ = 0;
    std::uint64_t position_ = 0;
    bool failed_ = false;
};

bool has_gguf_extension(const fs::path& path)
{
    std::string extension = nexus::runtime::path_to_utf8(path.extension());
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char character) {
                       return static_cast<char>(std::tolower(character));
                   });
    return extension == ".gguf";
}

} // namespace

std::string gguf_architecture(const fs::path& path)
{
    GgufHeaderReader reader(path);
    if (!reader.ok()) {
        return {};
    }
    std::array<char, 4> magic{};
    std::uint32_t version = 0;
    std::uint64_t tensor_count = 0;
    std::uint64_t kv_count = 0;
    if (!reader.read_bytes(magic.data(), magic.size()) ||
        std::memcmp(magic.data(), "GGUF", 4) != 0 ||
        !reader.read_int(version) || version == 0 || version > 3 ||
        !reader.read_int(tensor_count) || !reader.read_int(kv_count) ||
        kv_count > 100000) {
        return {};
    }
    (void)tensor_count;
    for (std::uint64_t i = 0; i < kv_count; ++i) {
        std::string key;
        std::uint32_t type = 0;
        if (!reader.read_string(key, 4096) || !reader.read_int(type)) {
            return {};
        }
        if (key == "general.architecture") {
            if (type != 8) {
                return {};
            }
            std::string architecture;
            if (!reader.read_string(architecture, 256) ||
                architecture.empty()) {
                return {};
            }
            return architecture;
        }
        if (!reader.skip_value(type)) {
            return {};
        }
    }
    return {};
}

JsonValue installed_models_list(const fs::path& models_directory)
{
    JsonValue data = JsonValue::make_array();
    std::error_code error_code;
    if (!models_directory.empty() &&
        fs::is_directory(models_directory, error_code)) {
        std::vector<fs::path> files;
        for (const auto& entry :
             fs::directory_iterator(models_directory, error_code)) {
            if (error_code) {
                break;
            }
            std::error_code entry_error;
            if (!entry.is_symlink(entry_error) &&
                entry.is_regular_file(entry_error) &&
                has_gguf_extension(entry.path())) {
                files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end());
        for (const fs::path& file : files) {
            JsonValue item = JsonValue::make_object();
            item.object["file_name"] = JsonValue::make_string(
                nexus::runtime::path_to_utf8(file.filename()));
            item.object["path"] =
                JsonValue::make_string(nexus::runtime::path_to_utf8(file));
            const std::uintmax_t size = fs::file_size(file, error_code);
            item.object["size_bytes"] = JsonValue::make_number(
                static_cast<double>(error_code ? 0 : size));
            const std::string architecture = gguf_architecture(file);
            if (architecture.empty()) {
                item.object["architecture"] = JsonValue{};
                item.object["support"] = JsonValue::make_string("unknown");
                item.object["runtime_supported"] = JsonValue{};
            } else {
                const bool supported = architecture == "llama" ||
                                       architecture == "qwen2" ||
                                       architecture == "gemma2" ||
                                       architecture == "phi3";
                item.object["architecture"] =
                    JsonValue::make_string(architecture);
                item.object["support"] = JsonValue::make_string(
                    supported ? "supported" : "unsupported");
                item.object["runtime_supported"] =
                    JsonValue::make_bool(supported);
            }
            data.array.push_back(std::move(item));
        }
    }
    JsonValue root = JsonValue::make_object();
    root.object["object"] = JsonValue::make_string("list");
    root.object["data"] = std::move(data);
    root.object["models_directory"] = JsonValue::make_string(
        nexus::runtime::path_to_utf8(models_directory));
    return root;
}

JsonValue preferences_get(const fs::path& preferences_file)
{
    const fs::path file = resolve_preferences_file(preferences_file);
    const nexus::shared::Preferences preferences =
        nexus::shared::load_preferences_from(file);
    JsonValue languages = JsonValue::make_array();
    for (const nexus::shared::LanguageChoice& choice :
         nexus::shared::response_languages()) {
        JsonValue item = JsonValue::make_object();
        item.object["code"] =
            JsonValue::make_string(std::string(choice.code));
        item.object["label"] =
            JsonValue::make_string(std::string(choice.label));
        item.object["instruction"] = JsonValue::make_string(
            nexus::shared::instruction_for(choice.value));
        languages.array.push_back(std::move(item));
    }
    JsonValue root = JsonValue::make_object();
    root.object["response_language"] = JsonValue::make_string(
        std::string(nexus::shared::to_code(preferences.response_language)));
    root.object["languages"] = std::move(languages);
    root.object["default_system_prompt"] =
        JsonValue::make_string(kDefaultSystemPrompt);
    return root;
}

bool preferences_update(const fs::path& preferences_file,
                        const JsonValue& body, JsonValue& result, int& status,
                        std::string& error)
{
    if (!body.is_object()) {
        status = 400;
        error = "request body must be a JSON object";
        return false;
    }
    const JsonValue* value = body.find("response_language");
    if (value == nullptr || !value->is_string()) {
        status = 400;
        error = "response_language must be a string code";
        return false;
    }
    bool known = false;
    for (const nexus::shared::LanguageChoice& choice :
         nexus::shared::response_languages()) {
        if (choice.code == value->string) {
            known = true;
            break;
        }
    }
    if (!known) {
        status = 400;
        error = "unknown response_language code: " + value->string;
        return false;
    }
    const fs::path file = resolve_preferences_file(preferences_file);
    nexus::shared::Preferences preferences =
        nexus::shared::load_preferences_from(file);
    preferences.response_language =
        nexus::shared::from_code(value->string);
    std::string save_error;
    if (!nexus::shared::save_preferences_to(file, preferences, save_error)) {
        status = 500;
        error = save_error;
        return false;
    }
    result = preferences_get(file);
    return true;
}

} // namespace nexus::server
