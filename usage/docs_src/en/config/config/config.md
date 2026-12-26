---
id: config
title: "Configuration — Optional Macros"
band: config
group: config
group_title: "编译期宏配置"
group_title_en: "Compile-time Macros"
band_title: "宏配置"
band_title_en: "Configuration"
order: 0
icon:
header: "config/ecs_config.hpp"
---
This page lists only public configuration macros intended for library users, grouped by configuration file. All configuration files live in the repository's `include/config/` directory.

## How each macro is set

Different macros take effect in different ways:

| Macro | Default | File | How to set |
|------|---------|------|------------|
| `LCF_MINIMAL_STACK` | `0` | `config/ecs_config.hpp` | `#define` before including headers (or pass `-DLCF_MINIMAL_STACK=1`) |
| `REFLECT_MAX_FIELDS` | `256` | `config/reflect_config.hpp` | `#define` before including reflection headers |
| `LCF_REFLECT_AGGREGATE_HARD_MAX` | `1024` | `config/reflect_config.hpp` | `#define` before including reflection headers |
| `LCF_REFLECT_MAX_INHERITANCE_DEPTH` | `128` | `config/reflect_config.hpp` | `#define` before including reflection headers |
| `UTF8PP_USE_LAYERED_ALLOCATOR` | Defined | `config/utf8pp_config.hpp` | Edit the `#define` line in that config file (comment/uncomment) |
| `VOID_ANY_ENABLE_SSO` | Defined | `config/void_any_config.hpp` | Edit the `#define` line in that config file (comment/uncomment) |
| `VOID_ANY_USE_LAYERED_ALLOCATOR` | Defined | `config/void_any_config.hpp` | Edit the `#define` line in that config file (comment/uncomment) |

> `utf8pp_config.hpp` and `void_any_config.hpp` unconditionally `#define` their switches when included. Toggle them by commenting/uncommenting inside those config files rather than relying on `-D` flags alone.

## Global stack memory control (LCF_MINIMAL_STACK)

Goal: reduce stack usage as far as possible.

- `0` (default, desktop): keeps stack allocation and default inlining.
- `1`: disables most stack allocation and moves large arrays to the heap. The scope covers, across the whole ECS module (`include/ecs`), every local buffer whose size grows with the component type count, the inline buffers of iterators and iteration guards, and the component swap / batch temporaries (heap allocation or a buffer-free path), plus the large temporaries in radix sort helpers and UTF-8 stream processing; forced inlining is disabled as well (`LCF_FORCE_INLINE` becomes `inline`, `LCF_FLATTEN` is emptied).
- Not affected: fixed small arrays stored as object members (such as cached version arrays in views) and the element types of heap containers — they live inside objects or containers, not in library stack frames.
- Use case: embedded targets or threads with very small stacks; desktop builds keep the default `0`.
- Allocation failure fallback: ECS swap temporaries fall back to small chunked processing; view and group traversal buffers return from the current traversal without invoking the callback and retry on the next access; iterators and iteration guards use the set's own heap overflow buffer.

```cpp
#define LCF_MINIMAL_STACK 1
#include "ecs/manager.hpp"
```

## Reflection configuration (reflect_config.hpp)

Configuration file: `include/config/reflect_config.hpp`. All three macros have defaults; to override, `#define` the macro before including any reflection header.

| Macro | Default | Allowed values | Scope |
|------|--------|----------------|-------|
| `REFLECT_MAX_FIELDS` | `256` | Any integer in `[1, 1024]` (need not be a power of two) | Only bounds the automatic field probe in `add_aggregate_type<T>` |
| `LCF_REFLECT_AGGREGATE_HARD_MAX` | `1024` | Integer `<= 1024` | Declared hard ceiling of the structured-binding ladder (decoupled from `REFLECT_MAX_FIELDS`) |
| `LCF_REFLECT_MAX_INHERITANCE_DEPTH` | `128` | Positive integer | Maximum upward recursion depth for inherited field/method lookup, overload resolution, and `inheritance_view` |

Key points:

- `REFLECT_MAX_FIELDS` accepts any integer from `1` to `1024` (for example `200`, `300`, `512`), no longer restricted to 16/32/64/128/256. Values outside `[1, 1024]` cause a `static_assert` failure.
- `LCF_REFLECT_AGGREGATE_HARD_MAX` defaults to `1024` and must be `<= 1024` (`static_assert(LCF_REFLECT_AGGREGATE_HARD_MAX <= 1024)` in `aggregate.hpp`). Exceeding the macro ladder ceiling fails to compile.
- Explicit registration (`add_field` / `add_fields` / `add_field_raw` / `add_private_offsets`) and all method registration are **not limited by `REFLECT_MAX_FIELDS`**; they are bounded only by available memory.
- When an aggregate's member count exceeds `REFLECT_MAX_FIELDS`, or it has bit-fields, raw C array members, a base class with data members, reference members, or is not default-constructible, `add_aggregate_type<T>` does not cause a hard compile error and does not fail: it registers the basic type info with **0 automatic fields**. Register fields explicitly afterwards with `add_fields` / `add_field` (after `add_type<T>()` or `add_aggregate_type<T>()`). For large aggregates needing auto-expansion above 256 members, raise `REFLECT_MAX_FIELDS` (up to 1024) or use explicit registration for arbitrary counts.

```cpp
#define REFLECT_MAX_FIELDS 512
#define LCF_REFLECT_MAX_INHERITANCE_DEPTH 128
#include "reflection/manager.hpp"
```

## void_any storage configuration

File: `include/config/void_any_config.hpp`.

| Macro | `#define` kept | `#define` commented out |
|------|------|------|
| `VOID_ANY_ENABLE_SSO` | Small-object inline storage enabled | Inline storage disabled |
| `VOID_ANY_USE_LAYERED_ALLOCATOR` | Heap path uses `memory::layered_allocator` | Heap path uses `std::malloc` / `std::free` |

## utf8pp allocator configuration

File: `include/config/utf8pp_config.hpp`.

| Macro | `#define` kept | `#define` commented out |
|------|------|------|
| `UTF8PP_USE_LAYERED_ALLOCATOR` | Heap path uses `memory::layered_allocator` | Heap path uses `std::malloc` / `std::free` |

## Notes

| Case | Result | Recommendation |
|------|--------|----------------|
| Defining a macro after including library headers | Has no effect for that translation unit | Define before includes or via compiler options |
| Different macro values across translation units | Inconsistent behavior | Set via compiler options globally or use consistent config files |
| `REFLECT_MAX_FIELDS` set to 0, negative, or above 1024 | `static_assert` failure | Use any integer in `[1, 1024]` (default 256) |
| `LCF_REFLECT_AGGREGATE_HARD_MAX` set above 1024 | `static_assert` failure | Keep `<= 1024` (default 1024) |
| Looking up members deeper than `LCF_REFLECT_MAX_INHERITANCE_DEPTH` | Recursion stops at the depth limit and deeper bases are not found | Keep inheritance chains within the limit, or raise the macro (default 128) |
