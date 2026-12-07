#pragma once
// OOM 统一处理（全 part 统一政策）:
// - 单一错误码: 所有分配失败统一 om_err_out_of_memory（"out_of_memory"）。
// - 单一致命漏斗 handle_oom: 调用方无失败通道（假定分配必成功）的站点一律走这里:
//   输出诊断（含错误码名 out_of_memory）→ 若已注册 oom_hook 则先触发钩子（仅统一通知,
//   不改变致命语义）→ std::abort。项目禁止异常, 致命站点注册钩子后也保持终止。
// - 单一可恢复漏斗 handle_oom_recoverable: API 本身返回失败哨兵（nullptr/0/false）
//   或带 operating_message& 的站点走这里: 有钩子→通知后返回 false, 调用方返回失败哨兵
//   （有 om& 则 write_failure(om_err_out_of_memory.code, msg_level::error, site)）;
//   无钩子→转入 handle_oom 致命。有钩子时直接 return, 不再进 handle_oom,
//   故同一次失败不会经两个漏斗重复触发钩子。
// - 钩子仅通知: 同一次失败可能在内层池与外层分配器各通知一次, 钩子实现应幂等。
// - 越界/溢出/不变量类终止不属于 OOM, 不走本漏斗（保留原 LCF_TRAP/abort）。

#include <cstdio>
#include <cstdlib>
#include <cstddef>
#include <source_location>
#include "../force_inline.hpp"
#include "../operating_message.hpp"

namespace memory {

// OOM 通知钩子: 致命漏斗 abort 前统一通知; 可恢复漏斗注册后不再 abort
using oom_hook = void (*)(size_t requested_bytes, const char* allocator_name) noexcept;

// 函数局部 static: 头文件多编译单元共享同一钩子槽
inline oom_hook& oom_hook_slot() noexcept
{
    static oom_hook hook = nullptr;
    return hook;
}

inline void set_oom_hook(oom_hook hook) noexcept
{
    oom_hook_slot() = hook;
}

[[noreturn]] LCF_FORCE_INLINE void handle_oom(
    size_t requested_bytes,
    const char* allocator_name,
    std::source_location loc = std::source_location::current()) noexcept
{
    std::fprintf(stderr,
        "[OOM] 内存分配失败 (错误码: out_of_memory)\n"
        "  分配器: %s\n"
        "  请求字节: %zu\n"
        "  位置: %s:%lu\n"
        "  函数: %s\n",
        allocator_name ? allocator_name : "unknown",
        requested_bytes,
        loc.file_name(), static_cast<unsigned long>(loc.line()), loc.function_name());
    std::fflush(stderr);
    // 统一通知: 致命站点在 abort 前触发钩子（仅通知, 不改变终止结果）
    if (const oom_hook hook = oom_hook_slot()) [[unlikely]]
    {
        hook(requested_bytes, allocator_name);
    }
    std::abort();
}

[[noreturn]] LCF_FORCE_INLINE void handle_oom(
    size_t requested_bytes,
    const char* allocator_name,
    operating_message& error,
    std::source_location loc = std::source_location::current()) noexcept
{
    error.write_failure(om_err_out_of_memory.code, msg_level::error, loc);
    std::fprintf(stderr,
        "[OOM] 内存分配失败 (错误码: out_of_memory): %s, 请求 %zu 字节, 位置 %s:%lu\n",
        allocator_name ? allocator_name : "unknown",
        requested_bytes,
        loc.file_name(), static_cast<unsigned long>(loc.line()));
    std::fflush(stderr);
    // 统一通知: 致命站点在 abort 前触发钩子（仅通知, 不改变终止结果）
    if (const oom_hook hook = oom_hook_slot()) [[unlikely]]
    {
        hook(requested_bytes, allocator_name);
    }
    std::abort();
}

// 有钩子: 通知后返回 false, 调用方返回 nullptr 并经 operating_message 上报
// 无钩子: 保持旧行为, 诊断后 abort
[[nodiscard]] inline bool handle_oom_recoverable(
    size_t requested_bytes,
    const char* allocator_name,
    std::source_location loc = std::source_location::current()) noexcept
{
    const oom_hook hook = oom_hook_slot();
    if (hook) [[unlikely]]
    {
        hook(requested_bytes, allocator_name);
        return false;
    }
    handle_oom(requested_bytes, allocator_name, loc);
}

} // namespace memory
