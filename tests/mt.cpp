#include "test.hpp"
#include <atomic>
#include <eon/mt.hpp>
#include <numeric>

struct FakeMutex {
    bool locked = false, fail = false;

    void lock() {
        if (locked) {
            throw std::logic_error("locked");
        }
        locked = true;
    }

    bool try_lock() {
        if (fail || locked) {
            return false;
        }
        locked = true;
        return true;
    }

    void unlock() {
        locked = false;
    }
};

struct ChunkSum {
    template <typename It>
    int operator()(It b, It e) const {
        return std::accumulate(b, e, 0);
    }
};
namespace m = eon::mt;

TEST(Mt, ConcurrencyLimits) {
    EXPECT_GE(m::available(), 1);
    EXPECT_GE(m::concurrent_available(), 2);
    EXPECT_EQ(m::optimal(0), 0);
    EXPECT_EQ(m::optimal(1), 1);
    EXPECT_EQ(m::optimal(std::numeric_limits<unsigned>::max()), m::available());
    EXPECT_EQ(m::concurrent_optimal(0), 0);
    EXPECT_EQ(m::concurrent_optimal(1), 1);
    EXPECT_EQ(m::concurrent_optimal(std::numeric_limits<unsigned>::max()), m::concurrent_available());
}

TEST(Mt, ConcurrencyLimitsHandleSizesAboveUnsignedMax) {
    if constexpr (std::numeric_limits<std::size_t>::digits > std::numeric_limits<unsigned>::digits) {
        std::size_t const above_unsigned_max = std::size_t{std::numeric_limits<unsigned>::max()} + 1;
        EXPECT_EQ(m::optimal(above_unsigned_max), m::available());
        EXPECT_EQ(m::concurrent_optimal(above_unsigned_max), m::concurrent_available());
        EXPECT_EQ(m::concurrent_optimal(std::numeric_limits<std::size_t>::max()), m::concurrent_available());
    }
}

constexpr auto max_work = std::numeric_limits<std::size_t>::max();
static_assert(m::detail::chunk_partition(max_work, 1).size_at(0) == max_work);
static_assert(m::detail::chunk_partition(max_work, 2).size_at(0) == max_work / 2 + 1);
static_assert(m::detail::chunk_partition(max_work, 2).size_at(1) == max_work / 2);

TEST(Mt, BalancedChunkPartitioning) {
    for (std::size_t size : {0u, 1u, 2u, 7u, 32u, 101u}) {
        for (std::size_t threads : {1u, 2u, 3u, 16u}) {
            m::detail::chunk_partition const chunks(size, threads);
            std::size_t total = chunks.size_at(0);
            for (std::size_t index = 1; index < threads; ++index) {
                EXPECT_LE(chunks.size_at(index), chunks.size_at(index - 1));
                total += chunks.size_at(index);
            }
            EXPECT_EQ(total, size);
            EXPECT_LE(chunks.size_at(0) - chunks.size_at(threads - 1), 1);
        }
    }
}

TEST(Mt, ChunkAsyncHandlesLazyRangeAboveUnsignedMax) {
    if constexpr (std::numeric_limits<std::size_t>::digits > std::numeric_limits<unsigned>::digits) {
        std::size_t const size = std::size_t{std::numeric_limits<unsigned>::max()} + 1;
        auto values = std::views::iota(std::size_t{0}, size);
        auto futures = m::for_each_chunk_async(
            values, [](auto chunk) { return static_cast<std::size_t>(std::ranges::distance(chunk)); },
            std::launch::deferred);

        EXPECT_EQ(futures.size(), m::concurrent_optimal(size));
        std::size_t total = 0;
        for (auto & future : futures) {
            total += future.get();
        }
        EXPECT_EQ(total, size);
    }
}

TEST(Mt, LockOwnershipMovesAndErrors) {
    FakeMutex a, b;
    {
        m::unique_lock guard(a);
        EXPECT_TRUE(guard.owns_lock());
        EXPECT_TRUE(a.locked);
        EXPECT_THROW(([&] { guard.lock(); })(), std::system_error);
        EXPECT_THROW(([&] { (void)guard.try_lock(); })(), std::system_error);
        guard.unlock();
        EXPECT_FALSE(guard);
        EXPECT_FALSE(a.locked);
        EXPECT_THROW(([&] { guard.unlock(); })(), std::system_error);
        EXPECT_TRUE(guard.try_lock());
    }
    EXPECT_FALSE(a.locked);
    {
        m::unique_lock guard(std::defer_lock, a, b);
        EXPECT_FALSE(guard);
        guard.lock();
        EXPECT_TRUE(a.locked && b.locked);
        m::unique_lock moved(std::move(guard));
        EXPECT_TRUE(moved);
        EXPECT_FALSE(guard);
    }
    EXPECT_FALSE(a.locked);
    EXPECT_FALSE(b.locked);
    b.fail = true;
    {
        m::unique_lock guard(std::try_to_lock, a, b);
        EXPECT_FALSE(guard);
        EXPECT_FALSE(a.locked);
    }
    b.fail = false;
    a.lock();
    {
        m::unique_lock guard(std::adopt_lock, a);
        EXPECT_TRUE(guard);
    }
    EXPECT_FALSE(a.locked);
    {
        m::unique_lock first(a);
        m::unique_lock second(b);
        first = std::move(second);
        EXPECT_FALSE(a.locked);
        EXPECT_TRUE(b.locked);
        EXPECT_TRUE(first && !second);
    }
}

TEST(Mt, RangeForEachVisitsEveryElement) {
    for (int size : {0, 1, 2, 17, 257}) {
        SCOPED_TRACE(size);
        std::vector<int> v(size, 0);
        m::for_each(v, [](int & n) { ++n; });
        EXPECT_TRUE(std::ranges::all_of(v, [](int n) { return n == 1; }));
    }
}

TEST(Mt, IteratorForEachVisitsEveryElement) {
    for (int size : {0, 1, 2, 17, 257}) {
        SCOPED_TRACE(size);
        std::vector<int> v(size, 0);
        m::for_each(v.begin(), v.end(), [](int & n) { ++n; });
        EXPECT_TRUE(std::ranges::all_of(v, [](int n) { return n == 1; }));
    }
}

TEST(Mt, ExecutionPolicyForEachVisitsEveryElement) {
    for (int size : {0, 1, 2, 17, 257}) {
        SCOPED_TRACE(size);
        std::vector<int> v(size, 0);
        m::for_each(std::execution::seq, v, [](int & n) { ++n; });
        EXPECT_TRUE(std::ranges::all_of(v, [](int n) { return n == 1; }));
    }
}

TEST(Mt, DeferredForEachReturnsOneFuturePerElement) {
    for (int size : {0, 1, 2, 17, 257}) {
        SCOPED_TRACE(size);
        std::vector<int> v(size, 0);
        auto futures = m::for_each_async(v, [](int & n) { return ++n; }, std::launch::deferred);
        EXPECT_EQ(futures.size(), v.size());
        for (auto & f : futures) {
            EXPECT_EQ(f.get(), 1);
        }
    }
}

TEST(Mt, ChunkAsyncCoversEntireRange) {
    for (int size : {0, 1, 2, 17, 257}) {
        SCOPED_TRACE(size);
        std::vector<int> v(size, 0);
        std::ranges::fill(v, 4);
        auto chunks = m::for_each_chunk_async(v, ChunkSum{}, std::launch::async);
        int sum = 0;
        for (auto & f : chunks) {
            sum += f.get();
        }
        EXPECT_EQ(sum, size * 4);
    }
}

TEST(Mt, ChunkAsyncAcceptsSubrangeOnlyCallback) {
    std::array values{1, 2, 3, 4};
    auto futures = m::for_each_chunk_async(
        values.begin(), values.end(), [](auto chunk) { return std::accumulate(chunk.begin(), chunk.end(), 0); },
        std::launch::deferred);
    int sum = 0;
    for (auto & future : futures) {
        sum += future.get();
    }
    EXPECT_EQ(sum, 10);
}

TEST(Mt, SingleChunkReceivesAnEmptyStopTokenOnTheCaller) {
    std::array values{42};
    bool called = false;
    m::for_each_chunk(values, [&](std::stop_token token, auto begin, auto end) {
        called = true;
        EXPECT_FALSE(token.stop_possible());
        EXPECT_EQ(std::distance(begin, end), 1);
        EXPECT_EQ(*begin, 42);
    });
    EXPECT_TRUE(called);
}

TEST(Mt, SubrangeCallbacksReceiveTokensAndFinishNormally) {
    std::array values{1, 2};
    std::atomic<int> worker_elements{0}, caller_elements{0}, stopped_elements{0};
    m::for_each_chunk(values, [&](std::stop_token token, auto chunk) {
        if (token.stop_requested()) {
            stopped_elements += static_cast<int>(chunk.size());
        }
        auto & count = token.stop_possible() ? worker_elements : caller_elements;
        count += static_cast<int>(chunk.size());
    });
    EXPECT_EQ(worker_elements.load(), 1);
    EXPECT_EQ(caller_elements.load(), 1);
    EXPECT_EQ(stopped_elements.load(), 0);
}

TEST(Mt, AsyncExceptionsAreStoredInFutures) {
    std::vector<int> v{1, 2};
    auto fs = m::for_each_async(v, [](int) -> int { throw std::runtime_error("test"); }, std::launch::async);
    for (auto & f : fs) {
        EXPECT_THROW(([&] { (void)f.get(); })(), std::runtime_error);
    }
}

struct LvalueOnlyTask {
    int operator()() & {
        return 42;
    }
};

struct RvalueOnlyTask {
    int operator()() &&;
};

template <typename Task>
concept CanAddTask = requires(m::thread_pool<int> & pool) { pool.add_task(Task{}); };

static_assert(CanAddTask<LvalueOnlyTask>);
static_assert(!CanAddTask<RvalueOnlyTask>);

TEST(Mt, ThreadPoolInvokesStoredTaskAsLvalue) {
    m::thread_pool<int> pool(1);
    auto result = pool.add_task(LvalueOnlyTask{});
    EXPECT_EQ(result.get(), 42);
}

TEST(Mt, ThreadPoolTasksExceptionsAndResizing) {
    {
        m::thread_pool<int> pool(2);
        EXPECT_EQ(pool.size(), 2);
        std::vector<std::future<int>> results;
        for (int i = 0; i < 100; ++i) {
            results.push_back(pool.add_task([i] { return i * i; }));
        }
        for (int i = 0; i < 100; ++i) {
            EXPECT_EQ(results[i].get(), i * i);
        }
        auto ex = pool.add_task([]() -> int { throw std::runtime_error("test"); });
        EXPECT_THROW(([&] { (void)ex.get(); })(), std::runtime_error);
        pool.resize(3);
        EXPECT_EQ(pool.size(), 3);
        pool.resize(1);
        EXPECT_EQ(pool.size(), 1);
        pool.force_resize(3);
        EXPECT_EQ(pool.size(), 3);
        pool.force_resize(1);
        EXPECT_EQ(pool.size(), 1);
        EXPECT_EQ(pool.add_task([p = std::make_unique<int>(7)] { return *p; }).get(), 7);
        pool.wait();
    }
}

TEST(Mt, ThreadPoolStartsWithZeroWorkers) {
    {
        m::thread_pool<> pool(0);
        EXPECT_EQ(pool.size(), 0);
        auto f = pool.add_task([] {});
        pool.resize(1);
        f.get();
        pool.wait_and_deallocate();
        EXPECT_EQ(pool.size(), 0);
    }
}
