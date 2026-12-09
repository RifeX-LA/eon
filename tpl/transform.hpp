#pragma once

#include <array>
#include <functional>
#include <tuple>
#include <type_traits>
#include <utility>

#include <eon/tpl/concepts.hpp>
#include <eon/tpl/type_traits.hpp>
#include <eon/utility.hpp>

namespace eon::tpl {

namespace detail {

template <typename T>
        struct storable_transform_result : std::bool_constant < !std::is_void_v<T> &&
    requires {
    sizeof(std::decay_t<T>);
} && std::is_constructible_v < std::decay_t<T>, T >>{};

template <std::size_t I, typename Tuple, typename Fn>
using transform_result_t = decltype(std::invoke(std::declval<Fn>(), std::get<I>(std::declval<Tuple>())));

template <typename Tuple, typename Fn, std::size_t... I>
requires (storable_transform_result<transform_result_t<I, Tuple, Fn &>>::value && ...)
[[nodiscard]] constexpr auto transform_impl(Tuple && tuple, Fn fn, std::index_sequence<I...>) noexcept(
    noexcept(std::tuple<std::decay_t<transform_result_t<I, Tuple, Fn &>>...>{
        std::invoke(fn, std::get<I>(std::forward<Tuple>(tuple)))...})) {
    using transformed_t = std::tuple<std::decay_t<transform_result_t<I, Tuple, Fn &>>...>;
    return transformed_t{std::invoke(fn, std::get<I>(std::forward<Tuple>(tuple)))...};
}

} // namespace detail

template <typename Tuple, typename Fn>
requires (tuple_invocable<Fn &, Tuple> && tuple_transformed_all_of_v<detail::storable_transform_result, Fn &, Tuple>)
[[nodiscard]] constexpr auto transform(Tuple && tuple, Fn fn) noexcept(noexcept(
    detail::transform_impl(std::forward<Tuple>(tuple), eon::pass_fn(fn), make_tuple_index_sequence<Tuple>{}))) {
    return detail::transform_impl(std::forward<Tuple>(tuple), eon::pass_fn(fn), make_tuple_index_sequence<Tuple>{});
}

} // namespace eon::tpl
