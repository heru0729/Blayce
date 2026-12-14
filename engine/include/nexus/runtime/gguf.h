#pragma once

#include "nexus/runtime/dtype.h"
#include "nexus/runtime/memory_pool.h"
#include "nexus/runtime/shape.h"
#include "nexus/runtime/tensor.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace nexus::runtime {

enum class GgufValueType : std::uint32_t {
    uint8 = 0,
    int8 = 1,
    uint16 = 2,
    int16 = 3,
    uint32 = 4,
    int32 = 5,
    float32 = 6,
    boolean = 7,
    string = 8,
    array = 9,
    uint64 = 10,
    int64 = 11,
    float64 = 12,
};

std::string_view to_string(GgufValueType type) noexcept;

struct GgufValue {
    using Array = std::vector<GgufValue>;
    using Storage = std::variant<std::uint64_t, std::int64_t, double, bool,
                                 std::string, Array>;

    GgufValueType type = GgufValueType::uint32;
    Storage value = std::uint64_t{0};

    GgufValue() = default;
    GgufValue(GgufValueType type_value, Storage storage)
        : type(type_value), value(std::move(storage)) {}

    bool is_unsigned() const noexcept;
    bool is_signed() const noexcept;
    bool is_array() const noexcept { return type == GgufValueType::array; }
    bool is_string() const noexcept { return type == GgufValueType::string; }

    // Typed accessors throw Error(invalid_argument) when the stored type does
    // not match. Integer conversions are required to be exact (no silent
    // truncation).
    std::uint64_t as_uint(std::string_view key) const;
    std::int64_t as_int(std::string_view key) const;
    double as_number(std::string_view key) const;
    bool as_bool(std::string_view key) const;
    const std::string& as_string(std::string_view key) const;
    const Array& as_array(std::string_view key) const;
};

struct GgufTensorInfo {
    std::string name;
    std::vector<std::uint64_t> ggml_dims; // original GGUF order (ne[0] first)
    Shape shape;                          // reversed, row-major logical order
    std::uint32_t ggml_type = 0;
    std::optional<DType> dtype;           // null when this build cannot decode
    std::uint64_t numel = 0;
    std::uint64_t offset = 0;             // relative to the data section
    std::uint64_t size_bytes = 0;         // 0 if the type layout is unknown
    bool supported = false;
};

struct GgufFileInfo {
    std::filesystem::path path;
    std::uint32_t version = 0;
    std::uint64_t alignment = 32;
    std::uint64_t file_size = 0;
    std::uint64_t data_offset = 0;
    std::map<std::string, GgufValue, std::less<>> metadata;
    std::vector<GgufTensorInfo> tensors;
    std::string architecture;

    const GgufValue* find_metadata(std::string_view key) const noexcept;

    std::optional<std::string> metadata_string(std::string_view key) const;
    std::optional<std::uint64_t> metadata_uint(std::string_view key) const;
    std::optional<std::int64_t> metadata_int(std::string_view key) const;
    std::optional<double> metadata_number(std::string_view key) const;

    // Architecture-scoped keys such as "<arch>.context_length".
    std::optional<std::uint32_t> context_length() const;
    std::optional<std::uint32_t> embedding_length() const;
    std::optional<std::uint32_t> block_count() const;
    std::optional<std::uint32_t> head_count() const;

    // Number of entries in tokenizer.ggml.tokens, or 0 when absent.
    std::size_t token_count() const;

    // e.g. "F16, Q8_0" or "Q4_K (unsupported)".
    std::string quantization_summary() const;

    std::size_t unsupported_tensor_count() const noexcept;
    bool all_tensors_supported() const noexcept;
};

// Parse and validate the GGUF header, metadata and tensor directory. Never
// reads tensor payloads and never throws for unsupported architecture or
// quantization; those are reported in the returned info.
class GgufParser {
public:
    static GgufFileInfo inspect(const std::filesystem::path& path);
};

struct ModelLoadOptions {
    // Reject the model when any tensor uses a quantization this build cannot
    // decode. Inspection still works through GgufParser.
    bool require_supported_quantization = true;

    // Reject architectures not present in the capability registry. Inspection
    // still works through GgufParser. This prevents silently "loading" a model
    // whose graph the runtime cannot understand.
    bool require_known_architecture = true;
};

// Read-only model backed by a memory mapping of the GGUF file. Tensor views
// borrow mapped memory; tensor_f32() dequantizes only when needed.
class GgufModel {
public:
    static std::shared_ptr<GgufModel> open(const std::filesystem::path& path,
                                           const ModelLoadOptions& options = {});

    ~GgufModel();

    GgufModel(const GgufModel&) = delete;
    GgufModel& operator=(const GgufModel&) = delete;

    const GgufFileInfo& info() const noexcept;
    const std::filesystem::path& path() const noexcept;
    const std::string& architecture() const noexcept;

    // True only when inference_status() reports ready.
    bool inference_ready() const;

    const GgufTensorInfo* find_tensor(std::string_view name) const noexcept;
    bool has_tensor(std::string_view name) const noexcept;
    std::vector<std::string> tensor_names() const;

    // Read-only mapped view. Throws Error(unsupported_quantization) for a type
    // this build cannot decode.
    Tensor tensor(std::string_view name) const;

    // F32 view for native F32 tensors, otherwise an owned dequantized copy.
    Tensor tensor_f32(std::string_view name, MemoryPool& pool) const;

    const GgufValue* metadata(std::string_view key) const noexcept;
    std::optional<std::string> metadata_string(std::string_view key) const;
    std::optional<std::uint64_t> metadata_uint(std::string_view key) const;
    std::optional<std::uint32_t> context_length() const;
    std::size_t token_count() const;

    struct Vocabulary {
        std::string model;
        std::string pre;
        std::vector<std::string> tokens;
        std::vector<float> scores;
        std::vector<std::int32_t> token_types;
        std::vector<std::string> merges;
        std::int32_t bos_token_id = -1;
        std::int32_t eos_token_id = -1;
        std::int32_t unk_token_id = -1;
        std::int32_t pad_token_id = -1;
        bool add_bos = false;
        bool add_eos = false;
        bool add_bos_specified = false;
        bool add_eos_specified = false;
        // tokenizer.ggml.add_space_prefix: SentencePiece dummy-prefix
        // behaviour. Gemma2 GGUF declares false; absent means unspecified
        // and the tokenizer keeps its historical default (true).
        bool add_space_prefix = true;
        bool add_space_prefix_specified = false;
    };

    struct InferenceStatus {
        bool ready = false;
        std::string reason;
    };

    // Structural readiness for this build's inference path. This does not run
    // a forward pass; it checks architecture support, weight storage
    // formats, tokenizer metadata, and required tensor names/metadata for
    // the llama/qwen2/gemma2/phi3 decoder graphs.
    InferenceStatus inference_status() const;

    // Parses tokenizer metadata. Returns nullopt when tokenizer data is absent.
    std::optional<Vocabulary> vocabulary() const;

private:
    GgufModel();

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Structural inference readiness for an inspected GGUF file. This does not map
// tensor payloads or run a forward pass. Engine::load() performs the full shape
// and numerical validation.
GgufModel::InferenceStatus evaluate_inference_status(const GgufFileInfo& info);

} // namespace nexus::runtime
