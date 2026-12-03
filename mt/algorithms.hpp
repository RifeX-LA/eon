#pragma once

#include <algorithm>
#include <execution>
#include <future>
#include <ranges>
#include <vector>

#include <eon/mt/concurrency_info.hpp>
#include <eon/utility.hpp>

namespace eon::mt {

namespace detail {

class chunk_partition {
public:
    constexpr chunk_partition(std::size_t size, std::size_t count) noexcept
        : minimum_size(size / count), larger_chunks(size % count) {
    }

    [[nodiscard]] constexpr std::size_t size_at(std::size_t index) const noexcept {
        return minimum_size + (index < larger_chunks);
    }

private:
    std::size_t minimum_size;
    std::size_t larger_chunks;
};

} // namespace detail

template <typename Fn, typename It>
concept jthread_iter_invocable =
    std::input_or_output_iterator<It> && (std::invocable<Fn, It, It> || std::invocable<Fn, std::stop_token, It, It>);

template <typename Fn, typename Rng>
concept jthread_range_invocable =
    std::ranges::range<Rng> && (std::invocable<Fn, Rng> || std::invocable<Fn, std::stop_token, Rng>);

template <typename Fn, typename It>
concept jthread_invocable = jthread_iter_invocable<Fn, It> || jthread_range_invocable<Fn, std::ranges::subrange<It>>;

namespace detail {

template <typename Fn, typename It>
concept async_chunk_invocable = std::invocable<Fn, It, It> || std::invocable<Fn, std::ranges::subrange<It>>;

template <typename Fn, typename... Args>
void invoke_chunk_callback(Fn && fn, Args &&... args) {
    if constexpr (std::invocable<Fn, Args...>) {
        std::invoke(std::forward<Fn>(fn), std::forward<Args>(args)...);
    } else {
        std::invoke(std::move(fn), std::forward<Args>(args)...);
    }
}

template <typename Fn, typename... Args>
void invoke_chunk(Fn && fn, std::stop_token token, Args &&... args) {
    if constexpr (std::invocable<Fn, std::stop_token, Args...>) {
        invoke_chunk_callback(std::forward<Fn>(fn), std::move(token), std::forward<Args>(args)...);
    } else {
        invoke_chunk_callback(std::forward<Fn>(fn), std::forward<Args>(args)...);
    }
}

template <typename It, jthread_invocable<It> Fn>
void run_chunk(std::stop_token token, It begin, It end, Fn && fn) {
    if constexpr (jthread_iter_invocable<Fn, It>) {
        invoke_chunk(std::forward<Fn>(fn), std::move(token), std::move(begin), std::move(end));
    } else {
        invoke_chunk(std::forward<Fn>(fn), std::move(token), std::ranges::subrange(std::move(begin), std::move(end)));
    }
}

} // namespace detail

template <std::ranges::forward_range Rng, jthread_invocable<std::ranges::iterator_t<Rng>> Fn>
void for_each_chunk(Rng && rng, Fn fn) {
    if (std::ranges::empty(rng)) {
        return;
    }

    auto const size = static_cast<std::size_t>(std::ranges::distance(rng));
    std::size_t threads_count = concurrent_optimal(size);
    if (threads_count < size) {
        ++threads_count; // +1 for current thread
    }

    std::size_t const worker_count = threads_count - 1;
    std::vector<std::jthread> threads;
    threads.reserve(worker_count);

    auto it = std::ranges::begin(rng);
    detail::chunk_partition const partition(size, threads_count);
    for (std::size_t index = 0; index < worker_count; ++index) {
        auto chunk_end = std::ranges::next(it, partition.size_at(index));
        threads.emplace_back(
            [fn = eon::pass_fn(fn), begin = std::move(it), end = chunk_end](std::stop_token token) mutable {
                detail::run_chunk(std::move(token), std::move(begin), std::move(end), fn);
            });
        it = std::move(chunk_end);
    }

    auto end = std::ranges::next(it, std::ranges::end(rng));
    detail::run_chunk(std::stop_token{}, std::move(it), std::move(end), eon::pass_fn(fn));

    // Joining explicitly avoids requesting stop on normal completion.
    for (auto & thread : threads) {
        thread.join();
    }
}

template <std::forward_iterator It, std::sentinel_for<It> Sent, jthread_invocable<It> Fn>
void for_each_chunk(It it, Sent sent, Fn fn) {
    for_each_chunk(std::ranges::subrange(std::move(it), std::move(sent)), std::move(fn));
}

template <std::ranges::forward_range Rng, std::indirectly_unary_invocable<std::ranges::iterator_t<Rng>> Fn>
void for_each(Rng && rng, Fn fn) {
    for_each_chunk(std::forward<Rng>(rng),
                   [&](auto beg, auto end) { std::ranges::for_each(std::move(beg), std::move(end), fn); });
}

template <std::forward_iterator It, std::sentinel_for<It> Sent, std::indirectly_unary_invocable<It> Fn>
void for_each(It it, Sent sent, Fn fn) {
    mt::for_each(std::ranges::subrange(std::move(it), std::move(sent)), std::move(fn));
}

template <typename ExecPolicy, std::ranges::forward_range Rng,
          std::indirectly_unary_invocable<std::ranges::iterator_t<Rng>> Fn>
requires (std::is_execution_policy_v<std::remove_cvref_t<ExecPolicy>>)
void for_each(ExecPolicy && exec, Rng && rng, Fn fn) {
    auto common_rng = rng | std::views::common;
    std::for_each(exec, std::ranges::begin(common_rng), std::ranges::end(common_rng), std::move(fn));
}

template <typename ExecPolicy, std::forward_iterator It, std::sentinel_for<It> Sent,
          std::indirectly_unary_invocable<It> Fn>
requires (std::is_execution_policy_v<std::remove_cvref_t<ExecPolicy>>)
void for_each(ExecPolicy && exec, It it, Sent sent, Fn fn) {
    mt::for_each(exec, std::ranges::subrange(std::move(it), std::move(sent)), std::move(fn));
}

template <std::ranges::forward_range Rng, detail::async_chunk_invocable<std::ranges::iterator_t<Rng>> Fn>
[[nodiscard]] auto for_each_chunk_async(Rng && rng, Fn fn,
                                        std::launch policy = std::launch::async | std::launch::deferred) {
    using iter_t = std::ranges::iterator_t<Rng>;
    using result_t =
        typename std::conditional_t<std::invocable<Fn, iter_t, iter_t>, std::invoke_result<Fn, iter_t, iter_t>,
                                    std::invoke_result<Fn, std::ranges::subrange<iter_t>>>::type;

    using futures_container_t = std::vector<std::future<result_t>>;

    if (std::ranges::empty(rng)) {
        return futures_container_t{};
    }

    auto const size = static_cast<std::size_t>(std::ranges::distance(rng));
    std::size_t const threads_count = concurrent_optimal(size);

    futures_container_t futures;
    futures.reserve(threads_count);

    auto it = std::ranges::begin(rng);
    detail::chunk_partition const partition(size, threads_count);
    for (std::size_t index = 0; index < threads_count; ++index) {
        auto chunk_end = std::ranges::next(it, partition.size_at(index));
        if constexpr (std::invocable<Fn, iter_t, iter_t>) {
            futures.emplace_back(std::async(policy, fn, std::move(it), chunk_end));
        } else {
            futures.emplace_back(std::async(policy, fn, std::ranges::subrange(std::move(it), chunk_end)));
        }
        it = std::move(chunk_end);
    }

    return futures;
}

template <std::forward_iterator It, std::sentinel_for<It> Sent, detail::async_chunk_invocable<It> Fn>
[[nodiscard]] auto for_each_chunk_async(It it, Sent sent, Fn fn,
                                        std::launch policy = std::launch::async | std::launch::deferred) {
    return for_each_chunk_async(std::ranges::subrange(std::move(it), std::move(sent)), std::move(fn), policy);
}

template <std::ranges::forward_range Rng, std::indirectly_unary_invocable<std::ranges::iterator_t<Rng>> Fn>
[[nodiscard]] auto for_each_async(Rng && rng, Fn fn, std::launch policy = std::launch::async | std::launch::deferred) {
    using fn_result_t = std::indirect_result_t<Fn, std::ranges::iterator_t<Rng>>;

    std::vector<std::future<fn_result_t>> futures;
    if constexpr (std::ranges::sized_range<Rng>) {
        futures.reserve(std::ranges::size(rng));
    }

    std::ranges::for_each(std::forward<Rng>(rng), [&]<typename T>(T && value) {
        if constexpr (std::ranges::borrowed_range<Rng> && !std::is_rvalue_reference_v<T &&>) {
            futures.emplace_back(std::async(policy, fn, std::ref(value)));
        } else {
            futures.emplace_back(std::async(policy, fn, std::forward<T>(value)));
        }
    });

    return futures;
}

template <std::forward_iterator It, std::sentinel_for<It> Sent, std::indirectly_unary_invocable<It> Fn>
[[nodiscard]] auto for_each_async(It it, Sent sent, Fn fn,
                                  std::launch policy = std::launch::async | std::launch::deferred) {
    return for_each_async(std::ranges::subrange(std::move(it), std::move(sent)), std::move(fn), policy);
}

} // namespace eon::mt
