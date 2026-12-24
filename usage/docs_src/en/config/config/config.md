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
| `REFLECT_MAX_FIELDS` | `64` | `config/reflect_config.hpp` | `#define` before including reflection headers (or via compiler flags) |
| `UTF8PP_USE_LAYERED_ALLOCATOR` | Defined | `config/utf8pp_config.hpp` | Edit the `#define` line in that config file (comment/uncomment) |
| `VOID_ANY_ENABLE_SSO` | Defined | `config/void_any_config.hpp` | Edit the `#define` line in that config file (comment/uncomment) |
| `VOID_ANY_USE_LAYERED_ALLOCATOR` | Defined | `config/void_any_config.hpp` | Edit the `#define` line in that config file (comment/uncomment) |

> `utf8pp_config.hpp` and `void_any_config.hpp` unconditionally `#define` their switches when included. Toggle them by commenting/uncommenting inside those config files rather than relying on `-D` flags alone.

## Stack usage control (LCF_MINIMAL_STACK)

- `0` (default): regular stack buffers and default inlining.
- `1`: large temporary buffers in ECS batch/group/reorder operations, radix sort helpers, and UTF-8 stream processing move to heap allocation, and forced inlining is disabled (`LCF_FORCE_INLINE` becomes `inline`).
- Use case: embedded targets or threads with very small stacks.
- Allocation failure fallback: ECS swap temporaries fall back to small chunked processing; other sites follow their fallback path.

```cpp
#define LCF_MINIMAL_STACK 1
#include "ecs/manager.hpp"
```

## Reflection aggregate probe limit (REFLECT_MAX_FIELDS)

- Allowed values: `16`, `32`, `64`, `128`, `256` (default `64`).
- Affects only automatic field-count probing in `add_aggregate_type<T>()`; explicit field registration (`add_field` / `add_fields`) is unlimited.
- For aggregates with more than 256 fields, register fields explicitly instead of relying on automatic probing.

```cpp
#define REFLECT_MAX_FIELDS 128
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
| `REFLECT_MAX_FIELDS` set to an unsupported value | `static_assert` failure | Use only 16 / 32 / 64 / 128 / 256 |
