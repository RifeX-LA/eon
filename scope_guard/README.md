# Scope guards

Include `<eon/scope_guard.hpp>`. Names are in `eon`; the project targets C++23.

```cpp
#include <eon/scope_guard.hpp>

int calls = 0;
{
    eon::scope_guard guard([&] { ++calls; });
} // calls == 1
```

- `scope_guard<Fn>` invokes its stored callable at destruction. It cannot be copied or moved.
- `cancelable_scope_guard<Fn>` adds `reset()` to discard the callback and
  `release()` to invoke it immediately at most once. A throwing callback is
  still discarded. Call `release()` only while a callback is stored. The guard
  cannot be copied or moved.
  While running, the callback must not call `release()` or `reset()` on the
  same guard.
- `scope_guard_container` stores move-only callbacks. It supports `push_back`,
  `append_range`, `reserve`, `empty`, `reset` and `release`. Stored callbacks
  run in insertion order, both at destruction and during `release()`.
  If a callback throws during `release()`, the exception propagates and
  the remaining callbacks are discarded. Callbacks must not modify the
  container or call `release()` on it while it is running them.
  `reset()` discards callbacks without calling them.

These are unconditional scope-exit guards, including during exception unwinding.
All guard destructors are `noexcept`: callbacks invoked there must not throw.
Any objects referenced by callbacks must remain alive until invocation.
