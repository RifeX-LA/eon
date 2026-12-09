#include "test.hpp"
#include <eon/lifetime.hpp>
std::size_t lifetime_total_from_peer();
std::size_t lifetime_alive_from_peer();

TEST(Lifetime, CountersAreSharedAcrossTranslationUnits) {
    auto alive = eon::lifetime::alive();
    auto total = eon::lifetime::total();
    {
        eon::lifetime value(42);
        EXPECT_EQ(lifetime_alive_from_peer(), alive + 1);
        EXPECT_EQ(lifetime_total_from_peer(), total + 1);
    }
    EXPECT_EQ(lifetime_alive_from_peer(), alive);
}

static_assert(std::is_nothrow_move_constructible_v<eon::lifetime>);
static_assert(std::is_nothrow_move_assignable_v<eon::lifetime>);
static_assert(std::is_nothrow_destructible_v<eon::lifetime>);

TEST(Lifetime, ConstructionAndDestructionUpdateCounters) {
    using L = eon::lifetime;
    auto alive = L::alive(), total = L::total();
    {
        L a;
        L b(std::numeric_limits<int>::min());
        L c(std::numeric_limits<int>::max());
        EXPECT_EQ(a.id(), 0);
        EXPECT_EQ(b.id(), std::numeric_limits<int>::min());
        EXPECT_EQ(c.id(), std::numeric_limits<int>::max());
        EXPECT_EQ(L::alive(), alive + 3);
        EXPECT_EQ(L::total(), total + 3);
        L copy(b);
        L moved(std::move(c));
        EXPECT_EQ(copy.id(), b.id());
        EXPECT_EQ(moved.id(), std::numeric_limits<int>::max());
        EXPECT_EQ(L::alive(), alive + 5);
        EXPECT_EQ(L::total(), total + 5);
    }
    EXPECT_EQ(L::alive(), alive);
    EXPECT_EQ(L::total(), total + 5);
}

TEST(Lifetime, CopyAssignmentCopiesId) {
    eon::lifetime a(1), b(2);
    a = b;
    EXPECT_EQ(a.id(), b.id());
}

TEST(Lifetime, MoveAssignmentCopiesId) {
    eon::lifetime a(1), b(2);
    a = std::move(b);
    EXPECT_EQ(a.id(), 2);
}

TEST(Lifetime, ComparisonsUseId) {
    eon::lifetime low(std::numeric_limits<int>::min()), high(std::numeric_limits<int>::max()), same(low);
    auto const total = eon::lifetime::total();
    EXPECT_LT(low, high);
    EXPECT_LE(low, same);
    EXPECT_GT(high, low);
    EXPECT_GE(high, low);
    EXPECT_EQ(low, same);
    EXPECT_NE(high, low);
    EXPECT_EQ(low <=> high, std::strong_ordering::less);
    EXPECT_EQ(eon::lifetime::total(), total);
}

TEST(Lifetime, StreamFormattingIncludesId) {
    eon::lifetime value(std::numeric_limits<int>::min());
    auto const total = eon::lifetime::total();
    std::ostringstream os;
    os << value;
    EXPECT_EQ(os.str(), "lifetime(-2147483648)");
    EXPECT_EQ(eon::lifetime::total(), total);
}

TEST(Lifetime, WideStreamPadsWholeValue) {
    eon::lifetime value(-42);
    std::wostringstream os;
    os.fill(L'.');
    os.width(16);
    os << value;
    EXPECT_EQ(os.str(), L"...lifetime(-42)");
    EXPECT_EQ(os.width(), 0);
}

template <typename CharT>
struct LifetimeStreamTraits : std::char_traits<CharT> {};

TEST(Lifetime, NarrowStreamWithCustomTraitsPadsWholeValue) {
    std::basic_ostringstream<char, LifetimeStreamTraits<char>> os;
    os.fill('.');
    os.width(16);
    auto const total = eon::lifetime::total();
    eon::lifetime const value(-42);

    EXPECT_EQ(&(os << value), &os);
    auto const text = os.str();
    EXPECT_EQ(std::string_view(text.data(), text.size()), "...lifetime(-42)");
    EXPECT_EQ(os.width(), 0);
    EXPECT_EQ(eon::lifetime::total(), total + 1);
}

TEST(Lifetime, WideStreamWithCustomTraitsWritesFormattedValue) {
    std::basic_ostringstream<wchar_t, LifetimeStreamTraits<wchar_t>> os;
    os << eon::lifetime(0);

    auto const text = os.str();
    EXPECT_EQ(std::wstring_view(text.data(), text.size()), L"lifetime(0)");
}

TEST(Lifetime, UtfStreamsWriteNumericId) {
    eon::lifetime const value(-42);
    std::basic_ostringstream<char8_t> utf8;
    std::basic_ostringstream<char16_t> utf16;
    std::basic_ostringstream<char32_t> utf32;
    utf8 << value;
    utf16 << value;
    utf32 << value;

    EXPECT_TRUE(utf8.good());
    EXPECT_TRUE(utf16.good());
    EXPECT_TRUE(utf32.good());
    EXPECT_TRUE(utf8.str() == u8"lifetime(-42)");
    EXPECT_TRUE(utf16.str() == u"lifetime(-42)");
    EXPECT_TRUE(utf32.str() == U"lifetime(-42)");
}

TEST(Lifetime, UtfStreamWritesWithPendingWidth) {
    std::basic_ostringstream<char16_t> os;
    os.width(16);
    os << eon::lifetime(-42);

    EXPECT_TRUE(os.good());
    EXPECT_TRUE(os.str() == u"lifetime(-42)");
    EXPECT_EQ(os.width(), 16);
}

TEST(Lifetime, StandardFormattingIncludesId) {
    eon::lifetime value(std::numeric_limits<int>::min());
    auto const total = eon::lifetime::total();
    EXPECT_EQ(std::format("{}", value), "lifetime(-2147483648)");
    EXPECT_EQ(std::format("{:x}", value), "lifetime(-80000000)");
    EXPECT_EQ(eon::lifetime::total(), total);
}
