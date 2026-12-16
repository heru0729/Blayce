#pragma once

#include "nexus/runtime/memory_pool.h"
#include "nexus/runtime/tensor.h"

#include <cstdint>
#include <string_view>
#include <vector>

namespace nexus::runtime {

// Storage precision for KV rows. f32 is the exact default; f16 halves the
// resident KV footprint and attention bandwidth at the cost of rounding
// every stored key/value element to IEEE half precision (relative error
// up to 2^-11 per element, overflow to infinity beyond ~65504). It is
// opt-in: enabling it changes model numerics, so callers must choose it
// explicitly (EngineOptions::kv_cache_dtype).
enum class KvCacheDType {
    f32,
    f16,
};

std::string_view to_string(KvCacheDType dtype) noexcept;

// Paged key/value cache for one inference session (F32 by default, F16
// storage when KvCacheDType::f16 is selected).
//
// Storage is split into fixed-size pages of `page_size` positions. A page
// holds keys and values for every layer:
//
//   [layer][key/value][page_size][kv_dim], kv_dim = kv_head_count * head_dim
//
// Logical positions are mapped to physical pages through a per-cache page
// table. Physical pages are allocated on the first write to a page, returned
// to a free list by reset(), and reused by the next sequence. This keeps the
// resident KV footprint proportional to the sequence length instead of the
// full context window, and makes allocation/free/reuse observable through
// PageStats().
//
// Fixed-size pages have no external fragmentation by construction; the only
// waste is the unused tail of the last mapped page, reported by
// internal_fragmentation_slots().
//
// This class is not thread-safe. A single Engine serializes generation.
class KVCache {
public:
    static constexpr std::uint32_t default_page_size = 16;

    struct PageStats {
        std::uint32_t page_size = 0;
        std::uint32_t logical_pages = 0;   // capacity / page_size, rounded up
        std::uint32_t mapped_pages = 0;    // logical pages backed by storage
        std::uint32_t allocated_pages = 0; // physical pages held by the cache
        std::uint32_t free_pages = 0;      // allocated pages ready for reuse
        std::uint32_t peak_allocated_pages = 0;
        std::uint64_t allocation_count = 0; // lifetime physical allocations
        std::uint64_t reuse_count = 0;      // lifetime page reuses from free list
        std::uint64_t release_count = 0;    // lifetime pages returned by reset()
        std::uint64_t internal_fragmentation_slots = 0;
    };

    KVCache(std::uint32_t layer_count, std::uint32_t kv_head_count,
            std::uint32_t head_dim, std::uint32_t capacity, MemoryPool& pool,
            std::uint32_t page_size = default_page_size,
            KvCacheDType dtype = KvCacheDType::f32);
    KVCache(std::uint32_t layer_count, std::uint32_t kv_head_count,
            std::uint32_t head_dim, std::uint32_t capacity,
            KvCacheDType dtype = KvCacheDType::f32);
    KVCache(std::uint32_t layer_count, std::uint32_t kv_head_count,
            std::uint32_t head_dim, std::uint32_t capacity,
            std::uint32_t page_size,
            KvCacheDType dtype = KvCacheDType::f32);

    std::uint32_t layer_count() const noexcept { return layer_count_; }
    std::uint32_t kv_head_count() const noexcept { return kv_head_count_; }
    std::uint32_t head_dim() const noexcept { return head_dim_; }
    std::uint32_t kv_dim() const noexcept { return kv_dim_; }
    std::uint32_t capacity() const noexcept { return capacity_; }
    std::uint32_t page_size() const noexcept { return page_size_; }
    std::uint32_t page_capacity() const noexcept { return page_capacity_; }
    KvCacheDType dtype() const noexcept { return dtype_; }
    // Bytes per stored element: 4 for f32, 2 for f16.
    std::uint32_t element_bytes() const noexcept
    {
        return dtype_ == KvCacheDType::f16 ? 2U : 4U;
    }

    // Number of positions currently considered valid. Attention must not read
    // beyond length() (except written-but-not-yet-committed positions, which the
    // engine writes before calling set_length()).
    std::uint32_t length() const noexcept { return length_; }

    // Copies key/value rows of kv_dim() floats into the cache at `position`,
    // allocating the page that contains `position` if necessary.
    void write(std::uint32_t layer, std::uint32_t position,
               const float* key, const float* value);

    // Sets the valid length. Must be <= capacity(). Used after writing a token.
    void set_length(std::uint32_t length);

    // Unmaps all logical pages and returns their storage to the free list. A
    // following sequence reuses those pages without new allocations.
    void reset() noexcept;

    // Returns every physical page to the MemoryPool. The cache stays usable and
    // will allocate pages again on demand.
    void release() noexcept;

    // Direct F32 row pointers. Only valid for KvCacheDType::f32 caches;
    // throws Error(invalid_state) for f16 caches, whose rows have no F32
    // representation in storage. Use read_key()/read_value() there.
    const float* key(std::uint32_t layer, std::uint32_t position) const;
    const float* value(std::uint32_t layer, std::uint32_t position) const;

    // Copies one row into dst[kv_dim()] as F32, converting from the storage
    // precision. Works for both dtypes; unmapped positions read as zero.
    void read_key(std::uint32_t layer, std::uint32_t position,
                  float* dst) const;
    void read_value(std::uint32_t layer, std::uint32_t position,
                    float* dst) const;

    // Row pointer for the first position of a logical page. Returns a shared
    // zero row when the page is not mapped. Callers add offset * kv_dim() for
    // positions inside the page. F32 caches only (see key()).
    const float* key_page(std::uint32_t layer, std::uint32_t logical_page) const;
    const float* value_page(std::uint32_t layer, std::uint32_t logical_page) const;

    // F16 equivalents of key_page()/value_page(): raw IEEE half bits,
    // offset * kv_dim() elements per position inside the page. Returns a
    // shared zero row when the page is not mapped. F16 caches only.
    const std::uint16_t* key_page_f16(std::uint32_t layer,
                                      std::uint32_t logical_page) const;
    const std::uint16_t* value_page_f16(std::uint32_t layer,
                                        std::uint32_t logical_page) const;

    std::uint64_t memory_bytes() const noexcept;   // physical pages in use
    std::uint64_t capacity_bytes() const noexcept; // full page table reservation
    std::uint64_t peak_memory_bytes() const noexcept;
    std::uint64_t metadata_bytes() const noexcept;
    std::uint64_t pool_live_bytes() const noexcept;

    PageStats page_stats() const noexcept;
    std::uint64_t internal_fragmentation_slots() const noexcept;

private:
    void check_layer(std::uint32_t layer) const;
    void check_position(std::uint32_t position) const;
    void check_page(std::uint32_t logical_page) const;
    std::uint32_t acquire_page();
    std::uint32_t mapped_page(std::uint32_t logical_page) const;
    std::size_t page_bytes() const noexcept;
    void check_f32_access(const char* what) const;
    void check_f16_access(const char* what) const;
    // Element offset of one row inside a physical page.
    std::size_t row_offset(std::uint32_t layer, bool is_value,
                           std::uint32_t offset_in_page) const noexcept;

    std::uint32_t layer_count_ = 0;
    std::uint32_t kv_head_count_ = 0;
    std::uint32_t head_dim_ = 0;
    std::uint32_t kv_dim_ = 0;
    std::uint32_t capacity_ = 0;
    std::uint32_t page_size_ = 0;
    std::uint32_t page_capacity_ = 0;
    std::uint32_t length_ = 0;
    std::uint32_t written_positions_ = 0;

    MemoryPool* pool_ = nullptr;
    std::vector<Tensor> pages_;
    std::vector<std::uint32_t> page_table_;
    std::vector<std::uint32_t> free_pages_;
    std::vector<float> zero_row_;
    std::vector<std::uint16_t> zero_row_f16_;
    KvCacheDType dtype_ = KvCacheDType::f32;

    std::uint64_t allocated_bytes_ = 0;
    std::uint64_t allocation_count_ = 0;
    std::uint64_t reuse_count_ = 0;
    std::uint64_t release_count_ = 0;
    std::uint32_t peak_allocated_pages_ = 0;
};

} // namespace nexus::runtime
