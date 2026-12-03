#pragma once

#include <array>
#include <functional>
#include <tuple>
#include <type_traits>
#include <utility>

#include <eon/tpl/type_traits.hpp>

namespace eon::tpl {

namespace detail {

template <typename Result>
concept storable_transform_result = !std::is_void_v<Result> && requires { sizeof(std::decay_t<Result>); } &&
                                    std::is_constructible_v<std::decay_t<Result>, Result>;

template <std::size_t I, typename Tuple, typename Fn>
using transform_result_t = decltype(std::invoke(std::declval<Fn &>(), std::get<I>(std::declval<Tuple>())));

template <typename Tuple, typename Fn, std::size_t... I>
requires (storable_transform_result<transform_result_t<I, Tuple, Fn>> && ...) &&
         std::is_constructible_v<std::tuple<std::decay_t<transform_result_t<I, Tuple, Fn>>...>,
                                 transform_result_t<I, Tuple, Fn>...>
constexpr auto transform_impl(Tuple && tuple, Fn & fn, std::index_sequence<I...>) {
    using Result = std::tuple<std::decay_t<transform_result_t<I, Tuple, Fn>>...>;
    return Result{std::invoke(fn, std::get<I>(std::forward<Tuple>(tuple)))...};
}

} // namespace detail

template <typename Tuple, typename Fn>
requires requires(Tuple && tuple, Fn & fn) {
    std::tuple_size<std::remove_cvref_t<Tuple>>::value;
    detail::transform_impl(std::forward<Tuple>(tuple), fn, make_tuple_index_sequence<Tuple>{});
}
constexpr auto transform(Tuple && tuple, Fn && fn) {
    return detail::transform_impl(std::forward<Tuple>(tuple), fn, make_tuple_index_sequence<Tuple>{});
}

} // namespace eon::tpl
