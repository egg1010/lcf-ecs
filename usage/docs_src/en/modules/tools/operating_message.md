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
One object per call, describing only the most recent failure.

- 2 bytes, trivially copyable, no allocation on the failure path
- 14-bit error code, returned by `code()`, 0 means success
- 2-bit level, returned by `level()`: debug / info / warn / error

## msg_level

```cpp
enum class msg_level : uint8_t {
    debug = 0,
    info  = 1,
    warn  = 2,
    error = 3
};
```

## Interfaces

| Interface | Description |
|------|------|
| `ok()` / `operator bool()` | Whether it succeeded |
| `code()` | Error code, 0 on success |
| `is_code(c)` | Test the error code |
| `level()` | Level of this failure |
| `write_failure(code, level)` | Record a failure, keeping the first failure |
| `write(false, code, level)` | Tagged failure write |
| `check(cond, ...)` | Write and return false when the condition does not hold |
| `operator+=(other)` | Merge, keeping the first failure |
| `reset()` | Restore to success |

## Usage

```cpp
const operating_message result = manager.add(e, position{1.0f, 2.0f, 3.0f});
if (!result)
{
    std::string_view name = om_error_name(result.code());
    std::fprintf(stderr, "add failed: %.*s level=%d\n",
                 static_cast<int>(name.size()), name.data(),
                 static_cast<int>(result.level()));
}
```

## Error codes

| Constant | Meaning |
|------|------|
| `om_err_type_mismatch` | Type mismatch |
| `om_err_invalid_entity` | Invalid entity |
| `om_err_version_mismatch` | Version mismatch |
| `om_err_out_of_range` | Index out of range |
| `om_err_null_pointer` | Null pointer |
| `om_err_capacity_exceeded` | Capacity exceeded |
| `om_err_not_found` | Not found |
| `om_err_already_exists` | Already exists |
| `om_err_out_of_memory` | Memory allocation failed |
| `om_err_invalid_argument` | Invalid argument |
| `om_err_unsupported_operation` | Not supported in the current mode |
| `om_err_cancelled` | Cancelled |
| `om_err_timeout` | Wait timed out |
| `om_err_not_running` | Target not started |
| `om_err_shutting_down` | Shutting down |
| `om_err_queue_full` | Queue full |
| `om_err_decode_failed` | Decode failed |
| `om_err_io_failed` | IO failed |
| `om_err_checksum_failed` | Checksum failed |
| `om_err_spawn_failed` | Failed to create the execution body |
| `om_err_internal_invariant` | Internal invariant violated |
| `om_err_task_body_faulted` | Task body threw during execution |

Custom error codes are generated with `om_user_error_code("my_error")`; the caller stores the name itself. Library codes and custom codes live in two separate pools and never overlap; `om_pool_of(code)` returns `0` for a library code and `1` for a custom code.

## First-failure helpers

Chain and pipeline executions share one error object per run and keep only the first failure:

```cpp
operating_message error;
if (!stage1(in, mid))
{
    return false;
}
if (!stage2(mid, out))
{
    return false;
}
```

| Interface | Description |
|------|------|
| `om_write_first_failure(dst, failed, level, code, site)` | Write the first failure when the destination is successful and return true; return false on failure or an empty destination |
| `om_merge_first_failure(dst, src)` | Copy the first failure of src when the destination is successful; does not overwrite an already failed destination |

## Name lookup

| Interface | Description |
|------|------|
| `om_error_name(code)` | Look up a name in the compile-time catalog; returns `"user_error"` for codes in the custom pool and `"unknown"` for other missing codes |
| `om_error_desc(code)` | Look up a description in the compile-time catalog; returns `用户自定义错误` for codes in the custom pool |

## Usage notes

| Note | Description |
|--------|------|
| No concurrent writes to the same object | One object is used in one thread only |
| No location information | Troubleshooting relies on error code names and the call stack |
| No allocation on the failure path | No heap allocation at all |
| No global state | Statistics, deduplication and recovery policies are implemented with caller-owned containers |
