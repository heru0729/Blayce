#include "nexus/runtime/memory_pool.h"

#include "nexus/runtime/error.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <mutex>
#include <new>
#include <string>

#if defined(_WIN32)
#include <malloc.h>
#endif

namespace nexus::runtime {
namespace {

void* aligned_allocate(std::size_t bytes, std::size_t alignment)
{
#if defined(_WIN32)
    return _aligned_malloc(bytes, alignment);
#else
    void* pointer = nullptr;
    if (posix_memalign(&pointer, alignment, bytes) != 0) {
        return nullptr;
    }
    return pointer;
#endif
}

void aligned_release(void* pointer) noexcept
{
#if defined(_WIN32)
    _aligned_free(pointer);
#else
    std::free(pointer);
#endif
}

bool is_power_of_two(std::size_t value) noexcept
{
    return value != 0 && (value & (value - 1)) == 0;
}

} // namespace

struct MemoryPool::State {
    explicit State(std::size_t alignment_value)
        : alignment(alignment_value)
    {
    }

    std::size_t alignment;
    mutable std::mutex mutex;
    Stats stats;
};

MemoryPool::MemoryPool(std::size_t alignment)
    : state_(std::make_shared<State>(alignment))
{
    if (!is_power_of_two(alignment) || alignment < alignof(void*)) {
        fail(ErrorCode::invalid_argument,
             "memory pool alignment must be a power of two and at least " +
                 std::to_string(alignof(void*)));
    }
}

MemoryPool::~MemoryPool() = default;
MemoryPool::MemoryPool(MemoryPool&& other) noexcept = default;
MemoryPool& MemoryPool::operator=(MemoryPool&& other) noexcept = default;

std::size_t MemoryPool::alignment() const noexcept
{
    return state_ ? state_->alignment : 0;
}

std::shared_ptr<void> MemoryPool::allocate(std::size_t bytes)
{
    if (!state_) {
        fail(ErrorCode::invalid_state, "allocation from a moved-from MemoryPool");
    }
    if (bytes == 0) {
        fail(ErrorCode::invalid_argument, "cannot allocate zero bytes");
    }
    if (bytes > static_cast<std::size_t>(
                    std::numeric_limits<std::ptrdiff_t>::max())) {
        fail(ErrorCode::out_of_memory,
             "requested allocation exceeds the supported addressable size");
    }

    void* pointer = aligned_allocate(bytes, state_->alignment);
    if (pointer == nullptr) {
        fail(ErrorCode::out_of_memory,
             "failed to allocate " + std::to_string(bytes) + " bytes");
    }

    auto state = state_;
    {
        std::lock_guard lock(state->mutex);
        ++state->stats.allocation_count;
        ++state->stats.live_allocations;
        state->stats.total_bytes += bytes;
        state->stats.live_bytes += bytes;
        state->stats.peak_live_bytes =
            std::max(state->stats.peak_live_bytes, state->stats.live_bytes);
    }

    return std::shared_ptr<void>(
        pointer, [state, bytes](void* raw) {
            aligned_release(raw);
            std::lock_guard lock(state->mutex);
            --state->stats.live_allocations;
            state->stats.live_bytes -= bytes;
        });
}

MemoryPool::Stats MemoryPool::stats() const noexcept
{
    if (!state_) {
        return {};
    }
    std::lock_guard lock(state_->mutex);
    return state_->stats;
}

MemoryPool& MemoryPool::default_pool()
{
    static MemoryPool pool(64);
    return pool;
}

} // namespace nexus::runtime
