#pragma once

#include <cstddef>
#include <functional>
#include <memory>

namespace nexus::runtime {

// Persistent worker pool used by CPU kernels. The calling thread does not join
// the work; it waits for completion. Exceptions thrown by workers are captured
// and rethrown from parallel_for on the calling thread.
class ThreadPool {
public:
    // 0 selects std::thread::hardware_concurrency(), clamped to [1, 256].
    explicit ThreadPool(std::size_t thread_count = 0);
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;
    ThreadPool(ThreadPool&&) = delete;
    ThreadPool& operator=(ThreadPool&&) = delete;

    std::size_t size() const noexcept;

    // Splits [begin, end) into chunks of at most `grain` items and runs
    // fn(chunk_begin, chunk_end) on the pool. A single-threaded pool executes
    // the work inline. Must not be called re-entrantly from a pool worker.
    void parallel_for(std::size_t begin,
                      std::size_t end,
                      std::size_t grain,
                      const std::function<void(std::size_t, std::size_t)>& fn);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Default grain used by tensor kernels: enough work per task to amortise
// scheduling, small enough to balance 16 hardware threads.
inline constexpr std::size_t kDefaultGrain = 1024;

} // namespace nexus::runtime
