#include "json_schema.hpp"

#include <cmath>

namespace nexus::server {

bool supported_schema_type(const std::string& type)
{
    return type == "object" || type == "array" || type == "string" ||
           type == "number" || type == "integer" || type == "boolean" ||
           type == "null";
}

bool validate_schema_definition(const JsonValue& schema, std::string& error)
{
    if (!schema.is_object()) {
        error = "schema must be an object";
        return false;
    }
    const JsonValue* type = schema.find("type");
    if (type == nullptr || !type->is_string()) {
        error = "schema.type must be a string";
        return false;
    }
    if (!supported_schema_type(type->string)) {
        error = "unsupported schema type: " + type->string;
        return false;
    }
    for (const char* unsupported :
         {"oneOf", "anyOf", "allOf", "$ref", "not"}) {
        if (schema.find(unsupported) != nullptr) {
            error = std::string("unsupported schema keyword: ") + unsupported;
            return false;
        }
    }
    if (type->string == "object") {
        const JsonValue* properties = schema.find("properties");
        if (properties != nullptr) {
            if (!properties->is_object()) {
                error = "schema.properties must be an object";
                return false;
            }
            if (properties->object.size() > 128) {
                error = "schema.properties has too many entries";
                return false;
            }
            for (const auto& [name, child] : properties->object) {
                if (name.empty() || name.size() > 128) {
                    error = "schema property names must be 1-128 bytes";
                    return false;
                }
                if (!validate_schema_definition(child, error)) {
                    error = name + ": " + error;
                    return false;
                }
            }
        }
        const JsonValue* required = schema.find("required");
        if (required != nullptr) {
            if (!required->is_array()) {
                error = "schema.required must be an array";
                return false;
            }
            if (required->array.size() > 128) {
                error = "schema.required has too many entries";
                return false;
            }
            for (const auto& name : required->array) {
                if (!name.is_string()) {
                    error = "schema.required entries must be strings";
                    return false;
                }
            }
        }
    } else if (type->string == "array") {
        const JsonValue* items = schema.find("items");
        if (items != nullptr && !validate_schema_definition(*items, error)) {
            error = "items: " + error;
            return false;
        }
    }
    return true;
}

bool validate_schema_value(const JsonValue& schema, const JsonValue& value,
                           const std::string& path, std::string& error)
{
    if (!schema.is_object()) {
        error = path + ": schema is not an object";
        return false;
    }
    const JsonValue* type = schema.find("type");
    if (type == nullptr || !type->is_string()) {
        error = path + ": schema has no type";
        return false;
    }
    const std::string& kind = type->string;
    bool matches = false;
    if (kind == "object") {
        matches = value.is_object();
    } else if (kind == "array") {
        matches = value.is_array();
    } else if (kind == "string") {
        matches = value.is_string();
    } else if (kind == "number") {
        matches = value.is_number();
    } else if (kind == "integer") {
        matches = value.is_number() && std::floor(value.number) == value.number;
    } else if (kind == "boolean") {
        matches = value.is_bool();
    } else if (kind == "null") {
        matches = value.is_null();
    }
    if (!matches) {
        error = path + ": expected " + kind;
        return false;
    }
    if (kind == "object") {
        const JsonValue* required = schema.find("required");
        if (required != nullptr) {
            for (const auto& name : required->array) {
                if (value.find(name.string) == nullptr) {
                    error = path + ": missing required field " + name.string;
                    return false;
                }
            }
        }
        const JsonValue* properties = schema.find("properties");
        if (properties != nullptr) {
            for (const auto& [name, child] : properties->object) {
                const JsonValue* member = value.find(name);
                if (member != nullptr &&
                    !validate_schema_value(child, *member,
                                           path + "." + name, error)) {
                    return false;
                }
            }
        }
    } else if (kind == "array") {
        const JsonValue* items = schema.find("items");
        if (items != nullptr) {
            for (std::size_t index = 0; index < value.array.size(); ++index) {
                if (!validate_schema_value(
                        *items, value.array[index],
                        path + "[" + std::to_string(index) + "]", error)) {
                    return false;
                }
            }
        }
    }
    return true;
}

} // namespace nexus::server
