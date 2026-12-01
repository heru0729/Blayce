#pragma once

#include "nexus/runtime/dtype.h"
#include "nexus/runtime/memory_pool.h"
#include "nexus/runtime/shape.h"

#include <cstddef>
#include <memory>
#include <span>

namespace nexus::runtime {

// A contiguous, row-major tensor. Storage may be owned by the tensor (allocate,
// from_f32, clone) or borrowed (wrap), for example from a read-only GGUF
// memory mapping. Wrapped storage never copies model weights.
class Tensor {
public:
    Tensor() noexcept = default;
    Tensor(const Tensor&) noexcept = default;
    Tensor& operator=(const Tensor&) noexcept = default;
    Tensor(Tensor&&) noexcept = default;
    Tensor& operator=(Tensor&&) noexcept = default;

    static Tensor allocate(const Shape& shape, DType dtype, MemoryPool& pool,
                           bool zero_init = false);
    static Tensor allocate(const Shape& shape, DType dtype, bool zero_init = false);

    static Tensor from_f32(const Shape& shape, std::span<const float> data,
                           MemoryPool& pool);
    static Tensor from_f32(const Shape& shape, std::span<const float> data);

    // Borrows external storage. `bytes` must cover the required storage size.
    // When `owner` is non-null it is kept alive for the lifetime of the view.
    static Tensor wrap(const Shape& shape, DType dtype, void* data,
                       std::size_t bytes, std::shared_ptr<void> owner = {},
                       bool read_only = false);

    bool valid() const noexcept { return data_ != nullptr; }
    const Shape& shape() const noexcept { return shape_; }
    std::int64_t dim(std::size_t index) const { return shape_.dim(index); }
    DType dtype() const noexcept { return dtype_; }
    std::size_t numel() const noexcept;
    std::size_t storage_bytes() const noexcept { return bytes_; }
    bool is_read_only() const noexcept { return read_only_; }
    bool is_quantized() const noexcept { return nexus::runtime::is_quantized(dtype_); }
    const DTypeInfo& type_info() const { return dtype_info(dtype_); }

    // Throws Error(invalid_state) for read-only tensors.
    void* mutable_data();
    void* data() { return mutable_data(); }
    const void* data() const noexcept { return data_; }

    float* f32_data();
    const float* f32_data() const;

    void zero();
    void fill(float value);

    // Converts/dequantizes into a new owned F32 tensor. F32 sources are cloned.
    Tensor to_f32(MemoryPool& pool) const;
    Tensor to_f32() const;

    // Byte-for-byte deep copy into `pool`.
    Tensor clone(MemoryPool& pool) const;
    Tensor clone() const;

    const std::shared_ptr<void>& owner() const noexcept { return owner_; }

private:
    Shape shape_;
    DType dtype_ = DType::f32;
    std::shared_ptr<void> owner_;
    std::uint8_t* data_ = nullptr;
    std::size_t bytes_ = 0;
    bool read_only_ = false;
};

std::size_t storage_bytes_for(const Shape& shape, DType dtype);

} // namespace nexus::runtime
