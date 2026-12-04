#include "nexus/sdk/json.hpp"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace nexus::sdk {
namespace {

void append_utf8(std::string& out, std::uint32_t code)
{
    if (code <= 0x7F) {
        out.push_back(static_cast<char>(code));
    } else if (code <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (code >> 6)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else if (code <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (code >> 12)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (code >> 18)));
        out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    }
}

class Parser {
public:
    Parser(std::string_view text, std::size_t max_depth)
        : text_(text), max_depth_(max_depth)
    {
    }

    JsonValue parse_document(std::string& error)
    {
        skip_space();
        JsonValue value = parse_value(0, error);
        if (!error.empty()) {
            return {};
        }
        skip_space();
        if (position_ != text_.size()) {
            error = "trailing characters after JSON value";
            return {};
        }
        return value;
    }

private:
    void skip_space()
    {
        while (position_ < text_.size()) {
            const char c = text_[position_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++position_;
            } else {
                break;
            }
        }
    }

    bool consume(char expected)
    {
        if (position_ < text_.size() && text_[position_] == expected) {
            ++position_;
            return true;
        }
        return false;
    }

    JsonValue parse_value(std::size_t depth, std::string& error)
    {
        if (depth > max_depth_) {
            error = "JSON nesting is too deep";
            return {};
        }
        if (position_ >= text_.size()) {
            error = "unexpected end of JSON";
            return {};
        }
        const char c = text_[position_];
        if (c == '{') {
            return parse_object(depth, error);
        }
        if (c == '[') {
            return parse_array(depth, error);
        }
        if (c == '"') {
            JsonValue value;
            value.type = JsonValue::Type::string;
            value.string = parse_string(error);
            return value;
        }
        if (c == 't' || c == 'f' || c == 'n') {
            return parse_literal(error);
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            return parse_number(error);
        }
        error = "unexpected character in JSON";
        return {};
    }

    JsonValue parse_object(std::size_t depth, std::string& error)
    {
        JsonValue value;
        value.type = JsonValue::Type::object;
        ++position_; // {
        skip_space();
        if (consume('}')) {
            return value;
        }
        while (true) {
            skip_space();
            if (position_ >= text_.size() || text_[position_] != '"') {
                error = "object key must be a string";
                return {};
            }
            const std::string key = parse_string(error);
            if (!error.empty()) {
                return {};
            }
            skip_space();
            if (!consume(':')) {
                error = "expected ':' in object";
                return {};
            }
            skip_space();
            JsonValue member = parse_value(depth + 1, error);
            if (!error.empty()) {
                return {};
            }
            value.object[key] = std::move(member);
            skip_space();
            if (consume(',')) {
                continue;
            }
            if (consume('}')) {
                return value;
            }
            error = "expected ',' or '}' in object";
            return {};
        }
    }

    JsonValue parse_array(std::size_t depth, std::string& error)
    {
        JsonValue value;
        value.type = JsonValue::Type::array;
        ++position_; // [
        skip_space();
        if (consume(']')) {
            return value;
        }
        while (true) {
            skip_space();
            JsonValue element = parse_value(depth + 1, error);
            if (!error.empty()) {
                return {};
            }
            value.array.push_back(std::move(element));
            skip_space();
            if (consume(',')) {
                continue;
            }
            if (consume(']')) {
                return value;
            }
            error = "expected ',' or ']' in array";
            return {};
        }
    }

    std::string parse_string(std::string& error)
    {
        if (!consume('"')) {
            error = "expected string";
            return {};
        }
        std::string result;
        while (position_ < text_.size()) {
            const char c = text_[position_++];
            if (c == '"') {
                return result;
            }
            if (static_cast<unsigned char>(c) < 0x20) {
                error = "control character in JSON string";
                return {};
            }
            if (c != '\\') {
                result.push_back(c);
                continue;
            }
            if (position_ >= text_.size()) {
                error = "unterminated escape";
                return {};
            }
            const char escape = text_[position_++];
            switch (escape) {
            case '"': result.push_back('"'); break;
            case '\\': result.push_back('\\'); break;
            case '/': result.push_back('/'); break;
            case 'b': result.push_back('\b'); break;
            case 'f': result.push_back('\f'); break;
            case 'n': result.push_back('\n'); break;
            case 'r': result.push_back('\r'); break;
            case 't': result.push_back('\t'); break;
            case 'u': {
                std::uint32_t code = 0;
                if (!parse_hex4(code)) {
                    error = "invalid \\u escape";
                    return {};
                }
                if (code >= 0xD800 && code <= 0xDBFF) {
                    if (position_ + 1 >= text_.size() ||
                        text_[position_] != '\\' ||
                        text_[position_ + 1] != 'u') {
                        error = "missing low surrogate";
                        return {};
                    }
                    position_ += 2;
                    std::uint32_t low = 0;
                    if (!parse_hex4(low) || low < 0xDC00 || low > 0xDFFF) {
                        error = "invalid low surrogate";
                        return {};
                    }
                    code = 0x10000 + ((code - 0xD800) << 10) +
                           (low - 0xDC00);
                } else if (code >= 0xDC00 && code <= 0xDFFF) {
                    error = "unexpected low surrogate";
                    return {};
                }
                append_utf8(result, code);
                break;
            }
            default:
                error = "invalid escape";
                return {};
            }
        }
        error = "unterminated string";
        return {};
    }

    bool parse_hex4(std::uint32_t& result)
    {
        if (position_ + 4 > text_.size()) {
            return false;
        }
        result = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = text_[position_++];
            result <<= 4;
            if (c >= '0' && c <= '9') {
                result |= static_cast<std::uint32_t>(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                result |= static_cast<std::uint32_t>(c - 'a' + 10);
            } else if (c >= 'A' && c <= 'F') {
                result |= static_cast<std::uint32_t>(c - 'A' + 10);
            } else {
                return false;
            }
        }
        return true;
    }

    JsonValue parse_literal(std::string& error)
    {
        if (text_.substr(position_, 4) == "true") {
            position_ += 4;
            JsonValue value;
            value.type = JsonValue::Type::boolean;
            value.boolean = true;
            return value;
        }
        if (text_.substr(position_, 5) == "false") {
            position_ += 5;
            JsonValue value;
            value.type = JsonValue::Type::boolean;
            value.boolean = false;
            return value;
        }
        if (text_.substr(position_, 4) == "null") {
            position_ += 4;
            return JsonValue{};
        }
        error = "invalid JSON literal";
        return {};
    }

    JsonValue parse_number(std::string& error)
    {
        const std::size_t begin = position_;
        if (text_[position_] == '-') {
            ++position_;
        }
        while (position_ < text_.size() &&
               ((text_[position_] >= '0' && text_[position_] <= '9') ||
                text_[position_] == '.' || text_[position_] == 'e' ||
                text_[position_] == 'E' || text_[position_] == '+' ||
                text_[position_] == '-')) {
            ++position_;
        }
        const std::string token(text_.substr(begin, position_ - begin));
        if (token.empty()) {
            error = "invalid number";
            return {};
        }
        char* end = nullptr;
        const double value = std::strtod(token.c_str(), &end);
        if (end == nullptr || *end != '\0' || !std::isfinite(value)) {
            error = "invalid number";
            return {};
        }
        JsonValue result;
        result.type = JsonValue::Type::number;
        result.number = value;
        return result;
    }

    std::string_view text_;
    std::size_t position_ = 0;
    std::size_t max_depth_ = 64;
};

} // namespace

const JsonValue* JsonValue::find(std::string_view key) const
{
    if (type != Type::object) {
        return nullptr;
    }
    const auto iterator = object.find(std::string(key));
    return iterator == object.end() ? nullptr : &iterator->second;
}

std::string JsonValue::as_string(std::string_view fallback) const
{
    return type == Type::string ? string : std::string(fallback);
}

double JsonValue::as_number(double fallback) const
{
    return type == Type::number ? number : fallback;
}

std::int64_t JsonValue::as_int(std::int64_t fallback) const
{
    if (type != Type::number) {
        return fallback;
    }
    return static_cast<std::int64_t>(number);
}

bool JsonValue::as_bool(bool fallback) const
{
    return type == Type::boolean ? boolean : fallback;
}

JsonValue JsonValue::parse(std::string_view text, std::string& error,
                           std::size_t max_depth)
{
    Parser parser(text, max_depth);
    error.clear();
    return parser.parse_document(error);
}

std::string json_escape(std::string_view text)
{
    std::ostringstream out;
    out << '"';
    for (const unsigned char c : text) {
        switch (c) {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
        case '\b': out << "\\b"; break;
        case '\f': out << "\\f"; break;
        case '\n': out << "\\n"; break;
        case '\r': out << "\\r"; break;
        case '\t': out << "\\t"; break;
        default:
            if (c < 0x20) {
                out << "\\u" << std::hex << std::setw(4)
                    << std::setfill('0') << static_cast<int>(c) << std::dec;
            } else {
                out << static_cast<char>(c);
            }
        }
    }
    out << '"';
    return out.str();
}

std::string JsonValue::dump() const
{
    switch (type) {
    case Type::null: return "null";
    case Type::boolean: return boolean ? "true" : "false";
    case Type::number: {
        std::ostringstream out;
        out << std::setprecision(15) << number;
        return out.str();
    }
    case Type::string: return json_escape(string);
    case Type::array: {
        std::string out = "[";
        for (std::size_t i = 0; i < array.size(); ++i) {
            if (i != 0) {
                out += ',';
            }
            out += array[i].dump();
        }
        out += ']';
        return out;
    }
    case Type::object: {
        std::string out = "{";
        bool first = true;
        for (const auto& entry : object) {
            if (!first) {
                out += ',';
            }
            first = false;
            out += json_escape(entry.first);
            out += ':';
            out += entry.second.dump();
        }
        out += '}';
        return out;
    }
    }
    return "null";
}

JsonValue JsonValue::make_object()
{
    JsonValue value;
    value.type = Type::object;
    return value;
}

JsonValue JsonValue::make_array()
{
    JsonValue value;
    value.type = Type::array;
    return value;
}

JsonValue JsonValue::make_string(std::string text)
{
    JsonValue value;
    value.type = Type::string;
    value.string = std::move(text);
    return value;
}

JsonValue JsonValue::make_number(double number)
{
    JsonValue value;
    value.type = Type::number;
    value.number = number;
    return value;
}

JsonValue JsonValue::make_bool(bool boolean)
{
    JsonValue value;
    value.type = Type::boolean;
    value.boolean = boolean;
    return value;
}

JsonValue JsonValue::make_null()
{
    return JsonValue{};
}

} // namespace nexus::sdk
