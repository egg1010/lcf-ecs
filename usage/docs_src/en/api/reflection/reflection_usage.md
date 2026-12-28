---
id: reflection_usage
title: "reflection — API and usage"
band: api
group: reflection
group_title: "Reflection 反射"
group_title_en: "Reflection"
band_title: "库接口"
band_title_en: "Library API"
order: 0
icon:
header: "reflection/manager.hpp reflection/ops/views.hpp part/operating_message.hpp"
---
Namespace `reflect`. Provides type registration, field and method metadata queries, inheritance-aware lookup, method invocation, enum queries, helper views (attributes, compare, construct, convert, container, inheritance), and unified error reporting. Including `"reflection/manager.hpp"` brings in `manager`, `query_view`, `enum_view`, `field_view` / `method_view`, and all views.

## 1. Entry points and storage scope

| Entry point | Type / return | Description |
|-------------|---------------|-------------|
| `reflect::manager` | Class (`reflect::manager m;`) | High-level registration & query facade owning its own private `storage` (accessible via the manager). Separate `manager` instances do not share registrations |
| `reflect::global()` | `storage&` | Process-wide shared singleton `storage` (`include/reflection/core/storage.hpp`) |
| `reflect::try_get<T>()` / `reflect::try_get_by_name(name)` | `query_view` | **Query only `reflect::global()`** (`valid()` is `false` when absent). They do **not** look into a `manager` instance's private storage |

> Types registered on a `reflect::manager m` must be queried with `m.get<T>()` (by type) or `m.find(name)` (by registered name). If you register directly on `reflect::global()` (`storage&`), use the global `reflect::try_get<T>()` or `query_view` / view factories. Likewise, `m.get_attributes<T>()` / `m.get_inheritance<T>()` bind to that manager's storage, whereas global free helpers like `reflect::get_attributes<T>()` read metadata from `global()` (note some view lookups fall back to `meta->owner_storage` for fields/conversions).

`manager` lookup helpers:

- `m.has<T>()` → `bool`; `m.type_count()` → `size_t` (registered type count in this store).
- `m.get<T>()` → `query_view` (**pure query** by `type_id`; returns `query_view` with `valid() == false` when unregistered — it does **not** auto-register types and reports no error).
- `m.find(const char* type_name)` → `query_view` (**pure query** by registered name; returns `valid() == false` view on miss, no error reported).
- `m.field<T>(name)` / `m.method<T>(name)` → `const field_meta*` / `const method_meta*` (include base members; metadata pointer only, no field address; `nullptr` on miss, null/empty name, or unregistered `T`, no error reported).
- Call helpers on `manager`: `m.invoke<R>(out, obj, name, args...)` and `m.invoke_void(obj, name, args...)` return `operating_message` (`obj` is a non-const `T&`); `m.try_invoke<R>(obj, name, args...)` is soft-failing (`obj` deduced as `T&`; `R = U&` yields `U*`).

## 2. Type registration and the exact "unlimited" boundary

| Registration kind | API | Count limit | Auto field names |
|-------------------|-----|-------------|------------------|
| Type skeleton only | `add_type<T>()`, `add_type_as<T>(name)` | Registers basic type info only; no field expansion | — |
| Aggregate auto-expansion | `add_aggregate_type<T>(name = nullptr)` | Bounded by **`REFLECT_MAX_FIELDS`** (default `256`, any integer `1..1024`) | Fixed as **`field_0`, `field_1`, ...** (**NOT C++ variable names**) |
| Explicit single field | `add_field<T>(name, &T::member)` / `add_field_raw<T>(...)` | **No fixed small cap**; bounded only by available memory | Name passed by caller |
| Explicit batch fields | `add_fields<T>(std::pair...)` / `add_fields<T>(tuple)` / `add_private_offsets<T>(...)` | **No fixed small cap**; bounded only by available memory | Names in the `pair` tuples |
| In-class tuple | `add_reflect_fields<T>()` | **No fixed small cap**; bounded only by available memory | Names in `reflect_fields()` tuple |
| Friend-access batch | `add_accessed_members<T>()` | **No fixed small cap**; bounded only by available memory | Names in `reflect_access<T>` lists |
| Method registration | `add_method<Fn>(name)` / `add_method(name, ptr)` / `add_methods(tuple)` / `add_static_method` / `add_virtual_method` | **No fixed cap on method count or overloads per name**; `arg_count` is `uint32_t` — **255-parameter limit removed**, 256+ parameters work | `name` (overloads coexist) |

### Aggregate auto-expansion boundaries and fallback

`add_aggregate_type<T>` relies on C++20 structured bindings, so automatic field expansion only runs when all of the following hold:

- `T` is an aggregate and default-constructible;
- Its non-static data member count is `<= REFLECT_MAX_FIELDS` (default `256`);
- It has **no bit-field and no raw C array member**;
- It has **no base class with data members** (empty data-less bases do not block aggregate expansion);
- It has **no reference member**.

When auto-expansion cannot proceed, `add_aggregate_type` **never causes a hard compile error** and never half-registers a type:

- **Field count > `REFLECT_MAX_FIELDS`**: returns **`om_err_reflect_limit`** and registers nothing (`m.has<T>()` is `false`, zero residue). Either raise `REFLECT_MAX_FIELDS` before including headers (`1..1024`, any integer, not just powers of two), or call `m.add_type<T>()` first and register fields explicitly with `add_field` / `add_fields` (explicit field count is not bounded by `REFLECT_MAX_FIELDS`).
- **Bit-field members, raw C array members, or a base class with data members** (or reference members that cannot bind to an address inside the object): returns **`om_err_reflect_aggregate_unsupported`**, also with zero type residue. Call `m.add_type<T>()` to register type basics (size, alignment, ctor/dtor hooks), then register fields manually:
  - Ordinary members including raw C arrays of any rank: `m.add_field<T>(name, &T::member)`;
  - Bit-fields or custom read/write members: `m.add_field_accessor<T>(name, field_type_id, read_fn, write_fn)` (see 3.1 below), or `add_field_raw` with a known offset.
- **Non-aggregate types or non-default-constructible aggregates**: same as `add_type<T>()` — registers basic type info only (`field_count == 0`) and returns `ok` (success).

The generated names `field_0`, `field_1`, ... do **not** match member variable names. Whenever code looks up fields by domain name (`field_by_name("hp")`), use explicit naming via `add_field` / `add_fields` / `reflect_fields`.

### Reserving field and method capacity (`reserve_fields` / `reserve_methods`)

Both interfaces have the signatures:

```cpp
template<typename T> operating_message reserve_fields(size_t count) noexcept;
template<typename T> operating_message reserve_methods(size_t count) noexcept;
```

Call them either on a `reflect::manager` (`m.reserve_fields<T>(count)` / `m.reserve_methods<T>(count)`) or by their same-named counterparts on `reflect::storage` (e.g. `m.store().reserve_fields<T>(count)` or `reflect::global().reserve_methods<T>(count)`; `m.store()` returns the `storage&` owned by that `manager`).

| Aspect | `reserve_fields<T>(count)` | `reserve_methods<T>(count)` |
|--------|----------------------------|-----------------------------|
| What is reserved | Reserves storage and index capacity for at least `count` fields of type `T` | Reserves storage and index capacity for at least `count` methods of type `T` |
| Meaning of `count` | Target total field capacity (NOT "add `count` more fields on top of existing capacity"). Existing larger capacity is never shrunk | Target total method capacity (each overload counts as one method); existing larger capacity is never shrunk |
| Effect on counts | **Does not change `field_count()`** and registers no fields; the range of `field(i)` iteration is unchanged | **Does not change `method_count()`** and registers no methods; the range of `method(i)` iteration is unchanged |
| When `T` is not registered yet | Ensures a type record for `T` exists (type skeleton with `field_count() == 0`; afterwards `m.has<T>()` is `true`), so subsequent `add_field<T>` calls that require a registered type work directly | Ensures a type record for `T` exists (`method_count() == 0`), so subsequent method registrations work directly |
| Subsequent registration | Registering up to the reserved number of fields avoids reallocations caused by insufficient capacity; reservation never adds fields by itself | Similarly reduces reallocations when registering methods afterwards; `count == 0` is valid (returns success and does not shrink capacity) |

Return values and failure boundaries (always check `om.ok()`):

| Result | Condition and boundary behavior |
|--------|---------------------------------|
| `ok() == true` (success) | Reservation succeeded (or existing capacity already satisfies `count`); stored field/method entries and counts are unchanged |
| `om_err_reflect_frozen` | The storage is frozen (via `m.freeze()` or `freeze()` on that `storage`); reported and returned, capacity unchanged. Unfreeze with the corresponding `unfreeze()` before reserving again |
| `om_err_out_of_memory` | Capacity memory allocation failed; reported and returned. Capacity reservation is best-effort allocation: failure does not remove already-registered fields/methods and does not change `field_count()`/`method_count()` to `count`. Capacity held before the call and any capacity successfully grown during this call is retained |
| `om_err_reflect_busy` | `T` has been marked retired by `m.retire_type<T>()` (`type_state::retired`); reported and returned |

Example:

```cpp
#include "reflection/manager.hpp"

struct Item { int a = 0; int b = 0; float c = 0.0f; };

int main()
{
    reflect::manager m;
    operating_message r1 = m.reserve_fields<Item>(8);         // reserve capacity for at least 8 fields
    operating_message r2 = m.store().reserve_methods<Item>(4); // reserve capacity for at least 4 methods via storage&
    if (!r1.ok() || !r2.ok()) { return 1; }

    // Counts are still 0 right after reservation, while the type record for Item exists
    if (m.get<Item>().field_count() != 0 || !m.has<Item>()) { return 2; }

    m.add_field<Item>("a", &Item::a);
    m.add_field<Item>("b", &Item::b);
    m.add_field<Item>("c", &Item::c);
    return m.get<Item>().field_count() == 3 ? 0 : 3;
}
```

## 3. Field registration, private members, and tuple batches

All registration methods return `operating_message` (**never `void`, never terminating the program**).

### Four ways to register private members

1. **In-class `static auto reflect_fields()` tuple + `m.add_reflect_fields<T>()`**:
   ```cpp
#include "reflection/manager.hpp"
#include <tuple>
#include <utility>

struct Point
{
    int x = 0;
private:
    int secret = 7;
public:
    static auto reflect_fields()
    {
        return std::tuple{
            std::pair<const char*, int Point::*>{"x", &Point::x},
            std::pair<const char*, int Point::*>{"secret", &Point::secret}
        };
    }
};

int main()
{
    reflect::manager m;
    m.add_type<Point>();
    if (!m.add_reflect_fields<Point>().ok()) { return 1; }
    return m.get<Point>().field_count() == 2 ? 0 : 2;
}
```
   If `T` has no callable `reflect_fields()`, returns `om_err_unsupported_operation`.
2. **`reflect_access<T>` + `m.add_accessed_members<T>()`**: declare `template<typename> friend struct ::reflect::reflect_access;` inside `T`, and specialize `template<> struct reflect::reflect_access<T>` outside the class with whichever static lists you need:
   - `static auto fields()` → tuple of `std::pair{ name, &T::field }`
   - `static auto methods()` → tuple of `std::pair{ name, &T::method }`
   - `static auto static_methods()` → tuple of `std::pair{ name, &T::static_fn }` (or free function pointer)

   `add_accessed_members<T>()` calls each list that exists (`has_access_fields` / `has_access_methods` / `has_access_static_methods`) and merges their results. If none of the three exists on `reflect_access<T>`, it returns `om_err_unsupported_operation`.
3. **Member or friend function registering directly**: inside a member or `friend` function of `T`, call `m.add_field<T>("secret", &T::secret)` and `m.add_method<&T::twice>("twice")`.
4. **Raw byte offset (low-level)**: `add_field_raw<T>(name, offset, type_id, size, trivially_copyable)` or `add_private_offsets<T>(descs, count)` (see [reflection — Metadata fields and capacity](reflection_meta.md)). Sets `field_flag_private` automatically, but is not type-checked like member pointers.

`add_fields<T>(tuple)` accepts a `std::tuple` of `std::pair{ "name", &T::field }` items and has no fixed item-count cap (bounded by memory). Batch calls register items one by one and merge their `operating_message` with `+=` (keeping the **first** failure status while continuing remaining items; already-registered items are **not** rolled back).

## 3.1 Any-rank arrays, accessor fields, and field lookup by name

### Any-rank arrays (no 4-dimension cap)

- `add_field<T>(name, &T::member)` registers raw C arrays of **any rank ≥ 1** (e.g. `int m[2][3][4][5][2]`) and `std::array<T, N>` as array fields.
- Runtime extents interface: `m.add_array_field<T>(name, offset, elem_type_id, extents, elem_stride = 0, tc = true)` (`extents` is `std::span<const size_t>` of any dimensionality; when `elem_stride == 0` it looks up registered element `size`, failing with `om_err_invalid_argument` if unknown; zero extent or product overflow returns `om_err_out_of_range`). Storage-level counterpart: `storage::register_array_field_span<T>`.

| API (`query_view`) | Return | Notes |
|--------------------|--------|-------|
| `is_array(i)` / `is_array_by_name(name)` | `bool` | `array_rank > 0` |
| `array_rank(i)` / `array_rank_by_name(name)` | `uint32_t` | Rank (`0` for non-array) |
| `array_total_elements(i)` / `array_total_elements_by_name(name)` | `size_t` | Product of extents (`0` for non-array) |
| `array_element_stride(i)` / `array_element_stride_by_name(name)` | `size_t` | Element byte stride |
| `array_extent(field_idx, dim)` / `array_extent_by_name(name, dim)` | `size_t` | Extent of 0-based dimension `dim` (`0` when `dim >= array_rank`; `fm.extent_at(dim)` has the same meaning) |
| `array_element_ptr(obj, field_idx, element_idx)` / `array_element_ptr_by_name` | `void*` / `const void*` | Flat element address (`element_idx` is `size_t`); `nullptr` out of range |
| `try_array_get<T>` / `try_array_set<T>` (+ `*_by_name`) | `T*` / `bool` | Soft failure, no error report (`array_get`/`array_set` report + fallback) |

### Accessor fields (bit-fields, reference members, computed properties)

```cpp
#include "reflection/manager.hpp"
#include <cstdio>

// read_fn(obj, dst_value): read field value from obj into dst_value (type field_type_id)
// write_fn(obj, src_value): write src_value into field on obj (pass nullptr for read-only accessor)
// 回调类型签名:
// using field_read_func  = void (*)(const void* obj, void* dst_value) noexcept;
// using field_write_func = void (*)(void* obj, const void* src_value) noexcept;

struct Meter
{
    unsigned raw = 20;
    unsigned level() const noexcept { return raw >> 2; }
    void set_level(unsigned v) noexcept { raw = v << 2; }
};

int main()
{
    reflect::manager m;
    m.add_type<Meter>();
    const int tid_u32 = type_id::get_type_id<unsigned>();
    m.add_field_accessor<Meter>("level", tid_u32,
        +[](const void* obj, void* dst) noexcept {
            *static_cast<unsigned*>(dst) = static_cast<const Meter*>(obj)->level();
        },
        +[](void* obj, const void* src) noexcept {
            static_cast<Meter*>(obj)->set_level(*static_cast<const unsigned*>(src));
        });

    Meter meter;
    unsigned lv = 0;
    operating_message r = m.get<Meter>().read_field<unsigned>(&meter, "level", lv); // lv == 5
    operating_message w = m.get<Meter>().write_field<unsigned>(&meter, "level", 12u); // raw -> 48
    std::printf("read_ok=%d lv=%u write_ok=%d raw=%u\n", int(r.ok()), lv, int(w.ok()), meter.raw);
    return (r.ok() && w.ok() && lv == 5 && meter.raw == 48) ? 0 : 1;
}
```

- Validation: null/empty `name` → `om_err_reflect_invalid_name`; `read_fn == nullptr` or `field_type_id <= 0` → `om_err_invalid_argument`. With `write_fn == nullptr` the field is read-only (`field_flag_const` set, `is_const()` true, `has_accessor()` true).
- Uniform value read/write methods on `query_view` (work for both normal and accessor fields):

| API (`query_view`) | Return | On failure |
|--------------------|--------|------------|
| `try_get_value(obj, field_idx_or_name, R& out)` | `bool` | Returns `false` without reporting; leaves `out` unchanged |
| `read_field(obj, field_idx_or_name, R& out)` | `operating_message` | Reports (`reflect_field_not_found` / `out_of_range` / `type_mismatch` / `null_pointer` etc.); leaves `out` unchanged |
| `try_set_value(obj, field_idx_or_name, const R& value)` | `bool` | Returns `false` (read-only or type mismatch) without reporting |
| `write_field(obj, field_idx_or_name, const R& value)` | `operating_message` | Reports (read-only field gives `om_err_unsupported_operation`); field unchanged |

> Accessor fields have no exposed raw address: `get_ptr` and the pointer `try_get_by_name` overloads return `nullptr` for `has_accessor()` fields. The `const void*` overload of `for_each_array_element` passes `const void*` to its callback (no `const_cast`).

### Looking up fields by name: `field_by_name`, `local_field_by_name`, and `find_field`

These `query_view` lookup methods take `const char* name`. Passing `name == nullptr`, an empty string `""`, or an invalid view (`valid() == false`) yields the empty result without reporting an error. They differ in **whether base-class fields are searched** and **whether they return a metadata pointer or an addressable result**:

| Method (`query_view`) | Return type | Search scope and returned value |
|-----------------------|-------------|---------------------------------|
| `local_field_by_name(name)` | `const field_meta*` | Searches **only fields directly declared on this type** (does not look into base classes). Returns the `field_meta*` or `nullptr` on a miss; does not give a field address |
| `field_by_name(name)` | `const field_meta*` | Searches **this type and its base classes** (this type first, then bases; a derived field with the same name shadows the base field). Returns `field_meta*` metadata only, not a field address; `nullptr` on a miss. `m.field<T>(name)` calls this |
| `find_field(name)` | `resolved_field` | Searches **this type and base classes** (same name visibility as `field_by_name`), returning a `resolved_field` value from which `rf.address(obj)` gives the field's address inside an object |
| `get_ptr(obj, field_name)` (plus a `const` overload) | `void*` / `const void*` | Finds by name (including base fields) and returns the field address directly; returns `nullptr` when `obj` is null, the field is not found, or the field is an accessor field (`has_accessor()`) |

Usage notes:

- **Metadata handle vs field address**: `local_field_by_name` and `field_by_name` return a `const field_meta*` handle — use it to inspect `name`, `type_id`, `is_const()`, `has_accessor()`, etc. To get the address of an ordinary field inside an object, use `get_ptr` or `find_field(name).address(obj)` (`address` already applies base-subobject adjustments needed by multiple/virtual inheritance).
- **Accessor fields (`meta->has_accessor() == true`)**: `field_by_name` and `local_field_by_name` still return their `field_meta*`, but accessor fields expose no raw memory address — `get_ptr(obj, name)`, the pointer `try_get_by_name` overloads, and `rf.address(obj)` all return `nullptr`. Read them with `read_field` / `try_get_value` and write them with `write_field` / `try_set_value`.
- **Lifetime of `resolved_field`**: `find_field` returns a `resolved_field` by value that you can pass around to resolve addresses on multiple objects of the same type while field metadata stays unchanged. After adding, removing, renaming, or rebinding fields (or changing bases) on the involved types, call `find_field` again to obtain a fresh `resolved_field`. The `meta` pointer itself follows the general metadata lifetime rule: appending fields does not move existing records, whereas removing or rebinding fields changes existing records.

Public members of `resolved_field` (declared in `reflection/base/meta.hpp`):

| `resolved_field` member | Type | Description |
|------------------------|------|-------------|
| `meta` | `const field_meta*` | Pointer to the field metadata record; `nullptr` when the field is not found (or `name` is invalid or the view is invalid). Non-null even when the hit is an accessor field |
| `merged_offset` | `ptrdiff_t` | Merged byte-offset component (relative to the adjusted base subobject address; with base-subobject adjustments it is **not** the total offset from `obj`'s start address). Not usable for address access on accessor fields; use `address(obj)` instead of adding `merged_offset` by hand |
| `valid()` / `explicit operator bool()` | `bool` | Whether a field was found (`meta != nullptr`); `if (rf.valid())` and `if (rf)` are equivalent |
| `address(obj)` | `void*` when given `void*`; `const void*` when given `const void*` | Given the object's start address (an object of the `query_view`'s type), returns the field address inside that object (with base-subobject adjustment). Returns `nullptr` when `!rf.valid()` (`meta == nullptr`), `obj == nullptr`, or the field is an accessor field (`meta->has_accessor()`) |

Example (`base_x` lives on base class `Base` and is addressed with `find_field`):

```cpp
#include "reflection/manager.hpp"

struct Base { int base_x = 1; };
struct Derived : Base { int own_y = 2; };

int main()
{
    reflect::manager m;
    m.add_type<Base>();
    m.add_field<Base>("base_x", &Base::base_x);
    m.add_type<Derived>();
    m.add_base<Derived, Base>();
    m.add_field<Derived>("own_y", &Derived::own_y);

    reflect::query_view q = m.get<Derived>();
    Derived obj;

    // local_field_by_name checks direct fields only; field_by_name includes bases
    const reflect::field_meta* local_own = q.local_field_by_name("own_y");
    const reflect::field_meta* local_base = q.local_field_by_name("base_x"); // nullptr: base_x comes from Base
    const reflect::field_meta* base_meta = q.field_by_name("base_x");        // non-null: field_by_name includes bases

    auto rf = q.find_field("base_x");
    if (rf.valid())
    {
        if (auto* p = static_cast<int*>(rf.address(&obj)); p != nullptr)
        {
            *p = 42;
        }
    }

    return (local_own != nullptr && local_base == nullptr && base_meta != nullptr
            && obj.base_x == 42) ? 0 : 1;
}
```

## 4. Methods: full cv/ref/noexcept qualifiers and reference returns

Member function pointers support **every combination** of cv (`none`, `const`, `volatile`, `const volatile`), ref-qualifier (`none`, `&`, `&&`), and `noexcept`.

`method_meta` public flags: `is_static`, `is_const`, `is_volatile`, `is_noexcept`, `ref_qual` (`0` none / `1` `&` / `2` `&&`), `return_kind` (`method_return_void` / `method_return_value` / `method_return_ref`), `return_is_const`, `arg_count` (`uint32_t`), `arg_type_ids`. See [reflection — Metadata fields and capacity](reflection_meta.md).

### Reference returns return pointers in `try_invoke`

`R = T&` and `R = const T&` methods register and invoke normally (no longer rejected by `static_assert`):

| Call API | With `R = T&` | With `R = const T&` | On failure |
|----------|---------------|----------------------|------------|
| `q.try_invoke<R>(obj, name, args...)` | `T*` | `const T*` | Returns `nullptr` without reporting an error |
| `q.invoke<R>(obj, name, args...)` | `T&` | `const T&` | Reports an error and returns a **static default-constructed `T` fallback reference** (`T` must be default-constructible; use `try_invoke` for non-default-constructible types) |
| `q.invoke_into(out, obj, name, args...)` | `out` has type `T` (value) | `out` has type `T` (value) | Copies the referenced value into `out` (`R` cannot be a reference type; `static_assert` enforces this) |

### Overload matching rules (read carefully)

`try_invoke` / `invoke` / `invoke_into` and other name-based call interfaces match overloads by **exact argument type** (after removing cv-qualifiers and references) and parameter count, with **overloads ordered by registration order** (earlier registered compatible overloads win). Matching checks **name + parameter count + canonical parameter type ids (cv/ref stripped) + return compatibility**:

- **No implicit numeric conversions**: an `int` argument does not match a `double` parameter.
- **Array arguments (including string literals)** keep array types after canonicalization and do **not** match `const char*` / pointer parameters. Store the literal in a `const char* s = "...";` variable and pass `s`.
- If two overloads share the same name and the exact same parameter list and differ only in cv/ref/noexcept (or return type), overloads likewise match in **registration order** on the first compatible overload — resolution does **not** filter by the object's const/ref category. Give differently-qualified overloads distinct registered names to avoid ambiguity.
- `&&`-qualified methods are invoked internally via `std::move(*self)` (right-value semantics, may consume state). Prefer `&` or unqualified versions when you do not want to move from the object.
- `invoke_void` / `invoke_void_call` (and `R = void` calls) only match `void`-returning methods (`return_kind == method_return_void`), never methods returning a value.

## 5. Method registration APIs (all return `operating_message`)

| Form | Notes |
|------|-------|
| `m.add_method<&T::fn>("name")` | Compile-time member function pointer (`template<auto Fn>`, preferred; cv/ref/noexcept auto-detected) |
| `m.add_method("name", ptr)` / `m.add_methods(tuple)` | Runtime member function pointer variable (**name first, pointer second**) or tuple batch of `(name, ptr)` |
| `m.add_static_method<C, &C::sfn>("name")` / `m.add_static_method<C>("name", fn_ptr)` / `m.add_static_methods<C>(tuple)` | Static member or free function on `C` (`is_static = true`; pass `nullptr` for `obj` when invoking). The single-value overload is `template<typename C, auto Fn>`, so pass `&C::sfn` as the second template argument, not `&C::sfn` alone |
| `m.add_virtual_method<&T::fn>("name", vtable_offset)` | Takes both arguments (`name` and `int vtable_offset` byte offset); stored in `method_meta::vtable_offset` and inspectable via `virtual_dispatch_view` |
| `m.add_method<T>("name", lambda_or_functor)` | Registers a lambda / functor as a member-style (or static-style) method on `T` (see below) |

### Lambda / functor methods (`add_method<T>(name, fn)`)

- When the lambda's first parameter is `T&`, `const T&`, or `T*`, it behaves as a **member-style method** (non-null `obj` required, base-subobject adjustment applies). Otherwise (e.g. first parameter is not `T`, or parameter list empty) it becomes a **static-style method** attached to `T` (`mm.is_static == true`; pass `nullptr` for `obj`).
- Stored inline by value in `method_meta` (`fn_storage_size` = `32` bytes): must be a class type, **trivially copyable**, size `<= 32` bytes, and have a non-overloaded non-template `operator()`. Otherwise returns `om_err_unsupported_operation` without a compile error.
- Duplicate detection: same name + identical lambda object bytes on the same type returns `om_err_reflect_duplicate`. Return types support `void`, values, and `T&`/`const T&` references (with `return_is_const` enforced).

Invalid names (null or `""`) return `om_err_reflect_invalid_name`. Duplicate detection on compile-time `add_method<Fn>(name)` / `add_static_method<C, Fn>(name)`: registering the **exact same function pointer under the same name** on that type returns `om_err_reflect_duplicate` (matched by pointer bytes). Same name with different parameter signatures (overloads) coexists freely; the same function pointer under a different name also coexists. On `manager`, `add_field<T>` requires `T` to be registered first (else `om_err_reflect_type_not_found`). Always branch on `om.ok()`.

### Method lookup and overload selection: `method_by_name` and `find_overload`

- `q.method_by_name(const char* name)` / `m.method<T>(name)` → `const method_meta*`: **lookup by name** (searches this type first, then bases). When multiple overloads share the same name, it **returns the first registered method with that name**, without picking an overload by argument types. Returns `nullptr` on a miss, null/empty `name`, or an invalid view, and **does not report an error**.
- `q.find_overload(const char* name, const int* given_ids, size_t n_args)` → `const method_meta*`: matches an overload given a list of parameter `type_id`s (elements are `type_id` values after removing cv and references). Returns `nullptr` if no overload matches.
- `q.try_invoke<R>(obj, name, args...)` / `q.invoke<R>(obj, name, args...)` / `q.invoke_into(out, obj, name, args...)`: match overloads by **exact argument types** (after removing cv and references) and argument count, with **registration order semantics among overloads** (overloads with the same name and identical parameter lists resolve to the first registered match).

### Invoking via an already-obtained `const method_meta*` (skipping per-call name/overload matching)

Once you have obtained a concrete `const method_meta*` handle through `method_by_name` or iteration (`method_ptr(i)` / `method(i)` / `method_view`), you can invoke that record directly with the interfaces below and **skip name lookup and overload matching on every call** (the arguments must match that record's signature — see the notes below). Even when the record belongs to a base class, the interface adjusts the passed object's address to the declaring subobject.

| Interface (`q` is `query_view`, `m` is `manager`) | Return value and behavior |
|------|---------------------------|
| `q.invoke_method_into<R>(R& out, void* obj, const method_meta* m_ptr, Args&&... args)` / `m.invoke_method(R& out, T& obj, const method_meta* m_ptr, Args&&... args)` (templates are `noexcept`) | Returns `operating_message`. Writes a value return into `out`; for a reference return, copies the referenced value into `out`. `R` must be a non-reference value type (neither a reference type nor `void`, enforced by `static_assert`). On failure it reports and returns: `m_ptr == nullptr` → `om_err_reflect_method_not_found`; null `obj`/`obj_ptr` for a non-static method → `om_err_null_pointer`; incompatible `R` for the record's return type, or failure to adjust to the declaring subobject → `om_err_type_mismatch`. **Failure does not modify `out`** |
| `q.invoke_method_void(void* obj, const method_meta* m_ptr, Args&&... args)` / `m.invoke_method_void(T& obj, const method_meta* m_ptr, Args&&... args)` | Returns `operating_message` (`noexcept`). Invokes the method and discards its return value (works for both `void`-returning and value-returning records). Failure reports and returns: `m_ptr == nullptr` → `om_err_reflect_method_not_found`; null `obj`/`obj_ptr` for a non-static method → `om_err_null_pointer`; subobject address adjustment failure → `om_err_type_mismatch` |
| `q.try_invoke_method<R = void>(void* obj, const method_meta* m_ptr, Args&&... args)` / `m.try_invoke_method<R = void>(T& obj, const method_meta* m_ptr, Args&&... args)` | Soft failure, **no error report**, `noexcept`. Return forms match `try_invoke<R>`: default `R = void` returns `bool` (`true` on successful execution); `R = T&` returns `T*`; `R = const T&` returns `const T*`; other non-reference value `R` returns `std::optional<R>`. Returns the failure value when `m_ptr` is `nullptr`, the object is null for a non-static method, the object does not belong to the declaring type's inheritance chain, or `R` is incompatible with the return type |

Notes:

- **Arguments must match the record**: invoking by `const method_meta*` **does not match overloads by argument types and does not check argument count or types**. The caller must ensure `args...` match the record's `arg_count` and parameter types (corresponding after removing cv and references — e.g. pass a `const char*` variable, not a string-literal array, to a `const char*` parameter).
- **Object argument form**: pass the `obj` pointer of `q.invoke_method_into` / `q.invoke_method_void` / `q.try_invoke_method` as a pointer to **an object of the query view's type `T`** (base-class declaring types are adjusted automatically); `manager` interfaces such as `m.invoke_method` take `obj` as a `T&` lvalue reference (they pass `&obj` internally). For a static method record (`m_ptr->is_static == true`) the `obj` pointer argument may be `nullptr`.
- **Record handle lifetime**: a `const method_meta*` stays valid as long as that record is not removed; after operations such as `remove_method` that remove records, later records shift indices, so re-obtain `m_ptr`.
- **Const protection for reference returns**: `try_invoke_method` enforces the same const protection as `try_invoke` — when `method_meta` points to a `const T&` return, `R = const T&` yields a pointer and `R = T&` yields `nullptr`.

Example (fetch `method_by_name` once, then call the handle repeatedly):

```cpp
#include "reflection/manager.hpp"

struct Calc
{
    int factor = 3;
    int apply(int v) const { return v * factor; }
};

int main()
{
    reflect::manager m;
    m.add_type<Calc>();
    m.add_method<&Calc::apply>("apply");

    Calc calc;
    const reflect::method_meta* m_ptr = m.get<Calc>().method_by_name("apply");
    if (m_ptr == nullptr) { return 1; }

    int out = 0;
    operating_message om1 = m.get<Calc>().invoke_method_into(out, &calc, m_ptr, 5); // out == 15
    operating_message om2 = m.invoke_method(out, calc, m_ptr, 7);                  // out == 21
    return (om1.ok() && om2.ok() && out == 21) ? 0 : 2;
}
```

## 6. Enums and enums' runtime array overload

`add_enum` three overloads on `manager` (all return `operating_message`):

- `m.add_enum<E>(const char* name, std::initializer_list<std::pair<E, const char*>> items)`
- `m.add_enum<E>(const char* name, const std::pair<E, const char*>* items, size_t count)` — works directly with runtime arrays or `std::vector` `.data()` + `.size()`.
- `m.add_enum<E>(const char* name, std::span<const std::pair<E, const char*>> items)` — non-owning view batch input.

Rules (**incremental merge + batch-atomic conflict rejection**):

- Empty enum or enumerator name → `om_err_reflect_invalid_name` (validated for all items before writing anything); `items == nullptr && count > 0` → `om_err_invalid_argument`.
- First registration of `E` creates the enum and inserts items. Calling `add_enum` again for an already-registered `E` **merges incrementally**:
  - Identical `(value, name)` pairs already present (or repeated identically within the same batch) are skipped idempotently without changing `value_count()`.
  - Any **same value with a different name** or **same name with a different value** (against existing entries or within this batch) rejects the **entire batch** with `om_err_reflect_duplicate` and leaves existing entries untouched; a conflicting first batch writes nothing (`find_enum` returns nothing for that enum).
  - Out-of-memory mid-way rolls back all entries added by this call to the pre-call size. `count == 0` (with `items == nullptr` allowed) is accepted and establishes an empty enum ready for later incremental fill.
- To replace the whole enum definition, call `m.remove_enum<E>()` first, then `add_enum`. Full example in [Reflection Example 3](qs_ref_enum.md).

`m.get_enum<E>()` returns `enum_view` (for lookup by enum name use the manager storage-level methods) (`valid()`, `value_to_name`, `name_to_value`, `for_each_value`, `value_count` — all pure queries, never report errors).

## 7. Inheritance, visibility, and name lookup

- `m.add_base<D, B>()`: `D` and `B` must be registered (else `om_err_reflect_type_not_found`), and `D*` must be implicitly convertible to `B*` (public inheritance, including public virtual inheritance). Private/protected inheritance: use `m.add_base_with_adjuster<D, B>(void* (*adjust)(void*) noexcept)`. Fixed-offset layouts: `m.add_base_with_offset<D, B>(ptrdiff_t offset)`. Remove with `m.remove_base<D, B>()`.
- Inheritance cycles return a failed `operating_message` (`om_err_invalid_argument`) without creating a cycle.
- **Name-based lookup includes registered bases (searches this type first, then walks registered bases upward)**:
  - `field_by_name` / `find_field` / `try_get_by_name` / `get_by_name` / `get_ptr`: derived fields shadow base fields of the same name; addresses are adjusted through the inheritance chain (works with multiple and virtual inheritance via `adjust_fn`). (Exception: `local_field_by_name` searches only this type's direct fields, not bases.)
  - `method_by_name` / `find_overload` / `try_invoke` / `invoke` / `invoke_into`: search methods and overloads up the base chain and call with the adjusted base subobject pointer (`method_by_name` returns the first registered method with that name; `try_invoke` / `invoke` match overloads by exact argument types in registration order).
  - `attribute_view` **by-field-name overloads** (`has_attr(name, key)`, `get_attr(name, key)`, `get_attr_as<V>(name, key)`) also find base-class fields.
  - Upward recursion depth is bounded by `LCF_REFLECT_MAX_INHERITANCE_DEPTH` (default `128`).
- **Index-based iteration excludes bases**: `field_count()`, `method_count()`, `field(i)`, `method(i)`, `field_ptr(i)`, `method_ptr(i)`, `field_view` (`m.get_fields<T>()`), `method_view` (`m.get_methods<T>()`), `try_get_at`/`get`, `compare_view`, and `hash_view` cover **direct fields/methods of this type only** (each overload counts as one entry in `method_count`). For serializing a class's own layout, index iteration gives clean non-duplicated output.
- `field_meta::offset` on a field record belonging to a base class is relative to that **base subobject**. Adding it to a `D*` cast to `char*` can be wrong under multiple/virtual inheritance — use `get_ptr` / `try_get_by_name` / `get_by_name` to get the properly adjusted field address.

## 8. Rename, remove, rebind, retire / purge

All return `operating_message` and never abort:

- Fields: `m.remove_field<T>(name)`, `m.rename_field<T>(old_name, new_name)`, `m.rebind_field<T>(name, new_member_ptr)` (rebinds field `name` to another data member's offset; array members return `om_err_unsupported_operation`).
- Type rename: `m.rename_type<T>(new_name)`.
- Method removal (two forms): `m.remove_method<&T::fn>("name")` (non-type template parameter is the member function pointer) or `m.remove_method("name", member_fn_ptr)`; static methods: `m.remove_static_method<C, &C::sfn>("name")`. Only the matching overload is affected.
- Method rename (two forms): `m.rename_method<&T::fn>(old_name, new_name)` or `m.rename_method(old_name, new_name, member_fn_ptr)` (**order: old name, new name, function pointer**). The template parameter on `manager` is `auto Fn`, not a type name — do not write `m.rename_method<T>`.
- Enums & bases: `m.remove_enum<E>()`, `m.remove_base<D, B>()`.
- Construct hooks & conversions: `m.set_construct_destruct<T>(create_fn, destroy_fn)` sets `construct_view` construction/destruction entries (`construct_func`/`destruct_func`); `m.add_convert<From, To>()` (`is_convertible || is_constructible`; on `manager` requires `From` already registered, while `storage` auto-ensures slots), function-pointer overloads `m.add_convert<From, To>(void (*fn)(const void*, void*) noexcept)` and `m.add_convert<From, To>(void (*fn)(const From&, To*) noexcept)`, and `m.add_convert<From, To, Fn>()` (`template<auto Fn>` compile-time callable, supporting either `(const From&) -> To` or `(const From&, To*)` form). Only one converter per `(From, To)` target type is allowed: registering a second converter for an already-registered `target_type_id` returns `om_err_reflect_duplicate`.
- Type lifecycle: `m.retire_type<T>()` (sets `type_meta::state = type_state::retired` so name lookups skip it) and `m.purge_type<T>()` (removes type metadata). Returns `om_err_reflect_busy` when the type is still referenced/busy.

Renames and removals immediately take effect for subsequent name lookups (no extra bookkeeping calls are needed). Typical failures: target name already used → `om_err_reflect_duplicate`; invalid name → `om_err_reflect_invalid_name`; missing type/field/method → `om_err_reflect_type_not_found` / `om_err_reflect_field_not_found` / `om_err_reflect_method_not_found`.

## 9. Field attributes and flags

- `m.set_field_attr<T>(field_name, attr_key, value)` → `operating_message` (direct fields only; missing field returns `om_err_reflect_field_not_found`).
- `m.set_field_flags<T>(field_name, flags)` → `operating_message` (`flags` is `uint8_t` and **overwrites the whole `flags` byte** — include `field_flag_const` etc. in the value if you want to keep them).
- `attribute_view` (`m.get_attributes<T>()` / `reflect::get_attributes(q)`):
  - `has_attr(field_name, key)`, `get_attr(field_name, key)`, `get_attr_as<V>(field_name, key)`: by-name overloads find base-class fields too.
  - `has_attr(field_idx, key)`, `get_attr(field_idx, key)`, `get_attr_as<V>(field_idx, key)`, `for_each_attr(field_idx, f)`: index overloads cover direct fields only.
  - Missing field/key: `has_attr` returns `false`, `get_attr` / `get_attr_as` return `nullptr`, `for_each_attr` does nothing — none report errors. Callback signature: `f(uint64_t key_hash, void_any& value)`.

## 10. Failure handling: error codes and fallback values, never terminating the program

Every former terminating the program/trap path in reflection (out-of-range access, type mismatch, failed invocation, missing field operation tables, bad registration) now reports or returns an error and produces a safe fallback value or failure flag. There are three behavior categories:

### A. Pure queries & soft pointer APIs: return empty/null/false, no error reported

- `field_ptr(i)` / `method_ptr(i)` (`nullptr` out of range), `field_by_name(name)` / `local_field_by_name(name)` / `method_by_name(name)` / `find_overload(name, ids, n)` (`nullptr` on miss, null/empty name, or invalid view).
- `find_field(name)` (returns a `resolved_field` with `valid() == false` / `meta == nullptr` on miss, null/empty name, or invalid view; for an accessor field `valid() == true` but `address(obj)` returns `nullptr`).
- `find<T>()` / `find(name)` (`query_view` with `valid() == false`).
- `try_get_at<R>` / `try_get_by_name<R>` / `get_ptr` (`nullptr` on failure).
- `try_array_get` / `try_array_get_by_name` / `array_element_ptr` / `array_element_ptr_by_name` (`nullptr` on failure).
- `try_array_set` / `try_array_set_by_name` (`false` on failure).
- `try_invoke<R>` (soft failure, **does not report**: `bool` `false` for `R = void`, `nullptr` for `R = T&`/`const T&`, empty `std::optional<R>` for value `R`).
- All `enum_view`, `inheritance_view`, `attribute_view`, `virtual_dispatch_view` queries; `convert_view` `can_convert_to` / `convert_to` (`convert_to` returns `false` or `std::nullopt` on failure).

### B. Fixed reference/value return APIs: report error + return static fallback (no abort)

| API | Typical error code reported | Fallback |
|-----|-----------------------------|----------|
| `query_view::field(i)` / `field_view[i]` / `method(i)` / `method_view[i]` | `om_err_out_of_range` | Reference to a static default `field_meta{}` / `method_meta{}` (`name == nullptr`, etc.) |
| `query_view::get<R>` | `om_err_type_mismatch` | Static default-constructed `R` reference (`R` must be default-constructible) |
| `query_view::get_by_name<R>` | `om_err_reflect_field_not_found` | Static default-constructed `R` reference |
| `array_get<T>` / `array_get_by_name<T>` | `om_err_out_of_range` | Static default-constructed `T` reference |
| `array_set` / `array_set_by_name` | `om_err_out_of_range` | Returns `void`, writes **nothing** |
| `query_view::invoke<R>` | `om_err_reflect_method_not_found` / `om_err_null_pointer` (and `om_err_reflect_type_not_found` / `om_err_reflect_invalid_name` for bad view/name) | `void` for `R = void` (delegates to `invoke_void_call`); value `R` returns `R{}`; reference `R` returns a reference to a static default-constructed `bare_t` (cv-stripped `T`, must be default-constructible) |
| `query_view::invoke_into(out, obj, name, args...)` / `invoke_void_call(obj, name, args...)` | Invalid view `om_err_reflect_type_not_found`, null `call_name` `om_err_reflect_invalid_name`, no matching overload `om_err_reflect_method_not_found`, null object on non-static `om_err_null_pointer`, or return-kind mismatch / non-assignable (see returned `operating_message`) | Returns a failed `operating_message`; `out` is **left unchanged** on failure |

> `invoke<R>` fallback details: non-reference `R` returns a value `R{}` (must be default-constructible); reference `R` (`T&`/`const T&`) returns a reference to a static default-constructed `bare_t` (cv-stripped `T`) object (`bare_t` must be default-constructible). `try_invoke` never uses fallbacks (`nullptr`/`std::nullopt`/`false`). Static fallback objects may be shared across calls — test success via `try_*` return values or `om.ok()` on `invoke_into`/`invoke_void_call`, never by inspecting fallback object state.

### C. Registration/mutation APIs: return `operating_message`

All registration and mutation interfaces — `add_*`, `remove_*`, `rename_*`, `rebind_*`, `set_field_*`, `add_enum`, `reserve_fields`, `reserve_methods`, etc. — return `operating_message`:

```cpp
#include "reflection/manager.hpp"

struct Resource
{
    int& slot() & noexcept { return id; }
    const int& slot() const & { return id; }
    int value() const volatile noexcept { return id; }
    int take() && { return id; }
    int id = 1;
};

int main()
{
    reflect::manager m;
    m.add_type<Resource>();
    m.add_method<static_cast<int&(Resource::*)() & noexcept>(&Resource::slot)>("slot_lvalue_ref");
    m.add_method<static_cast<const int&(Resource::*)() const &>(&Resource::slot)>("slot_const_lvalue_ref");
    m.add_method<&Resource::value>("value_cv_noexcept");
    m.add_method<&Resource::take>("take_rvalue_ref");
    Resource r;
    int* p1 = m.get<Resource>().try_invoke<int&>(&r, "slot_lvalue_ref");
    const int* p2 = m.get<Resource>().try_invoke<const int&>(&r, "slot_const_lvalue_ref");
    auto v = m.get<Resource>().try_invoke<int>(&r, "value_cv_noexcept");
    return (p1 != nullptr && p2 != nullptr && v.value_or(0) == 1) ? 0 : 1;
}
```

Mutation failure paths report through the unified error channel (updating `last_om_error()` and notifying configured hooks/listeners where applicable) and return a failed `operating_message`. Batch registration APIs merge per-item results with `+=`, so they retain the first failure code even when later items succeed, and do not roll back earlier items. Always branch on `om.ok()` rather than relying solely on hooks.

### Common error codes in reflection

| Code | Typical reflection cause |
|------|--------------------------|
| `om_err_reflect_type_not_found` | Calling `add_field`/`add_base` etc. on an unregistered type |
| `om_err_reflect_field_not_found` | `remove_field` / `rename_field` / `set_field_attr` / `get_by_name` on a missing field |
| `om_err_reflect_method_not_found` | `remove_method` / `rename_method` with no matching signature, or `invoke` finding no overload |
| `om_err_reflect_enum_not_found` | `remove_enum` on an unregistered enum |
| `om_err_reflect_duplicate` | Duplicate field name, type-name clash, re-registering an existing enum/base, or rename target already taken |
| `om_err_reflect_frozen` | Calling any registry-mutating API after `freeze()`, or calling `reserve_fields` / `reserve_methods` |
| `om_err_reflect_busy` | Retiring/purging/modifying a type that is still referenced or busy, or calling `reserve_fields` / `reserve_methods` on a retired type |
| `om_err_reflect_limit` | `add_aggregate_type` aggregate field count exceeds `REFLECT_MAX_FIELDS` auto-expansion probe limit (never used for explicit field/method counts or parameter counts) |
| `om_err_reflect_invalid_name` | Null or empty name string |
| `om_err_reflect_aggregate_unsupported` | Returned by `add_aggregate_type` for bit-fields, raw C array members, or data-member bases (or unbindable member address); **registers nothing (zero residue)** |
| `om_err_invalid_argument` | Offset above `PTRDIFF_MAX`, `type_id` / `field_type_id <= 0`, inheritance cycle, `items == nullptr` with `count > 0`, or null accessor `read_fn` |
| `om_err_unsupported_operation` | `add_reflect_fields` without `reflect_fields()`, `add_accessed_members` with an empty `reflect_access<T>`, `compare_view`/`hash_view` hitting a non-trivial field without an operation table, or non-assignable `invoke_into` target |
| `om_err_out_of_memory` | Allocation failure while growing metadata, parameter tables, or indexes, or while allocating capacity in `reserve_fields` / `reserve_methods` |
| `om_err_type_mismatch` / `om_err_out_of_range` / `om_err_null_pointer` | Runtime type mismatch, index out of range, null object/result pointer |

## 11. Helper views quick reference (non-aborting)

Views obtained via `m.get_xxx<T>()` use this manager's metadata; `reflect::get_xxx<T>()` template factories read `global()` metadata (pass an existing `const query_view&` to overloads like `reflect::get_construct(q)` to bind a specific view). `compare_view`, `hash_view`, and index-based `attribute_view` traverse **direct fields only** (expanding array elements).

| View / factory | Main public methods | Semantics & failure fallback |
|----------------|---------------------|------------------------------|
| `compare_view`: `m.get_compare<T>()` | `bool equal(const void* a, const void* b)`, `void clone(const void* src, void* dst)`, `void copy_assign(const void* src, void* dst)`, `void destroy_fields(void* obj)` | Uses per-field operation tables (`equal_fn`, `copy_construct_fn`, `copy_assign_fn`, `destroy_fn`) when present. Trivially copyable fields without ops fall back to `memcmp`/`memcpy`. Non-trivially-copyable fields missing the required op report `om_err_unsupported_operation` and stop that field's processing (`equal` returns `false`, `void` methods return). `clone` requires `dst` to be **uninitialized memory**; `copy_assign` requires `dst` to be **already constructed** and takes `(src, dst)` in that order (`src == dst` returns early). `equal` returns `true` when `a == b` (including both null), `false` for a single null |
| `hash_view`: `m.get_hash<T>()` | `uint64_t hash(const void* obj)` | 64-bit hash over direct fields (array elements hashed per item, using `hash_fn` when present or byte hashing for trivially copyable fields). Non-trivial fields missing `hash_fn` report `om_err_unsupported_operation` and return the partially accumulated hash (use only on matching object types) |
| `construct_view`: `m.get_construct<T>()` / `reflect::get_construct<T>()` | `bool has_default_construct()`, `void* create()` (heap allocate + default construct), `void* create_inplace(void* buf)` (placement construct into sufficiently large, aligned buffer), `void destroy(void* obj)` (destructs without freeing memory), `void destroy_heap(void* obj)` (destructs and frees heap objects) | All soft: `has_default_construct()` is `false` and `create`/`create_inplace` return `nullptr` when default construction is unavailable; `destroy`/`destroy_heap` safely skip null or missing hooks, never abort |
| `convert_view`: `m.get_convert<T>()` / `reflect::get_convert<T>()` | `bool can_convert_to(int target_type_id)` / `can_convert_to<U>()`, `bool convert_to(const void* src, int target_type_id, void* dst)`, `template<typename U> std::optional<U> convert_to(const void* src)` | Looks up conversions registered via `add_convert` in this type's `converters` table (no implicit arithmetic conversions). Missing target conversion or null `src`/`dst` returns `false` or `std::nullopt` without reporting an error. Custom converters can be registered via `add_convert` function-pointer overloads such as `void (*)(const void*, void*) noexcept` |
| `container_view`: `m.get_container<T>(void* obj)` (or `reflect::as_container(obj, type_id)` / `reflect::as_container(field_query_view, field_obj_ptr)`) | `valid()`, `is_container()`, `category()`, `element_type_id()`, `size()`, `get(index)`, `get_as<T>(index)`, `push_back(...)`, `clear()`, `reserve(n)`, `for_each(f)` | Soft APIs: `size()` returns `0` when invalid/out of scope, `get` returns `nullptr` on invalid index, `push_back`/`clear`/`reserve` safely no-op when unsupported |
| `inheritance_view`: `m.get_inheritance<T>()` | `is_derived_from<Base>()`, `is_base_of<Base>()`, `upcast<Base>(obj)`, `base_count()`, `derived_count()`, ... | Reflexive (`T` is derived from `T`), applies `adjust_fn` in `upcast`. See [Reflection Example 3](qs_ref_enum.md) |
| `virtual_dispatch_view`: `m.get_virtual_dispatch<T>()` | `bool is_virtual(const char* method_name)`, `int vtable_offset(const char* method_name)` | Queries `vtable_offset` metadata (including base methods), `-1` when non-virtual or not found. Does not dereference vtables itself; call methods via `query_view` |

## 12. Configuration macros and reflection error code strings

Three public configuration macros live in `include/config/reflect_config.hpp` (`#define` before including reflection headers):

- `REFLECT_MAX_FIELDS`: default `256`, any integer in `1..1024` (**not limited to 16/32/64/128/256** or powers of two); only bounds `add_aggregate_type` automatic probing.
- `LCF_REFLECT_AGGREGATE_HARD_MAX`: default `1024`, must be `<= 1024`; declared ceiling of the structured-binding ladder.
- `LCF_REFLECT_MAX_INHERITANCE_DEPTH`: default `128`; max upward recursion depth for inherited lookup, overload resolution, and `inheritance_view`.

All 10 `reflect_*` error codes are part of the unified `om_error_catalog`. Look up strings with the global functions in `part/operating_message.hpp` (global namespace, `inline`, non-`constexpr`):

- `::om_error_name(uint32_t)` / `::om_error_name(const operating_message&)` → `std::string_view` English name (`"reflect_duplicate"`; `"ok"` on success; `"unknown"` for unrecognized numeric codes; `"user_error"` for an unregistered user-pool `0x2000` code).
- `::om_error_desc(uint32_t)` / `::om_error_desc(const operating_message&)` → `std::string_view` Chinese description (`"成功"` on success; `"未知错误"` when unknown; `"用户自定义错误"` for unregistered user codes).
- `::om_error_name_cstr` / `::om_error_desc_cstr` return `const char*`.
- `reflect::error_name` / `reflect::error_desc` in `foundation.hpp` simply forward to `::om_error_name` / `::om_error_desc`. Prefer calling the global functions directly.

See [operating_message — Error object](operating_message.md) and [OM Extensions](om_extensions.md) for `report_error`, `last_om_error()`, `set_om_error_hook`, and user error codes.
