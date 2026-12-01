#include "nexus/runtime/thread_pool.h"

#include <gtest/gtest.h>

#include <atomic>
#include <cstddef>
#include <numeric>
#include <stdexcept>
#include <thread>
#include <vector>

using namespace nexus::runtime;

TEST(ThreadPoolTest, ExecutesEveryElementExactlyOnce)
{
    ThreadPool pool(4);
    EXPECT_EQ(pool.size(), 4U);

    std::vector<int> hits(5000, 0);
    pool.parallel_for(0, hits.size(), 37, [&](std::size_t begin, std::size_t end) {
        for (std::size_t i = begin; i < end; ++i) {
            ++hits[i];
        }
    });

    for (const int hit : hits) {
        EXPECT_EQ(hit, 1);
    }
}

TEST(ThreadPoolTest, EmptyRangeDoesNothing)
{
    ThreadPool pool(2);
    std::atomic<int> calls{0};
    pool.parallel_for(10, 10, 1, [&](std::size_t, std::size_t) { ++calls; });
    pool.parallel_for(20, 10, 1, [&](std::size_t, std::size_t) { ++calls; });
    EXPECT_EQ(calls.load(), 0);
}

TEST(ThreadPoolTest, ZeroGrainStillWorks)
{
    ThreadPool pool(3);
    std::vector<int> hits(100, 0);
    pool.parallel_for(0, hits.size(), 0, [&](std::size_t begin, std::size_t end) {
        for (std::size_t i = begin; i < end; ++i) {
            ++hits[i];
        }
    });
    EXPECT_EQ(std::accumulate(hits.begin(), hits.end(), 0), 100);
}

TEST(ThreadPoolTest, SingleThreadExecutesInline)
{
    ThreadPool pool(1);
    auto caller = std::this_thread::get_id();
    std::atomic<bool> same_thread{false};
    pool.parallel_for(0, 4, 1, [&](std::size_t, std::size_t) {
        same_thread = std::this_thread::get_id() == caller;
    });
    EXPECT_TRUE(same_thread.load());
}

TEST(ThreadPoolTest, ExceptionsPropagateToCaller)
{
    ThreadPool pool(4);
    EXPECT_THROW(
        pool.parallel_for(0, 1000, 10, [](std::size_t begin, std::size_t) {
            if (begin == 500) {
                throw std::runtime_error("worker failure");
            }
        }),
        std::runtime_error);

    // The pool must remain usable after an exception.
    std::atomic<int> total{0};
    pool.parallel_for(0, 100, 10, [&](std::size_t begin, std::size_t end) {
        total += static_cast<int>(end - begin);
    });
    EXPECT_EQ(total.load(), 100);
}

TEST(ThreadPoolTest, ConcurrentCallersAreIndependent)
{
    ThreadPool pool(4);
    std::atomic<int> first_total{0};
    std::atomic<int> second_total{0};

    std::thread first([&] {
        for (int iteration = 0; iteration < 20; ++iteration) {
            pool.parallel_for(0, 1000, 50,
                              [&](std::size_t begin, std::size_t end) {
                                  first_total += static_cast<int>(end - begin);
                              });
        }
    });
    std::thread second([&] {
        for (int iteration = 0; iteration < 20; ++iteration) {
            pool.parallel_for(0, 500, 25,
                              [&](std::size_t begin, std::size_t end) {
                                  second_total += static_cast<int>(end - begin);
                              });
        }
    });
    first.join();
    second.join();

    EXPECT_EQ(first_total.load(), 20000);
    EXPECT_EQ(second_total.load(), 10000);
}
