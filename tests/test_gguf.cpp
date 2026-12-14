#include "nexus/runtime/dtype.h"
#include "nexus/runtime/error.h"
#include "nexus/runtime/gguf.h"
#include "nexus/runtime/registry.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <string>
#include <utility>
#include <vector>

using namespace nexus::runtime;
namespace fs = std::filesystem;

namespace {

class TempFile {
public:
    explicit TempFile(const std::string& suffix = ".gguf")
    {
        static std::atomic<std::uint64_t> counter{0};
        const auto id = std::chrono::steady_clock::now().time_since_epoch().count();
        path_ = fs::temp_directory_path() /
                ("nexus_gguf_test_" + std::to_string(id) + "_" +
                 std::to_string(counter.fetch_add(1)) + suffix);
    }

    ~TempFile()
    {
        std::error_code error;
        fs::remove(path_, error);
    }

    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;

    const fs::path& path() const { return path_; }

    void write(const std::vector<std::uint8_t>& bytes) const
    {
        std::ofstream stream(path_, std::ios::binary | std::ios::trunc);
        ASSERT_TRUE(stream.good()) << path_.string();
        stream.write(reinterpret_cast<const char*>(bytes.data()),
                     static_cast<std::streamsize>(bytes.size()));
        ASSERT_TRUE(stream.good()) << path_.string();
    }

private:
    fs::path path_;
};

struct Writer {
    std::vector<std::uint8_t> bytes;

    void u8(std::uint8_t value) { bytes.push_back(value); }

    void u16(std::uint16_t value)
    {
        u8(static_cast<std::uint8_t>(value & 0xFFU));
        u8(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
    }

    void u32(std::uint32_t value)
    {
        for (unsigned int i = 0; i < 4; ++i) {
            u8(static_cast<std::uint8_t>((value >> (8U * i)) & 0xFFU));
        }
    }

    void u64(std::uint64_t value)
    {
        for (unsigned int i = 0; i < 8; ++i) {
            u8(static_cast<std::uint8_t>((value >> (8U * i)) & 0xFFU));
        }
    }

    void i8(std::int8_t value) { u8(static_cast<std::uint8_t>(value)); }

    void i16(std::int16_t value) { u16(static_cast<std::uint16_t>(value)); }

    void i32(std::int32_t value) { u32(static_cast<std::uint32_t>(value)); }

    void i64(std::int64_t value) { u64(static_cast<std::uint64_t>(value)); }

    void f32(float value)
    {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        u32(bits);
    }

    void f64(double value)
    {
        std::uint64_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        u64(bits);
    }

    void boolean(bool value) { u8(value ? 1 : 0); }

    void str(const std::string& value)
    {
        u64(value.size());
        const auto* data = reinterpret_cast<const std::uint8_t*>(value.data());
        bytes.insert(bytes.end(), data, data + value.size());
    }

    void align(std::size_t alignment)
    {
        while (bytes.size() % alignment != 0) {
            bytes.push_back(0);
        }
    }
};

using MetaWriter = std::function<void(Writer&)>;

void add_string(std::vector<MetaWriter>& metadata, std::string key, std::string value)
{
    metadata.push_back([key = std::move(key), value = std::move(value)](Writer& writer) {
        writer.str(key);
        writer.u32(8);
        writer.str(value);
    });
}

void add_uint32(std::vector<MetaWriter>& metadata, std::string key, std::uint32_t value)
{
    metadata.push_back([key = std::move(key), value](Writer& writer) {
        writer.str(key);
        writer.u32(4);
        writer.u32(value);
    });
}

void add_int32(std::vector<MetaWriter>& metadata, std::string key, std::int32_t value)
{
    metadata.push_back([key = std::move(key), value](Writer& writer) {
        writer.str(key);
        writer.u32(5);
        writer.i32(value);
    });
}

void add_int64(std::vector<MetaWriter>& metadata, std::string key, std::int64_t value)
{
    metadata.push_back([key = std::move(key), value](Writer& writer) {
        writer.str(key);
        writer.u32(11);
        writer.i64(value);
    });
}

void add_uint64(std::vector<MetaWriter>& metadata, std::string key, std::uint64_t value)
{
    metadata.push_back([key = std::move(key), value](Writer& writer) {
        writer.str(key);
        writer.u32(10);
        writer.u64(value);
    });
}

void add_float32(std::vector<MetaWriter>& metadata, std::string key, float value)
{
    metadata.push_back([key = std::move(key), value](Writer& writer) {
        writer.str(key);
        writer.u32(6);
        writer.f32(value);
    });
}

void add_float64(std::vector<MetaWriter>& metadata, std::string key, double value)
{
    metadata.push_back([key = std::move(key), value](Writer& writer) {
        writer.str(key);
        writer.u32(12);
        writer.f64(value);
    });
}

void add_bool(std::vector<MetaWriter>& metadata, std::string key, bool value)
{
    metadata.push_back([key = std::move(key), value](Writer& writer) {
        writer.str(key);
        writer.u32(7);
        writer.boolean(value);
    });
}

void add_string_array(std::vector<MetaWriter>& metadata, std::string key,
                      std::vector<std::string> values)
{
    metadata.push_back(
        [key = std::move(key), values = std::move(values)](Writer& writer) {
            writer.str(key);
            writer.u32(9);
            writer.u32(8);
            writer.u64(values.size());
            for (const auto& value : values) {
                writer.str(value);
            }
        });
}

struct TensorSpec {
    std::string name;
    std::vector<std::uint64_t> dims;
    std::uint32_t type = 0;
    std::vector<std::uint8_t> payload;
    std::uint64_t offset_override = std::numeric_limits<std::uint64_t>::max();
};

std::vector<std::uint8_t> make_f32_payload(std::size_t elements, float step = 0.25F)
{
    std::vector<std::uint8_t> payload(elements * 4);
    for (std::size_t i = 0; i < elements; ++i) {
        const float value = static_cast<float>(i) * step;
        std::memcpy(payload.data() + i * 4, &value, sizeof(value));
    }
    return payload;
}

std::vector<std::uint8_t> make_q8_payload(std::size_t blocks, std::int8_t quant = 3)
{
    std::vector<std::uint8_t> payload(blocks * 34, 0);
    const std::uint16_t scale = float_to_half(0.5F);
    for (std::size_t block = 0; block < blocks; ++block) {
        std::memcpy(payload.data() + block * 34, &scale, sizeof(scale));
        for (std::size_t i = 0; i < 32; ++i) {
            payload[block * 34 + 2 + i] = static_cast<std::uint8_t>(quant);
        }
    }
    return payload;
}

constexpr std::uint32_t kGgufMagic = 0x46554747U;

std::vector<std::uint8_t> build_gguf(const std::string& architecture,
                                     std::vector<TensorSpec> tensors,
                                     std::uint32_t version = 3,
                                     std::uint32_t reported_alignment = 32,
                                     bool include_tokenizer = true)
{
    std::vector<MetaWriter> metadata;
    if (!architecture.empty()) {
        add_string(metadata, "general.architecture", architecture);
    }
    add_string(metadata, "general.name", "nexus-unit-test");
    add_uint32(metadata, "general.alignment", reported_alignment);
    add_uint32(metadata, "general.file_type", 1);
    add_uint32(metadata, "llama.context_length", 2048);
    add_uint32(metadata, "llama.embedding_length", 32);
    add_uint32(metadata, "llama.block_count", 1);
    add_uint32(metadata, "llama.attention.head_count", 4);
    add_uint32(metadata, "test.u32", 4000000000U);
    add_int32(metadata, "test.i32", -123456);
    add_int64(metadata, "test.i64", -9000000000LL);
    add_uint64(metadata, "test.u64", 9000000000ULL);
    add_float32(metadata, "test.f32", 1.5F);
    add_float64(metadata, "test.f64", 3.25);
    add_bool(metadata, "test.bool", true);
    add_string(metadata, "test.str", "hello");
    add_string_array(metadata, "test.array", {"x", "y", "z"});

    if (include_tokenizer) {
        add_string(metadata, "tokenizer.ggml.model", "llama");
        add_string_array(metadata, "tokenizer.ggml.tokens", {"a", "b", "c", "d"});
        add_uint32(metadata, "tokenizer.ggml.bos_token_id", 1);
        add_uint32(metadata, "tokenizer.ggml.eos_token_id", 2);
        add_bool(metadata, "tokenizer.ggml.add_bos_token", true);
    }

    const std::size_t physical_alignment =
        reported_alignment != 0 &&
                (reported_alignment & (reported_alignment - 1U)) == 0U
            ? reported_alignment
            : 32U;

    std::uint64_t offset = 0;
    for (auto& tensor : tensors) {
        tensor.offset_override =
            tensor.offset_override == std::numeric_limits<std::uint64_t>::max()
                ? offset
                : tensor.offset_override;
        offset += tensor.payload.size();
        offset = (offset + physical_alignment - 1U) & ~(std::uint64_t{physical_alignment} - 1U);
    }

    Writer writer;
    writer.u32(kGgufMagic);
    writer.u32(version);
    writer.u64(tensors.size());
    writer.u64(metadata.size());
    for (const auto& entry : metadata) {
        entry(writer);
    }
    for (const auto& tensor : tensors) {
        writer.str(tensor.name);
        writer.u32(static_cast<std::uint32_t>(tensor.dims.size()));
        for (const auto dim : tensor.dims) {
            writer.u64(dim);
        }
        writer.u32(tensor.type);
        writer.u64(tensor.offset_override);
    }
    writer.align(physical_alignment);

    for (const auto& tensor : tensors) {
        writer.bytes.insert(writer.bytes.end(), tensor.payload.begin(),
                            tensor.payload.end());
        writer.align(physical_alignment);
    }
    return writer.bytes;
}

std::vector<TensorSpec> default_tensors()
{
    return {
        {"token_embd.weight", {32, 4}, 0, make_f32_payload(128)},
        {"blk.0.attn_q.weight", {32, 32}, 8, make_q8_payload(32)},
    };
}

ErrorCode capture_error_code(const std::function<void()>& fn)
{
    try {
        fn();
    } catch (const Error& error) {
        return error.code();
    }
    return ErrorCode::internal;
}

} // namespace

TEST(GgufParserTest, ParsesMetadataAndTensorDirectory)
{
    TempFile file;
    file.write(build_gguf("llama", default_tensors()));

    const GgufFileInfo info = GgufParser::inspect(file.path());
    EXPECT_EQ(info.version, 3U);
    EXPECT_EQ(info.architecture, "llama");
    EXPECT_EQ(info.alignment, 32U);
    EXPECT_EQ(info.tensors.size(), 2U);
    EXPECT_TRUE(info.all_tensors_supported());
    EXPECT_EQ(info.unsupported_tensor_count(), 0U);
    ASSERT_TRUE(info.context_length().has_value());
    EXPECT_EQ(*info.context_length(), 2048U);
    ASSERT_TRUE(info.embedding_length().has_value());
    EXPECT_EQ(*info.embedding_length(), 32U);
    ASSERT_TRUE(info.block_count().has_value());
    EXPECT_EQ(*info.block_count(), 1U);
    ASSERT_TRUE(info.head_count().has_value());
    EXPECT_EQ(*info.head_count(), 4U);
    EXPECT_EQ(info.token_count(), 4U);
    EXPECT_EQ(info.quantization_summary(), "f32, q8_0");
    ASSERT_TRUE(info.metadata_string("general.name").has_value());
    EXPECT_EQ(*info.metadata_string("general.name"), "nexus-unit-test");

    ASSERT_EQ(info.tensors.size(), 2U);
    const auto& embedding = info.tensors[0];
    EXPECT_EQ(embedding.name, "token_embd.weight");
    EXPECT_EQ(embedding.ggml_dims, (std::vector<std::uint64_t>{32, 4}));
    EXPECT_EQ(embedding.shape, Shape::matrix(4, 32));
    EXPECT_EQ(embedding.dtype, DType::f32);
    EXPECT_EQ(embedding.size_bytes, 512U);
    EXPECT_EQ(embedding.offset, 0U);
    EXPECT_TRUE(embedding.supported);

    const auto& quantized = info.tensors[1];
    EXPECT_EQ(quantized.shape, Shape::matrix(32, 32));
    EXPECT_EQ(quantized.dtype, DType::q8_0);
    EXPECT_EQ(quantized.size_bytes, 32U * 34U);
    EXPECT_EQ(quantized.offset, 512U);
}

TEST(GgufParserTest, MetadataValueTypes)
{
    TempFile file;
    file.write(build_gguf("llama", default_tensors()));
    const GgufFileInfo info = GgufParser::inspect(file.path());

    ASSERT_TRUE(info.metadata_uint("test.u32").has_value());
    EXPECT_EQ(*info.metadata_uint("test.u32"), 4000000000U);
    ASSERT_TRUE(info.metadata_int("test.i32").has_value());
    EXPECT_EQ(*info.metadata_int("test.i32"), -123456);
    ASSERT_TRUE(info.metadata_int("test.i64").has_value());
    EXPECT_EQ(*info.metadata_int("test.i64"), -9000000000LL);
    ASSERT_TRUE(info.metadata_uint("test.u64").has_value());
    EXPECT_EQ(*info.metadata_uint("test.u64"), 9000000000ULL);
    ASSERT_TRUE(info.metadata_number("test.f32").has_value());
    EXPECT_NEAR(*info.metadata_number("test.f32"), 1.5, 1.0e-6);
    ASSERT_TRUE(info.metadata_number("test.f64").has_value());
    EXPECT_NEAR(*info.metadata_number("test.f64"), 3.25, 1.0e-12);
    ASSERT_TRUE(info.metadata_string("test.str").has_value());
    EXPECT_EQ(*info.metadata_string("test.str"), "hello");

    const GgufValue* boolean = info.find_metadata("test.bool");
    ASSERT_NE(boolean, nullptr);
    EXPECT_TRUE(boolean->as_bool("test.bool"));

    const GgufValue* array = info.find_metadata("test.array");
    ASSERT_NE(array, nullptr);
    ASSERT_EQ(array->as_array("test.array").size(), 3U);
    EXPECT_EQ(array->as_array("test.array")[0].as_string("test.array"), "x");

    EXPECT_FALSE(info.metadata_uint("test.str").has_value());
    EXPECT_FALSE(info.metadata_uint("does.not.exist").has_value());
}

TEST(GgufModelTest, OpensAndReadsTensorsWithoutCopying)
{
    TempFile file;
    file.write(build_gguf("llama", default_tensors()));

    auto model = GgufModel::open(file.path());
    ASSERT_NE(model, nullptr);
    EXPECT_EQ(model->architecture(), "llama");
    EXPECT_FALSE(model->inference_ready());
    EXPECT_TRUE(model->has_tensor("token_embd.weight"));
    EXPECT_FALSE(model->has_tensor("missing"));
    EXPECT_EQ(model->tensor_names().size(), 2U);
    ASSERT_TRUE(model->context_length().has_value());
    EXPECT_EQ(*model->context_length(), 2048U);
    EXPECT_EQ(model->token_count(), 4U);

    Tensor embedding = model->tensor("token_embd.weight");
    EXPECT_EQ(embedding.dtype(), DType::f32);
    EXPECT_TRUE(embedding.is_read_only());
    EXPECT_EQ(embedding.shape(), Shape::matrix(4, 32));
    const Tensor& embedding_view = embedding;
    EXPECT_FLOAT_EQ(embedding_view.f32_data()[0], 0.0F);
    EXPECT_FLOAT_EQ(embedding_view.f32_data()[1], 0.25F);
    EXPECT_FLOAT_EQ(embedding_view.f32_data()[2], 0.5F);
    EXPECT_THROW(embedding.data(), Error);
    EXPECT_THROW(model->tensor("missing"), Error);

    Tensor quantized = model->tensor("blk.0.attn_q.weight");
    EXPECT_EQ(quantized.dtype(), DType::q8_0);
    EXPECT_EQ(quantized.shape(), Shape::matrix(32, 32));

    Tensor converted = model->tensor_f32("blk.0.attn_q.weight", MemoryPool::default_pool());
    EXPECT_EQ(converted.dtype(), DType::f32);
    for (std::size_t i = 0; i < converted.numel(); ++i) {
        ASSERT_FLOAT_EQ(converted.f32_data()[i], 1.5F) << "i=" << i;
    }
}

TEST(GgufModelTest, VocabularyMetadata)
{
    TempFile file;
    file.write(build_gguf("llama", default_tensors()));

    auto model = GgufModel::open(file.path());
    const auto vocabulary = model->vocabulary();
    ASSERT_TRUE(vocabulary.has_value());
    EXPECT_EQ(vocabulary->model, "llama");
    EXPECT_EQ(vocabulary->tokens, (std::vector<std::string>{"a", "b", "c", "d"}));
    EXPECT_EQ(vocabulary->bos_token_id, 1);
    EXPECT_EQ(vocabulary->eos_token_id, 2);
    EXPECT_EQ(vocabulary->unk_token_id, -1);
    EXPECT_TRUE(vocabulary->add_bos);
    EXPECT_FALSE(vocabulary->add_eos);
}

TEST(GgufModelTest, UnsupportedQuantizationIsReportedAndRejected)
{
    TempFile file;
    std::vector<TensorSpec> tensors{
        {"mystery.weight", {32, 32}, 99, {}},
    };
    file.write(build_gguf("llama", tensors));

    const GgufFileInfo info = GgufParser::inspect(file.path());
    ASSERT_EQ(info.tensors.size(), 1U);
    EXPECT_FALSE(info.tensors[0].supported);
    EXPECT_FALSE(info.tensors[0].dtype.has_value());
    EXPECT_EQ(info.unsupported_tensor_count(), 1U);
    EXPECT_NE(info.quantization_summary().find("unsupported"), std::string::npos);

    EXPECT_EQ(capture_error_code([&] { (void)GgufModel::open(file.path()); }),
              ErrorCode::unsupported_quantization);

    ModelLoadOptions options;
    options.require_supported_quantization = false;
    auto model = GgufModel::open(file.path(), options);
    ASSERT_NE(model, nullptr);
    EXPECT_THROW(model->tensor("mystery.weight"), Error);
}

TEST(GgufModelTest, UnknownArchitectureIsRejectedForLoading)
{
    TempFile file;
    file.write(build_gguf("mystery-arch", default_tensors()));

    const GgufFileInfo info = GgufParser::inspect(file.path());
    EXPECT_EQ(info.architecture, "mystery-arch");
    EXPECT_EQ(find_architecture(info.architecture), nullptr);
    EXPECT_FALSE(architecture_inference_implemented(info.architecture));

    EXPECT_EQ(capture_error_code([&] { (void)GgufModel::open(file.path()); }),
              ErrorCode::unsupported_architecture);

    ModelLoadOptions options;
    options.require_known_architecture = false;
    auto model = GgufModel::open(file.path(), options);
    ASSERT_NE(model, nullptr);
    EXPECT_FALSE(model->inference_ready());
}

TEST(GgufParserTest, RejectsBadMagic)
{
    TempFile file;
    auto bytes = build_gguf("llama", default_tensors());
    bytes[0] = 0;
    file.write(bytes);
    EXPECT_EQ(capture_error_code([&] { (void)GgufParser::inspect(file.path()); }),
              ErrorCode::malformed_file);
}

TEST(GgufParserTest, RejectsUnsupportedVersion)
{
    TempFile file;
    file.write(build_gguf("llama", default_tensors(), 1));
    EXPECT_EQ(capture_error_code([&] { (void)GgufParser::inspect(file.path()); }),
              ErrorCode::unsupported_version);
}

TEST(GgufParserTest, RejectsTruncatedHeader)
{
    TempFile file;
    auto bytes = build_gguf("llama", default_tensors());
    bytes.resize(24);
    file.write(bytes);
    EXPECT_EQ(capture_error_code([&] { (void)GgufParser::inspect(file.path()); }),
              ErrorCode::malformed_file);
}

TEST(GgufParserTest, RejectsTruncatedTensorData)
{
    TempFile file;
    auto bytes = build_gguf("llama", default_tensors());
    bytes.resize(bytes.size() - 1);
    file.write(bytes);
    EXPECT_EQ(capture_error_code([&] { (void)GgufParser::inspect(file.path()); }),
              ErrorCode::malformed_file);
}

TEST(GgufParserTest, RejectsDuplicateTensorNames)
{
    TempFile file;
    std::vector<TensorSpec> tensors{
        {"duplicate", {32}, 0, make_f32_payload(32)},
        {"duplicate", {32}, 0, make_f32_payload(32)},
    };
    file.write(build_gguf("llama", tensors));
    EXPECT_EQ(capture_error_code([&] { (void)GgufParser::inspect(file.path()); }),
              ErrorCode::malformed_file);
}

TEST(GgufParserTest, RejectsTensorOffsetPastEndOfFile)
{
    TempFile file;
    std::vector<TensorSpec> tensors{
        {"bad.offset", {32}, 0, make_f32_payload(32), 0xFFFFFFFFULL},
    };
    file.write(build_gguf("llama", tensors));
    EXPECT_EQ(capture_error_code([&] { (void)GgufParser::inspect(file.path()); }),
              ErrorCode::malformed_file);
}

TEST(GgufParserTest, RejectsInvalidAlignment)
{
    TempFile file;
    file.write(build_gguf("llama", default_tensors(), 3, 31));
    EXPECT_EQ(capture_error_code([&] { (void)GgufParser::inspect(file.path()); }),
              ErrorCode::malformed_file);
}

TEST(GgufParserTest, RejectsZeroRankTensor)
{
    TempFile file;
    std::vector<TensorSpec> tensors{
        {"zero.rank", {}, 0, {}},
    };
    file.write(build_gguf("llama", tensors));
    EXPECT_EQ(capture_error_code([&] { (void)GgufParser::inspect(file.path()); }),
              ErrorCode::malformed_file);
}

TEST(GgufParserTest, RejectsZeroDimension)
{
    TempFile file;
    std::vector<TensorSpec> tensors{
        {"zero.dim", {0, 32}, 0, {}},
    };
    file.write(build_gguf("llama", tensors));
    EXPECT_EQ(capture_error_code([&] { (void)GgufParser::inspect(file.path()); }),
              ErrorCode::malformed_file);
}

TEST(GgufParserTest, MissingFileFails)
{
    const fs::path missing =
        fs::temp_directory_path() / "nexus_gguf_test_does_not_exist.gguf";
    std::error_code error;
    fs::remove(missing, error);
    EXPECT_THROW(GgufParser::inspect(missing), Error);
}

TEST(GgufParserTest, EmptyFileFails)
{
    TempFile file;
    file.write({});
    EXPECT_EQ(capture_error_code([&] { (void)GgufParser::inspect(file.path()); }),
              ErrorCode::malformed_file);
}

TEST(GgufModelTest, MissingArchitectureRejectedForLoading)
{
    TempFile file;
    file.write(build_gguf("", default_tensors()));
    const GgufFileInfo info = GgufParser::inspect(file.path());
    EXPECT_TRUE(info.architecture.empty());
    EXPECT_EQ(capture_error_code([&] { (void)GgufModel::open(file.path()); }),
              ErrorCode::unsupported_architecture);
}

TEST(GgufModelTest, UnsupportedArchitectureExplainsBlocker)
{
    GgufFileInfo info;
    info.architecture = "gemma";
    const auto status = evaluate_inference_status(info);
    EXPECT_FALSE(status.ready);
    EXPECT_NE(status.reason.find("Gemma graph"), std::string::npos);

    info.architecture = "phi2";
    const auto phi = evaluate_inference_status(info);
    EXPECT_FALSE(phi.ready);
    EXPECT_NE(phi.reason.find("Phi-2 graph"), std::string::npos);

    // gemma2/phi3/qwen2 are implemented in this build; an empty file is
    // rejected for missing tokenizer/tensors, not for its architecture.
    EXPECT_TRUE(architecture_inference_implemented("gemma2"));
    EXPECT_TRUE(architecture_inference_implemented("phi3"));
    EXPECT_TRUE(architecture_inference_implemented("qwen2"));
    info.architecture = "gemma2";
    EXPECT_FALSE(evaluate_inference_status(info).ready);
    info.architecture = "phi3";
    EXPECT_FALSE(evaluate_inference_status(info).ready);
}

TEST(GgufParserTest, AlignmentAboveDefaultIsHonored)
{
    // The builder pads tensor starts to 32 bytes; a larger reported alignment
    // only changes the data-section offset and is still valid.
    TempFile file;
    file.write(build_gguf("llama", default_tensors(), 3, 64));
    const GgufFileInfo info = GgufParser::inspect(file.path());
    EXPECT_EQ(info.alignment, 64U);
    EXPECT_EQ(info.data_offset % 64U, 0U);
    EXPECT_TRUE(info.all_tensors_supported());
}
