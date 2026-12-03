# Nullable invocation

Include `<eon/nullable.hpp>`. Names are in `eon`; the project targets C++23.

`nullable<T>` requires a default-constructible underlying type, a conversion
usable with `static_cast<bool>`, and dereferencing. Examples include `std::optional`,
raw pointers and owning smart pointers.

`invoke_nullable(callable, value, args...)` calls
`std::invoke(callable, *value, args...)` only when `value` is present.
A nullable invocation result is returned directly as a decayed value;
a non-nullable result is wrapped in `std::optional`. Void callbacks are
supported. An absent input returns an empty/default result without invoking
the callable.

```cpp
#include <optional>
#include <eon/nullable.hpp>

struct widget {
    std::optional<int> number;
};

std::optional<widget> object{widget{42}};
auto copy = eon::invoke_nullable(&widget::number, object); // optional<int>
auto pointer = eon::invoke_nullable_ref(&widget::number, object); // int*
if (pointer) {
    *pointer = 7; // changes object->number
}
```

`invoke_nullable_ref` returns a pointer for lvalue-reference results. If that
reference names a nullable object, the pointer refers to its contained value
only when present. For other result categories it delegates to
`invoke_nullable`. Returned pointers do not extend object lifetimes.
Callable exceptions propagate.

`to_optional(value)` returns a `std::optional` by value. For an existing
optional it copies an lvalue or moves from an rvalue when possible. For other
nullable inputs it constructs the contained value from the dereference result,
preserving its value category. A pointer to an empty optional yields an engaged
outer optional with an empty inner value. An absent input yields an empty
optional. The value type must be valid for `std::optional` and constructible
from the dereference result.

`to_optional_ref(value)` borrows the object that `*value` refers to. It accepts
a nullable lvalue (including a pointer variable) whose dereference yields an
lvalue reference to an object. The result is an empty optional for absent
input, or an optional containing a reference wrapper for the original object.
The reference preserves the constness of `*value`. The object must stay alive
while the reference is used. Resetting an owning optional destroys its value.

```cpp
std::optional<int> count{4};
auto copy = eon::to_optional(count);         // owns a copy of 4
auto borrowed = eon::to_optional_ref(count); // optional<reference_wrapper<int>>
auto next = borrowed.transform([](auto ref) { return ++ref.get(); });
// count and next both contain 5
```

With manual `std::ref(*count)`, the caller must first check that `count` is
engaged. `to_optional_ref` performs that check and carries absence through
C++23 optional operations such as `transform`.

`invoke_nullable`, `invoke_nullable_ref`, `to_optional` and `to_optional_ref` can be used in
constant expressions when the operations they perform allow it.

`nullable_reference_t<T>` describes dereferencing `T`;
`nullable_value_t<T>` removes the reference from that type.
