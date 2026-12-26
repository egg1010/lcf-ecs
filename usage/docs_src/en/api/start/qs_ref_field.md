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

This example covers type and field registration on `reflect::manager`, batch `add_fields`, named access through `query_view` (including base-class fields), soft-failure lookups, array element access, and field metadata iteration.

## Complete example

```cpp
#include "reflection/manager.hpp"
#include <cstdio>
#include <tuple>
#include <utility>

struct BaseInfo
{
    int id = 7;
};

struct Item : BaseInfo
{
    double width = 1.5;
    double height = 2.5;
    int values[4] = {10, 20, 30, 40};
};

int main()
{
    reflect::manager m;

    // 1. Register types and explicitly named fields (add_aggregate_type<Item>() would auto-name field_0, ...)
    operating_message om = m.add_type<BaseInfo>();
    om += m.add_field<BaseInfo>("id", &BaseInfo::id);

    om += m.add_type<Item>();
    om += m.add_fields<Item>(std::tuple{
        std::pair<const char*, double Item::*>{"width", &Item::width},
        std::pair<const char*, double Item::*>{"height", &Item::height}
    });
    om += m.add_field<Item>("values", &Item::values); // C array member is registered as an array field

    if (!om)
    {
        // Every registration API returns operating_message (never aborts); look up strings uniformly
        std::printf("register failed: %.*s (%.*s)\n",
                    int(::om_error_name(om).size()), ::om_error_name(om).data(),
                    int(::om_error_desc(om).size()), ::om_error_desc(om).data());
        return 1;
    }

    // 2. Duplicate direct field name is rejected with om_err_reflect_duplicate (not silently overwritten)
    operating_message dup = m.add_field<Item>("width", &Item::width);
    std::printf("dup ok=%d code=%u\n", int(dup.ok()), dup.code());

    // 3. View queries: name-based lookup sees base fields and adjusts subobject offsets
    Item item;
    reflect::query_view q = m.get<Item>();

    // get_by_name returns a reference (on failure reports om_err_reflect_field_not_found and returns a static fallback)
    double* w = q.try_get_by_name<double>(&item, "width"); // soft failure: nullptr on miss/mismatch, no report
    if (w != nullptr) { *w = 3.25; }
    q.get_by_name<double>(&item, "height") = 4.5;

    // Base field "id" works via name lookup (correct even with multiple/virtual inheritance)
    if (int* idp = q.try_get_by_name<int>(&item, "id"))
    {
        *idp = 99;
    }

    std::printf("width=%.2f height=%.2f id=%d\n",
                item.width, item.height, item.id);

    // 4. Array fields: try_get_by_name returns nullptr for arrays; use array_* helpers
    if (int* e2 = q.try_array_get_by_name<int>(&item, "values", 2)) // soft failure, no report
    {
        std::printf("values[2]=%d\n", *e2);
    }
    bool set_ok = q.try_array_set_by_name(&item, "values", 1, 200); // true on write, false otherwise, no report
    std::printf("set values[1] ok=%d now=%d\n", int(set_ok), item.values[1]);

    // array_set returns void: on failure it reports om_err_out_of_range and writes nothing
    q.array_set_by_name(&item, "values", 0, 100);

    // Iterate array elements via index of a DIRECT field
    for (size_t i = 0; i < q.field_count(); ++i)
    {
        const reflect::field_meta* fm = q.field_ptr(i);
        if (fm != nullptr && fm->array_rank > 0)
        {
            q.for_each_array_element(&item, i, [](void* elem, uint32_t idx, int /*type_id*/)
            {
                int* v = static_cast<int*>(elem);
                *v += int(idx); // elements can be modified in place
            });
        }
    }

    // 5. Index enumeration covers DIRECT fields only; out-of-range never aborts
    std::printf("direct field_count=%zu (base id not included)\n", q.field_count());
    for (size_t i = 0; i < q.field_count(); ++i)
    {
        const reflect::field_meta* fm = q.field_ptr(i); // pointer API: nullptr on OOB, no error reported
        if (fm != nullptr)
        {
            std::printf("  [%zu] %s tid=%d array_rank=%u\n", i, fm->name, fm->type_id, unsigned(fm->array_rank));
        }
    }

    const reflect::field_meta* miss = q.field_by_name("no_such_field");
    std::printf("missing field ptr is null: %d\n", int(miss == nullptr)); // pure query: nullptr, no report
    return 0;
}
```

## Key points

- **Registration returns `operating_message`**: never `void`, never `abort`. Call `m.add_type<T>()` (or `add_aggregate_type<T>()`) before `m.add_field<T>` / `add_fields<T>` — `add_field` returns `om_err_reflect_type_not_found` if `T` is not registered yet. Re-registering an existing direct field name returns `om_err_reflect_duplicate` and leaves the old field intact.
- **`add_aggregate_type` vs explicit fields**: auto-expansion names members `field_0`, `field_1`, ... and is bounded by `REFLECT_MAX_FIELDS` (default `256`, configurable to any integer in `1..1024`). Explicit `add_field` / `add_fields` use your names and are not bounded by `REFLECT_MAX_FIELDS` (bounded only by available memory).
- **By-name lookup includes bases; index enumeration does not**:
  - `field_by_name`, `try_get_by_name`, `get_by_name`, `get_ptr`, and `array_*_by_name` walk registered bases (via `add_base`, `add_base_with_offset`, or `add_base_with_adjuster`) and compute the correct subobject address even under multiple or virtual inheritance. Derived names shadow base names. Upward recursion is bounded by `LCF_REFLECT_MAX_INHERITANCE_DEPTH` (default `128`).
  - `field_count()`, `field_ptr(i)`, `field(i)`, `get<R>(obj, i)`, and `m.get_fields<T>()` reflect **direct fields only**.
- **Three failure styles — pick deliberately**:
  1. Soft-failure pointer/bool APIs (`try_get_by_name`, `try_array_get*`, `try_array_set*`, `field_ptr`, `get_ptr`, `field_by_name`): return `nullptr` / `false` / `void` on failure and **do not report errors** through the global hook.
  2. Reference-returning APIs (`get<R>`, `get_by_name<R>`, `array_get*`): on failure report via unified `report_error` (`om_err_reflect_field_not_found`, `om_err_type_mismatch`, `om_err_out_of_range`, ...) and return a static default-constructed fallback reference — **never abort**. `R` must be default-constructible (use `try_*` for non-default-constructible types).
  3. `array_set` / `array_set_by_name` return **`void`**: failure reports `om_err_out_of_range` without writing. Use `try_array_set*` (`bool`) when you need a success flag.
- **About `field_meta::offset`**: for a direct field it is relative to the owning type; for a **base-class** field obtained via `field_by_name`, it is relative to that base subobject. Prefer `try_get_by_name` / `get_ptr` for instance addresses rather than adding a base field's `offset` to a derived pointer (which breaks under multiple inheritance).
