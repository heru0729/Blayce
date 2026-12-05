#include "generation_queue.hpp"

#include <algorithm>
#include <chrono>

namespace nexus::server {

void GenerationQueue::reset(std::size_t max_inflight,
                            std::size_t queue_capacity,
                            std::uint32_t timeout_ms)
{
    std::lock_guard lock(mutex_);
    max_inflight_ = std::max<std::size_t>(1, max_inflight);
    queue_capacity_ = queue_capacity;
    timeout_ms_ = timeout_ms;
    tickets_.clear();
    next_ticket_ = 0;
    active_ = 0;
    rejected_ = 0;
    timeouts_ = 0;
    disconnected_ = 0;
    completed_ = 0;
    shutdown_ = false;
}

AdmissionResult GenerationQueue::acquire(
    const std::function<bool()>& client_alive)
{
    std::unique_lock lock(mutex_);
    if (shutdown_) {
        return AdmissionResult::shutdown;
    }
    if (tickets_.empty() && active_ < max_inflight_) {
        ++active_;
        return AdmissionResult::acquired;
    }
    if (tickets_.size() >= queue_capacity_) {
        ++rejected_;
        return AdmissionResult::busy;
    }

    const std::uint64_t ticket = next_ticket_++;
    tickets_.insert(ticket);
    const auto deadline =
        std::chrono::steady_clock::now() +
        std::chrono::milliseconds(timeout_ms_);

    for (;;) {
        if (shutdown_) {
            tickets_.erase(ticket);
            cv_.notify_all();
            return AdmissionResult::shutdown;
        }
        if (client_alive && !client_alive()) {
            tickets_.erase(ticket);
            ++disconnected_;
            cv_.notify_all();
            return AdmissionResult::disconnected;
        }
        if (!tickets_.empty() && *tickets_.begin() == ticket &&
            active_ < max_inflight_) {
            tickets_.erase(ticket);
            ++active_;
            cv_.notify_all();
            return AdmissionResult::acquired;
        }
        const auto now = std::chrono::steady_clock::now();
        if (now >= deadline) {
            tickets_.erase(ticket);
            ++timeouts_;
            cv_.notify_all();
            return AdmissionResult::busy;
        }
        // Wake periodically to observe disconnects even when no slot is
        // released. 100 ms bounds disconnect detection latency.
        const auto slice = std::min(
            deadline, now + std::chrono::milliseconds(100));
        cv_.wait_until(lock, slice);
    }
}

void GenerationQueue::release()
{
    {
        std::lock_guard lock(mutex_);
        if (active_ > 0) {
            --active_;
            ++completed_;
        }
    }
    cv_.notify_all();
}

void GenerationQueue::shutdown()
{
    {
        std::lock_guard lock(mutex_);
        shutdown_ = true;
    }
    cv_.notify_all();
}

std::size_t GenerationQueue::active() const
{
    std::lock_guard lock(mutex_);
    return active_;
}

std::size_t GenerationQueue::waiters() const
{
    std::lock_guard lock(mutex_);
    return tickets_.size();
}

std::size_t GenerationQueue::rejected() const
{
    std::lock_guard lock(mutex_);
    return rejected_;
}

std::size_t GenerationQueue::timeouts() const
{
    std::lock_guard lock(mutex_);
    return timeouts_;
}

std::size_t GenerationQueue::disconnected() const
{
    std::lock_guard lock(mutex_);
    return disconnected_;
}

std::size_t GenerationQueue::completed() const
{
    std::lock_guard lock(mutex_);
    return completed_;
}

std::size_t GenerationQueue::max_inflight() const
{
    std::lock_guard lock(mutex_);
    return max_inflight_;
}

std::size_t GenerationQueue::queue_capacity() const
{
    std::lock_guard lock(mutex_);
    return queue_capacity_;
}

} // namespace nexus::server
