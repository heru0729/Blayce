#pragma once

#include <atomic>
#include <cstdint>
#include <string>

namespace nexus::runtime::detail {

// Process-wide accounting for device-local GPU memory reserved by engines.
// Reservations are estimates made before Vulkan allocations so that multiple
// engines in one process cannot each plan against the full device budget.
class GpuMemoryManager {
public:
    static GpuMemoryManager& instance() noexcept;

    std::uint64_t reserved_bytes() const noexcept;
    // Bytes still available below `limit_bytes` after other reservations.
    std::uint64_t available_bytes(std::uint64_t limit_bytes) const noexcept;
    // Atomically reserves `bytes`. Fails without changing the reservation when
    // the process-wide total would exceed `limit_bytes`.
    bool reserve(std::uint64_t bytes, std::uint64_t limit_bytes,
                 std::string& error);
    void release(std::uint64_t bytes) noexcept;

    // Test hook. Only valid while no reservations are live.
    void reset_for_tests() noexcept;

private:
    GpuMemoryManager() = default;

    std::atomic<std::uint64_t> reserved_{0};
};

// RAII reservation owned by one engine. The estimate is held for the engine
// lifetime because paged KV storage can grow up to its planned capacity.
class GpuMemoryReservation {
public:
    GpuMemoryReservation() = default;
    ~GpuMemoryReservation();

    GpuMemoryReservation(const GpuMemoryReservation&) = delete;
    GpuMemoryReservation& operator=(const GpuMemoryReservation&) = delete;
    GpuMemoryReservation(GpuMemoryReservation&& other) noexcept;
    GpuMemoryReservation& operator=(GpuMemoryReservation&& other) noexcept;

    bool reserve(std::uint64_t bytes, std::uint64_t limit_bytes,
                 std::string& error);
    void release() noexcept;
    std::uint64_t bytes() const noexcept { return bytes_; }

private:
    std::uint64_t bytes_ = 0;
};

} // namespace nexus::runtime::detail
