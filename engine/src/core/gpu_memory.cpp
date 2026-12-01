#include "core/gpu_memory.hpp"

#include <limits>

namespace nexus::runtime::detail {

GpuMemoryManager& GpuMemoryManager::instance() noexcept
{
    static GpuMemoryManager manager;
    return manager;
}

std::uint64_t GpuMemoryManager::reserved_bytes() const noexcept
{
    return reserved_.load(std::memory_order_acquire);
}

std::uint64_t GpuMemoryManager::available_bytes(
    std::uint64_t limit_bytes) const noexcept
{
    const std::uint64_t reserved = reserved_bytes();
    return reserved >= limit_bytes ? 0 : limit_bytes - reserved;
}

bool GpuMemoryManager::reserve(std::uint64_t bytes,
                               std::uint64_t limit_bytes,
                               std::string& error)
{
    if (bytes == 0) {
        return true;
    }
    if (bytes > limit_bytes) {
        error = "GPU memory request of " + std::to_string(bytes) +
                " bytes exceeds the process limit of " +
                std::to_string(limit_bytes) + " bytes";
        return false;
    }
    std::uint64_t current = reserved_.load(std::memory_order_relaxed);
    for (;;) {
        const std::uint64_t remaining = limit_bytes - current;
        if (bytes > remaining) {
            error = "GPU memory reservation would exceed the process limit (" +
                    std::to_string(current) + " of " +
                    std::to_string(limit_bytes) + " bytes already reserved)";
            return false;
        }
        if (reserved_.compare_exchange_weak(current, current + bytes,
                                            std::memory_order_acq_rel,
                                            std::memory_order_relaxed)) {
            return true;
        }
    }
}

void GpuMemoryManager::release(std::uint64_t bytes) noexcept
{
    if (bytes == 0) {
        return;
    }
    std::uint64_t current = reserved_.load(std::memory_order_relaxed);
    for (;;) {
        const std::uint64_t next =
            bytes > current ? 0 : current - bytes;
        if (reserved_.compare_exchange_weak(current, next,
                                            std::memory_order_acq_rel,
                                            std::memory_order_relaxed)) {
            return;
        }
    }
}

void GpuMemoryManager::reset_for_tests() noexcept
{
    reserved_.store(0, std::memory_order_release);
}

GpuMemoryReservation::~GpuMemoryReservation()
{
    release();
}

GpuMemoryReservation::GpuMemoryReservation(
    GpuMemoryReservation&& other) noexcept
    : bytes_(other.bytes_)
{
    other.bytes_ = 0;
}

GpuMemoryReservation& GpuMemoryReservation::operator=(
    GpuMemoryReservation&& other) noexcept
{
    if (this != &other) {
        release();
        bytes_ = other.bytes_;
        other.bytes_ = 0;
    }
    return *this;
}

bool GpuMemoryReservation::reserve(std::uint64_t bytes,
                                   std::uint64_t limit_bytes,
                                   std::string& error)
{
    if (bytes_ != 0) {
        error = "GPU memory reservation is already held";
        return false;
    }
    if (!GpuMemoryManager::instance().reserve(bytes, limit_bytes, error)) {
        return false;
    }
    bytes_ = bytes;
    return true;
}

void GpuMemoryReservation::release() noexcept
{
    if (bytes_ != 0) {
        GpuMemoryManager::instance().release(bytes_);
        bytes_ = 0;
    }
}

} // namespace nexus::runtime::detail
