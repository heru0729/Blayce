#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

namespace nexus::runtime {

// Aligned allocator with live allocation accounting. Allocations returned by
// allocate() keep the pool's shared state alive, so a tensor may safely outlive
// the MemoryPool handle it was created from.
class MemoryPool {
public:
    struct Stats {
        std::uint64_t allocation_count = 0; // successful allocations, lifetime
        std::uint64_t live_allocations = 0;
        std::uint64_t total_bytes = 0;      // lifetime bytes requested
        std::uint64_t live_bytes = 0;
        std::uint64_t peak_live_bytes = 0;
    };

    explicit MemoryPool(std::size_t alignment = 64);
    ~MemoryPool();

    MemoryPool(const MemoryPool&) = delete;
    MemoryPool& operator=(const MemoryPool&) = delete;
    MemoryPool(MemoryPool&& other) noexcept;
    MemoryPool& operator=(MemoryPool&& other) noexcept;

    std::size_t alignment() const noexcept;

    // Returns an owning, aligned block. Throws Error(out_of_memory) or
    // Error(invalid_argument) for a zero-size request.
    std::shared_ptr<void> allocate(std::size_t bytes);

    Stats stats() const noexcept;

    // Process-wide pool used by convenience Tensor constructors.
    static MemoryPool& default_pool();

private:
    struct State;
    std::shared_ptr<State> state_;
};

} // namespace nexus::runtime
