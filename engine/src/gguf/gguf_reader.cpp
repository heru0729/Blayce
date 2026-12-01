#include "gguf_internal.hpp"

#include "nexus/runtime/error.h"
#include "nexus/runtime/mapped_file.h"
#include "nexus/runtime/registry.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <utility>

namespace nexus::runtime {
namespace {

constexpr std::uint32_t kGgufMagic = 0x46554747U; // "GGUF" little endian
constexpr std::uint64_t kMaxEntries = 1'000'000;
constexpr std::uint64_t kMaxArrayEntries = 10'000'000;
constexpr std::uint64_t kMaxStringBytes = 512ULL * 1024ULL * 1024ULL;
constexpr int kMaxArrayDepth = 8;

class Reader {
public:
    Reader(const std::uint8_t* data, std::size_t size)
        : data_(data)
        , size_(size)
    {
    }

    std::size_t position() const noexcept { return position_; }
    std::size_t remaining() const noexcept { return size_ - position_; }

    void require(std::size_t count, const char* what) const
    {
        if (count > remaining()) {
            fail(ErrorCode::malformed_file,
                 std::string("truncated GGUF while reading ") + what + " at offset " +
                     std::to_string(position_) + " (need " + std::to_string(count) +
                     " bytes, " + std::to_string(remaining()) + " available)");
        }
    }

    std::uint8_t read_u8(const char* what)
    {
        require(1, what);
        return data_[position_++];
    }

    std::uint16_t read_u16(const char* what)
    {
        require(2, what);
        const std::uint16_t value =
            static_cast<std::uint16_t>(data_[position_]) |
            static_cast<std::uint16_t>(static_cast<std::uint16_t>(data_[position_ + 1])
                                       << 8U);
        position_ += 2;
        return value;
    }

    std::uint32_t read_u32(const char* what)
    {
        require(4, what);
        const std::uint32_t value =
            static_cast<std::uint32_t>(data_[position_]) |
            (static_cast<std::uint32_t>(data_[position_ + 1]) << 8U) |
            (static_cast<std::uint32_t>(data_[position_ + 2]) << 16U) |
            (static_cast<std::uint32_t>(data_[position_ + 3]) << 24U);
        position_ += 4;
        return value;
    }

    std::uint64_t read_u64(const char* what)
    {
        require(8, what);
        std::uint64_t value = 0;
        for (unsigned int i = 0; i < 8; ++i) {
            value |= static_cast<std::uint64_t>(data_[position_ + i]) << (8U * i);
        }
        position_ += 8;
        return value;
    }

    float read_f32(const char* what)
    {
        const std::uint32_t bits = read_u32(what);
        float value = 0.0F;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    double read_f64(const char* what)
    {
        const std::uint64_t bits = read_u64(what);
        double value = 0.0;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    std::string read_string(const char* what)
    {
        const std::uint64_t length = read_u64(what);
        if (length > kMaxStringBytes) {
            fail(ErrorCode::malformed_file,
                 std::string(what) + " is unreasonably large (" +
                     std::to_string(length) + " bytes)");
        }
        const auto size = static_cast<std::size_t>(length);
        require(size, what);
        std::string result(reinterpret_cast<const char*>(data_ + position_), size);
        position_ += size;
        return result;
    }

private:
    const std::uint8_t* data_;
    std::size_t size_;
    std::size_t position_ = 0;
};

GgufValueType parse_value_type(std::uint32_t raw)
{
    if (raw > 12U) {
        fail(ErrorCode::malformed_file,
             "unknown GGUF metadata value type " + std::to_string(raw));
    }
    return static_cast<GgufValueType>(raw);
}

GgufValue read_value(Reader& reader, GgufValueType type, int depth)
{
    using Storage = GgufValue::Storage;
    switch (type) {
    case GgufValueType::uint8:
        return GgufValue(type, Storage{static_cast<std::uint64_t>(reader.read_u8("uint8"))});
    case GgufValueType::int8:
        return GgufValue(
            type, Storage{static_cast<std::int64_t>(
                      static_cast<std::int8_t>(reader.read_u8("int8")))});
    case GgufValueType::uint16:
        return GgufValue(type,
                         Storage{static_cast<std::uint64_t>(reader.read_u16("uint16"))});
    case GgufValueType::int16:
        return GgufValue(
            type, Storage{static_cast<std::int64_t>(
                      static_cast<std::int16_t>(reader.read_u16("int16")))});
    case GgufValueType::uint32:
        return GgufValue(type,
                         Storage{static_cast<std::uint64_t>(reader.read_u32("uint32"))});
    case GgufValueType::int32:
        return GgufValue(
            type, Storage{static_cast<std::int64_t>(
                      static_cast<std::int32_t>(reader.read_u32("int32")))});
    case GgufValueType::float32:
        return GgufValue(type, Storage{static_cast<double>(reader.read_f32("float32"))});
    case GgufValueType::boolean:
        return GgufValue(type, Storage{reader.read_u8("bool") != 0});
    case GgufValueType::string:
        return GgufValue(type, Storage{reader.read_string("string")});
    case GgufValueType::uint64:
        return GgufValue(type, Storage{reader.read_u64("uint64")});
    case GgufValueType::int64:
        return GgufValue(
            type, Storage{static_cast<std::int64_t>(reader.read_u64("int64"))});
    case GgufValueType::float64:
        return GgufValue(type, Storage{reader.read_f64("float64")});
    case GgufValueType::array: {
        if (depth >= kMaxArrayDepth) {
            fail(ErrorCode::malformed_file, "GGUF metadata arrays are nested too deeply");
        }
        const auto element_type = parse_value_type(reader.read_u32("array element type"));
        const std::uint64_t count = reader.read_u64("array length");
        if (count > kMaxArrayEntries) {
            fail(ErrorCode::malformed_file,
                 "GGUF metadata array has too many entries (" + std::to_string(count) +
                     ")");
        }
        GgufValue::Array values;
        values.reserve(static_cast<std::size_t>(count));
        for (std::uint64_t i = 0; i < count; ++i) {
            values.push_back(read_value(reader, element_type, depth + 1));
        }
        return GgufValue(type, Storage{std::move(values)});
    }
    }
    fail(ErrorCode::malformed_file, "unreachable GGUF value type");
}

std::uint64_t checked_product(const std::vector<std::uint64_t>& dims,
                              const std::string& tensor_name)
{
    std::uint64_t product = 1;
    for (const auto dim : dims) {
        if (dim == 0) {
            fail(ErrorCode::malformed_file,
                 "tensor '" + tensor_name + "' has a zero dimension");
        }
        if (product > std::numeric_limits<std::uint64_t>::max() / dim) {
            fail(ErrorCode::malformed_file,
                 "tensor '" + tensor_name + "' element count overflows uint64");
        }
        product *= dim;
    }
    return product;
}

std::uint64_t align_up(std::uint64_t value, std::uint64_t alignment)
{
    if (alignment == 0 || (alignment & (alignment - 1)) != 0) {
        fail(ErrorCode::malformed_file,
             "GGUF alignment must be a power of two, got " + std::to_string(alignment));
    }
    const std::uint64_t remainder = value % alignment;
    if (remainder == 0) {
        return value;
    }
    const std::uint64_t increment = alignment - remainder;
    if (value > std::numeric_limits<std::uint64_t>::max() - increment) {
        fail(ErrorCode::malformed_file, "GGUF data offset overflows uint64");
    }
    return value + increment;
}

std::uint32_t metadata_u32(const GgufFileInfo& info, std::string_view key,
                           std::uint32_t fallback)
{
    const GgufValue* value = info.find_metadata(key);
    if (value == nullptr) {
        return fallback;
    }
    const std::uint64_t raw = value->as_uint(key);
    if (raw > std::numeric_limits<std::uint32_t>::max()) {
        fail(ErrorCode::malformed_file,
             "metadata '" + std::string(key) + "' is too large");
    }
    return static_cast<std::uint32_t>(raw);
}

} // namespace

std::string_view to_string(GgufValueType type) noexcept
{
    switch (type) {
    case GgufValueType::uint8: return "uint8";
    case GgufValueType::int8: return "int8";
    case GgufValueType::uint16: return "uint16";
    case GgufValueType::int16: return "int16";
    case GgufValueType::uint32: return "uint32";
    case GgufValueType::int32: return "int32";
    case GgufValueType::float32: return "float32";
    case GgufValueType::boolean: return "bool";
    case GgufValueType::string: return "string";
    case GgufValueType::array: return "array";
    case GgufValueType::uint64: return "uint64";
    case GgufValueType::int64: return "int64";
    case GgufValueType::float64: return "float64";
    }
    return "unknown";
}

bool GgufValue::is_unsigned() const noexcept
{
    switch (type) {
    case GgufValueType::uint8:
    case GgufValueType::uint16:
    case GgufValueType::uint32:
    case GgufValueType::uint64:
        return true;
    default:
        return false;
    }
}

bool GgufValue::is_signed() const noexcept
{
    switch (type) {
    case GgufValueType::int8:
    case GgufValueType::int16:
    case GgufValueType::int32:
    case GgufValueType::int64:
        return true;
    default:
        return false;
    }
}

std::uint64_t GgufValue::as_uint(std::string_view key) const
{
    if (is_unsigned()) {
        return std::get<std::uint64_t>(value);
    }
    if (is_signed()) {
        const auto signed_value = std::get<std::int64_t>(value);
        if (signed_value < 0) {
            fail(ErrorCode::invalid_argument,
                 "metadata '" + std::string(key) + "' is negative");
        }
        return static_cast<std::uint64_t>(signed_value);
    }
    fail(ErrorCode::invalid_argument,
         "metadata '" + std::string(key) + "' expects an integer but holds " +
             std::string(to_string(type)));
}

std::int64_t GgufValue::as_int(std::string_view key) const
{
    if (is_signed()) {
        return std::get<std::int64_t>(value);
    }
    if (is_unsigned()) {
        const auto unsigned_value = std::get<std::uint64_t>(value);
        if (unsigned_value >
            static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
            fail(ErrorCode::invalid_argument,
                 "metadata '" + std::string(key) + "' does not fit in int64");
        }
        return static_cast<std::int64_t>(unsigned_value);
    }
    fail(ErrorCode::invalid_argument,
         "metadata '" + std::string(key) + "' expects an integer but holds " +
             std::string(to_string(type)));
}

double GgufValue::as_number(std::string_view key) const
{
    if (type == GgufValueType::float32 || type == GgufValueType::float64) {
        return std::get<double>(value);
    }
    if (is_unsigned()) {
        return static_cast<double>(std::get<std::uint64_t>(value));
    }
    if (is_signed()) {
        return static_cast<double>(std::get<std::int64_t>(value));
    }
    fail(ErrorCode::invalid_argument,
         "metadata '" + std::string(key) + "' expects a number but holds " +
             std::string(to_string(type)));
}

bool GgufValue::as_bool(std::string_view key) const
{
    if (type != GgufValueType::boolean) {
        fail(ErrorCode::invalid_argument,
             "metadata '" + std::string(key) + "' expects a bool but holds " +
                 std::string(to_string(type)));
    }
    return std::get<bool>(value);
}

const std::string& GgufValue::as_string(std::string_view key) const
{
    if (type != GgufValueType::string) {
        fail(ErrorCode::invalid_argument,
             "metadata '" + std::string(key) + "' expects a string but holds " +
                 std::string(to_string(type)));
    }
    return std::get<std::string>(value);
}

const GgufValue::Array& GgufValue::as_array(std::string_view key) const
{
    if (type != GgufValueType::array) {
        fail(ErrorCode::invalid_argument,
             "metadata '" + std::string(key) + "' expects an array but holds " +
                 std::string(to_string(type)));
    }
    return std::get<Array>(value);
}

const GgufValue* GgufFileInfo::find_metadata(std::string_view key) const noexcept
{
    const auto it = metadata.find(key);
    return it == metadata.end() ? nullptr : &it->second;
}

std::optional<std::string> GgufFileInfo::metadata_string(std::string_view key) const
{
    const GgufValue* value = find_metadata(key);
    if (value == nullptr || !value->is_string()) {
        return std::nullopt;
    }
    return value->as_string(key);
}

std::optional<std::uint64_t> GgufFileInfo::metadata_uint(std::string_view key) const
{
    const GgufValue* value = find_metadata(key);
    if (value == nullptr || (!value->is_unsigned() && !value->is_signed())) {
        return std::nullopt;
    }
    try {
        return value->as_uint(key);
    } catch (const Error&) {
        return std::nullopt;
    }
}

std::optional<std::int64_t> GgufFileInfo::metadata_int(std::string_view key) const
{
    const GgufValue* value = find_metadata(key);
    if (value == nullptr || (!value->is_unsigned() && !value->is_signed())) {
        return std::nullopt;
    }
    try {
        return value->as_int(key);
    } catch (const Error&) {
        return std::nullopt;
    }
}

std::optional<double> GgufFileInfo::metadata_number(std::string_view key) const
{
    const GgufValue* value = find_metadata(key);
    if (value == nullptr) {
        return std::nullopt;
    }
    if (!value->is_unsigned() && !value->is_signed() &&
        value->type != GgufValueType::float32 && value->type != GgufValueType::float64) {
        return std::nullopt;
    }
    return value->as_number(key);
}

std::optional<std::uint32_t> GgufFileInfo::context_length() const
{
    if (architecture.empty()) {
        return std::nullopt;
    }
    const auto key = architecture + ".context_length";
    const auto value = metadata_uint(key);
    if (!value || *value > std::numeric_limits<std::uint32_t>::max()) {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(*value);
}

std::optional<std::uint32_t> GgufFileInfo::embedding_length() const
{
    if (architecture.empty()) {
        return std::nullopt;
    }
    const auto value = metadata_uint(architecture + ".embedding_length");
    if (!value || *value > std::numeric_limits<std::uint32_t>::max()) {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(*value);
}

std::optional<std::uint32_t> GgufFileInfo::block_count() const
{
    if (architecture.empty()) {
        return std::nullopt;
    }
    const auto value = metadata_uint(architecture + ".block_count");
    if (!value || *value > std::numeric_limits<std::uint32_t>::max()) {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(*value);
}

std::optional<std::uint32_t> GgufFileInfo::head_count() const
{
    if (architecture.empty()) {
        return std::nullopt;
    }
    const auto value = metadata_uint(architecture + ".attention.head_count");
    if (!value || *value > std::numeric_limits<std::uint32_t>::max()) {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(*value);
}

std::size_t GgufFileInfo::token_count() const
{
    const GgufValue* tokens = find_metadata("tokenizer.ggml.tokens");
    if (tokens == nullptr || !tokens->is_array()) {
        return 0;
    }
    return tokens->as_array("tokenizer.ggml.tokens").size();
}

std::string GgufFileInfo::quantization_summary() const
{
    std::set<std::string> names;
    for (const auto& tensor : tensors) {
        if (tensor.dtype) {
            names.emplace(to_string(*tensor.dtype));
        } else {
            names.emplace(std::string(ggml_type_name(tensor.ggml_type)) +
                          " (unsupported)");
        }
    }
    std::string result;
    for (const auto& name : names) {
        if (!result.empty()) {
            result.append(", ");
        }
        result.append(name);
    }
    return result.empty() ? "none" : result;
}

std::size_t GgufFileInfo::unsupported_tensor_count() const noexcept
{
    std::size_t count = 0;
    for (const auto& tensor : tensors) {
        if (!tensor.supported) {
            ++count;
        }
    }
    return count;
}

bool GgufFileInfo::all_tensors_supported() const noexcept
{
    return unsupported_tensor_count() == 0;
}

namespace detail {

GgufFileInfo parse_gguf(const std::uint8_t* data, std::size_t size,
                        const std::filesystem::path& path)
{
    if (data == nullptr || size == 0) {
        fail(ErrorCode::malformed_file, "empty GGUF image: '" + path.string() + "'");
    }

    Reader reader(data, size);
    const std::uint32_t magic = reader.read_u32("magic");
    if (magic != kGgufMagic) {
        fail(ErrorCode::malformed_file,
             "'" + path.string() + "' is not a GGUF file (bad magic)");
    }

    GgufFileInfo info;
    info.path = path;
    info.file_size = size;
    info.version = reader.read_u32("version");
    if (info.version != 2 && info.version != 3) {
        fail(ErrorCode::unsupported_version,
             "GGUF version " + std::to_string(info.version) +
                 " is not supported (supported: 2, 3)");
    }

    const std::uint64_t tensor_count = reader.read_u64("tensor count");
    const std::uint64_t metadata_count = reader.read_u64("metadata count");
    if (tensor_count > kMaxEntries || metadata_count > kMaxEntries) {
        fail(ErrorCode::malformed_file, "GGUF entry counts exceed safety limits");
    }

    for (std::uint64_t i = 0; i < metadata_count; ++i) {
        std::string key = reader.read_string("metadata key");
        const auto type = parse_value_type(reader.read_u32("metadata value type"));
        GgufValue value = read_value(reader, type, 0);
        const auto [it, inserted] = info.metadata.emplace(std::move(key), std::move(value));
        if (!inserted) {
            fail(ErrorCode::malformed_file,
                 "duplicate GGUF metadata key '" + it->first + "'");
        }
    }

    const GgufValue* architecture = info.find_metadata("general.architecture");
    if (architecture != nullptr) {
        if (!architecture->is_string()) {
            fail(ErrorCode::malformed_file,
                 "metadata 'general.architecture' is not a string");
        }
        info.architecture = architecture->as_string("general.architecture");
        if (info.architecture.empty()) {
            fail(ErrorCode::malformed_file,
                 "metadata 'general.architecture' is empty");
        }
    }

    info.alignment = metadata_u32(info, "general.alignment", 32);
    if (info.alignment == 0 || (info.alignment & (info.alignment - 1)) != 0) {
        fail(ErrorCode::malformed_file,
             "invalid general.alignment " + std::to_string(info.alignment));
    }

    std::set<std::string> tensor_names;
    info.tensors.reserve(static_cast<std::size_t>(tensor_count));
    for (std::uint64_t index = 0; index < tensor_count; ++index) {
        GgufTensorInfo tensor;
        tensor.name = reader.read_string("tensor name");
        if (tensor.name.empty()) {
            fail(ErrorCode::malformed_file, "GGUF contains a tensor with an empty name");
        }
        if (!tensor_names.insert(tensor.name).second) {
            fail(ErrorCode::malformed_file,
                 "duplicate GGUF tensor name '" + tensor.name + "'");
        }

        const std::uint32_t rank = reader.read_u32("tensor rank");
        if (rank == 0 || rank > 8) {
            fail(ErrorCode::malformed_file,
                 "tensor '" + tensor.name + "' has unsupported rank " +
                     std::to_string(rank));
        }
        tensor.ggml_dims.reserve(rank);
        for (std::uint32_t dim = 0; dim < rank; ++dim) {
            tensor.ggml_dims.push_back(reader.read_u64("tensor dimension"));
        }
        tensor.numel = checked_product(tensor.ggml_dims, tensor.name);

        try {
            tensor.shape = Shape::from_reversed_dims(tensor.ggml_dims);
        } catch (const Error& error) {
            fail(ErrorCode::malformed_file,
                 "tensor '" + tensor.name + "' has an invalid shape: " + error.what());
        }

        tensor.ggml_type = reader.read_u32("tensor type");
        tensor.dtype = dtype_from_ggml(tensor.ggml_type);
        tensor.offset = reader.read_u64("tensor offset");

        if (tensor.numel > std::numeric_limits<std::size_t>::max()) {
            fail(ErrorCode::malformed_file,
                 "tensor '" + tensor.name + "' is too large for this platform");
        }

        if (tensor.dtype) {
            const auto& dtype = *tensor.dtype;
            const auto block = dtype_info(dtype).block_size;
            if (block > 1 && tensor.ggml_dims.front() % block != 0) {
                fail(ErrorCode::malformed_file,
                     "tensor '" + tensor.name + "' innermost dimension " +
                         std::to_string(tensor.ggml_dims.front()) +
                         " is not a multiple of the " + std::to_string(block) +
                         " element block size for " + std::string(to_string(dtype)));
            }
            try {
                tensor.size_bytes =
                    static_cast<std::uint64_t>(bytes_for_elements(
                        dtype, static_cast<std::size_t>(tensor.numel)));
            } catch (const Error& error) {
                fail(ErrorCode::malformed_file,
                     "tensor '" + tensor.name + "' storage size is invalid: " +
                         error.what());
            }
            tensor.supported = true;
        } else {
            tensor.size_bytes = 0;
            tensor.supported = false;
        }

        info.tensors.push_back(std::move(tensor));
    }

    info.data_offset = align_up(static_cast<std::uint64_t>(reader.position()),
                                info.alignment);
    if (info.data_offset > static_cast<std::uint64_t>(size)) {
        fail(ErrorCode::malformed_file,
             "GGUF tensor data offset " + std::to_string(info.data_offset) +
                 " exceeds file size " + std::to_string(size));
    }
    const std::uint64_t data_bytes =
        static_cast<std::uint64_t>(size) - info.data_offset;

    for (auto& tensor : info.tensors) {
        if (tensor.offset > data_bytes) {
            fail(ErrorCode::malformed_file,
                 "tensor '" + tensor.name + "' offset " + std::to_string(tensor.offset) +
                     " is outside the data section");
        }
        if (tensor.size_bytes != 0) {
            if (tensor.offset > data_bytes ||
                tensor.size_bytes > data_bytes - tensor.offset) {
                fail(ErrorCode::malformed_file,
                     "tensor '" + tensor.name + "' data range exceeds the file");
            }
        }
    }

    return info;
}

} // namespace detail

GgufFileInfo GgufParser::inspect(const std::filesystem::path& path)
{
    const auto file = MappedFile::open(path);
    return detail::parse_gguf(file->data(), file->size(), path);
}

} // namespace nexus::runtime
