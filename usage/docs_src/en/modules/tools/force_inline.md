---
id: "force_inline"
title: "force_inline — Cross-platform Compiler Attribute Macros"
band: "modules"
group: "tools"
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 3
icon: "F"
header: "part/force_inline.hpp"
---
Header: `part/force_inline.hpp`. Cross-compiler (MSVC / GCC / Clang) attribute and intrinsic macros in one place.

## Inlining and attributes

| Macro | Description |
|------|-------------|
| `LCF_FORCE_INLINE` | Force-inline annotation |
| `LCF_NOINLINE` | Prevent inlining |
| `LCF_PURE` | Pure function hint (empty on MSVC) |
| `LCF_FLATTEN` | Inline callees hint |
| `LCF_RESTRICT` | Pointer qualifier `__restrict` |
| `LCF_NO_UNIQUE_ADDRESS` | Empty member address sharing |

## Assumptions, architecture and fences

| Macro | Description |
|------|-------------|
| `LCF_ASSUME(cond)` | Declare that `cond` holds on this path |
| `LCF_UNREACHABLE()` | Mark unreachable path (compiler hint) |
| `LCF_TRAP()` | Compatibility no-op macro (expands to `((void)0)`; never breaks into a debugger, never traps, never terminates the process). All library errors go through `report_error` / `operating_message` reporting and safe fallback |
| `LCF_HAS_X86_SIMD` | `1` on x86/x64 targets, `0` elsewhere |
| `LCF_TARGET_AVX2` / `LCF_TARGET_SSE42` | Per-function target attribute (empty on MSVC) |
| `LCF_CPU_HAS_AVX2()` / `LCF_CPU_HAS_SSE42()` | Runtime CPU feature check |
| `LCF_PREFETCH_R(ptr)` / `LCF_PREFETCH_NTA(ptr)` | Memory prefetch hints |
| `LCF_COMPILER_FENCE()` / `LCF_MEMORY_FENCE()` | Compiler / full memory fence |
| `LCF_LOAD_FENCE()` / `LCF_STORE_FENCE()` | Load fence / store fence |

## Example

```cpp
#include "part/force_inline.hpp"

struct point { float x, y, z; };

LCF_FORCE_INLINE float dot(const point& a, const point& b) noexcept
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

LCF_NOINLINE int slow_path(int v) noexcept
{
    LCF_ASSUME(v >= 0);
    return v * 2;
}
```
