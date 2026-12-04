#include <eon/strong_type.hpp>

#include <compare>
#include <concepts>
#include <limits>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

#include <gtest/gtest.h>

namespace {

struct UserId final : eon::strong_type<int, UserId> {
    using strong_type::strong_type;
};

struct OrderId final : eon::strong_type<int, OrderId> {
    using strong_type::strong_type;
};

struct Measurement final : eon::strong_type<double, Measurement> {
    using strong_type::strong_type;
};

struct Text final : eon::strong_type<std::string, Text> {
    using strong_type::strong_type;
};

constexpr int user_number(UserId const & id) noexcept {
    return id.underlying();
}

static_assert(std::same_as<UserId::underlying_type, int>);
static_assert(std::same_as<UserId::underlying_type, OrderId::underlying_type>);
static_assert(std::constructible_from<UserId, int>);
static_assert(!std::convertible_to<int, UserId>);
static_assert(!std::constructible_from<UserId, OrderId>);
static_assert(!std::is_invocable_v<decltype(user_number), OrderId const &>);
static_assert(user_number(UserId{42}) == 42);
static_assert(UserId{1} < UserId{2});
static_assert(OrderId{42} == OrderId{42});

template <typename L, typename R>
concept HasAnyComparison =
    requires(L const & lhs, R const & rhs) { lhs == rhs; } || requires(L const & lhs, R const & rhs) { lhs != rhs; } ||
    requires(L const & lhs, R const & rhs) { lhs <=> rhs; } || requires(L const & lhs, R const & rhs) { lhs < rhs; } ||
    requires(L const & lhs, R const & rhs) { lhs <= rhs; } || requires(L const & lhs, R const & rhs) { lhs > rhs; } ||
    requires(L const & lhs, R const & rhs) { lhs >= rhs; };

static_assert(std::three_way_comparable<UserId, std::strong_ordering>);
static_assert(std::three_way_comparable<OrderId, std::strong_ordering>);
static_assert(!HasAnyComparison<UserId, OrderId>);
static_assert(!HasAnyComparison<OrderId, UserId>);

using MoveOnly = std::unique_ptr<int>;

struct MoveOnlyWrapper final : eon::strong_type<MoveOnly, MoveOnlyWrapper> {
    using strong_type::strong_type;
};

static_assert(std::constructible_from<MoveOnlyWrapper, MoveOnly &&>);
static_assert(!std::constructible_from<MoveOnlyWrapper, MoveOnly &>);
static_assert(!std::constructible_from<MoveOnlyWrapper, MoveOnly const &>);

struct CopyOnly {
    int value = 42;

    CopyOnly() = default;
    CopyOnly(CopyOnly const &) = default;
    CopyOnly(CopyOnly &&) = delete;
};

struct ExplicitMove {
    std::unique_ptr<int> value;

    ExplicitMove() = default;
    ExplicitMove(ExplicitMove const &) = delete;

    explicit ExplicitMove(ExplicitMove && other) noexcept(false) : value(std::move(other.value)) {
    }
};

using WrappedCopy = eon::strong_type<CopyOnly, struct CopyTag>;
using WrappedMove = eon::strong_type<ExplicitMove, struct MoveTag>;

static_assert(std::is_nothrow_constructible_v<WrappedCopy, CopyOnly const &>);
static_assert(!std::is_convertible_v<CopyOnly const &, WrappedCopy>);
static_assert(std::is_constructible_v<WrappedMove, ExplicitMove &&>);
static_assert(!std::is_nothrow_constructible_v<WrappedMove, ExplicitMove &&>);
static_assert(!std::is_convertible_v<ExplicitMove &&, WrappedMove>);
static_assert(!std::is_constructible_v<WrappedMove, ExplicitMove const &>);

using Number = eon::strong_type<int, UserId>;

static_assert(std::constructible_from<Number, int const &>);
static_assert(std::constructible_from<Number, int>);
static_assert(!std::convertible_to<int, Number>);
static_assert(!std::convertible_to<Number, int>);
static_assert(std::same_as<decltype(std::declval<Number &>().underlying()), int &>);
static_assert(std::same_as<decltype(std::declval<Number const &>().underlying()), int const &>);
static_assert(noexcept(std::declval<Number &>().underlying()));
static_assert(noexcept(std::declval<Number const &>().underlying()));
static_assert([] {
    UserId id{42};
    id.underlying() = 7;
    return user_number(id) == 7;
}());

constexpr int minimum = std::numeric_limits<int>::min();
constexpr int maximum = std::numeric_limits<int>::max();
static_assert(Number{minimum} == Number{minimum});
static_assert(Number{minimum} != Number{maximum});
static_assert((Number{minimum} <=> Number{maximum}) == std::strong_ordering::less);
static_assert((Number{maximum} <=> Number{minimum}) == std::strong_ordering::greater);
static_assert((Number{0} <=> Number{0}) == std::strong_ordering::equal);
static_assert(std::same_as<decltype(Measurement{1.0} <=> Measurement{2.0}), std::partial_ordering>);

TEST(StrongType, OwnsACopyOfAnLvalue) {
    std::string source = "original";
    const Text wrapped{source};
    source = "changed";

    EXPECT_EQ(wrapped.underlying(), "original");
}

TEST(StrongType, CopiesAPayloadWithDeletedMove) {
    CopyOnly source;
    const WrappedCopy wrapped{std::as_const(source)};
    source.value = 7;

    EXPECT_EQ(wrapped.underlying().value, 42);
}

TEST(StrongType, TransfersOwnershipThroughAnExplicitMove) {
    ExplicitMove source;
    source.value = std::make_unique<int>(42);
    auto * address = source.value.get();

    const WrappedMove wrapped{std::move(source)};

    EXPECT_EQ(source.value.get(), nullptr);
    EXPECT_EQ(wrapped.underlying().value.get(), address);
}

TEST(StrongType, StoresATemporaryValue) {
    const Text wrapped{std::string{"temporary"}};

    EXPECT_EQ(wrapped.underlying(), "temporary");
}

TEST(StrongType, TakesOwnershipOfAMoveOnlyValue) {
    auto source = std::make_unique<int>(42);
    auto * address = source.get();

    const MoveOnlyWrapper wrapped{std::move(source)};

    EXPECT_EQ(source.get(), nullptr);
    EXPECT_EQ(wrapped.underlying().get(), address);
}

} // namespace
