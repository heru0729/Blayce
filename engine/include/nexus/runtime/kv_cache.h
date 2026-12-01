#pragma once

#include "nexus/runtime/memory_pool.h"
#include "nexus/runtime/tensor.h"

#include <cstdint>

namespace nexus::runtime {

// F32 key/value cache for one inference session.
//
// Layout is [layer][2][capacity][kv_dim], where kv_dim =
// kv_head_count * head_dim. Keys and values for all layers stay resident; the
// engine writes a position for every layer and then calls set_length().
//
// This class is not thread-safe. A single Engine serializes generation.
class KVCache {
public:
    KVCache(std::uint32_t layer_count,
            std::uint32_t kv_head_count,
            std::uint32_t head_dim,
            std::uint32_t capacity,
            MemoryPool& pool);
    KVCache(std::uint32_t layer_count,
            std::uint32_t kv_head_count,
            std::uint32_t head_dim,
            std::uint32_t capacity);

    std::uint32_t layer_count() const noexcept { return layer_count_; }
    std::uint32_t kv_head_count() const noexcept { return kv_head_count_; }
    std::uint32_t head_dim() const noexcept { return head_dim_; }
    std::uint32_t kv_dim() const noexcept { return kv_dim_; }
    std::uint32_t capacity() const noexcept { return capacity_; }

    // Number of positions currently considered valid. Attention must not read
    // beyond length() (except written-but-not-yet-committed positions, which the
    // engine writes before calling set_length()).
    std::uint32_t length() const noexcept { return length_; }

    // Copies key/value rows of kv_dim() floats into the cache at `position`.
    // position must be < capacity().
    void write(std::uint32_t layer, std::uint32_t position,
               const float* key, const float* value);

    // Sets the valid length. Must be <= capacity(). Used after writing a token.
    void set_length(std::uint32_t length);
    void reset() noexcept { length_ = 0; }

    const float* key(std::uint32_t layer, std::uint32_t position) const;
    const float* value(std::uint32_t layer, std::uint32_t position) const;

    std::uint64_t memory_bytes() const noexcept;
    std::uint64_t pool_live_bytes() const noexcept;

private:
    void check_layer(std::uint32_t layer) const;
    void check_position(std::uint32_t position) const;

    std::uint32_t layer_count_ = 0;
    std::uint32_t kv_head_count_ = 0;
    std::uint32_t head_dim_ = 0;
    std::uint32_t kv_dim_ = 0;
    std::uint32_t capacity_ = 0;
    std::uint32_t length_ = 0;

    MemoryPool* pool_ = nullptr;
    Tensor storage_;
};

} // namespace nexus::runtime
