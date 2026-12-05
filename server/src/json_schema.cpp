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
    for (const char* keyword : {"minLength", "maxLength", "minimum",
                                "maximum", "minItems", "maxItems"}) {
        const JsonValue* value = schema.find(keyword);
        if (value != nullptr &&
            (!value->is_number() || value->number < 0)) {
            error = std::string("schema.") + keyword +
                    " must be a non-negative number";
            return false;
        }
    }
    if (const JsonValue* additional = schema.find("additionalProperties");
        additional != nullptr && !additional->is_bool()) {
        error = "schema.additionalProperties must be a boolean";
        return false;
    }
    if (const JsonValue* values = schema.find("enum"); values != nullptr) {
        if (!values->is_array() || values->array.empty() ||
            values->array.size() > 64) {
            error = "schema.enum must be a non-empty array of at most 64 values";
            return false;
        }
        for (const auto& value : values->array) {
            if (!(value.is_string() || value.is_number() || value.is_bool() ||
                  value.is_null())) {
                error = "schema.enum entries must be scalar JSON values";
                return false;
            }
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

bool scalar_equal(const JsonValue& left, const JsonValue& right)
{
    if (left.is_string() && right.is_string()) {
        return left.string == right.string;
    }
    if (left.is_number() && right.is_number()) {
        return left.number == right.number;
    }
    if (left.is_bool() && right.is_bool()) {
        return left.boolean == right.boolean;
    }
    return left.is_null() && right.is_null();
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
    if (kind == "string") {
        if (const JsonValue* min = schema.find("minLength");
            min != nullptr && value.string.size() < min->number) {
            error = path + ": string is shorter than minLength";
            return false;
        }
        if (const JsonValue* max = schema.find("maxLength");
            max != nullptr && value.string.size() > max->number) {
            error = path + ": string is longer than maxLength";
            return false;
        }
    }
    if (kind == "number" || kind == "integer") {
        if (const JsonValue* min = schema.find("minimum");
            min != nullptr && value.number < min->number) {
            error = path + ": number is below minimum";
            return false;
        }
        if (const JsonValue* max = schema.find("maximum");
            max != nullptr && value.number > max->number) {
            error = path + ": number is above maximum";
            return false;
        }
    }
    if (kind == "array") {
        if (const JsonValue* min = schema.find("minItems");
            min != nullptr && value.array.size() < min->number) {
            error = path + ": array has fewer than minItems";
            return false;
        }
        if (const JsonValue* max = schema.find("maxItems");
            max != nullptr && value.array.size() > max->number) {
            error = path + ": array has more than maxItems";
            return false;
        }
    }
    if (const JsonValue* allowed = schema.find("enum"); allowed != nullptr) {
        bool found = false;
        for (const auto& candidate : allowed->array) {
            if (scalar_equal(candidate, value)) {
                found = true;
                break;
            }
        }
        if (!found) {
            error = path + ": value is not in enum";
            return false;
        }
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
        const JsonValue* additional = schema.find("additionalProperties");
        if (additional != nullptr && additional->is_bool() &&
            !additional->boolean) {
            for (const auto& [name, member] : value.object) {
                (void)member;
                if (properties == nullptr ||
                    properties->find(name) == nullptr) {
                    error = path + ": additional property not allowed: " + name;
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
