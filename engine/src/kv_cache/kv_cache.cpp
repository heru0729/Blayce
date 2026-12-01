#include "nexus/runtime/kv_cache.h"

#include "nexus/runtime/error.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <string>

namespace nexus::runtime {
namespace {

constexpr std::uint32_t invalid_page = std::numeric_limits<std::uint32_t>::max();

} // namespace

KVCache::KVCache(std::uint32_t layer_count, std::uint32_t kv_head_count,
                 std::uint32_t head_dim, std::uint32_t capacity, MemoryPool& pool,
                 std::uint32_t page_size)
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
    if (page_size == 0) {
        fail(ErrorCode::invalid_argument, "KV cache page size must be > 0");
    }

    const std::uint64_t kv_dim64 =
        static_cast<std::uint64_t>(kv_head_count) * head_dim;
    if (kv_dim64 > std::numeric_limits<std::uint32_t>::max()) {
        fail(ErrorCode::out_of_range, "KV cache kv_dim overflows uint32");
    }
    kv_dim_ = static_cast<std::uint32_t>(kv_dim64);

    // A page cannot be larger than the whole cache; small test/production
    // caches fall back to one page per position instead of failing.
    page_size_ = std::min(page_size, capacity);
    const std::uint64_t page_capacity =
        (static_cast<std::uint64_t>(capacity) + page_size_ - 1U) / page_size_;
    if (page_capacity > std::numeric_limits<std::uint32_t>::max()) {
        fail(ErrorCode::out_of_range, "KV cache page count overflows uint32");
    }
    page_capacity_ = static_cast<std::uint32_t>(page_capacity);

    const std::uint64_t page_elements =
        static_cast<std::uint64_t>(layer_count) * 2ULL * page_size_ * kv_dim_;
    if (page_elements >
        static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
        fail(ErrorCode::out_of_range, "KV cache page size overflows int64");
    }

    page_table_.assign(page_capacity_, invalid_page);
    free_pages_.reserve(page_capacity_);
    pages_.reserve(page_capacity_);
    zero_row_.assign(kv_dim_, 0.0F);
}

KVCache::KVCache(std::uint32_t layer_count, std::uint32_t kv_head_count,
                 std::uint32_t head_dim, std::uint32_t capacity)
    : KVCache(layer_count, kv_head_count, head_dim, capacity,
              MemoryPool::default_pool(), default_page_size)
{
}

KVCache::KVCache(std::uint32_t layer_count, std::uint32_t kv_head_count,
                 std::uint32_t head_dim, std::uint32_t capacity,
                 std::uint32_t page_size)
    : KVCache(layer_count, kv_head_count, head_dim, capacity,
              MemoryPool::default_pool(), page_size)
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

void KVCache::check_page(std::uint32_t logical_page) const
{
    if (logical_page >= page_capacity_) {
        fail(ErrorCode::out_of_range,
             "KV cache page " + std::to_string(logical_page) +
                 " exceeds page count " + std::to_string(page_capacity_));
    }
}

std::uint32_t KVCache::acquire_page()
{
    if (!free_pages_.empty()) {
        const std::uint32_t page = free_pages_.back();
        free_pages_.pop_back();
        ++reuse_count_;
        // Do not expose stale key/value data when a page is reused.
        std::memset(pages_[page].f32_data(), 0, page_bytes());
        return page;
    }
    if (pages_.size() >= page_capacity_) {
        fail(ErrorCode::out_of_range,
             "KV cache exhausted " + std::to_string(page_capacity_) + " pages");
    }

    Tensor page = Tensor::allocate(
        Shape{static_cast<std::int64_t>(layer_count_), 2,
              static_cast<std::int64_t>(page_size_),
              static_cast<std::int64_t>(kv_dim_)},
        DType::f32, *pool_, true);
    const std::size_t bytes = page.storage_bytes();
    pages_.push_back(std::move(page));
    allocated_bytes_ += bytes;
    ++allocation_count_;
    peak_allocated_pages_ =
        std::max(peak_allocated_pages_, static_cast<std::uint32_t>(pages_.size()));
    return static_cast<std::uint32_t>(pages_.size() - 1);
}

std::uint32_t KVCache::mapped_page(std::uint32_t logical_page) const
{
    return page_table_[logical_page];
}

void KVCache::write(std::uint32_t layer, std::uint32_t position,
                    const float* key, const float* value)
{
    check_layer(layer);
    check_position(position);
    if (key == nullptr || value == nullptr) {
        fail(ErrorCode::invalid_argument, "KV cache write received a null row");
    }

    const std::uint32_t logical_page = position / page_size_;
    if (page_table_[logical_page] == invalid_page) {
        page_table_[logical_page] = acquire_page();
    }
    const std::uint32_t physical_page = page_table_[logical_page];
    const std::size_t row = static_cast<std::size_t>(kv_dim_);
    const std::size_t plane = static_cast<std::size_t>(page_size_) * row;
    const std::size_t layer_base =
        static_cast<std::size_t>(layer) * 2U * plane;
    const std::size_t offset =
        static_cast<std::size_t>(position % page_size_) * row;
    float* target = pages_[physical_page].f32_data() + layer_base + offset;
    std::memcpy(target, key, row * sizeof(float));
    std::memcpy(target + plane, value, row * sizeof(float));
    written_positions_ = std::max(written_positions_, position + 1U);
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

void KVCache::reset() noexcept
{
    for (std::uint32_t logical = 0; logical < page_capacity_; ++logical) {
        if (page_table_[logical] != invalid_page) {
            free_pages_.push_back(page_table_[logical]);
            page_table_[logical] = invalid_page;
            ++release_count_;
        }
    }
    length_ = 0;
    written_positions_ = 0;
}

void KVCache::release() noexcept
{
    pages_.clear();
    free_pages_.clear();
    std::fill(page_table_.begin(), page_table_.end(), invalid_page);
    allocated_bytes_ = 0;
    length_ = 0;
    written_positions_ = 0;
}

const float* KVCache::key(std::uint32_t layer, std::uint32_t position) const
{
    check_layer(layer);
    check_position(position);
    const std::uint32_t logical_page = position / page_size_;
    const std::uint32_t physical_page = mapped_page(logical_page);
    if (physical_page == invalid_page) {
        return zero_row_.data();
    }
    const std::size_t row = static_cast<std::size_t>(kv_dim_);
    const std::size_t plane = static_cast<std::size_t>(page_size_) * row;
    const std::size_t layer_base =
        static_cast<std::size_t>(layer) * 2U * plane;
    return pages_[physical_page].f32_data() + layer_base +
           static_cast<std::size_t>(position % page_size_) * row;
}

const float* KVCache::value(std::uint32_t layer, std::uint32_t position) const
{
    check_layer(layer);
    check_position(position);
    const std::uint32_t logical_page = position / page_size_;
    const std::uint32_t physical_page = mapped_page(logical_page);
    if (physical_page == invalid_page) {
        return zero_row_.data();
    }
    const std::size_t row = static_cast<std::size_t>(kv_dim_);
    const std::size_t plane = static_cast<std::size_t>(page_size_) * row;
    const std::size_t layer_base =
        static_cast<std::size_t>(layer) * 2U * plane;
    return pages_[physical_page].f32_data() + layer_base + plane +
           static_cast<std::size_t>(position % page_size_) * row;
}

const float* KVCache::key_page(std::uint32_t layer,
                               std::uint32_t logical_page) const
{
    check_layer(layer);
    check_page(logical_page);
    const std::uint32_t physical_page = mapped_page(logical_page);
    if (physical_page == invalid_page) {
        return zero_row_.data();
    }
    const std::size_t row = static_cast<std::size_t>(kv_dim_);
    const std::size_t plane = static_cast<std::size_t>(page_size_) * row;
    const std::size_t layer_base =
        static_cast<std::size_t>(layer) * 2U * plane;
    return pages_[physical_page].f32_data() + layer_base;
}

const float* KVCache::value_page(std::uint32_t layer,
                                 std::uint32_t logical_page) const
{
    check_layer(layer);
    check_page(logical_page);
    const std::uint32_t physical_page = mapped_page(logical_page);
    if (physical_page == invalid_page) {
        return zero_row_.data();
    }
    const std::size_t row = static_cast<std::size_t>(kv_dim_);
    const std::size_t plane = static_cast<std::size_t>(page_size_) * row;
    const std::size_t layer_base =
        static_cast<std::size_t>(layer) * 2U * plane;
    return pages_[physical_page].f32_data() + layer_base + plane;
}

std::size_t KVCache::page_bytes() const noexcept
{
    return static_cast<std::size_t>(layer_count_) * 2U *
           static_cast<std::size_t>(page_size_) *
           static_cast<std::size_t>(kv_dim_) * sizeof(float);
}

std::uint64_t KVCache::memory_bytes() const noexcept
{
    return allocated_bytes_;
}

std::uint64_t KVCache::capacity_bytes() const noexcept
{
    return static_cast<std::uint64_t>(page_capacity_) * page_bytes();
}

std::uint64_t KVCache::peak_memory_bytes() const noexcept
{
    return static_cast<std::uint64_t>(peak_allocated_pages_) * page_bytes();
}

std::uint64_t KVCache::metadata_bytes() const noexcept
{
    return static_cast<std::uint64_t>(page_table_.capacity()) * sizeof(std::uint32_t) +
           static_cast<std::uint64_t>(free_pages_.capacity()) * sizeof(std::uint32_t) +
           static_cast<std::uint64_t>(pages_.capacity()) * sizeof(Tensor) +
           static_cast<std::uint64_t>(zero_row_.capacity()) * sizeof(float);
}

std::uint64_t KVCache::pool_live_bytes() const noexcept
{
    return pool_ ? pool_->stats().live_bytes : 0;
}

std::uint64_t KVCache::internal_fragmentation_slots() const noexcept
{
    const std::uint32_t mapped =
        static_cast<std::uint32_t>(pages_.size() - free_pages_.size());
    if (mapped == 0) {
        return 0;
    }
    const std::uint64_t reserved =
        static_cast<std::uint64_t>(mapped) * page_size_;
    return reserved > written_positions_ ? reserved - written_positions_ : 0;
}

KVCache::PageStats KVCache::page_stats() const noexcept
{
    PageStats stats;
    stats.page_size = page_size_;
    stats.logical_pages = page_capacity_;
    stats.allocated_pages = static_cast<std::uint32_t>(pages_.size());
    stats.free_pages = static_cast<std::uint32_t>(free_pages_.size());
    stats.mapped_pages = stats.allocated_pages - stats.free_pages;
    stats.peak_allocated_pages = peak_allocated_pages_;
    stats.allocation_count = allocation_count_;
    stats.reuse_count = reuse_count_;
    stats.release_count = release_count_;
    stats.internal_fragmentation_slots = internal_fragmentation_slots();
    return stats;
}

} // namespace nexus::runtime
