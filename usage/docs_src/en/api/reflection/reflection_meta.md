---
id: reflection_meta
title: "reflection — Metadata fields and limits"
band: api
group: reflection
group_title: "Reflection 反射"
group_title_en: "Reflection"
band_title: "库接口"
band_title_en: "Library API"
order: 1
icon: R
header: "reflection/manager.hpp reflection/base/foundation.hpp reflection/base/meta.hpp"
---
Namespace `reflect`. This page lists the public metadata fields you read from query interfaces, the return-value semantics of metadata lookups, and count/configuration limits.

## How to treat metadata pointers and references

- Metadata records returned by `query_view`, `field_view`, and `method_view` are owned by the module. Read them; do not delete them or write into their internal fields.
- Appending fields or methods does not move existing records. Removing fields or methods (`remove_field`, `remove_method`, etc.) shifts later indices down; `rebind_field` updates an existing field's byte offset in place (array fields cannot be rebound).
- `add_aggregate_type` auto-generated field names are `field_0`, `field_1`, ...; explicit `add_field` / `add_fields` field names are the names you pass.

## field_meta

Ways to obtain it:
- `q.field_ptr(i)` / `fv.at(i)` returns `const field_meta*` (`nullptr` when out of range or invalid; never reports). Direct fields only.
- `q.field(i)` / `fv[i]` returns `const field_meta&` (out of range reports `om_err_out_of_range` and returns a static fallback record).
- `q.field_by_name(name)` / `m.field<T>(name)` returns `const field_meta*` (searches registered bases too; `nullptr` when not found, never reports).

| Public field / method | Type | Meaning |
|-----------------------|------|---------|
| `name` | `const char*` | Field name (interned in storage string pool) |
| `offset` | `ptrdiff_t` | Byte offset relative to owning type subobject start (or base subobject when record came from a base; unused for accessor fields). For accurate addresses in inheritance hierarchies use `get_ptr`/`try_get_by_name`/`resolved_field::address` |
| `type_id` | `int` | Field `type_id` (element `type_id` for arrays) |
| `flags` | `uint8_t` | `field_flag_const` (`1u << 0`), `field_flag_private` (`1u << 1`) |
| `array_rank` | `uint32_t` | Array rank: `0` non-array; `>= 1` any-rank array (no 4D cap) |
| `total_elements` | `size_t` | Total array elements (`0` for non-array) |
| `extents` | `std::array<size_t, 4>` | First 4 dimension lengths (`extents[0..3]`) |
| `ext_extents` | `dense<size_t>` | Extents from dimension index `4` upward (5th dimension onward); empty for rank `<= 4` |
| `extent_at(dim)` | `size_t` | Extent of 0-based dimension `dim` (`0` when `dim >= array_rank`) |
| `element_stride` | `size_t` | Element byte stride (arrays) |
| `trivially_copyable` | `bool` | Whether field (or element) is trivially copyable |
| `read_accessor` / `write_accessor` | `field_read_func` / `field_write_func` | Accessor callbacks (`read_accessor != nullptr` marks an accessor field; null `write_accessor` means read-only) |
| `has_accessor()` | `bool` | Whether accessor field (read via `read_field`/`try_get_value`, write via `write_field`/`try_set_value`) |
| `is_const()` / `is_private()` | `bool` | Flag queries |

Use `attribute_view` (see `reflection_usage`) to read and write field attributes.

## method_meta

Ways to obtain it: `q.method_ptr(i)` (`nullptr` out of range, no report), `q.method(i)` (reports and returns fallback reference out of range), `q.method_by_name(name)` / `m.method<T>(name)` (searches bases; `nullptr` if missing), `q.find_overload(name, given_ids, n_args)` (exact parameter `type_id` match including bases).

| Public query field | Type | Meaning |
|--------------------|------|---------|
| `name` | `const char*` | Method name (each overload occupies one entry) |
| `arg_count` | `uint32_t` | Parameter count; no 255 cap |
| `return_type_id` | `int` | Return type `type_id` (`-1` for `void`; for `T&`/`const T&`, the cv-stripped referenced type's `type_id`) |
| `return_kind` | `uint8_t` | Return category: `method_return_void` (`0`), `method_return_value` (`1`), `method_return_ref` (`2`, covers `T&` and `const T&`) |
| `return_is_const` | `bool` | Whether a reference return refers to a `const` object (meaningful when `return_kind == method_return_ref`) |
| `is_static` | `bool` | Whether static / free function |
| `is_const` | `bool` | Member function is `const`-qualified |
| `is_volatile` | `bool` | Member function is `volatile`-qualified |
| `is_noexcept` | `bool` | Member function is `noexcept`-qualified |
| `ref_qual` | `uint8_t` | Ref qualifier: `0` none, `1` `&`, `2` `&&` |
| `arg_type_ids` | `const int*` | Array of parameter `type_id`s (references and top-level cv stripped; may be `nullptr` when `arg_count` is `0`) |
| `vtable_offset` | `int` | Slot offset recorded by `add_virtual_method`; `-1` for ordinary methods |
| `declaring_type_id` | `int` | `type_id` of the type declaring this method (used to compute the correct subobject address for direct-record invocation) |

## field_view and method_view

`m.get_fields<T>()` returns `field_view`; `m.get_methods<T>()` returns `method_view`. Both iterate **direct fields / direct methods of this type only** (excluding bases) and support range `for`.

| Interface | Description |
|-----------|-------------|
| `size()` / `empty()` | Element count / whether empty |
| `begin()` / `end()` | Iterators yielding `const field_meta&` or `const method_meta&` |
| `at(i)` | Returns `const field_meta*` / `const method_meta*`; `nullptr` when out of range (no report) |
| `operator[](i)` | Returns `const` record reference; out of range reports `om_err_out_of_range` and returns a static fallback reference |

## Enum queries and type_state constants

`type_meta::state` uses constants from `type_state`: `type_state::empty` (`0`), `type_state::live` (`1`), `type_state::retired` (`2`). Prefer `q.valid()` or `m.has<T>()` to check whether a type is usable.

Query enums with `enum_view` from `m.get_enum<E>()`. Enums registered via `add_enum` do not require a separate `add_type` call. `name_to_value` and `value_to_name` convert via the enum's underlying integer type, so negative enumerators with signed underlying types round-trip correctly.

## Count and configuration limits summary

| Item | Rule |
|------|------|
| Explicitly registered field count (`add_field` / `add_fields` / `add_field_raw` / `add_private_offsets`) | No fixed cap; bounded only by available memory |
| Method count and overloads per name | No fixed cap; bounded only by available memory |
| Method parameter count | `arg_count` is `uint32_t` (no 255 limit). Parameter type-id array allocation failure returns `om_err_out_of_memory` |
| `REFLECT_MAX_FIELDS` | Default `256`; any integer in `1..1024` (not restricted to powers of two); out-of-range values fail a `static_assert`. Only constrains auto-expansion in `add_aggregate_type<T>`, never explicit registration |
| `LCF_REFLECT_MAX_INHERITANCE_DEPTH` | Default `128` (positive integer): maximum inheritance chain depth for name lookup, overload matching, and inheritance view walks |
| Nested path `get_by_path` | Path depth limit of `256` (returns `nullptr` beyond it) |

## offset_desc (for offset-based registration)

`offset_desc` is declared in `reflection/base/foundation.hpp`:

| Field | Type | Meaning |
|-------|------|---------|
| `name` | `const char*` | Field name |
| `offset` | `size_t` | Byte offset (unsigned `size_t` input; values above `PTRDIFF_MAX` (`detail::max_field_offset`) rejected. Stored internally as `ptrdiff_t`, never truncated at 4 GiB) |
| `type_id` | `int` | Field `type_id` (must be `> 0`) |
| `size` | `uint32_t` | Field byte size (recorded in `element_stride`) |
| `trivially_copyable` | `bool` | Whether trivially copyable |

Pass entries to `m.add_private_offsets<T>(descs, count)` or to `m.add_field_raw<T>(desc.name, desc.offset, desc.type_id, desc.size, desc.trivially_copyable)` (sets `field_flag_private` automatically).

## Reflection error codes and string lookup

The 10 reflection-specific error codes are part of the global unified error catalog and work directly with `::om_error_name` and `::om_error_desc`:

| Error constant | English name (`om_error_name`) | Meaning (returned by `om_error_desc` in Chinese) |
|----------------|-------------------------------|--------------------------------------------------|
| `om_err_reflect_type_not_found` | `"reflect_type_not_found"` | Target type is not registered |
| `om_err_reflect_field_not_found` | `"reflect_field_not_found"` | Field not found |
| `om_err_reflect_method_not_found` | `"reflect_method_not_found"` | Method not found or arguments do not match |
| `om_err_reflect_enum_not_found` | `"reflect_enum_not_found"` | Enum not registered |
| `om_err_reflect_duplicate` | `"reflect_duplicate"` | Duplicate definition (type name, field name, method pointer, or enum) |
| `om_err_reflect_frozen` | `"reflect_frozen"` | Registry is frozen; writes are rejected |
| `om_err_reflect_busy` | `"reflect_busy"` | Type is retired or current state disallows the operation |
| `om_err_reflect_limit` | `"reflect_limit"` | Capacity limit: `add_aggregate_type` field count exceeds `REFLECT_MAX_FIELDS` auto-expansion limit (explicit field/method and parameter counts are not bounded by it) |
| `om_err_reflect_invalid_name` | `"reflect_invalid_name"` | Invalid name (null or empty string) |
| `om_err_reflect_aggregate_unsupported` | `"reflect_aggregate_unsupported"` | Returned by `add_aggregate_type` for bit-fields, raw C array members, or data-member bases (or unbindable member address); **nothing registered (zero residue)** |

Lookup and hook example:

```cpp
#include "reflection/manager.hpp"
#include <cstdio>

int main()
{
    reflect::manager m;
    m.add_type_as<int>("the_int");
    operating_message err = m.add_type_as<double>("the_int"); // name already taken

    std::printf("%.*s\n", static_cast<int>(::om_error_name(err).size()), ::om_error_name(err).data());
    std::printf("%.*s\n", static_cast<int>(::om_error_desc(err).size()), ::om_error_desc(err).data());

    set_om_error_hook(+[](const operating_message& om, const om_error_site& site, void*) noexcept
    {
        std::printf("hook err=%s item=%s\n",
                    ::om_error_name(om).data(),
                    site.item != nullptr ? site.item : "");
    }, nullptr);

    m.set_field_flags<int>("missing", 0); // triggers the hook with item="missing"
    set_om_error_hook(nullptr);
    return err.ok() ? 1 : 0;
}
```
