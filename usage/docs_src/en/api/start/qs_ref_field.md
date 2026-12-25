---
id: qs_ref_field
title: "Reflection Example 1: Fields & Arrays"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 4
icon: R
header: reflection/manager.hpp
---

This example covers type and field registration on `reflect::manager`, batch `add_fields`, named access through `query_view`, soft-failure lookups, array element access, and field metadata iteration.

## API Overview

| Interface | Purpose |
|---|---|
| `m.add_type_as<T>(name)` | Register type `T` under a custom name; returns `operating_message`. |
| `m.add_fields<T>(tuple_of_pairs)` | Register member pointers with names in a `std::tuple`; returns `operating_message`. |
| `m.has<T>()` / `m.get<T>()` / `m.find(name)` | Check registration and obtain a `query_view` by type or name. |
| `q.get_by_name<T>(obj, field)` | Return reference `T&` to a field by name for direct assignment. |
| `q.try_get_by_name<T>(obj, field)` | Soft lookup by field name; returns `nullptr` when missing. |
| `q.array_set_by_name<T>(obj, name, idx, val)` | Write element `idx` of an array field by field name. |
| `q.array_element_ptr_by_name(obj, name, idx)` | Return element address as `void*`, or `nullptr` if out of range or missing. |
| `m.get_fields<T>()` | Return a list of `field_meta` exposing public members such as `name` and `offset`. |

## Complete Example

Header: `reflection/manager.hpp`. The following complete program was compiled and run locally:

```cpp
#include "reflection/manager.hpp"
#include <cstdio>
#include <cstdlib>
#include <tuple>

struct vec3
{
    float x;
    float y;
    float z;
    float weights[3];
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

    check(m.add_type_as<vec3>("vec3").ok(), "register type with explicit name");
    check(m.add_fields<vec3>(std::tuple{
        std::pair{"x", &vec3::x},
        std::pair{"y", &vec3::y},
        std::pair{"z", &vec3::z},
        std::pair{"weights", &vec3::weights}
    }).ok(), "register fields in batch");

    check(m.has<vec3>(), "has<vec3> is true");

    // Obtain query views by type or by registered type name
    auto q = m.get<vec3>();
    auto by_name = m.find("vec3");
    check(q.valid() && by_name.valid(), "query_view handles are valid");
    check(q.field_count() == 4, "registered 4 fields");

    // Read and write fields by name
    vec3 v{1.0f, 2.0f, 3.0f, {0.1f, 0.2f, 0.3f}};
    q.get_by_name<float>(&v, "y") = 20.0f;
    check(v.y == 20.0f, "get_by_name updates field y");

    // Soft failure: unknown field returns nullptr without aborting
    float* missing = q.try_get_by_name<float>(&v, "unknown");
    check(missing == nullptr, "unknown field returns nullptr");

    // Read and write a single array element by field name and index
    q.array_set_by_name<float>(&v, "weights", 1, 9.5f);
    float* elem = static_cast<float*>(q.array_element_ptr_by_name(&v, "weights", 1));
    check(elem != nullptr && *elem == 9.5f, "array element written and read back");

    // Inspect field metadata
    std::size_t seen = 0;
    for (const reflect::field_meta& f : m.get_fields<vec3>())
    {
        std::printf("field %s offset %u\n", f.name, static_cast<unsigned>(f.offset));
        ++seen;
    }
    check(seen == 4, "iterated 4 fields");

    std::printf("Field reflection example passed\n");
    return 0;
}
```

## Usage Notes

- Use `query_view::valid()` to check validity and `field_count()` for the number of registered fields.
- Non-`try_` `get_by_name` expects the field to exist; use `try_` variants and null checks for uncertain names.
- `array_element_ptr_by_name` returns `void*`; `static_cast` it to the element pointer type.

## See Also

[Quick Start](quickstart), [Reflection Example 2: Methods & Invocation](qs_ref_method), [Reflection Example 3: Enums, Inheritance & Freeze](qs_ref_enum), [reflection_usage](reflection_usage), [reflection_meta](reflection_meta).
