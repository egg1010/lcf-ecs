---
id: qs_ref_enum
title: "Reflection Example 3: Enums, Inheritance & Freeze"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 6
icon: R
header: reflection/manager.hpp
---

This example shows enum registration and name/value conversion, `add_base` inheritance and upcasting, and how `freeze` / `unfreeze` rejects writes to the registry while frozen.

## API Overview

| Interface | Purpose |
|---|---|
| `m.add_enum<E>(name, entries)` | Register an enum with `{value, name}` entries; returns `operating_message`. |
| `m.get_enum<E>()` | Get the enum view with `value_to_name` and `name_to_value`. |
| `m.add_base<D, B>()` | Register derived type `D` inheriting from base `B`; returns `operating_message`. |
| `m.get_inheritance<D>()` | Get inheritance queries: `is_derived_from<B>()` and pointer conversion `upcast<B>(ptr)`. |
| `m.freeze()` / `m.unfreeze()` / `m.frozen()` | Freeze or unfreeze the registry and query its frozen state. |

## Complete Example

Header: `reflection/manager.hpp`. The following complete program was compiled and run locally:

```cpp
#include "reflection/manager.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>

enum class color : std::uint32_t
{
    red = 1,
    green = 2,
    blue = 4
};

struct shape_base
{
    int id = 7;
};

struct circle : shape_base
{
    float radius = 2.5f;
};

struct extra_type
{
    int v;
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

    // Enum name/value conversion
    check(m.add_enum<color>("color", {
        {color::red, "red"},
        {color::green, "green"},
        {color::blue, "blue"}
    }).ok(), "register enum color");

    auto ev = m.get_enum<color>();
    const char* text = ev.value_to_name(color::blue);
    check(text != nullptr, "value_to_name returns non-null");

    color parsed{};
    check(ev.name_to_value("green", parsed), "name_to_value succeeds");
    check(parsed == color::green, "parsed value is green");
    std::printf("name of blue: %s\n", text);

    // Inheritance registration and upcasting
    check(m.add_type<shape_base>().ok(), "register base shape_base");
    check(m.add_type<circle>().ok(), "register derived circle");
    check(m.add_base<circle, shape_base>().ok(), "register base relationship");

    auto ih = m.get_inheritance<circle>();
    check(ih.is_derived_from<shape_base>(), "circle derives from shape_base");

    circle c;
    shape_base* base = ih.upcast<shape_base>(&c);
    check(base != nullptr && base->id == 7, "upcast returns valid base pointer");

    // Freeze protection: writes fail with an explicit error code while queries keep working
    m.freeze();
    check(m.frozen(), "frozen after freeze()");

    auto add_err = m.add_type<extra_type>();
    check(!add_err.ok(), "adding a type fails while frozen");
    check(add_err.code() == om_err_reflect_frozen.code, "error code is om_err_reflect_frozen");

    m.unfreeze();
    check(!m.frozen() && m.add_type<extra_type>().ok(), "adding works again after unfreeze");

    std::printf("Enum, inheritance and freeze example passed\n");
    return 0;
}
```

## Usage Notes

- `name_to_value(name, out)` returns `bool`; only use `out` when it returns `true`.
- `upcast<B>(&derived)` returns a base pointer when the base relationship is registered and `nullptr` otherwise.
- While frozen, mutating calls such as `add_type` return `ok() == false` with `code() == om_err_reflect_frozen.code`; read-only queries keep working.

## See Also

[Quick Start](quickstart), [Reflection Example 1: Fields & Arrays](qs_ref_field), [Reflection Example 2: Methods & Invocation](qs_ref_method), [reflection_usage](reflection_usage), [reflection_meta](reflection_meta), [operating_message](operating_message).
