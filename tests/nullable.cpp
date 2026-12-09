#include "test.hpp"
#include <eon/nullable.hpp>
#include <expected>

static_assert(eon::nullable<int *> && eon::nullable<std::optional<int>> && eon::nullable<std::unique_ptr<int>>);
static_assert(!eon::nullable<int> && !eon::nullable<void *>);
static_assert(std::same_as<eon::nullable_reference_t<const std::optional<int> &>, const int &>);
static_assert(std::same_as<eon::nullable_reference_t<std::optional<int> &&>, int &&>);
static_assert(std::same_as<eon::nullable_value_t<const int *>, const int>);

static_assert(!eon::to_optional(static_cast<int *>(nullptr)).has_value());
static_assert(std::same_as<decltype(eon::to_optional(std::declval<int const *>())), std::optional<int const>>);
static_assert([] {
    int number = 0;
    auto copy = eon::to_optional(&number);
    number = 42;
    return copy == 0;
}());

static_assert([] {
    constexpr std::optional<int> source{42};
    auto copy = eon::to_optional(source);
    static_assert(std::same_as<decltype(copy), std::optional<int>>);
    *copy = 7;
    return *source == 42;
}());

static_assert(!eon::to_optional(std::optional<int>{}));
static_assert(!eon::to_optional(std::expected<int, int>{std::unexpected{7}}));
static_assert(eon::to_optional(std::expected<int, int>{0}) == 0);

template <typename T>
concept CanConvertToOptional = requires(T && value) { eon::to_optional(std::forward<T>(value)); };

using MoveOnlyOptional = std::optional<std::unique_ptr<int>>;
static_assert(CanConvertToOptional<MoveOnlyOptional>);
static_assert(!CanConvertToOptional<MoveOnlyOptional &>);
static_assert(!CanConvertToOptional<int>);
static_assert(!CanConvertToOptional<std::unique_ptr<int> *>);
static_assert(!CanConvertToOptional<int (*)()>);
static_assert(!CanConvertToOptional<int (*)[2]>);
static_assert(!CanConvertToOptional<std::nullopt_t const *>);
static_assert(!CanConvertToOptional<std::in_place_t const *>);

template <typename T>
concept CanConvertToOptionalRef = requires(T && value) { eon::to_optional_ref(std::forward<T>(value)); };

struct ByValueNullable {
    explicit operator bool() const;
    int operator*() const;
};

static_assert(eon::nullable<ByValueNullable>);
static_assert(!CanConvertToOptionalRef<ByValueNullable &>);
static_assert(!CanConvertToOptionalRef<std::optional<int>>);
static_assert(!CanConvertToOptionalRef<const std::optional<int>>);
static_assert(!CanConvertToOptionalRef<int *>);
static_assert(!CanConvertToOptionalRef<int (*&)()>);

static_assert([] {
    int * pointer = nullptr;
    std::optional<int> source;
    if (eon::to_optional_ref(pointer) || eon::to_optional_ref(source)) {
        return false;
    }
    source.emplace(42);
    pointer = &*source;
    auto borrowed = eon::to_optional_ref(source);
    auto readonly = eon::to_optional_ref(std::as_const(source));
    auto through_pointer = eon::to_optional_ref(std::as_const(pointer));
    static_assert(std::same_as<decltype(borrowed), std::optional<std::reference_wrapper<int>>>);
    static_assert(std::same_as<decltype(readonly), std::optional<std::reference_wrapper<const int>>>);
    static_assert(std::same_as<decltype(through_pointer), decltype(borrowed)>);
    borrowed->get() = 7;
    return *source == 7 && &readonly->get() == pointer && &through_pointer->get() == pointer;
}());

TEST(ToOptionalRef, BorrowsMoveOnlyValue) {
    MoveOnlyOptional owner{std::make_unique<int>(42)};
    auto result = eon::to_optional_ref(owner);
    ASSERT_TRUE(result);
    EXPECT_EQ(&result->get(), &*owner);
    ASSERT_TRUE(*owner);
    EXPECT_EQ(**owner, 42);
}

struct IncompleteValue;
static_assert(!CanConvertToOptional<IncompleteValue *>);

static_assert([] {
    std::optional value{42};
    std::optional<int> empty;
    auto add_one = [](int v) { return v + 1; };
    auto get_ref = [](int & v) -> int & { return v; };
    return eon::invoke_nullable(add_one, value) == 43 && !eon::invoke_nullable(add_one, empty) &&
           eon::invoke_nullable_ref(get_ref, value) == &*value && eon::invoke_nullable_ref(get_ref, empty) == nullptr;
}());

TEST(ToOptional, MovesOwnedValueFromTemporaryOptional) {
    auto source = std::make_optional(std::make_unique<int>(42));
    auto * address = source->get();
    auto result = eon::to_optional(std::move(source));
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->get(), address);
    ASSERT_TRUE(source.has_value());
    EXPECT_EQ(source->get(), nullptr);
}

TEST(ToOptional, SmartPointerCopiesPointeeAndPreservesOwnership) {
    auto owner = std::make_unique<int>(42);
    auto result = eon::to_optional(std::move(owner));
    ASSERT_TRUE(owner);
    *owner = 7;
    EXPECT_EQ(result, 42);
    owner.reset();
    EXPECT_FALSE(eon::to_optional(owner).has_value());
}

TEST(ToOptional, PointerToEmptyOptionalProducesEngagedOuterOptional) {
    std::optional<int> inner;
    auto outer = eon::to_optional(&inner);
    ASSERT_TRUE(outer.has_value());
    EXPECT_FALSE(outer->has_value());
}

TEST(ToOptional, PropagatesExceptionsFromCopyingTheValue) {
    struct ThrowingCopy {
        ThrowingCopy() = default;

        ThrowingCopy(ThrowingCopy const &) {
            throw std::runtime_error("copy");
        }
    };

    ThrowingCopy value;
    EXPECT_THROW((void)eon::to_optional(&value), std::runtime_error);
    EXPECT_FALSE(eon::to_optional(static_cast<ThrowingCopy *>(nullptr)));
}

struct Node {
    int value = 7;
    std::optional<int> child = 9;
};

TEST(Nullable, InvokesOnlyForPresentInput) {
    Node n;
    Node * p = &n;
    int calls = 0;
    auto fn = [&](Node & v, int x) {
        ++calls;
        return v.value + x;
    };
    EXPECT_EQ(eon::invoke_nullable(fn, p, 2), 9);
    EXPECT_EQ(calls, 1);
    p = nullptr;
    EXPECT_FALSE(eon::invoke_nullable(fn, p, 2));
    EXPECT_EQ(calls, 1);
}

TEST(Nullable, ValueResultIsCopied) {
    Node n;
    Node * p = nullptr;
    EXPECT_EQ(eon::invoke_nullable(&Node::value, &n), 7);
    auto copy = eon::invoke_nullable(&Node::value, &n);
    ASSERT_TRUE(copy.has_value());
    *copy = 99;
    EXPECT_EQ(n.value, 7);
}

TEST(Nullable, ReferenceResultAliasesOriginal) {
    Node n;
    Node * p = nullptr;
    int * ref = eon::invoke_nullable_ref(&Node::value, &n);
    ASSERT_EQ(ref, &n.value);
    *ref = 8;
    EXPECT_EQ(n.value, 8);
    EXPECT_EQ(eon::invoke_nullable_ref(&Node::value, p), nullptr);
}

TEST(Nullable, NestedNullableIsFlattened) {
    Node n;
    Node * p = nullptr;
    EXPECT_EQ(eon::invoke_nullable(&Node::child, &n), 9);
    EXPECT_EQ(eon::invoke_nullable_ref(&Node::child, &n), &*n.child);
    n.child.reset();
    EXPECT_FALSE(eon::invoke_nullable(&Node::child, &n));
    EXPECT_EQ(eon::invoke_nullable_ref(&Node::child, &n), nullptr);
    EXPECT_EQ(eon::invoke_nullable_ref(&Node::child, p), nullptr);
}

TEST(Nullable, VoidCallbackRunsOnlyForPresentInput) {
    Node n;
    Node * p = nullptr;
    int calls = 0;
    auto nothing = [&](Node &) { ++calls; };
    eon::invoke_nullable(nothing, &n);
    eon::invoke_nullable(nothing, p);
    EXPECT_EQ(calls, 1);
}

TEST(Nullable, ValueReturningRefInvocationWrapsResult) {
    Node n;
    EXPECT_EQ(eon::invoke_nullable_ref([](Node &) { return 42; }, &n), 42);
}

TEST(Nullable, EmptyOptionalSkipsCallback) {
    std::optional<int> empty;
    EXPECT_FALSE(eon::invoke_nullable([](int) { return 1; }, empty));
}

TEST(Nullable, UniquePointerInputIsDereferenced) {
    auto owned = std::make_unique<int>(12);
    EXPECT_EQ(eon::invoke_nullable([](int x) { return x * 2; }, owned), 24);
}

TEST(Nullable, RvalueInputTransfersOwnership) {
    std::optional<std::unique_ptr<int>> movable(std::in_place, std::make_unique<int>(42));
    auto moved = eon::invoke_nullable([](std::unique_ptr<int> && x) { return std::move(x); }, std::move(movable));
    ASSERT_TRUE(moved);
    EXPECT_EQ(*moved, 42);
    EXPECT_FALSE(*movable);
}

TEST(Nullable, CallbackExceptionPropagates) {
    Node n;
    EXPECT_THROW(([&] { eon::invoke_nullable([](Node &) -> int { throw std::runtime_error("test"); }, &n); })(),
                 std::runtime_error);
}

TEST(Nullable, ConstReferenceResultPreservesConstness) {
    const Node cn;
    static_assert(std::same_as<decltype(eon::invoke_nullable_ref(&Node::value, &cn)), const int *>);
    EXPECT_EQ(eon::invoke_nullable_ref(&Node::value, &cn), &cn.value);
}
