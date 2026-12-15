#include "nexus/runtime/thread_pool.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

namespace nexus::runtime {
namespace {

struct BatchState {
    std::mutex mutex;
    std::condition_variable done;
    std::atomic<std::size_t> pending{0};
    std::exception_ptr error;
};

} // namespace

struct ThreadPool::Impl {
    std::mutex mutex;
    std::condition_variable work_available;
    std::deque<std::function<void()>> tasks;
    std::vector<std::thread> workers;
    std::size_t thread_count = 1;
    bool stopping = false;

    void worker_loop()
    {
        for (;;) {
            std::function<void()> task;
            {
                std::unique_lock lock(mutex);
                work_available.wait(lock, [this] {
                    return stopping || !tasks.empty();
                });
                if (tasks.empty()) {
                    if (stopping) {
                        return;
                    }
                    continue;
                }
                task = std::move(tasks.front());
                tasks.pop_front();
            }
            task();
        }
    }

    static void execute(const std::function<void(std::size_t, std::size_t)>& fn,
                        const std::shared_ptr<BatchState>& batch,
                        std::size_t begin, std::size_t end)
    {
        try {
            fn(begin, end);
        } catch (...) {
            std::lock_guard lock(batch->mutex);
            if (!batch->error) {
                batch->error = std::current_exception();
            }
        }
        if (batch->pending.fetch_sub(1, std::memory_order_acq_rel) == 1) {
            // Last chunk: wake the caller if it is already waiting. Taking
            // the mutex first closes the race with the caller's predicate
            // check so the notification cannot be lost.
            std::lock_guard lock(batch->mutex);
            batch->done.notify_all();
        }
    }
};

ThreadPool::ThreadPool(std::size_t thread_count)
    : impl_(std::make_unique<Impl>())
{
    if (thread_count == 0) {
        thread_count = std::thread::hardware_concurrency();
    }
    thread_count = std::clamp<std::size_t>(thread_count, 1, 256);
    impl_->thread_count = thread_count;

    impl_->workers.reserve(thread_count - 1);
    for (std::size_t i = 0; i + 1 < thread_count; ++i) {
        impl_->workers.emplace_back([this] { impl_->worker_loop(); });
    }
}

ThreadPool::~ThreadPool()
{
    {
        std::lock_guard lock(impl_->mutex);
        impl_->stopping = true;
    }
    impl_->work_available.notify_all();
    for (auto& worker : impl_->workers) {
        if (worker.joinable()) {
            worker.join();
        }
    }
}

std::size_t ThreadPool::size() const noexcept
{
    return impl_->thread_count;
}

void ThreadPool::parallel_for(std::size_t begin, std::size_t end,
                              std::size_t grain,
                              const std::function<void(std::size_t, std::size_t)>& fn)
{
    if (begin >= end) {
        return;
    }
    if (grain == 0) {
        grain = 1;
    }

    const std::size_t count = end - begin;
    const std::size_t chunks = (count + grain - 1) / grain;

    if (impl_->thread_count == 1 || chunks == 1) {
        for (std::size_t chunk = 0; chunk < chunks; ++chunk) {
            const std::size_t chunk_begin = begin + chunk * grain;
            const std::size_t chunk_end = std::min(end, chunk_begin + grain);
            fn(chunk_begin, chunk_end);
        }
        return;
    }

    auto batch = std::make_shared<BatchState>();
    // The caller executes the last chunk itself instead of only waiting:
    // one fewer queued task and no wake-up latency for that chunk. fn is
    // captured by reference; the caller blocks until the batch completes,
    // so the reference outlives every task.
    batch->pending.store(chunks, std::memory_order_relaxed);

    {
        std::lock_guard lock(impl_->mutex);
        for (std::size_t chunk = 0; chunk + 1 < chunks; ++chunk) {
            const std::size_t chunk_begin = begin + chunk * grain;
            const std::size_t chunk_end = std::min(end, chunk_begin + grain);
            impl_->tasks.emplace_back([&fn, batch, chunk_begin, chunk_end] {
                Impl::execute(fn, batch, chunk_begin, chunk_end);
            });
        }
    }
    impl_->work_available.notify_all();

    const std::size_t caller_begin = begin + (chunks - 1) * grain;
    Impl::execute(fn, batch, caller_begin, end);

    std::exception_ptr error;
    {
        std::unique_lock lock(batch->mutex);
        batch->done.wait(lock, [&] {
            return batch->pending.load(std::memory_order_acquire) == 0;
        });
        error = batch->error;
    }
    if (error) {
        std::rethrow_exception(error);
    }
}

} // namespace nexus::runtime
