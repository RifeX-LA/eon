#pragma once

#include <algorithm>
#include <cstddef>
#include <thread>

namespace eon::mt {

/**
 * @brief Returns the number of hardware thread contexts or 1 if this information is unavailable.
 */
[[nodiscard]] inline unsigned int available() noexcept {
    return std::max(1u, std::thread::hardware_concurrency());
}

/**
 * @brief Returns the number of hardware thread contexts or 2 if this information is unavailable.
 */
[[nodiscard]] inline unsigned int concurrent_available() noexcept {
    return std::max(2u, std::thread::hardware_concurrency());
}

/**
 * @brief Returns the optimal number of hardware thread contexts for task size of <b>n</b>.
 * Actually returns std::min(n, eon::mt::available()).
 */
[[nodiscard]] inline unsigned int optimal(std::size_t n) noexcept {
    return static_cast<unsigned int>(std::min(n, static_cast<std::size_t>(available())));
}

/**
 * @brief Returns the optimal number of hardware thread contexts for a task size of <b>n</b>.
 * Actually returns std::min(n, eon::mt::concurrent_available()).
 */
[[nodiscard]] inline unsigned int concurrent_optimal(std::size_t n) noexcept {
    return static_cast<unsigned int>(std::min(n, static_cast<std::size_t>(concurrent_available())));
}

} // namespace eon::mt
