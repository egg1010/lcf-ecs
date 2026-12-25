---
id: qs_ref_method
title: "Reflection Example 2: Methods & Invocation"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 5
icon: R
header: reflection/manager.hpp
---

This example demonstrates compile-time and pointer-based method registration, `invoke` and `invoke_void` calls, soft-failure `try_invoke` for mismatched arguments or missing methods, method metadata iteration, and `rename_method`.

## API Overview

| Interface | Purpose |
|---|---|
| `m.add_type<T>()` | Register type `T`; returns `operating_message`. |
| `m.add_method<&T::fn>(name)` | Register a method with a compile-time member-pointer template argument. |
| `m.add_method(name, &T::fn)` | Register a method with a runtime member-pointer argument. |
| `m.invoke(out, obj, name, args...)` | Invoke a method with a return value and store the result in `out`; returns `operating_message`. |
| `m.invoke_void(obj, name, args...)` | Invoke a `void`-returning method; returns `operating_message`. |
| `m.try_invoke<R>(obj, name, args...)` | Soft invocation returning `std::optional<R>` (empty on failure); also available on `query_view`. |
| `m.get_methods<T>()` / `m.rename_method(old, new, &T::fn)` | Iterate `method_meta` entries and rename a member method. |

## Complete Example

Header: `reflection/manager.hpp`. The following complete program was compiled and run locally:

```cpp
#include "reflection/manager.hpp"
#include <cstdio>
#include <cstdlib>
#include <optional>

struct calculator
{
    int base = 10;

    int add(int a, int b)
    {
        return base + a + b;
    }

    void reset(int new_base)
    {
        base = new_base;
    }
};

void check(bool ok, const char* label)
{
    if (!ok)
    {
        std::printf("failed: %s\n", label);
        std::exit(1);
    }
}

int main()
{
    reflect::manager m;

    check(m.add_type<calculator>().ok(), "register calculator type");
    check(m.add_field("base", &calculator::base).ok(), "register field base");
    check(m.add_method<&calculator::add>("add").ok(), "register method add (compile-time)");
    check(m.add_method("reset", &calculator::reset).ok(), "register method reset (pointer)");

    calculator c;

    // Method with return value: result is written to the first argument
    int sum = 0;
    check(m.invoke(sum, c, "add", 3, 4).ok(), "invoke add");
    check(sum == 17, "10 + 3 + 4 equals 17");

    // Void method: invoke_void
    check(m.invoke_void(c, "reset", 100).ok(), "invoke_void calls reset");
    check(c.base == 100, "reset updates base");

    // Soft failure: wrong argument types or unknown method return empty optional
    std::optional<int> bad_args = m.try_invoke<int>(c, "add", 1.5, "text");
    std::optional<int> unknown_fn = m.try_invoke<int>(c, "not_exist", 1, 2);
    check(!bad_args.has_value(), "mismatched arguments return empty optional");
    check(!unknown_fn.has_value(), "unknown method returns empty optional");

    // Direct invocation through query_view
    auto q = m.get<calculator>();
    check(q.try_invoke<int>(&c, "add", 5, 6).value_or(0) == 111, "query_view try_invoke succeeds");

    // Iterate method metadata and rename a method
    std::size_t method_count = 0;
    for (const reflect::method_meta& mm : m.get_methods<calculator>())
    {
        std::printf("method %s arg_count %u\n", mm.name, static_cast<unsigned>(mm.arg_count));
        ++method_count;
    }
    check(method_count == 2, "2 methods registered");

    check(m.rename_method("add", "plus", &calculator::add).ok(), "rename method add to plus");
    check(m.invoke(sum, c, "plus", 1, 1).ok() && sum == 102, "renamed method still callable");

    std::printf("Method reflection example passed\n");
    return 0;
}
```

## Usage Notes

- Pass the output variable as `invoke`'s first argument `out` to receive the return value.
- `try_invoke` argument count and types must match registration; otherwise it returns an empty `std::optional` without aborting.
- `method_meta` exposes `name` and `arg_count`, which is handy for checking reflection setup.

## See Also

[Quick Start](quickstart), [Reflection Example 1: Fields & Arrays](qs_ref_field), [Reflection Example 3: Enums, Inheritance & Freeze](qs_ref_enum), [reflection_usage](reflection_usage), [reflection_meta](reflection_meta).
