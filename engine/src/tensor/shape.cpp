#include "nexus/runtime/shape.h"

#include "nexus/runtime/error.h"

#include <limits>
#include <sstream>

namespace nexus::runtime {
namespace {

std::int64_t checked_numel(const std::vector<std::int64_t>& dims)
{
    std::uint64_t product = 1;
    for (const std::int64_t dim : dims) {
        if (dim <= 0) {
            fail(ErrorCode::invalid_argument,
                 "shape dimensions must be positive, got " + std::to_string(dim));
        }
        const auto value = static_cast<std::uint64_t>(dim);
        if (product > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) /
                          value) {
            fail(ErrorCode::out_of_range, "shape element count overflows int64");
        }
        product *= value;
    }
    return static_cast<std::int64_t>(product);
}

} // namespace

Shape::Shape(std::span<const std::int64_t> dims)
    : dims_(dims.begin(), dims.end())
    , numel_(checked_numel(dims_))
{
}

Shape::Shape(std::initializer_list<std::int64_t> dims)
    : dims_(dims)
    , numel_(checked_numel(dims_))
{
}

Shape Shape::matrix(std::int64_t rows, std::int64_t cols)
{
    return Shape{rows, cols};
}

Shape Shape::vector(std::int64_t elements)
{
    return Shape{elements};
}

Shape Shape::from_reversed_dims(std::span<const std::uint64_t> dims)
{
    if (dims.empty()) {
        fail(ErrorCode::invalid_argument, "GGUF tensor has no dimensions");
    }
    if (dims.size() > 8) {
        fail(ErrorCode::invalid_argument,
             "unsupported tensor rank " + std::to_string(dims.size()));
    }
    std::vector<std::int64_t> reversed;
    reversed.reserve(dims.size());
    for (auto it = dims.rbegin(); it != dims.rend(); ++it) {
        if (*it == 0) {
            fail(ErrorCode::invalid_argument, "tensor dimension must not be zero");
        }
        if (*it > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
            fail(ErrorCode::out_of_range, "tensor dimension does not fit in int64");
        }
        reversed.push_back(static_cast<std::int64_t>(*it));
    }
    return Shape(std::span<const std::int64_t>(reversed.data(), reversed.size()));
}

std::int64_t Shape::dim(std::size_t index) const
{
    if (index >= dims_.size()) {
        fail(ErrorCode::out_of_range, "shape dimension index " + std::to_string(index) +
                                          " out of range for rank " +
                                          std::to_string(dims_.size()));
    }
    return dims_[index];
}

std::int64_t Shape::last_dim() const
{
    return dims_.empty() ? 1 : dims_.back();
}

std::vector<std::int64_t> Shape::strides() const
{
    std::vector<std::int64_t> result(dims_.size(), 1);
    std::int64_t stride = 1;
    for (std::size_t i = dims_.size(); i-- > 0;) {
        result[i] = stride;
        stride *= dims_[i];
    }
    return result;
}

std::string Shape::to_string() const
{
    std::ostringstream stream;
    stream << '[';
    for (std::size_t i = 0; i < dims_.size(); ++i) {
        if (i != 0) {
            stream << ", ";
        }
        stream << dims_[i];
    }
    stream << ']';
    return stream.str();
}

} // namespace nexus::runtime
