#pragma once

#include <compare>
#include <concepts>
#include <type_traits>
#include <utility>

namespace eon {

template <typename T, typename Derived>
class strong_type {
public:
    using underlying_type = T;

    constexpr explicit strong_type(underlying_type const & value) noexcept(
        std::is_nothrow_copy_constructible_v<underlying_type>)
    requires (std::copy_constructible<underlying_type>)
        : _underlying(value) {
    }

    constexpr explicit strong_type(underlying_type && value) noexcept(
        std::is_nothrow_move_constructible_v<underlying_type>)
    requires (std::move_constructible<underlying_type>)
        : _underlying(std::move(value)) {
    }

    [[nodiscard]] constexpr auto operator<=>(strong_type const &) const = default;

    [[nodiscard]] constexpr underlying_type & underlying() noexcept {
        return _underlying;
    }

    [[nodiscard]] constexpr underlying_type const & underlying() const noexcept {
        return _underlying;
    }

private:
    T _underlying;
};

} // namespace eon
