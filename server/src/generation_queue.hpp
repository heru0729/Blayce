#pragma once

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <set>

namespace nexus::server {

enum class AdmissionResult {
    acquired,
    busy,
    shutdown,
    disconnected,
};

// Bounded, FIFO-fair generation admission. Tickets are served in arrival
// order; a waiter only acquires when it owns the oldest ticket and a slot is
// free. Waiters can observe client disconnects while queued.
class GenerationQueue {
public:
    void reset(std::size_t max_inflight, std::size_t queue_capacity,
               std::uint32_t timeout_ms);
    AdmissionResult acquire(const std::function<bool()>& client_alive = {});
    void release();
    void shutdown();

    std::size_t active() const;
    std::size_t waiters() const;
    std::size_t rejected() const;
    std::size_t timeouts() const;
    std::size_t disconnected() const;
    std::size_t completed() const;
    std::size_t max_inflight() const;
    std::size_t queue_capacity() const;

private:
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::set<std::uint64_t> tickets_;
    std::uint64_t next_ticket_ = 0;
    std::size_t max_inflight_ = 1;
    std::size_t queue_capacity_ = 1;
    std::uint32_t timeout_ms_ = 2000;
    std::size_t active_ = 0;
    std::size_t rejected_ = 0;
    std::size_t timeouts_ = 0;
    std::size_t disconnected_ = 0;
    std::size_t completed_ = 0;
    bool shutdown_ = false;
};

} // namespace nexus::server
