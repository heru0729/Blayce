#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <vector>

namespace nexus::runtime {

// Row-major logical shape. An empty shape is a scalar with one element.
class Shape {
public:
    Shape() = default;
    explicit Shape(std::span<const std::int64_t> dims);
    Shape(std::initializer_list<std::int64_t> dims);

    static Shape matrix(std::int64_t rows, std::int64_t cols);
    static Shape vector(std::int64_t elements);

    // GGUF stores dimensions in ggml order (fastest varying first); this helper
    // reverses them into the row-major order used by the tensor engine.
    static Shape from_reversed_dims(std::span<const std::uint64_t> dims);

    std::size_t rank() const noexcept { return dims_.size(); }
    std::int64_t dim(std::size_t index) const;
    std::int64_t operator[](std::size_t index) const { return dim(index); }
    std::int64_t numel() const noexcept { return numel_; }
    std::int64_t last_dim() const;

    std::vector<std::int64_t> strides() const;
    std::vector<std::int64_t> dims() const { return dims_; }
    const std::vector<std::int64_t>& raw_dims() const noexcept { return dims_; }

    bool operator==(const Shape& other) const noexcept { return dims_ == other.dims_; }
    bool operator!=(const Shape& other) const noexcept { return !(*this == other); }

    // e.g. "[2, 3, 4]"
    std::string to_string() const;

private:
    std::vector<std::int64_t> dims_;
    std::int64_t numel_ = 1;
};

} // namespace nexus::runtime
