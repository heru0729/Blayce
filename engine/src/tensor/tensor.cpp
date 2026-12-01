#include "nexus/runtime/tensor.h"

#include "nexus/runtime/error.h"

#include <cstring>
#include <limits>
#include <string>

namespace nexus::runtime {
namespace {

std::size_t checked_bytes(std::size_t elements, std::size_t element_size)
{
    if (element_size != 0 &&
        elements > std::numeric_limits<std::size_t>::max() / element_size) {
        fail(ErrorCode::out_of_range, "tensor storage size overflows size_t");
    }
    return elements * element_size;
}

void validate_layout(const Shape& shape, DType dtype)
{
    if (shape.numel() <= 0) {
        fail(ErrorCode::invalid_argument, "tensor must contain at least one element");
    }
    if (is_quantized(dtype)) {
        const auto block = dtype_info(dtype).block_size;
        if (static_cast<std::uint64_t>(shape.last_dim()) % block != 0) {
            fail(ErrorCode::invalid_argument,
                 "innermost dimension " + std::to_string(shape.last_dim()) +
                     " is not block aligned (block size " + std::to_string(block) +
                     ") for dtype " + std::string(to_string(dtype)));
        }
    }
}

} // namespace

std::size_t storage_bytes_for(const Shape& shape, DType dtype)
{
    validate_layout(shape, dtype);
    const auto elements = static_cast<std::size_t>(shape.numel());
    if (is_quantized(dtype)) {
        return bytes_for_elements(dtype, elements);
    }
    return checked_bytes(elements, dtype_info(dtype).type_size);
}

Tensor Tensor::allocate(const Shape& shape, DType dtype, MemoryPool& pool,
                        bool zero_init)
{
    const std::size_t bytes = storage_bytes_for(shape, dtype);
    auto owner = pool.allocate(bytes);

    Tensor tensor;
    tensor.shape_ = shape;
    tensor.dtype_ = dtype;
    tensor.owner_ = std::move(owner);
    tensor.data_ = static_cast<std::uint8_t*>(tensor.owner_.get());
    tensor.bytes_ = bytes;
    if (zero_init) {
        std::memset(tensor.data_, 0, bytes);
    }
    return tensor;
}

Tensor Tensor::allocate(const Shape& shape, DType dtype, bool zero_init)
{
    return allocate(shape, dtype, MemoryPool::default_pool(), zero_init);
}

Tensor Tensor::from_f32(const Shape& shape, std::span<const float> data,
                        MemoryPool& pool)
{
    if (static_cast<std::uint64_t>(data.size()) !=
        static_cast<std::uint64_t>(shape.numel())) {
        fail(ErrorCode::shape_mismatch,
             "from_f32: expected " + std::to_string(shape.numel()) + " values, got " +
                 std::to_string(data.size()));
    }
    Tensor tensor = allocate(shape, DType::f32, pool);
    std::memcpy(tensor.data_, data.data(), data.size_bytes());
    return tensor;
}

Tensor Tensor::from_f32(const Shape& shape, std::span<const float> data)
{
    return from_f32(shape, data, MemoryPool::default_pool());
}

Tensor Tensor::wrap(const Shape& shape, DType dtype, void* data,
                    std::size_t bytes, std::shared_ptr<void> owner,
                    bool read_only)
{
    const std::size_t required = storage_bytes_for(shape, dtype);
    if (data == nullptr) {
        fail(ErrorCode::invalid_argument, "Tensor::wrap received null storage");
    }
    if (bytes < required) {
        fail(ErrorCode::invalid_argument,
             "Tensor::wrap storage is too small: need " + std::to_string(required) +
                 " bytes, got " + std::to_string(bytes));
    }

    Tensor tensor;
    tensor.shape_ = shape;
    tensor.dtype_ = dtype;
    tensor.owner_ = std::move(owner);
    tensor.data_ = static_cast<std::uint8_t*>(data);
    tensor.bytes_ = bytes;
    tensor.read_only_ = read_only;
    return tensor;
}

std::size_t Tensor::numel() const noexcept
{
    return static_cast<std::size_t>(shape_.numel());
}

void* Tensor::mutable_data()
{
    if (!valid()) {
        fail(ErrorCode::invalid_state, "tensor has no storage");
    }
    if (read_only_) {
        fail(ErrorCode::invalid_state, "tensor storage is read-only");
    }
    return data_;
}

float* Tensor::f32_data()
{
    if (dtype_ != DType::f32) {
        fail(ErrorCode::unsupported_dtype,
             "tensor is " + std::string(to_string(dtype_)) + ", not f32");
    }
    return static_cast<float*>(mutable_data());
}

const float* Tensor::f32_data() const
{
    if (dtype_ != DType::f32) {
        fail(ErrorCode::unsupported_dtype,
             "tensor is " + std::string(to_string(dtype_)) + ", not f32");
    }
    if (!valid()) {
        fail(ErrorCode::invalid_state, "tensor has no storage");
    }
    return reinterpret_cast<const float*>(data_);
}

void Tensor::zero()
{
    if (!valid()) {
        fail(ErrorCode::invalid_state, "tensor has no storage");
    }
    if (read_only_) {
        fail(ErrorCode::invalid_state, "tensor storage is read-only");
    }
    std::memset(data_, 0, bytes_);
}

void Tensor::fill(float value)
{
    if (dtype_ != DType::f32) {
        fail(ErrorCode::unsupported_dtype, "fill currently supports f32 tensors only");
    }
    float* data = f32_data();
    for (std::size_t i = 0; i < numel(); ++i) {
        data[i] = value;
    }
}

Tensor Tensor::to_f32(MemoryPool& pool) const
{
    if (!valid()) {
        fail(ErrorCode::invalid_state, "cannot convert an empty tensor");
    }
    Tensor result = allocate(shape_, DType::f32, pool);
    if (dtype_ == DType::f32) {
        std::memcpy(result.data_, data_, result.bytes_);
        return result;
    }
    dequantize_row(dtype_, data_, reinterpret_cast<float*>(result.data_), numel());
    return result;
}

Tensor Tensor::to_f32() const
{
    return to_f32(MemoryPool::default_pool());
}

Tensor Tensor::clone(MemoryPool& pool) const
{
    if (!valid()) {
        fail(ErrorCode::invalid_state, "cannot clone an empty tensor");
    }
    Tensor result = allocate(shape_, dtype_, pool);
    std::memcpy(result.data_, data_, bytes_);
    return result;
}

Tensor Tensor::clone() const
{
    return clone(MemoryPool::default_pool());
}

} // namespace nexus::runtime
