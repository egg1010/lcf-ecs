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
命名空间 `memory`。头文件 `part/memory/oom_handler.hpp`（内部已包含 `part/operating_message.hpp`）。

统一政策：**所有分配失败使用单一错误码 `om_err_out_of_memory`**（英文名 `"out_of_memory"`，中文说明 `"内存分配失败"`），并且 **OOM 处理函数一律不终止程序（不调用 `std::abort` 或 `LCF_TRAP`，也没有 `[[noreturn]]`）**。

`handle_oom` 现在只是统一上报漏斗：通知兼容 OOM 钩子（若设置）→ 调全局 `report_error`（写入 `last_om_error()` 并触发 `om_error_hook`，若设置）→ 正常返回。它本身不再打印 `[OOM]` 文本行，也不替调用方决定如何收尾。调用方拿到返回后必须走自身失败通道（返回 `nullptr` / `false` / 空哨兵，或返回带失败码的 `operating_message`）。

## 接口

全部函数均 `noexcept`：

| 接口 | 返回值 | 说明 |
|------|--------|------|
| `using oom_hook = void (*)(size_t requested_bytes, const char* allocator_name) noexcept;` | — | OOM 兼容通知钩子类型 |
| `set_oom_hook(oom_hook hook)` | `void` | 设置兼容 OOM 钩子；传 `nullptr` 注销。钩子仅做通知，调用后 `handle_oom` 仍会返回 |
| `oom_hook_slot()` | `oom_hook&` | 返回当前进程共享的钩子槽引用（`set_oom_hook` 内部即写此槽） |
| `handle_oom(size_t requested_bytes, const char* allocator_name, std::source_location loc = std::source_location::current())` | `void` | 统一漏斗：① 若已设置 `oom_hook` 则先调 `hook(requested_bytes, allocator_name)`；② 调 `::report_error(om_err_out_of_memory, om_error_site{allocator_name, nullptr, requested_bytes, loc}, msg_level::error)`（写 `last_om_error()` 并同步触发 `om_error_hook`）；③ 正常返回。`allocator_name` 可为 `nullptr`（此时 `site.subject` 为 `nullptr`） |
| `handle_oom(size_t requested_bytes, const char* allocator_name, operating_message& error, std::source_location loc = std::source_location::current())` | `void` | 先调 `error.write_failure(om_err_out_of_memory.code, msg_level::error, loc)`（写入 `error` 时遵循首错不覆盖，若 `error` 已失败则不改 `error`），再执行上面三参数 `handle_oom` 的完整上报与返回流程 |
| `handle_oom_recoverable(size_t requested_bytes, const char* allocator_name, std::source_location loc = std::source_location::current())`（`[[nodiscard]]`） | `bool` | 调用三参数 `handle_oom(requested_bytes, allocator_name, loc)` 通知一次后**固定返回 `false`**（不再检查是否注册钩子、不再转入任何终止分支）。用于 `return` 语句一行完成“上报 + 返回失败哨兵” |

补充说明：

- **`error` 首错不覆盖、`last_om_error` 每次覆盖**：四参数 `handle_oom` 写入调用方的 `error` 时保留 `error` 已有首错；但它随后调用的 `report_error` 会无条件更新 `last_om_error()` 并触发 `om_error_hook`（细节见 [operating_message](operating_message)）。
- **新代码优先用 `om_error_hook`**：`oom_hook` 为兼容接口。若只需在一个地方处理所有错误（含 OOM），直接 `set_om_error_hook(...)` 过滤 `om.code() == om_err_out_of_memory.code` 即可（此时 `site.subject` 是分配器名、`site.index` 是请求字节数、`site.loc` 是出错源码位置）；同时设置了 `oom_hook` 和 `om_error_hook` 时两者都会被调用。`handle_oom` 本身不额外打印文本，需要控制台中文诊断可挂 `set_om_error_hook(&om_print_chinese_hook)`。
- **容量超限**：容量溢出由相应容器/分配器上报 `om_err_capacity_exceeded` 并返回失败哨兵，不由 `handle_oom` 处理，同样不触发 `LCF_TRAP`。
- **钩子仅通知且不保证只调一次**：同一次分配失败可能在内层池与外层分配器各通知一次，钩子实现应幂等；钩子无法“批准恢复分配”或阻止 `handle_oom` 返回后调用方返回失败。
- **线程安全**：`oom_hook_slot()` 是普通非原子静态变量，`set_oom_hook` 请在单线程初始化阶段调用；`report_error` 对 `last_om_error()` 与全局钩子的并发写入规则同 `operating_message` 页（多线程并发上报 `last_om_error()` 需外部加锁保护）。

## 使用

标准写法如下（含可选钩子注册）：

```cpp
#include "part/memory/oom_handler.hpp"
#include <cstdio>
#include <cstdlib>

// 可选：兼容 OOM 钩子（仅通知）
void on_oom(size_t requested_bytes, const char* allocator_name) noexcept
{
    std::fprintf(stderr, "oom: %s requested %zu bytes\n",
                 allocator_name ? allocator_name : "unknown", requested_bytes);
}

// 写法 1：不带 out 参数的 handle_oom —— 上报后返回 nullptr
void* alloc_or_null(size_t n)
{
    void* p = std::malloc(n);
    if (!p)
    {
        memory::handle_oom(n, "alloc_or_null");
    }
    return p; // p 失败时为 nullptr
}

// 写法 2：带 operating_message& 的 handle_oom —— 同时写调用方的错误对象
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

// 写法 3：handle_oom_recoverable 固定返回 false，一行完成上报并返回 false
bool ensure_capacity(size_t bytes)
{
    void* p = std::realloc(nullptr, bytes);
    if (!p)
    {
        return memory::handle_oom_recoverable(bytes, "ensure_capacity"); // 上报后返回 false
    }
    std::free(p);
    return true;
}

// 可选：使用统一 om_error_hook 接收所有错误（包括 OOM）
void on_any_om_error(const operating_message& om, const om_error_site& site, void*) noexcept
{
    if (om.code() == om_err_out_of_memory.code)
    {
        // site.subject = 分配器名（可能为 nullptr），site.index = 请求字节数
        std::fprintf(stderr, "OOM bytes=%zu\n", site.index);
    }
}

void init_hooks()
{
    memory::set_oom_hook(on_oom);                // 可选，传 nullptr 可注销
    set_om_error_hook(&on_any_om_error);         // 可选，与 oom_hook 独立工作
}
```

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 以为 `handle_oom` 会打印 `[OOM]` 文本行或终止程序 | 新版既不打印也不终止，静默更新 `last_om_error()`（除非设置了钩子） | 检查返回哨兵与 `operating_message`；需要日志时在 `om_error_hook` 中输出 |
| 调用 `handle_oom` 后忽略失败、继续使用未分配到的指针 | 内存并未分配成功，继续使用空指针是未定义行为 | 调用后必须立即 `return nullptr` / `return false` / 返回错误 `om` |
| 认为 `handle_oom_recoverable` 在未设钩子时才会返回 false | 现在它**无条件**调 `handle_oom` 并返回 false | 把它当“上报后返回 false”的简写（`return handle_oom_recoverable(...)`）使用 |
| 在钩子内做非幂等状态累加 | 同一失败可能在内层池与外层分配器重复通知 | 钩子只做幂等记录或原子计数，必要时按现场去重 |
| 依赖 `handle_oom` 覆盖 `operating_message&` 里已有的首错 | 写入 `error` 遵循首错不覆盖 | 如需新错误码请先用新的 `operating_message` 或先 `error.reset()` |
