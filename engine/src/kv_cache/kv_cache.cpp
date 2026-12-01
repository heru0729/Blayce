#include "nexus/runtime/kv_cache.h"

#include "nexus/runtime/error.h"

#include <cstring>
#include <limits>
#include <string>

namespace nexus::runtime {

KVCache::KVCache(std::uint32_t layer_count, std::uint32_t kv_head_count,
                 std::uint32_t head_dim, std::uint32_t capacity, MemoryPool& pool)
    : layer_count_(layer_count)
    , kv_head_count_(kv_head_count)
    , head_dim_(head_dim)
    , capacity_(capacity)
    , pool_(&pool)
{
    if (layer_count == 0) {
        fail(ErrorCode::invalid_argument, "KV cache layer count must be > 0");
    }
    if (kv_head_count == 0) {
        fail(ErrorCode::invalid_argument, "KV cache kv_head_count must be > 0");
    }
    if (head_dim == 0) {
        fail(ErrorCode::invalid_argument, "KV cache head_dim must be > 0");
    }
    if (capacity == 0) {
        fail(ErrorCode::invalid_argument, "KV cache capacity must be > 0");
    }

    const std::uint64_t kv_dim64 =
        static_cast<std::uint64_t>(kv_head_count) * head_dim;
    if (kv_dim64 > std::numeric_limits<std::uint32_t>::max()) {
        fail(ErrorCode::out_of_range, "KV cache kv_dim overflows uint32");
    }
    kv_dim_ = static_cast<std::uint32_t>(kv_dim64);

    const std::uint64_t elements =
        static_cast<std::uint64_t>(layer_count) * 2ULL * capacity * kv_dim_;
    if (elements > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
        fail(ErrorCode::out_of_range, "KV cache element count overflows int64");
    }
    storage_ = Tensor::allocate(
        Shape{static_cast<std::int64_t>(layer_count), 2,
              static_cast<std::int64_t>(capacity), static_cast<std::int64_t>(kv_dim_)},
        DType::f32, pool, true);
}

KVCache::KVCache(std::uint32_t layer_count, std::uint32_t kv_head_count,
                 std::uint32_t head_dim, std::uint32_t capacity)
    : KVCache(layer_count, kv_head_count, head_dim, capacity,
              MemoryPool::default_pool())
{
}

void KVCache::check_layer(std::uint32_t layer) const
{
    if (layer >= layer_count_) {
        fail(ErrorCode::out_of_range,
             "KV cache layer " + std::to_string(layer) + " out of range [0, " +
                 std::to_string(layer_count_) + ")");
    }
}

void KVCache::check_position(std::uint32_t position) const
{
    if (position >= capacity_) {
        fail(ErrorCode::out_of_range,
             "KV cache position " + std::to_string(position) + " exceeds capacity " +
                 std::to_string(capacity_));
    }
}

void KVCache::write(std::uint32_t layer, std::uint32_t position,
                    const float* key, const float* value)
{
    check_layer(layer);
    check_position(position);
    if (key == nullptr || value == nullptr) {
        fail(ErrorCode::invalid_argument, "KV cache write received a null row");
    }

    const std::size_t row = static_cast<std::size_t>(kv_dim_);
    const std::size_t plane = static_cast<std::size_t>(capacity_) * row;
    const std::size_t layer_base = static_cast<std::size_t>(layer) * 2U * plane;
    float* target = storage_.f32_data() + layer_base +
                    static_cast<std::size_t>(position) * row;
    std::memcpy(target, key, row * sizeof(float));
    std::memcpy(target + plane, value, row * sizeof(float));
}

void KVCache::set_length(std::uint32_t length)
{
    if (length > capacity_) {
        fail(ErrorCode::out_of_range,
             "KV cache length " + std::to_string(length) + " exceeds capacity " +
                 std::to_string(capacity_));
    }
    length_ = length;
}

const float* KVCache::key(std::uint32_t layer, std::uint32_t position) const
{
    check_layer(layer);
    check_position(position);
    const std::size_t row = static_cast<std::size_t>(kv_dim_);
    const std::size_t plane = static_cast<std::size_t>(capacity_) * row;
    return storage_.f32_data() + static_cast<std::size_t>(layer) * 2U * plane +
           static_cast<std::size_t>(position) * row;
}

const float* KVCache::value(std::uint32_t layer, std::uint32_t position) const
{
    check_layer(layer);
    check_position(position);
    const std::size_t row = static_cast<std::size_t>(kv_dim_);
    const std::size_t plane = static_cast<std::size_t>(capacity_) * row;
    return storage_.f32_data() + static_cast<std::size_t>(layer) * 2U * plane + plane +
           static_cast<std::size_t>(position) * row;
}

std::uint64_t KVCache::memory_bytes() const noexcept
{
    return static_cast<std::uint64_t>(storage_.storage_bytes());
}

std::uint64_t KVCache::pool_live_bytes() const noexcept
{
    return pool_ ? pool_->stats().live_bytes : 0;
}

} // namespace nexus::runtime
