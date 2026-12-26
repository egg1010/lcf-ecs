---
id: om_extensions
title: "om_extensions — Error catalog and diagnostics"
band: modules
group: tools
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 7
icon: O
header: "part/om_extensions.hpp"
---
Header: `part/om_extensions.hpp` (which already includes `part/operating_message.hpp`). Interfaces on this page are in the global namespace. The catalog is a compile-time constant; history and logger instances are owned by the caller.

## Which header defines what

| Interface | Header |
|------|------------|
| `om_error_entry`, `om_error_catalog`, `om_error_catalog_count`, `om_catalog_codes_unique()`, `om_catalog_names_unique()` | `part/operating_message.hpp` |
| `om_error_name` / `om_error_desc` (`uint32_t` and `const operating_message&` overloads) and `om_error_name_cstr` / `om_error_desc_cstr` | `part/operating_message.hpp` |
| `om_error_site`, `om_error_record`, `om_error_hook`, `set_om_error_hook`, `get_om_error_hook`, `report_error`, `last_om_error`, `om_print_chinese_hook` | `part/operating_message.hpp` |
| `om_write_first_failure`, `om_merge_first_failure` | `part/om_extensions.hpp` |
| `om_record`, `om_history`, `om_history_*`, `om_logger`, `om_sink_fn` | `part/om_extensions.hpp` |

> To look up error strings, report errors, or read the catalog, include `part/operating_message.hpp` alone. You need `part/om_extensions.hpp` for the first-failure pointer helper, ring history, or `om_logger`. The `reflect::error_name` / `reflect::error_desc` helpers (`reflection/base/foundation.hpp`) are inline forwards to `::om_error_name` / `::om_error_desc`; prefer the global functions.

## Error code catalog

The catalog expands `LCF_OM_ERROR_LIST` from `part/operating_message.hpp` and stays in sync with `om_err_*` constants: **33 entries** (23 general codes + 10 `reflect_*` codes), library codes only (bit 13 = 0; `om_err_none` is excluded). The catalog is `constexpr`; `om_error_name` / `om_error_desc` are non-`constexpr` runtime lookups that also consult the user error-code table.

| Interface | Description |
|------|------|
| `om_error_entry` | Catalog row: `uint32_t code`, `std::string_view name`, `std::string_view description` |
| `inline constexpr om_error_entry om_error_catalog[]` | Compile-time catalog array (33 entries, all `reflect_*` codes included) |
| `inline constexpr size_t om_error_catalog_count` | Number of catalog entries (33) |
| `om_catalog_codes_unique()` → `bool` (`constexpr`) | Whether all catalog codes are distinct |
| `om_catalog_names_unique()` → `bool` (`constexpr`) | Whether all catalog names are distinct |

String lookup example (`part/operating_message.hpp`, global namespace):

```cpp
std::string_view en = om_error_name(om); // "ok" on success; catalog name; registered name or "user_error" for user codes
std::string_view zh = om_error_desc(om); // "成功" on success; Chinese description; registered desc or "用户自定义错误" for user codes
// Also accepts raw uint32_t codes: om_error_name(code), om_error_desc(code)
```

## First-failure helpers

Write only to the target `operating_message` (keeping its first failure) and never invoke the `report_error` hook:

| Interface | Description |
|------|------|
| `om_write_first_failure(operating_message* dst, bool failed, msg_level level, msg::code_tag code, std::source_location site, std::string_view text = {})` → `bool` (`noexcept`) | When `failed == true`, `dst != nullptr`, and `*dst` is currently successful, writes `code` and `level` and returns true; otherwise returns false. `text` is not stored (even when non-empty it only calls `write_failure_text`, which stores code and level only) |
| `om_merge_first_failure(operating_message& dst, const operating_message& src)` → `bool` (`noexcept`) | Copies `src` into `dst` and returns true only when `dst` is currently successful and `src` failed; otherwise leaves `dst` unchanged and returns false |

## Ring history

| Interface | Description |
|------|------|
| `om_record` | One record: `msg_level level` / `uint32_t code` / `uint16_t msg_len` / `char msg_buf[64]` |
| `om_history` | `ring_buffer<om_record, 1024>` (fixed capacity 1024; oldest records overwritten) |
| `om_history_push(hist, om, lv = msg_level::info)` → `void` (`noexcept`) | Appends a record with `level = lv` and `code = om.code()`; `msg_len` is 0 because `text()` is always empty |
| `om_history_visit(hist, handler)` → `size_t` (`noexcept`) | Read-only traversal calling `handler(level, code, text)` (`text` is always empty); returns number of visited records |
| `om_history_flush(hist, handler)` → `size_t` (`noexcept`) | Pops records in runs and hands them to `handler(level, code, text)`; returns number of popped records |
| `om_history_dropped(hist)` → `uint64_t` (`noexcept`) | Number of records dropped by ring overwrite |

## Message logger

| Interface | Description |
|------|------|
| `om_sink_fn` | Callback type `void(msg_level, uint32_t, std::string_view)` |
| `om_logger(om_history* sink = nullptr, om_sink_fn cb = nullptr)` | Construct with an optional history buffer and/or callback (both may be null) |
| `write(lv, sw, args...)` → `void` (`noexcept`) | Calls `clear_message()` (a no-op), writes `msg::level_tag{lv}` and `args` (such as `om_err_*`) into the inner `operating_message` with success flag `sw` (`false` records a tag code, still subject to the inner object's first-failure rule), then publishes: invokes `cb(lv, om_.code(), om_.text())` and pushes to `sink` if set |
| `code()` / `inner()` / `take()` | Read current error code / access inner `operating_message&` / take the `operating_message` by value |
| `text()` / `operator bool` | Always empty `string_view` / whether the inner message is successful |

Note: `write` does not `reset()` the inner error code (`clear_message()` is a no-op), so an earlier failure code is kept on later `write` calls. Call `logger.inner().reset()` before writing a fresh independent status when you want to clear previous state.

```cpp
#include "part/om_extensions.hpp"
#include <cstdio>

om_history hist;
om_logger logger(&hist, [](msg_level, uint32_t code, std::string_view) {
    std::printf("code=%u name=%.*s\n", code,
                static_cast<int>(om_error_name(code).size()), om_error_name(code).data());
});

logger.write(msg_level::error, false, om_err_not_found);   // record one failure
std::printf("history=%zu\n", hist.size());                 // 1
```

## Deprecated compatibility interfaces

`om_scope_timer`, `om_scope_cycles`, and `om_logger::write_fmt` are marked `[[deprecated]]` and are no-ops on text/error-code state. Do not use them in new code.

## Usage limits

| Wrong | Problem | Right |
|---------|---------|-------|
| Assuming `om_error_catalog` is in `om_extensions.hpp` or that `om_error_name` is `constexpr` | Wrong header or constant-expression compile failure | Both catalog and `om_error_name`/`om_error_desc` are in `part/operating_message.hpp`; call `om_error_name` at runtime |
| Expecting `om_error_catalog` to list user codes | It contains only the 33 library codes | Use `om_error_name(om)` / `om_error_desc(om)` to cover both pools too (dispatches by `bit13`: user table when `bit13=1`, catalog when `bit13=0`) |
| Treating `om_history` as an unbounded log or relying on record text | Capacity is 1024; record text is always empty | Drain with `om_history_flush`; use `code`/`level` and look up strings via `om_error_desc(code)` |
| Sharing one `om_logger` across threads or mutating the user-code table concurrently | Neither is internally synchronized | Keep one `om_logger` per thread; register user codes during single-threaded initialization |
