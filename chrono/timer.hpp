#pragma once

#include <chrono>
#include <cmath>
#include <concepts>
#include <functional>
#include <limits>
#include <stdexcept>

#include <eon/chrono/time_unit.hpp>

namespace eon::chrono {

namespace detail {

template <typename Duration, typename Measure>
Duration average_duration(std::size_t count, Measure measure) {
    if (count == 0) {
        return Duration::zero();
    }

    using rep_t = typename Duration::rep;
    using measurement_t = std::invoke_result_t<Measure &>;
    using wide_measurement_t = std::chrono::duration<long double, typename measurement_t::period>;
    using wide_result_t = std::chrono::duration<long double, typename Duration::period>;

    wide_measurement_t total{};
    for (std::size_t i = 0; i < count; ++i) {
        total += measure();
    }

    auto const average = std::chrono::duration_cast<wide_result_t>(total / static_cast<long double>(count)).count();
    if constexpr (std::integral<rep_t> && !std::same_as<rep_t, bool>) {
        // The first positive integer outside the range is exactly representable.
        if (average >= std::ldexp(1.L, std::numeric_limits<rep_t>::digits)) {
            throw std::overflow_error("timer average does not fit in the duration representation");
        }
    }
    return Duration(static_cast<rep_t>(average));
}

} // namespace detail

/**
 * @brief std::chrono based timer
 * @tparam Rep an arithmetic type representing the number of ticks
 * @tparam Period <b>std::ratio</b> representing the tick period
 */
template <typename Rep = double, typename Period = std::ratio<1>>
class timer {
public:
    using rep_type = Rep;
    using period_type = typename Period::type;
    using duration_type = std::chrono::duration<rep_type, period_type>;
    using clock_type = std::chrono::steady_clock;

public:
    /**
     * @brief creates timer with current time
     */
    timer() : m_start(clock_type::now()) {
    }

    /**
     * @brief returns elapsed duration
     */
    [[nodiscard]] duration_type duration() const {
        return std::chrono::duration_cast<duration_type>(clock_type::now() - m_start);
    }

    /**
     * @brief returns elapsed time
     */
    [[nodiscard]] rep_type elapsed() const {
        return duration().count();
    }

    /**
     * @brief resets the timer
     */
    void reset() {
        m_start = clock_type::now();
    }

    /**
     * @brief returns the time point which from the timer started counting
     */
    [[nodiscard]] clock_type::time_point time_point() const noexcept {
        return m_start;
    }

    /**
     * @brief returns callable's execution duration
     * @param callable any object that can be invoked with <b>args</b>
     * @param args arguments to pass to <b>callable</b>
     */
    template <typename... Args, std::invocable<Args...> Callable>
    static duration_type duration(Callable && callable, Args &&... args) {
        timer const timer;
        std::invoke(std::forward<Callable>(callable), std::forward<Args>(args)...);
        return timer.duration();
    }

    /**
     * @brief returns pair contains callable's execution duration and callable's invoke result
     * @param callable any object that can be invoked with <b>args</b>
     * @param args arguments to pass to <b>callable</b>
     */
    template <typename... Args, std::invocable<Args...> Callable>
    requires (!std::is_void_v<std::invoke_result_t<Callable, Args...>>)
    static std::pair<duration_type, std::invoke_result_t<Callable, Args...>> duration_r(Callable && callable,
                                                                                        Args &&... args) {
        timer const timer;
        auto && result = std::invoke(std::forward<Callable>(callable), std::forward<Args>(args)...);
        auto dur = timer.duration();

        return {std::move(dur), std::forward<decltype(result)>(result)};
    }

    /**
     * @brief returns callable's execution time
     * @param callable any object that can be invoked with <b>args</b>
     * @param args arguments to pass to <b>callable</b>
     */
    template <typename... Args, std::invocable<Args...> Callable>
    static rep_type elapsed(Callable && callable, Args &&... args) {
        return duration(std::forward<Callable>(callable), std::forward<Args>(args)...).count();
    }

    /**
     * @brief returns pair contains callable's execution time and callables' invoke result
     * @param callable any object that can be invoked with <b>args</b>
     * @param args arguments to pass to <b>callable</b>
     */
    template <typename... Args, std::invocable<Args...> Callable>
    requires (!std::is_void_v<std::invoke_result_t<Callable, Args...>>)
    static std::pair<rep_type, std::invoke_result_t<Callable, Args...>> elapsed_r(Callable && callable,
                                                                                  Args &&... args) {
        auto && [dur, result] = duration_r(std::forward<Callable>(callable), std::forward<Args>(args)...);
        return {dur.count(), std::forward<decltype(result)>(result)};
    }

    /**
     * @brief executes <b>callable</b> object <b>count</b> times and returns the average execution
     * duration
     * @param count count of iterations
     * @param callable any object that can be invoked with <b>args</b>
     * @param args arguments to pass to <b>callable</b>
     * @return zero if count is zero
     * @throws std::overflow_error if the average does not fit in an integral representation
     */
    template <typename... Args, std::invocable<Args...> Callable>
    static duration_type avg_duration(std::size_t count, Callable && callable, Args &&... args) {
        return detail::average_duration<duration_type>(count, [&] {
            auto const start = clock_type::now();
            std::invoke(std::forward<Callable>(callable), std::forward<Args>(args)...);
            return clock_type::now() - start;
        });
    }

    /**
     * @brief executes <b>callable</b> <b>count</b> times and returns the average execution time
     * @param count count of iterations
     * @param callable any object that can be invoked with <b>args</b>
     * @param args arguments to pass to <b>callable</b>
     * @return zero if count is zero
     * @throws std::overflow_error if the average does not fit in an integral representation
     */
    template <typename... Args, std::invocable<Args...> Callable>
    static rep_type avg_elapsed(std::size_t count, Callable && callable, Args &&... args) {
        return avg_duration(count, std::forward<Callable>(callable), std::forward<Args>(args)...).count();
    }

private:
    clock_type::time_point m_start;
};

} // namespace eon::chrono
