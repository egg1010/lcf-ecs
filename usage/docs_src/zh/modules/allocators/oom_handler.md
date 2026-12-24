---
id: oom_handler
title: "oom_handler — OOM 处理"
band: modules
group: allocators
group_title: "内存分配器"
group_title_en: "Memory Allocators"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 6
icon: O
header: "part/memory/oom_handler.hpp"
---
命名空间 `memory`。

统一政策：所有内存分配失败使用单一错误码 `om_err_out_of_memory`（字符串 "out_of_memory"）。按调用方是否有失败通道分两类站点：

- **致命站点**（调用方假定分配必成功，如容器扩容、默认构造）：走 `handle_oom` —— 输出诊断 → 若已注册钩子则先触发钩子 → 终止程序（`std::abort`）。注册钩子不改变终止结果。
- **可恢复站点**（API 本身返回失败哨兵或带 `operating_message&`）：走 `handle_oom_recoverable` —— 已注册钩子时通知钩子并返回 false，调用方据此返回失败哨兵（nullptr/0/false，有 `operating_message&` 则写入 `om_err_out_of_memory`）；未注册钩子时转入致命 `handle_oom`。

诊断首行含 `[OOM]` 与错误码名 `out_of_memory`，并给出分配器名、请求字节数与源码位置。

## 接口

| 接口 | 说明 |
|------|------|
| `using oom_hook = void (*)(size_t requested_bytes, const char* allocator_name) noexcept;` | OOM 通知钩子类型 |
| `set_oom_hook(oom_hook hook)` | 注册钩子；传 nullptr 注销。钩子仅通知，不改变致命站点的终止结果 |
| `handle_oom(size_t requested_bytes, const char* allocator_name, std::source_location loc = std::source_location::current())` | 致命漏斗：输出 OOM 诊断 → 若已注册钩子则触发钩子 → 终止程序；`allocator_name` 可为 nullptr |
| `handle_oom(size_t requested_bytes, const char* allocator_name, operating_message& error, std::source_location loc = std::source_location::current())` | 同上，并先向 `error` 写入 `om_err_out_of_memory`（error 级） |
| `handle_oom_recoverable(size_t requested_bytes, const char* allocator_name, std::source_location loc = std::source_location::current())` | 可恢复漏斗：已注册钩子 → 触发钩子并返回 false；未注册钩子 → 转入致命 `handle_oom`。返回值标记 `[[nodiscard]]` |

> 注：两个 `handle_oom` 重载均标记 `[[noreturn]]`，调用后不会返回。
>
> 钩子仅通知：同一次失败可能在内层池与外层分配器各通知一次，钩子实现应幂等。

## 使用

```cpp
using namespace memory;

// 注册 OOM 通知钩子（仅通知；致命站点仍会终止）
void on_oom(size_t requested_bytes, const char* allocator_name) noexcept
{
    std::fprintf(stderr, "oom: %s requested %zu bytes\n",
                 allocator_name ? allocator_name : "unknown", requested_bytes);
}
set_oom_hook(on_oom);
// set_oom_hook(nullptr);  // 注销钩子

void* custom_alloc(size_t n)
{
    void* p = std::malloc(n);
    if (!p)
    {
        handle_oom(n, "custom_alloc");
    }
    return p;
}

// 包装函数可透传调用处的位置信息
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

// 可恢复站点：失败返回 nullptr 并上报错误码（需已注册钩子，否则转入致命终止）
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

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 期望 `handle_oom` 返回后继续执行 | 调用后程序终止 | 在调用前完成必要的状态清理 |
| 对可恢复的分配失败误用 `handle_oom` | 会终止程序 | 可恢复场景用 `handle_oom_recoverable` 或检查分配接口的 nullptr 返回值 |
| 注册钩子期望阻止致命站点终止 | 钩子仅通知，致命站点仍终止 | 在钩子内做必要清理；需要可恢复时改用带失败通道的接口 |
| 钩子实现不幂等 | 同一次失败可能在内层池与外层分配器各通知一次 | 钩子对同一失败的重复通知做幂等处理 |
