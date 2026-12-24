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
Namespace `memory`.

Unified policy: every memory allocation failure uses the single error code `om_err_out_of_memory` (the string "out_of_memory"). Sites fall into two classes depending on whether the caller has a failure channel:

- **Fatal sites** (the caller assumes allocation must succeed, e.g. container growth, default construction): go through `handle_oom` — print a diagnostic → invoke the hook first if one is registered → terminate the program (`std::abort`). Registering a hook does not change the termination outcome.
- **Recoverable sites** (the API itself returns a failure sentinel or takes `operating_message&`): go through `handle_oom_recoverable` — with a hook registered, notify the hook and return false, and the caller returns its failure sentinel accordingly (nullptr/0/false, writing `om_err_out_of_memory` when an `operating_message&` is available); without a hook registered, it falls through to the fatal `handle_oom`.

The first diagnostic line contains `[OOM]` and the error code name `out_of_memory`, followed by the allocator name, the requested byte count, and the source location.

## Interfaces

| Interface | Description |
|------|------|
| `using oom_hook = void (*)(size_t requested_bytes, const char* allocator_name) noexcept;` | OOM notification hook type |
| `set_oom_hook(oom_hook hook)` | Register the hook; pass nullptr to unregister. The hook only notifies; it does not change the termination outcome of fatal sites |
| `handle_oom(size_t requested_bytes, const char* allocator_name, std::source_location loc = std::source_location::current())` | Fatal funnel: print an OOM diagnostic → invoke the hook if registered → terminate the program; `allocator_name` may be nullptr |
| `handle_oom(size_t requested_bytes, const char* allocator_name, operating_message& error, std::source_location loc = std::source_location::current())` | Same as above, and first writes `om_err_out_of_memory` (error level) into `error` |
| `handle_oom_recoverable(size_t requested_bytes, const char* allocator_name, std::source_location loc = std::source_location::current())` | Recoverable funnel: hook registered → invoke the hook and return false; no hook registered → fall through to the fatal `handle_oom`. The return value is marked `[[nodiscard]]` |

> Note: both `handle_oom` overloads are marked `[[noreturn]]`; they never return after being called.
>
> The hook only notifies: the same failure may be notified once by the inner pool and once by the outer allocator, so hook implementations should be idempotent.

## Usage

```cpp
using namespace memory;

// Register an OOM notification hook (notification only; fatal sites still terminate)
void on_oom(size_t requested_bytes, const char* allocator_name) noexcept
{
    std::fprintf(stderr, "oom: %s requested %zu bytes\n",
                 allocator_name ? allocator_name : "unknown", requested_bytes);
}
set_oom_hook(on_oom);
// set_oom_hook(nullptr);  // unregister the hook

void* custom_alloc(size_t n)
{
    void* p = std::malloc(n);
    if (!p)
    {
        handle_oom(n, "custom_alloc");
    }
    return p;
}

// A wrapper can forward the caller's source location
void* checked_alloc(size_t n,
    std::source_location loc = std::source_location::current())
{
    void* p = std::malloc(n);
    if (!p)
    {
        handle_oom(n, "checked_alloc", loc);
    }
    return p;
}

// Recoverable site: return nullptr and report the error code on failure
// (requires a registered hook; otherwise it falls through to fatal termination)
void* try_alloc(size_t n, operating_message& error)
{
    void* p = std::malloc(n);
    if (!p && !handle_oom_recoverable(n, "try_alloc"))
    {
        error.write_failure(om_err_out_of_memory.code, msg_level::error);
    }
    return p;
}
```

## Restrictions

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Expecting execution to continue after `handle_oom` returns | The program terminates after the call | Perform the necessary state cleanup before calling |
| Misusing `handle_oom` for recoverable allocation failures | It terminates the program | Use `handle_oom_recoverable` in recoverable scenarios, or check the nullptr return value of the allocation interface |
| Registering a hook expecting it to prevent fatal-site termination | The hook only notifies; fatal sites still terminate | Do the necessary cleanup inside the hook; use interfaces with a failure channel when recoverability is needed |
| A non-idempotent hook implementation | The same failure may be notified once by the inner pool and once by the outer allocator | Make the hook handle repeated notifications of the same failure idempotently |
