#pragma once

#include "json.hpp"

#include <string>

namespace nexus::server {

// Supported JSON Schema subset used by structured output and tool arguments.
// The implementation intentionally rejects composition keywords instead of
// pretending to support full JSON Schema.
bool supported_schema_type(const std::string& type);

bool validate_schema_definition(const JsonValue& schema, std::string& error);

bool validate_schema_value(const JsonValue& schema, const JsonValue& value,
                           const std::string& path, std::string& error);

} // namespace nexus::server
