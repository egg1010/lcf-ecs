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

This example shows enum registration and name/value conversion, the runtime enum-array overload, `add_base` inheritance registration and upcasting, inherited member access, and how `freeze` / `unfreeze` reject writes to the registry while frozen.

## Complete example

```cpp
#include "reflection/manager.hpp"
#include <cstdio>
#include <vector>

enum class Color : int
{
    red = 1,
    green = 2,
    blue = 3
};

struct Shape
{
    int tag = 1;
    int area() const noexcept { return tag; }
};

struct Circle : Shape
{
    int radius = 5;
};

int main()
{
    reflect::manager m;

    // 1. Enum registration (initializer_list overload; returns operating_message, never aborts)
    operating_message e1 = m.add_enum<Color>("Color", {
        {Color::red, "red"},
        {Color::green, "green"},
        {Color::blue, "blue"}
    });
    std::printf("enum register ok=%d\n", int(e1.ok()));

    // Identical (value, name) re-registration is idempotent (incremental merge, ok()==1)
    operating_message e_same = m.add_enum<Color>("Color", { {Color::red, "red"} });
    std::printf("enum same ok=%d\n", int(e_same.ok()));

    // Same value with a different name (or same name with a different value) returns duplicate
    operating_message e_dup = m.add_enum<Color>("Color", { {Color::red, "scarlet"} });
    std::printf("enum conflict ok=%d code=%u\n", int(e_dup.ok()), e_dup.code());

    // Enum query view: pure queries never report errors
    reflect::enum_view ev = m.get_enum<Color>();
    if (ev.valid())
    {
        const char* name = ev.value_to_name(Color::green); // deduces E from argument
        Color col = Color::red;
        bool found = ev.name_to_value("blue", col); // writes col and returns true on hit; leaves col unchanged on miss
        std::printf("color green=%s, blue found=%d val=%d, count=%zu\n",
                    name ? name : "(null)", int(found), int(col), ev.value_count());

        Color untouched = Color::green;
        bool miss = ev.name_to_value("not_an_enum_item", untouched);
        std::printf("miss=%d untouched_is_green=%d\n", int(miss), int(untouched == Color::green));

        ev.for_each_value([](uint64_t v, const char* n) {
            std::printf("  value=%llu name=%s\n", static_cast<unsigned long long>(v), n ? n : "");
        });
    }

    // 2. Inheritance registration and named lookup: add_base<D, B>() requires D, B registered and public inheritance
    m.add_type<Shape>();
    m.add_field<Shape>("tag", &Shape::tag);
    m.add_method<&Shape::area>("area");

    m.add_type<Circle>();
    m.add_field<Circle>("radius", &Circle::radius);
    operating_message b_ok = m.add_base<Circle, Shape>(); // static_cast-based adjuster handles virtual bases too

    Circle c;
    reflect::query_view qc = m.get<Circle>();
    int* tag_ptr = qc.try_get_by_name<int>(&c, "tag"); // finds Shape::tag on base
    if (tag_ptr != nullptr) { *tag_ptr = 42; }

    int area2 = 0;
    qc.invoke_into<int>(area2, &c, "area"); // base-class methods are callable directly (recommended error-code API)

    // Inheritance relation view (bound to this manager's storage)
    reflect::inheritance_view iv = m.get_inheritance<Circle>();
    bool is_shape = iv.is_derived_from<Shape>();
    Shape* up = iv.upcast<Shape>(&c); // Base* overload (also void* upcast(void*, int) overload exists)
    std::printf("tag=%d area=%d is_derived=%d up=%p direct_bases=%zu\n",
                c.tag, area2, int(is_shape), static_cast<void*>(up), iv.base_count());
    (void)b_ok;

    // 3. Freeze & unfreeze: mutating APIs return om_err_reflect_frozen while frozen (never abort)
    m.freeze();
    operating_message frozen_add = m.add_field<Circle>("extra", &Circle::radius);
    std::printf("frozen=%d add_while_frozen_code=%u is_frozen_code=%d\n",
                int(m.frozen()), frozen_add.code(), int(frozen_add.code() == om_err_reflect_frozen));

    // Freeze only blocks writes; queries still work normally!
    int* still_reads = qc.try_get_by_name<int>(&c, "radius");
    std::printf("read while frozen ok=%d\n", int(still_reads != nullptr));

    m.unfreeze();
    std::printf("after unfreeze frozen=%d\n", int(m.frozen()));
    return 0;
}
```

## Key points

### 1. Enum registration and the runtime array overload

- Three public overloads on `manager`:
  - `m.add_enum<E>(const char* name, std::initializer_list<std::pair<E, const char*>> items)`
  - `m.add_enum<E>(const char* name, const std::pair<E, const char*>* items, size_t count)` — pass `.data()` and `.size()` from a `std::vector` or array built at runtime:
  - `m.add_enum<E>(const char* name, std::span<const std::pair<E, const char*>> items)` — non-owning `std::span` view overload:
    ```cpp
#include "reflection/manager.hpp"
#include <cstdio>
#include <span>
#include <vector>

enum class Color : int { red = 1, green = 2, blue = 3, alpha = 4 };

int main()
{
    reflect::manager m;
    std::vector<std::pair<Color, const char*>> items = {
        {Color::red, "red"}, {Color::green, "green"}
    };
    // 运行时数组 / vector 指针+数量重载，或 std::span 重载
    operating_message om = m.add_enum<Color>("ColorRuntime", items.data(), items.size());
    std::pair<Color, const char*> more[] = { {Color::blue, "blue"}, {Color::alpha, "alpha"} };
    om += m.add_enum<Color>("ColorRuntime", std::span<const std::pair<Color, const char*>>(more));
    std::printf("ok=%d count=%zu\n", int(om.ok()), m.get_enum<Color>().value_count()); // ok=1 count=4
    return om.ok() ? 0 : 1;
}
    ```
- Validation rules:
  - Null/empty enum `name` or any null/empty enumerator `items[i].second` → `om_err_reflect_invalid_name`.
  - `items == nullptr` with `count > 0` → `om_err_invalid_argument`; `count == 0` is accepted (registers an enum with 0 entries).
  - **Re-calling `add_enum` merges incrementally**: pairs identical to existing `(value, name)` entries are skipped idempotently with success; only new `(value, name)` entries are appended (works after an initial empty `count == 0` registration too). To replace the whole enum, call `m.remove_enum<E>()` first.
  - **Conflict rejects the whole batch**: any same-value-different-name or same-name-different-value clash (against existing entries or within this batch) returns `om_err_reflect_duplicate` and changes nothing; a conflicting first batch registers no enum at all.
  - On out-of-memory midway, values added in the current call are rolled back to the prior size and a failed `operating_message` is returned. Identical `(value, name)` pairs within one batch are deduplicated to a single entry.
- Negative values of signed underlying types are stored via standard integer conversion to `uint64_t`; `value_to_name` and `name_to_value` apply the inverse conversion consistently.

### 2. Inheritance registration and visibility

| API | Constraints and behavior |
|-----|--------------------------|
| `m.add_base<D, B>()` | `static_assert(std::is_base_of_v<B, D>)`. Both `D` and `B` must already be registered (else `om_err_reflect_type_not_found`), and `D*` must be convertible to `B*` (public unambiguous inheritance — public virtual inheritance also qualifies; the internal `static_cast` lambda adjusts virtual base addresses correctly). Private/protected inheritance returns `om_err_unsupported_operation` (use `add_base_with_adjuster` instead). Duplicate base registration or an inheritance cycle returns a failed `operating_message` (cycles use `om_err_invalid_argument`) |
| `m.add_base_with_offset<D, B>(ptrdiff_t offset)` | Records a fixed byte offset for the base subobject (`D` and `B` must be registered, else `om_err_reflect_type_not_found`) |
| `m.add_base_with_adjuster<D, B>(void* (*adjust)(void*) noexcept)` | Custom pointer-adjusting function, suitable for private inheritance, special layouts, or cross-module adjustment. Field/method lookup through this base invokes `adjust` to compute the base subobject address |

- Remove a base edge with `m.remove_base<D, B>()` (also returns `operating_message`).
- **Inheritance visibility vs index enumeration**:
  - `field_by_name`, `try_get_by_name`, `get_by_name`, `get_ptr`, `method_by_name`, `find_overload`, and all method invocation helpers walk registered bases upward and adjust subobject addresses (correct for multiple and virtual inheritance). Derived names/methods shadow bases on name lookup.
  - `field_count()`, `method_count()`, `field(i)`, `method(i)`, `m.get_fields<T>()`, and `m.get_methods<T>()` cover **direct fields/methods only**. Use index iteration for serializing a type's own layout, and name lookup for inherited access.
- `inheritance_view` (`m.get_inheritance<T>()`, bound to this manager's storage):
  - `is_derived_from<Base>()` / `is_derived_from(int base_tid)` and `is_base_of<Base>()` / `is_base_of(int derived_tid)` are **reflexive**: a type compared with itself returns `true`. Pure queries never report errors.
  - `upcast<Base>(void* derived_obj)` returns `Base*` and `upcast(void* derived_obj, int base_type_id)` returns `void*`: adjusts the derived pointer to the base subobject (using `adjust_fn` when present); returns `nullptr` on null input or when the base is not found, and returns `derived_obj` itself when the target base id equals the type's own id.
  - `base_count()`, `derived_count()` (direct only), `base_type_id_at(idx)`, `derived_type_id_at(idx)` (`-1` out of range), `for_each_base(f)` (callback `f(int base_tid, ptrdiff_t offset)`), `for_each_derived(f)` (callback `f(int derived_tid)`).
  - Recursive traversal is bounded by `LCF_REFLECT_MAX_INHERITANCE_DEPTH` (default `128`).

### 3. Freeze semantics

- `m.freeze()`, `m.unfreeze()`, `m.frozen()` (`void freeze() noexcept`, `void unfreeze() noexcept`, `bool frozen() const noexcept`) toggle the frozen state of this manager's storage. `m.store().freeze()` / `m.store().unfreeze()` / `m.store().frozen()` operate on the same flag.
- While frozen, all registry-mutating public methods (`add_*`, `remove_*`, `rename_*`, `rebind_*`, `set_field_*`, ...) return `om_err_reflect_frozen` and report through the unified error channel — they never abort and leave metadata untouched.
- All query APIs (`get`, `find`, `field_by_name`, `method_by_name`, `enum_view`, ...) continue to work while frozen.
