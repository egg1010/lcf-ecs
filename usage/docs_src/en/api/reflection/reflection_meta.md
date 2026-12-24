---
id: reflection_meta
title: "reflection — Metadata fields and capacity"
band: api
group: reflection
group_title: "Reflection 反射"
group_title_en: "Reflection"
band_title: "库接口"
band_title_en: "Library API"
order: 1
icon:
header: "reflection/manager.hpp reflection/base/foundation.hpp reflection/base/meta.hpp"
---
Namespace `reflect`.

The metadata structure fields returned by the query interfaces, plus the module capacity configuration. For the high-level interfaces see [reflection — Reflection module usage](reflection_usage).

## Metadata fields

`m.field<T>(name)` returns `const field_meta*`:

| Field | Description |
|------|------|
| `name` | Field name |
| `offset` | Offset from the start of the object (bytes) |
| `type_id` | Field type id; for an array field, the element type id |
| `flags` | Bit flags, queried with `is_const()` / `is_private()` |
| `array_rank` | Array rank; 0 for scalar |
| `total_elements` | Total number of array elements |
| `extents[4]` | Element count per dimension; the first `array_rank` entries are valid |
| `element_stride` | Element stride (bytes) |
| `trivially_copyable` | Whether the field (for arrays, the element) is trivially copyable |
| `attrs` | Field attribute list; each element contains `key_hash` and `value` |

`m.method<T>(name)` returns `const method_meta*`:

| Field | Description |
|------|------|
| `name` | Method name |
| `arg_count` | Number of arguments |
| `return_type_id` | Return type id; -1 for void |
| `is_const` / `is_static` | const method / static method |
| `arg_type_ids` | Array of argument type ids; nullptr means not set |
| `vtable_offset` | vtable offset of the virtual function; -1 for non-virtual |

Callback parameters of `for_each_value` from `m.get_enum<E>()`:

| Parameter | Description |
|------|------|
| `value` | Enum value, stored as the underlying type |
| `name` | Enum item name |

## Capacity and configuration

| Configuration | Default | Description |
|------|--------|------|
| `REFLECT_MAX_FIELDS` | 64 | Upper bound of fields automatically traversed for an aggregate type; choose from 16/32/64/128/256 |

Field and method metadata grows with actual registrations and has no fixed count limit. When a type has more than 256 fields, use `add_type<T>()` and `add_fields<T>(...)` to register all fields explicitly, which is not constrained by the automatic traversal limit. The process-level by-name type registry has a separate limit that is independent of the per-type field and method counts.

The configuration lives in `config/reflect_config.hpp`; define a macro with the same name before including the reflection headers to override it.
