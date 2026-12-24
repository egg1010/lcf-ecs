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
Header: `part/om_extensions.hpp`. Global namespace. The catalog is a compile-time constant; history and logger instances are owned by the caller.

## Error catalog

The catalog expands the error list of `operating_message.hpp` and stays in sync with the `om_err_*` constants.

| Interface | Description |
|------|------|
| `om_error_entry` | Catalog row: `code` / `name` / `description` |
| `om_error_catalog` | Compile-time catalog array |
| `om_error_catalog_count` | Number of catalog entries |
| `om_catalog_codes_unique()` | Whether all catalog codes are distinct (`constexpr`) |
| `om_catalog_names_unique()` | Whether all catalog names are distinct (`constexpr`) |

## Ring history

| Interface | Description |
|------|------|
| `om_record` | One record: `level` / `code` / `msg_len` / `msg_buf[64]` |
| `om_history` | `ring_buffer<om_record, 1024>` |
| `om_history_push(hist, om, lv)` | Append a record; `lv` defaults to `msg_level::info` |
| `om_history_visit(hist, handler)` | Read-only traversal calling `handler(level, code, text)`; returns the number of visited records |
| `om_history_flush(hist, handler)` | Pop in batches and hand them to `handler`; returns the number of popped records |
| `om_history_dropped(hist)` | Number of records dropped by ring overwrite |

## Message logger

| Interface | Description |
|------|------|
| `om_sink_fn` | Callback type `void(msg_level, uint32_t, std::string_view)` |
| `om_logger(sink, cb)` | Construct, optionally bound to a history and a callback |
| `write(lv, sw, args...)` | Build and publish one message; `sw` is the success flag, and `false` records the code carried by a `msg::code_tag` |
| `code()` / `inner()` / `take()` | Read the code / access the inner `operating_message` / take the message |
| `operator bool` | Whether the inner message succeeded |

```cpp
om_history hist;
om_logger logger(&hist, [](msg_level, uint32_t code, std::string_view) {
    std::printf("code=%u\n", code);
});

logger.write(msg_level::error, false, om_err_not_found);   // record one failure
std::printf("history=%zu\n", hist.size());
```

## Usage limits

| Wrong | Problem | Right |
|---------|---------|-------|
| Treating `om_history` as an unbounded log | Capacity is fixed at 1024; the oldest records are overwritten | Drain it regularly with `om_history_flush` |
| Relying on record text | The text feature was removed and `text()` is always empty | Use `level` and `code` only |
| Sharing one `om_logger` across threads | The instance is not internally synchronized | Keep one per thread |
