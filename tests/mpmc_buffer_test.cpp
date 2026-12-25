#include <gtest/gtest.h>
#include "../src/mpmc_buffer.hpp"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <latch>
#include <mutex>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>



// Black-box tests: only push_back and pop_front are used.
//
// Contract under test:
//   - holds up to Capacity elements, in FIFO order
//   - push_back waits while the buffer is full
//   - pop_front waits while the buffer is empty, then returns the oldest element
//   - every operation is safe to call from any number of threads

using namespace std::chrono_literals;

namespace {

// How long an operation must stay pending before we call it "blocked".
constexpr auto kBlockedFor = 50ms;

// A deadlocked thread can't be joined, so a hang ends the process with a
// message instead of stalling the test run forever.
class Watchdog {
    public:
        explicit Watchdog(std::chrono::seconds limit = 20s)
            : m_thread([this, limit] {
                std::unique_lock lock(m_mutex);
                if (!m_cv.wait_for(lock, limit, [this] { return m_done; })) {
                    std::fprintf(stderr, "Watchdog: test hung (deadlock or lost wakeup?)\n");
                    std::fflush(nullptr);
                    std::_Exit(1);
                }
            }) {}
        ~Watchdog() {
            {
                std::lock_guard lock(m_mutex);
                m_done = true;
            }
            m_cv.notify_one();
            m_thread.join();
        }
    private:
        std::mutex m_mutex;
        std::condition_variable m_cv;
        bool m_done = false;
        std::thread m_thread; // last, so it starts after the other members exist
};

class mpmc_buffer_test : public ::testing::Test {
    private:
        Watchdog m_watchdog;
};

static_assert(std::is_void_v<decltype(std::declval<MPMCBuffer<int, 1>&>().push_back(0))>);
static_assert(std::is_same_v<decltype(std::declval<MPMCBuffer<int, 1>&>().pop_front()), int>);

// The buffer has no empty(), so push a sentinel and pop it straight back: FIFO
// order means any leftover element would come out first.
template <typename T, size_t Capacity>
void expect_drained(MPMCBuffer<T, Capacity>& buffer, T sentinel) {
    buffer.push_back(sentinel);
    EXPECT_EQ(buffer.pop_front(), sentinel) << "buffer still held an element";
}

struct Item {
    int producer;
    int sequence;
    bool operator==(const Item&) const = default;
};

// Runs producers and consumers against one buffer, then checks that every item
// arrives exactly once and that each consumer sees any one producer's items in
// the order they were pushed.
template <size_t Capacity>
void run_stress(int producers, int consumers, int items_per_producer) {
    const int total = producers * items_per_producer;
    MPMCBuffer<Item, Capacity> buffer;
    std::vector<std::vector<Item>> received(consumers);
    std::atomic<int> tickets{0}; // so consumers pop exactly `total` times
    std::latch start(producers + consumers);
    std::vector<std::thread> threads;

    for (int p = 0; p < producers; ++p) {
        threads.emplace_back([&, p] {
            start.arrive_and_wait();
            for (int i = 0; i < items_per_producer; ++i) {
                buffer.push_back(Item{p, i});
            }
        });
    }
    for (int c = 0; c < consumers; ++c) {
        threads.emplace_back([&, c] {
            start.arrive_and_wait();
            while (tickets.fetch_add(1) < total) {
                received[c].push_back(buffer.pop_front());
            }
        });
    }
    for (auto& thread : threads) {
        thread.join();
    }

    std::vector<std::vector<int>> seen(producers, std::vector<int>(items_per_producer, 0));
    for (const auto& items : received) {
        std::vector<int> last(producers, -1);
        for (const auto& [producer, sequence] : items) {
            ASSERT_GE(producer, 0);
            ASSERT_LT(producer, producers);
            ASSERT_GE(sequence, 0);
            ASSERT_LT(sequence, items_per_producer);
            ASSERT_GT(sequence, last[producer]) << "out of order for producer " << producer;
            last[producer] = sequence;
            ++seen[producer][sequence];
        }
    }
    for (int p = 0; p < producers; ++p) {
        for (int i = 0; i < items_per_producer; ++i) {
            ASSERT_EQ(seen[p][i], 1) << "producer " << p << ", item " << i;
        }
    }
    expect_drained(buffer, Item{-1, -1});
}

} // namespace

// ---------- Single-threaded behaviour ----------

TEST_F(mpmc_buffer_test, push_then_pop) {
    MPMCBuffer<int, 10> buffer;
    buffer.push_back(42);
    EXPECT_EQ(buffer.pop_front(), 42);
    expect_drained(buffer, -1);
}

// All Capacity slots must be usable without blocking.
TEST_F(mpmc_buffer_test, fill_to_capacity_and_drain_in_order) {
    MPMCBuffer<int, 10> buffer;
    for (int i = 0; i < 10; ++i) {
        buffer.push_back(i);
    }
    for (int i = 0; i < 10; ++i) {
        EXPECT_EQ(buffer.pop_front(), i);
    }
    expect_drained(buffer, -1);
}

// Every fill level, starting from every offset.
TEST_F(mpmc_buffer_test, wrap_around) {
    MPMCBuffer<int, 7> buffer;
    int next_push = 0;
    int next_pop = 0;
    for (int round = 0; round < 7; ++round) {
        for (int fill = 1; fill <= 7; ++fill) {
            for (int i = 0; i < fill; ++i) {
                buffer.push_back(next_push++);
            }
            for (int i = 0; i < fill; ++i) {
                ASSERT_EQ(buffer.pop_front(), next_pop++);
            }
        }
        // Shift the starting offset by one for the next round.
        buffer.push_back(next_push++);
        ASSERT_EQ(buffer.pop_front(), next_pop++);
    }
}

TEST_F(mpmc_buffer_test, capacity_one) {
    MPMCBuffer<int, 1> buffer;
    for (int i = 0; i < 5; ++i) {
        buffer.push_back(i);
        ASSERT_EQ(buffer.pop_front(), i);
    }
}

TEST_F(mpmc_buffer_test, string_elements) {
    MPMCBuffer<std::string, 2> buffer;
    const std::string large(1000, 'x'); // too long for the small-string optimisation
    buffer.push_back(large);
    buffer.push_back("");
    EXPECT_EQ(buffer.pop_front(), large);
    EXPECT_EQ(buffer.pop_front(), "");
}

// ---------- Blocking behaviour ----------

TEST_F(mpmc_buffer_test, pop_waits_for_data) {
    MPMCBuffer<int, 10> buffer;
    auto pop = std::async(std::launch::async, [&] { return buffer.pop_front(); });
    EXPECT_EQ(pop.wait_for(kBlockedFor), std::future_status::timeout)
        << "pop_front returned while the buffer was empty";
    buffer.push_back(42);
    EXPECT_EQ(pop.get(), 42);
    expect_drained(buffer, -1);
}

TEST_F(mpmc_buffer_test, push_waits_for_space) {
    MPMCBuffer<int, 3> buffer;
    for (int i = 0; i < 3; ++i) {
        buffer.push_back(i);
    }
    auto push = std::async(std::launch::async, [&] { buffer.push_back(3); });
    ASSERT_EQ(push.wait_for(kBlockedFor), std::future_status::timeout)
        << "push_back returned while the buffer was full";
    EXPECT_EQ(buffer.pop_front(), 0);
    push.get();
    // The waiting push must neither overwrite data nor jump the queue.
    for (int i = 1; i <= 3; ++i) {
        EXPECT_EQ(buffer.pop_front(), i);
    }
    expect_drained(buffer, -1);
}

TEST_F(mpmc_buffer_test, each_push_releases_one_waiting_consumer) {
    constexpr int kConsumers = 4;
    MPMCBuffer<int, 10> buffer;
    std::atomic<int> finished{0};
    std::atomic<int> sum{0};
    std::vector<std::thread> consumers;
    for (int c = 0; c < kConsumers; ++c) {
        consumers.emplace_back([&] {
            sum += buffer.pop_front();
            ++finished;
        });
    }
    std::this_thread::sleep_for(kBlockedFor);
    EXPECT_EQ(finished, 0);

    buffer.push_back(1);
    std::this_thread::sleep_for(kBlockedFor);
    EXPECT_EQ(finished, 1);

    // Pushed back to back, so a missed notification leaves a consumer stuck.
    for (int value : {10, 100, 1000}) {
        buffer.push_back(value);
    }
    for (auto& consumer : consumers) {
        consumer.join();
    }
    EXPECT_EQ(sum, 1111);
    expect_drained(buffer, -1);
}

TEST_F(mpmc_buffer_test, capacity_bounds_concurrent_producers) {
    constexpr int kProducers = 8;
    constexpr int kCapacity = 3;
    MPMCBuffer<int, kCapacity> buffer;
    std::atomic<int> finished{0};
    std::vector<std::thread> producers;
    for (int p = 0; p < kProducers; ++p) {
        producers.emplace_back([&, p] {
            buffer.push_back(p);
            ++finished;
        });
    }
    std::this_thread::sleep_for(kBlockedFor);
    EXPECT_EQ(finished, kCapacity);

    std::vector<int> seen(kProducers, 0);
    for (int i = 0; i < kProducers; ++i) {
        const int popped = buffer.pop_front();
        EXPECT_GE(popped, 0);
        EXPECT_LT(popped, kProducers);
        if (popped >= 0 && popped < kProducers) {
            ++seen[popped];
        }
    }
    for (auto& producer : producers) {
        producer.join();
    }
    EXPECT_EQ(seen, std::vector<int>(kProducers, 1));
    expect_drained(buffer, -1);
}

// ---------- Concurrency ----------

TEST_F(mpmc_buffer_test, single_producer_single_consumer) {
    run_stress<16>(1, 1, 20'000);
}

TEST_F(mpmc_buffer_test, many_producers_single_consumer) {
    run_stress<16>(4, 1, 5'000);
}

TEST_F(mpmc_buffer_test, single_producer_many_consumers) {
    run_stress<16>(1, 4, 20'000);
}

TEST_F(mpmc_buffer_test, many_producers_many_consumers) {
    run_stress<16>(4, 4, 5'000);
}

// One slot keeps threads constantly blocking and waking each other.
TEST_F(mpmc_buffer_test, contention_on_one_slot) {
    run_stress<1>(4, 4, 2'000);
}

TEST(mpmc_buffer_test, deleted_copy_constructor) {
    struct MyObject {
        int value; 

        MyObject() = default; 
        MyObject(int value_) : value(value_) {}
        MyObject(const MyObject&) = delete;
        MyObject& operator=(const MyObject&) = delete; 
        MyObject(MyObject&& other) : value(other.value) {}
        MyObject& operator=(MyObject&& other) {
            value = other.value; 

            return (*this);
        }
    };

    MPMCBuffer<MyObject, 100> buffer; 
    buffer.push_back(MyObject{0}); 

    MyObject instance;
    buffer.push_back(std::move(instance));
}