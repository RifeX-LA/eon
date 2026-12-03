# Strong type

Include `<eon/strong_type.hpp>` and derive each domain type from
`eon::strong_type<T, Derived>`, passing the domain type itself as `Derived`.
Construction is explicit. `underlying()` returns a mutable reference for a
non-const wrapper and a const reference for a const wrapper. Keep the wrapper
alive while using that reference. Equality and three-way comparison use the stored value when
the corresponding comparison is available for `T`.

```cpp
#include <cstdint>
#include <eon/strong_type.hpp>

struct Port final : eon::strong_type<std::uint16_t, Port> {
    using strong_type::strong_type;
};

struct RetryCount final : eon::strong_type<std::uint16_t, RetryCount> {
    using strong_type::strong_type;
};

constexpr std::uint16_t port_number(Port const & port) {
    return port.underlying();
}

static_assert(port_number(Port{443}) == 443);
static_assert(Port{80} < Port{443});
// static_assert(Port{443} == RetryCount{443}); // Does not compile.
```

Functions taking `Port` reject `RetryCount`. Each class has a distinct base
specialization, so inherited comparisons also reject mixed domain types
even when their underlying types match. The constructors
copy from an lvalue and move from an rvalue if the corresponding operation
is supported by the underlying type.
