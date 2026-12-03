# Tuple utilities

Include `<eon/tpl.hpp>` or individual headers in this directory. Names are in
`eon::tpl`; the project targets C++23.

## Iteration and traits

For the iteration functions below, update direct includes of the former
`<eon/tpl/functions.hpp>` header to `<eon/tpl/for_each.hpp>`.

`for_each(tuple, fn)` invokes `fn` on elements in index order, preserving their
reference categories. It accesses elements through `std::get`.
`for_each_tuple_index<Tuple>(fn)` passes
`std::integral_constant<std::size_t, I>` for every index. Both algorithms
invoke their local callable as an lvalue, supporting stateful mutable callables.
`for_each_template_type<Template<T...>>(fn)` passes `std::type_identity<T>`
for each type parameter.

`transform(tuple, fn)` calls the same callable as an lvalue once per element,
from left to right, forwarding each element's value category. It accepts
`std::tuple`, `std::pair` and `std::array` and returns a `std::tuple` of
decayed results. Empty input produces `std::tuple<>` without invoking `fn`.
An lvalue reference result is copied into the tuple. To keep a reference,
return `std::ref(x)` or `std::cref(x)`. The tuple stores the wrapper by value,
so the referenced object must outlive its use.

`std::apply` passes every element to a single invocation. For element-wise
mapping, `tpl::transform` works directly with standard C++23 tuples without
adding a dependency on Boost.Hana.

```cpp
#include <eon/tpl.hpp>

constexpr auto doubled = eon::tpl::transform(std::pair{2, 1.5}, [](auto x) { return x * 2; });
static_assert(doubled == std::tuple{4, 3.0});
```

Traits include `make_tuple_index_sequence<Tuple>`, `tuple_all_of`,
`index_sequence_all_of` and invocation/noexcept checks. Tuple size metadata
normalizes cv/ref qualifiers. `aggregate_size_v<T>` uses aggregate-initialization
probes to count top-level aggregate elements; it is not general reflection.

## Stream I/O

`io(tuple)` wraps an existing tuple for stream insertion/extraction.
Output is parenthesized, with `, ` between elements. Strings use double quotes,
characters use single quotes, and nested tuples use the same notation.
Tuple output uses the stream's format flags, precision, fill character and
locale, including in nested tuples. A pending field width is passed to the
tuple's first formatted insertion, and the original stream's width resets to zero.
An output stream already in a failed state is left as is. A failure to write
the buffered tuple sets `badbit` and honors the stream's exception mask.

```cpp
#include <sstream>
#include <string>
#include <tuple>
#include <eon/tpl.hpp>

std::tuple<int, std::string, char> value{42, "hello", 'x'};
std::stringstream stream;
stream << eon::tpl::io(value); // (42, "hello", 'x')

std::tuple<int, std::string, char> restored;
stream >> eon::tpl::io(restored);
```

Use `io(tuple, separator)` for a custom separator, including an empty one.
The wrapper references the tuple; string separators may also be stored as
views, so keep both alive through the stream operation. Extraction requires
matching parentheses and separators and reports failures through stream state.
Previously read elements may already have changed when later input fails.
The algorithms rely on `std::get` and are intended for standard tuples, pairs
and arrays; the public `eon::tuple_like` concept alone does not guarantee support
for every ADL-only tuple customization.
