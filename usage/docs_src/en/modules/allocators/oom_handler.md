---
id: oom_handler
title: "oom_handler — OOM handling"
band: modules
group: allocators
group_title: "内存分配器"
group_title_en: "Memory Allocators"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 6
icon:
header: "part/memory/oom_handler.hpp"
---
Namespace `memory`. Header `part/memory/oom_handler.hpp` (already includes `part/operating_message.hpp`).

Unified policy: every allocation failure uses the single error code `om_err_out_of_memory` (name `"out_of_memory"`, Chinese description `"内存分配失败"`), and **OOM handling functions never terminate the program** (no `std::abort`, no `LCF_TRAP`, no `[[noreturn]]`).

`handle_oom` is now a unified reporting funnel: notify the legacy OOM hook (if set) → call global `report_error` (updates `last_om_error()` and invokes `om_error_hook` if set) → return normally. It no longer prints a `[OOM]` diagnostic line and does not decide how to unwind for the caller. Once it returns, the caller must follow its own failure channel (return `nullptr` / `false` / an empty sentinel, or return a failure `operating_message`).

## Interfaces

All functions are `noexcept`:

| Interface | Return type | Description |
|------|--------|------|
| `using oom_hook = void (*)(size_t requested_bytes, const char* allocator_name) noexcept;` | — | Legacy OOM notification hook type |
| `set_oom_hook(oom_hook hook)` | `void` | Sets the legacy OOM hook; pass `nullptr` to unregister. The hook only notifies; `handle_oom` still returns afterwards |
| `oom_hook_slot()` | `oom_hook&` | Reference to the process-wide hook slot used by `set_oom_hook` |
| `handle_oom(size_t requested_bytes, const char* allocator_name, std::source_location loc = std::source_location::current())` | `void` | Unified funnel: (1) if `oom_hook` is set, call `hook(requested_bytes, allocator_name)` first; (2) call `::report_error(om_err_out_of_memory, om_error_site{allocator_name, nullptr, requested_bytes, loc}, msg_level::error)` (writes `last_om_error()` and invokes `om_error_hook`); (3) return normally. `allocator_name` may be `nullptr` (`site.subject` becomes `nullptr`) |
| `handle_oom(size_t requested_bytes, const char* allocator_name, operating_message& error, std::source_location loc = std::source_location::current())` | `void` | First calls `error.write_failure(om_err_out_of_memory.code, msg_level::error, loc)` (first-failure preserved on `error`: if `error` already failed, `error` is unchanged), then runs the full three-argument `handle_oom` reporting and returns |
| `handle_oom_recoverable(size_t requested_bytes, const char* allocator_name, std::source_location loc = std::source_location::current())` (`[[nodiscard]]`) | `bool` | Calls the three-argument `handle_oom(requested_bytes, allocator_name, loc)` once and **always returns `false`** (no longer branches on whether a hook is set). Convenience for `return handle_oom_recoverable(...);` |

Additional notes:

- **`error` keeps the first failure; `last_om_error` is overwritten every time**: the four-argument `handle_oom` preserves an existing failure in the caller's `error` object, but the subsequent `report_error` call unconditionally updates `last_om_error()` and invokes `om_error_hook` (see [operating_message](operating_message)).
- **Prefer `om_error_hook` in new code**: `oom_hook` is kept for compatibility. To observe all errors (including OOM) in one place, call `set_om_error_hook(...)` and filter `om.code() == om_err_out_of_memory.code` (`site.subject` is the allocator name, `site.index` is requested bytes, `site.loc` is the source location). If both hooks are set, both are called. `handle_oom` prints nothing itself; for built-in Chinese console diagnostics you can install `set_om_error_hook(&om_print_chinese_hook)`.
- **Capacity overflow**: capacity overflow is reported by the container/allocator with `om_err_capacity_exceeded` and a failure sentinel, not through `handle_oom`, and likewise never traps.
- **Hooks only notify and may fire more than once per failure**: the same failure can be reported once by an inner pool and once by an outer allocator, so hooks must be idempotent. A hook cannot veto returning or turn an OOM into a successful allocation.
- **Thread safety**: `oom_hook_slot()` is a plain non-atomic static variable — call `set_oom_hook` during single-threaded initialization. Concurrent `report_error` updates to `last_om_error()` and the global hook follow the rules documented on [operating_message](operating_message) (guard concurrent reporting with your own lock if you read `last_om_error()`).

## Usage

Standard patterns:

```cpp
#include "part/memory/oom_handler.hpp"
#include <cstdio>
#include <cstdlib>

// Optional legacy OOM hook (notification only)
void on_oom(size_t requested_bytes, const char* allocator_name) noexcept
{
    std::fprintf(stderr, "oom: %s requested %zu bytes\n",
                 allocator_name ? allocator_name : "unknown", requested_bytes);
}

// Pattern 1: handle_oom without an out-parameter — report and return nullptr
void* alloc_or_null(size_t n)
{
    void* p = std::malloc(n);
    if (!p)
    {
        memory::handle_oom(n, "alloc_or_null");
    }
    return p; // nullptr on failure
}

// Pattern 2: handle_oom with operating_message& — also record into the caller's error object
bool alloc_into(size_t n, void** out_ptr, operating_message& err)
{
    void* p = std::malloc(n);
    if (!p)
    {
        memory::handle_oom(n, "alloc_into", err);
        *out_ptr = nullptr;
        return false;
    }
    *out_ptr = p;
    return true;
}

// Pattern 3: handle_oom_recoverable always returns false after reporting
bool ensure_capacity(size_t bytes)
{
    void* p = std::realloc(nullptr, bytes);
    if (!p)
    {
        return memory::handle_oom_recoverable(bytes, "ensure_capacity");
    }
    std::free(p);
    return true;
}

// Optional: one unified om_error_hook for all errors including OOM
void on_any_om_error(const operating_message& om, const om_error_site& site, void*) noexcept
{
    if (om.code() == om_err_out_of_memory.code)
    {
        std::fprintf(stderr, "OOM bytes=%zu\n", site.index);
    }
}

void init_hooks()
{
    memory::set_oom_hook(on_oom);            // optional; pass nullptr to clear
    set_om_error_hook(&on_any_om_error);     // optional; independent of oom_hook
}
```

## Usage limits

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Expecting `handle_oom` to print `[OOM]` or terminate | It prints nothing and returns normally, silently updating `last_om_error()` unless hooks are set | Check return sentinels and `operating_message`; emit logs from an `om_error_hook` if needed |
| Continuing to dereference the pointer after `handle_oom` returns | Allocation still failed; dereferencing a null pointer is UB | Immediately `return nullptr` / `return false` / return an error `om` after calling it |
| Assuming `handle_oom_recoverable` only returns false when a hook is set | It now always calls `handle_oom` and returns false | Use it as the "report and return false" shorthand |
| Non-idempotent state accumulation in hooks | The same failure may be reported by both inner pool and outer allocator | Keep hook side effects idempotent or deduplicated by site |
| Expecting `handle_oom(..., err)` to overwrite an earlier failure in `err` | Writing `err` keeps its first failure | Pass a fresh `operating_message` or call `err.reset()` first when a fresh code is wanted |
