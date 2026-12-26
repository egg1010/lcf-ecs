---
id: operating_message
title: "operating_message — Error object"
band: modules
group: tools
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 0
icon:
header: "part/operating_message.hpp"
---
One object per call, describing only the most recent failure. Unified error reporting, error-string lookup, and reflection error codes all integrate through it.

- 2 bytes (`uint16_t bits_` internally), trivially copyable, no heap allocation when writing or querying.
- The low 14 bits hold the error code (`code_mask = 0x3FFFu`), returned by `code()` (0 means success); the top 2 bits hold the level (`level_shift = 14u`), returned by `level()` as debug / info / warn / error.
- The object stores **no text**: `text()` always returns an empty `std::string_view`. Strings live in the compile-time error catalog and in the user error-code registry; query them on demand with `om_error_name` / `om_error_desc`. This keeps copying fixed-cost and failure handling allocation-free.

## msg_level

```cpp
enum class msg_level : uint8_t {
    debug = 0,
    info  = 1,
    warn  = 2,
    error = 3
};
```

## Object interfaces

| Interface | Description |
|------|------|
| `ok()` / `operator bool()` | Whether it succeeded (`ok()` requires the whole internal bit value to be 0) |
| `code()` | 14-bit error code, 0 on success |
| `is_code(c)` | Test the error code (compared under the 14-bit mask) |
| `level()` | Failure level |
| `write_failure(code, level, loc = ...)` | Write code and level, **keeping the first failure** (no-op if already failed); `loc` is not stored in the object |
| `write_failure_text(code, level, loc, text)` | Compatibility overload; ignores `text` and forwards to `write_failure` |
| `write(success, args...)` / `write(args...)` | Extracts `msg::code_tag` (`om_err_*` constants) and `msg::level_tag` tags from arguments; does nothing when `success == true` or already failed; `write(false, ...)` without a non-zero code falls back to `om_err_internal_invariant`; never stores text |
| `check(cond, args...)` | When `cond` is false, runs `write(false, args...)` and returns false; otherwise returns true |
| `operator+=(other)` | Merges another `operating_message` (copies it only if this object is successful and `other` failed); keeps the first failure |
| `operator+=(std::string_view)` / `clear_message()` | No-ops (text support removed); do not clear the code |
| `reset()` | Restores success (`bits_ = 0`) |
| `text()` / `truncated()` / `message_size()` | Always return empty string / false / 0 |
| `set_text_mode(m)` / `text_mode()` / `set_min_level(l)` / `get_min_level()` | No-op compatibility interfaces: `text_mode()` is always `om_text_mode::off`, `get_min_level()` is always `msg_level::debug` |
| `operator<<(ostream, om)` | Prints `ok` on success; `code=<number> level=<0..3>` on failure. Never prints a description |

> `write_failure`, `write`, and `operator+=` modify only this object — they do **not** write `last_om_error()` or invoke the global hook. Call `report_error` explicitly to report. Code 0 is reserved for success: do not pass 0 to `write_failure` (a non-zero level with code 0 would produce `code()==0` while `ok()==false`).

Convenience factory (in `part/operating_message.hpp`, does not report):

```cpp
operating_message om_failure(msg::code_tag code, msg_level level,
                             std::source_location site = std::source_location::current()) noexcept;
```

## Error codes and pools

- `om_err_*` constants have type `msg::code_tag` (member `.code`, implicitly convertible to `uint32_t`, and directly usable in `om.write(om_err_xxx)`).
- Library codes expand from the single list macro `LCF_OM_ERROR_LIST`: **33 codes** (23 general codes + 10 `reflect_*` codes), all in the library pool (bit 13 = 0, `om_pool_of` returns `0`) and guaranteed distinct at compile time. `om_err_none` (code 0) is only a placeholder and is not part of `om_error_catalog`.
- User codes live in the user pool (bit 13 = 1, `om_user_pool_flag = 0x2000u`); `om_pool_of(code)` / `om_pool_of(om)` returns `1`. `constexpr uint32_t om_user_error_code(const char* name)` computes a user-pool code at compile time; `constexpr uint32_t om_error_code(const char* name)` computes a library-pool code.

General library codes (23):

| Constant | `om_error_name` | Meaning |
|------|------------------------|----------|
| `om_err_type_mismatch` | `type_mismatch` | Type mismatch |
| `om_err_invalid_entity` | `invalid_entity` | Invalid entity |
| `om_err_version_mismatch` | `version_mismatch` | Version mismatch |
| `om_err_out_of_range` | `out_of_range` | Index out of range |
| `om_err_null_pointer` | `null_pointer` | Null pointer |
| `om_err_capacity_exceeded` | `capacity_exceeded` | Capacity exceeded |
| `om_err_not_found` | `not_found` | Not found |
| `om_err_already_exists` | `already_exists` | Already exists |
| `om_err_out_of_memory` | `out_of_memory` | Memory allocation failed |
| `om_err_invalid_argument` | `invalid_argument` | Invalid argument |
| `om_err_unsupported_operation` | `unsupported_operation` | Unsupported operation |
| `om_err_cancelled` | `cancelled` | Cancelled |
| `om_err_timeout` | `timeout` | Wait timed out |
| `om_err_not_running` | `not_running` | Target not running |
| `om_err_shutting_down` | `shutting_down` | Shutting down |
| `om_err_queue_full` | `queue_full` | Queue full |
| `om_err_decode_failed` | `decode_failed` | Decode failed |
| `om_err_io_failed` | `io_failed` | IO failed |
| `om_err_checksum_failed` | `checksum_failed` | Checksum failed |
| `om_err_spawn_failed` | `spawn_failed` | Failed to create the execution body |
| `om_err_internal_invariant` | `internal_invariant` | Internal invariant violated |
| `om_err_task_body_faulted` | `thread_task_body_faulted` | Task body threw during execution |
| `om_err_busy` | `thread_busy` | Resource busy |

Reflection codes (10, included directly in the unified catalog):

| Constant | `om_error_name` | `om_error_desc` (Chinese) |
|------|-----------------|---------------------------|
| `om_err_reflect_type_not_found` | `reflect_type_not_found` | 反射类型未找到 |
| `om_err_reflect_field_not_found` | `reflect_field_not_found` | 反射字段未找到 |
| `om_err_reflect_method_not_found` | `reflect_method_not_found` | 反射方法未找到 |
| `om_err_reflect_enum_not_found` | `reflect_enum_not_found` | 反射枚举未找到 |
| `om_err_reflect_duplicate` | `reflect_duplicate` | 反射定义重复 |
| `om_err_reflect_frozen` | `reflect_frozen` | 反射已冻结不可写 |
| `om_err_reflect_busy` | `reflect_busy` | 反射类型正在使用 |
| `om_err_reflect_limit` | `reflect_limit` | 反射数量超限 (reserved; explicit registrations are not count-limited) |
| `om_err_reflect_invalid_name` | `reflect_invalid_name` | 反射名称非法 |
| `om_err_reflect_aggregate_unsupported` | `reflect_aggregate_unsupported` | 聚合类型含不支持自动反射的成员 |

## Looking up error names and Chinese descriptions

All of these are defined in **`part/operating_message.hpp`** in the **global namespace**, as `inline ... noexcept` functions (not `constexpr`, callable at runtime). Including `part/operating_message.hpp` (or `reflection/manager.hpp`) is enough; `om_extensions.hpp` is not required for them.

| Interface | Return type | Description |
|------|----------|------|
| `om_error_name(uint32_t code)` / `om_error_name(const operating_message& om)` | `std::string_view` | English name string |
| `om_error_desc(uint32_t code)` / `om_error_desc(const operating_message& om)` | `std::string_view` | Chinese description string |
| `om_error_name_cstr(uint32_t code)` | `const char*` | English name as C string |
| `om_error_desc_cstr(uint32_t code)` / `om_error_desc_cstr(const operating_message& om)` | `const char*` | Chinese description as C string (for an `om` C-string name use `om_error_name_cstr(om.code())`) |

Return rules (routed by bit 13 into the library catalog or the user table; pools never cross):

| Input case | `om_error_name` | `om_error_desc` |
|----------|-----------------|-----------------|
| Success (`code == 0` or `om.ok()`) | `"ok"` | `"成功"` |
| Library code present in `om_error_catalog` (all 33 codes) | Catalog English name | Catalog Chinese description |
| User-pool code (bit 13 = 1) registered in the user table | Registered name (`"user_error"` for the code-only registration overloads) | Registered description, or `"用户自定义错误"` if empty |
| User-pool code (bit 13 = 1) not registered | `"user_error"` | `"用户自定义错误"` |
| Any other unlisted code (bit 13 = 0, not in catalog) | `"unknown"` | `"未知错误"` |

Returned `string_view` / `const char*` values point into static catalog strings or strings owned by the user table; callers do not free them. Unregistering a user error code destroys its table entry and invalidates views pointing to it.

Reflection also provides equivalent wrappers `reflect::error_name(...)` / `reflect::error_desc(...)` (`reflection/base/foundation.hpp`) that forward to `::om_error_name` / `::om_error_desc`. Prefer `::om_error_name` / `::om_error_desc` in new code.

## Creating and registering user error codes

Registration is optional; unregistered user codes still work but return the "not registered" strings above.

```cpp
operating_message om = make_user_error(7, msg_level::warn); // forces bit 13 into the user pool
```

Registration interfaces (all `noexcept`, not internally locked):

| Interface | Description |
|------|------|
| `om_register_user_error(const operating_message& om, std::string_view description, uint32_t* out_code = nullptr)` → `operating_message` | Register/update the Chinese description for `om.code()` (forces bit 13 = 1); stored name is `"user_error"` |
| `om_register_user_error(uint32_t code, std::string_view description, uint32_t* out_code = nullptr)` → `operating_message` | Same by numeric code (forces bit 13 = 1); calling again for the same code updates its description |
| `om_register_user_error(std::string_view name, std::string_view description, uint32_t* out_code)` → `operating_message` | Allocate (or reuse by name) a user code and register both `name` and `description`; reusing a name returns the existing code and updates its description; empty `name` or null `out_code` returns `om_err_invalid_argument` |
| `om_alloc_user_error_code(std::string_view name, std::string_view description)` → `uint32_t` | One-step allocate/reuse returning the full code (with `0x2000` bit); returns `0` on failure |
| `om_unregister_user_error(uint32_t code)` → `bool` | Unregister a user code; false if not in the user pool or not registered |
| `om_is_user_error_registered(uint32_t code)` → `bool` | Whether the user code is currently registered |
| `om_user_error_count()` → `size_t` | Number of currently registered user codes |

- The low 13 bits (`1..0x1FFF`, i.e. 1..8191) avoid collisions automatically. A full pool returns `om_err_capacity_exceeded`, and allocation/copy failure returns `om_err_out_of_memory` (nothrow allocation throughout). These registration failures are only returned as `operating_message`; they do not call `report_error` or update `last_om_error()`.
- Threading rule: the user table is **not locked internally**. Register/unregister during single-threaded initialization; perform only read-only lookups during concurrent execution.

## Unified error reporting (`report_error`, hook, and `last_om_error`)

Defined in `part/operating_message.hpp`, global namespace:

```cpp
struct om_error_site
{
    const char* subject{nullptr};  // context subject (e.g. type name, allocator name)
    const char* item{nullptr};     // context item (e.g. field name)
    size_t index{0};               // extra numeric value (index, expected code, requested bytes)
    std::source_location loc{std::source_location::current()};
};

using om_error_hook = void (*)(const operating_message& om,
                               const om_error_site& site, void* user) noexcept;

struct om_error_record
{
    operating_message om{};
    om_error_site site{};
};
```

| Interface | Description |
|------|------|
| `report_error(msg::code_tag code, const om_error_site& site = {}, msg_level level = msg_level::error)` → `operating_message` (`noexcept`) | Build a failure `om` (code + level) → unconditionally store `{om, site}` into global `last_om_error()` → call `hook(om, site, user)` synchronously if a hook is set → return `om` |
| `report_error(const operating_message& om, const om_error_site& site = {})` → `operating_message` (`noexcept`) | **If `om.ok()` is true: returns `om` immediately without touching `last_om_error()` or the hook.** Otherwise stores `last_om_error()`, invokes the hook synchronously, and returns `om` (keeping `om`'s original level and code) |
| `set_om_error_hook(om_error_hook hook, void* user = nullptr)` (`noexcept`) | Set the global hook and user pointer; pass `nullptr` for `hook` to disable hook calls (`last_om_error` is still updated) |
| `get_om_error_hook()` → `om_error_hook` (`noexcept`) | Get the current hook function pointer |
| `last_om_error()` → `const om_error_record&` (`noexcept`) | Most recent reported record (fields `.om` and `.site`; `.om` is initially successful) |
| `om_print_chinese_hook(om, site, user)` (`noexcept`) | Ready-made Chinese printing hook: prints `[OM] 中文说明 (英文名, code=..., level=...)` plus non-null `subject`/`item`, non-zero `index`, and source location to `stderr`; install with `set_om_error_hook(&om_print_chinese_hook)` |

> **Site string lifetime**: `site.subject` and `site.item` are stored by raw pointer in `last_om_error()` and passed to the hook. They must point to long-lived strings (string literals, static name buffers), never `c_str()` of temporary `std::string` objects.

> **Thread safety**: the hook pointer, `user` pointer, and `last_om_error()` record are **process-wide plain static variables** (not `thread_local`, non-atomic, no internal locking). Call `set_om_error_hook` during single-threaded initialization. If multiple threads call `report_error` concurrently, accesses to `last_om_error()` race and overwrite each other; protect multi-threaded `report_error` / `last_om_error()` access with your own mutex (for example, lock around `report_error` and copy the record). The `operating_message` returned by value is independent of other threads.

## Non-fatal assertion helpers (`msg` namespace)

In `part/operating_message.hpp`, all `noexcept`:

| Interface | Return type | Behavior |
|------|--------|------|
| `msg::fail_(std::string_view what, std::source_location loc)` | `void` | **No longer calls `std::abort` or `LCF_TRAP`**: calls `report_error(om_err_internal_invariant, {nullptr, nullptr, 0, loc})` (`error` level) and returns normally; `what` is ignored for storage |
| `[[nodiscard]] msg::expect_ok(om, loc = ...)` | `bool` | If `om` fails, calls `report_error(om, {"expect_ok", nullptr, 0, loc})` and returns false; true on success |
| `[[nodiscard]] msg::expect_code(om, expected, loc = ...)` | `bool` | True when `om.is_code(expected)`; otherwise calls `report_error(om, {"expect_code", nullptr, expected, loc})` and returns false (note: if `om` is successful while `expected != 0`, `report_error` skips reporting a successful `om`, so `last_om_error` and the hook are not touched) |
| `[[nodiscard]] msg::expect_fail(om, loc = ...)` | `bool` | True when `om` fails; if `om` unexpectedly succeeds, reports `om_err_internal_invariant` (`subject="expect_fail"`) and returns false |
| `msg::debug_break()` | `void` | **Never triggers a debug trap and never terminates the process**: calls `report_error(om_err_internal_invariant, ...)` through the unified reporting hook (including user callbacks registered with `set_om_error_hook`, where a debugger breakpoint can be placed) and returns normally |

Deprecated compatibility interfaces (`[[deprecated]]`, no-ops or always empty; do not use in new code): `min_level_guard`, `message_snapshot`, `snapshot_of`, `appended_since`, `om_clear_if_over`.

## Example

```cpp
#include "part/operating_message.hpp"
#include <cstdio>

static void on_error(const operating_message& om, const om_error_site& site, void*) noexcept
{
    if (site.subject != nullptr && site.item != nullptr)
    {
        std::fprintf(stderr, "err %u on %s.%s\n", om.code(), site.subject, site.item);
    }
}

void demo()
{
    set_om_error_hook(&on_error);

    operating_message result;
    result.write(om_err_reflect_type_not_found, msg::warn); // first failure kept, hook NOT called
    result.write(om_err_out_of_memory, msg::error);          // ignored: first failure kept

    const operating_message reported =
        report_error(om_err_reflect_frozen, om_error_site{"MyType", "value", 0, std::source_location::current()},
                     msg_level::error);
    std::printf("%s / %s\n", om_error_name(reported).data(), om_error_desc(reported).data());
    std::printf("last_om_error = %s\n", om_error_name(last_om_error().om).data());

    if (!msg::expect_ok(result))
    {
        std::printf("expect_ok reported: %s\n", om_error_desc(last_om_error().om).data());
    }
}
```

## First-failure helpers (defined in `part/om_extensions.hpp`)

`om_write_first_failure` and `om_merge_first_failure` live in `part/om_extensions.hpp` (see [om_extensions](om_extensions)). Like `write_failure`, they keep the first failure on the target object and do not invoke the global hook themselves.

## Usage notes

| Note | Description |
|--------|------|
| No concurrent writes to one object | Use a given `operating_message` instance from one thread at a time |
| First-failure write vs reporting | `write*` / `operator+=` keep the first failure without reporting; call `report_error` to update `last_om_error` and notify the hook |
| No text or site inside the object | Site info is kept only in `last_om_error().site` and passed to the hook during `report_error`; `text()` is always empty |
| Unified string lookup | Global `om_error_name` / `om_error_desc` cover general codes, all 10 reflection codes, and user codes |
