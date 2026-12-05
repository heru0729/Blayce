#include "generation_queue.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

namespace {

using nexus::server::AdmissionResult;
using nexus::server::GenerationQueue;

bool wait_until(const std::function<bool()>& predicate,
                std::chrono::milliseconds timeout = std::chrono::seconds(2))
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (predicate()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return predicate();
}

TEST(GenerationQueueTest, ServesWaitersInArrivalOrder)
{
    GenerationQueue queue;
    queue.reset(1, 4, 3000);
    ASSERT_EQ(queue.acquire(), AdmissionResult::acquired);

    std::mutex order_mutex;
    std::vector<int> order;
    std::atomic<int> started{0};
    const auto worker = [&](int id) {
        started.fetch_add(1);
        const AdmissionResult result = queue.acquire();
        if (result == AdmissionResult::acquired) {
            {
                std::lock_guard lock(order_mutex);
                order.push_back(id);
            }
            queue.release();
        }
    };

    std::thread first(worker, 1);
    ASSERT_TRUE(wait_until([&]() { return started.load() == 1; }));
    ASSERT_TRUE(wait_until([&]() { return queue.waiters() == 1; }));
    std::thread second(worker, 2);
    ASSERT_TRUE(wait_until([&]() { return started.load() == 2; }));
    ASSERT_TRUE(wait_until([&]() { return queue.waiters() == 2; }));
    std::thread third(worker, 3);
    ASSERT_TRUE(wait_until([&]() { return started.load() == 3; }));
    ASSERT_TRUE(wait_until([&]() { return queue.waiters() == 3; }));

    queue.release();
    first.join();
    second.join();
    third.join();

    EXPECT_EQ(order, (std::vector<int>{1, 2, 3}));
    EXPECT_EQ(queue.active(), 0U);
    EXPECT_EQ(queue.waiters(), 0U);
    EXPECT_EQ(queue.completed(), 4U);
}

TEST(GenerationQueueTest, TimesOutWaitersAndReportsBusy)
{
    GenerationQueue queue;
    queue.reset(1, 1, 80);
    ASSERT_EQ(queue.acquire(), AdmissionResult::acquired);
    const auto started = std::chrono::steady_clock::now();
    EXPECT_EQ(queue.acquire(), AdmissionResult::busy);
    const auto elapsed = std::chrono::steady_clock::now() - started;
    EXPECT_GE(elapsed, std::chrono::milliseconds(70));
    EXPECT_EQ(queue.timeouts(), 1U);
    EXPECT_EQ(queue.waiters(), 0U);
    queue.release();
}

TEST(GenerationQueueTest, ReleasesSlotWhenWaitingClientDisconnects)
{
    GenerationQueue queue;
    queue.reset(1, 1, 3000);
    ASSERT_EQ(queue.acquire(), AdmissionResult::acquired);

    std::atomic<bool> alive{true};
    AdmissionResult result = AdmissionResult::busy;
    std::thread waiter([&]() { result = queue.acquire([&]() {
                                    return alive.load();
                                }); });
    ASSERT_TRUE(wait_until([&]() { return queue.waiters() == 1; }));
    const auto disconnect_started = std::chrono::steady_clock::now();
    alive.store(false);
    waiter.join();
    const auto elapsed =
        std::chrono::steady_clock::now() - disconnect_started;
    EXPECT_EQ(result, AdmissionResult::disconnected);
    EXPECT_LT(elapsed, std::chrono::milliseconds(500));
    EXPECT_EQ(queue.disconnected(), 1U);
    EXPECT_EQ(queue.waiters(), 0U);
    queue.release();
}

TEST(GenerationQueueTest, RejectsWhenBoundedQueueIsFull)
{
    GenerationQueue queue;
    queue.reset(1, 1, 3000);
    ASSERT_EQ(queue.acquire(), AdmissionResult::acquired);

    AdmissionResult waiter_result = AdmissionResult::busy;
    std::thread waiter([&]() { waiter_result = queue.acquire(); });
    ASSERT_TRUE(wait_until([&]() { return queue.waiters() == 1; }));
    EXPECT_EQ(queue.acquire(), AdmissionResult::busy);
    EXPECT_EQ(queue.rejected(), 1U);

    queue.release();
    waiter.join();
    EXPECT_EQ(waiter_result, AdmissionResult::acquired);
    queue.release();
    EXPECT_EQ(queue.active(), 0U);
}

TEST(GenerationQueueTest, ZeroCapacityRejectsImmediately)
{
    GenerationQueue queue;
    queue.reset(1, 0, 0);
    ASSERT_EQ(queue.acquire(), AdmissionResult::acquired);
    const auto started = std::chrono::steady_clock::now();
    EXPECT_EQ(queue.acquire(), AdmissionResult::busy);
    EXPECT_LT(std::chrono::steady_clock::now() - started,
              std::chrono::milliseconds(50));
    EXPECT_EQ(queue.rejected(), 1U);
    EXPECT_EQ(queue.waiters(), 0U);
    queue.release();
}

TEST(GenerationQueueTest, ShutdownWakesWaiters)
{
    GenerationQueue queue;
    queue.reset(1, 1, 3000);
    ASSERT_EQ(queue.acquire(), AdmissionResult::acquired);
    AdmissionResult waiter_result = AdmissionResult::busy;
    std::thread waiter([&]() { waiter_result = queue.acquire(); });
    ASSERT_TRUE(wait_until([&]() { return queue.waiters() == 1; }));
    queue.shutdown();
    waiter.join();
    EXPECT_EQ(waiter_result, AdmissionResult::shutdown);
    EXPECT_EQ(queue.waiters(), 0U);
}

} // namespace
