#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace nexus::server {

// Small, strict JSON value used by the local API server. It intentionally
// supports only the subset needed for OpenAI-compatible request/response
// bodies and diagnostics, with explicit depth/size limits.
struct JsonValue {
    enum class Type {
        null,
        boolean,
        number,
        string,
        array,
        object,
    };

    Type type = Type::null;
    bool boolean = false;
    double number = 0.0;
    std::string string;
    std::vector<JsonValue> array;
    std::map<std::string, JsonValue> object;

    bool is_null() const noexcept { return type == Type::null; }
    bool is_bool() const noexcept { return type == Type::boolean; }
    bool is_number() const noexcept { return type == Type::number; }
    bool is_string() const noexcept { return type == Type::string; }
    bool is_array() const noexcept { return type == Type::array; }
    bool is_object() const noexcept { return type == Type::object; }

    const JsonValue* find(std::string_view key) const;

    // Returns an empty string when the value is not a string.
    std::string as_string(std::string_view fallback = {}) const;
    double as_number(double fallback = 0.0) const;
    std::int64_t as_int(std::int64_t fallback = 0) const;
    bool as_bool(bool fallback = false) const;

    static JsonValue parse(std::string_view text, std::string& error,
                           std::size_t max_depth = 64);
    std::string dump() const;

    static JsonValue make_object();
    static JsonValue make_array();
    static JsonValue make_string(std::string value);
    static JsonValue make_number(double value);
    static JsonValue make_bool(bool value);
    static JsonValue make_null();
};

// Escapes a UTF-8 string as a JSON string literal (including quotes).
std::string json_escape(std::string_view text);

} // namespace nexus::server
