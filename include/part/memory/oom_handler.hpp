#pragma once
// OOM 统一处理（不终止政策）:
// - 单一错误码: 所有分配失败统一 om_err_out_of_memory（"out_of_memory"）。
// - 统一上报漏斗 handle_oom: 触发 legacy oom_hook（若注册）与统一 report_error
//   （om_error_hook / last_om_error）后返回, 绝不 abort。调用方拿到返回后走自身
//   失败通道（nullptr / false / 原缓冲不变 / 空哨兵）。
// - 可恢复漏斗 handle_oom_recoverable: 调 handle_oom 通知一次后返回 false,
//   调用方返回失败哨兵（有 om& 则写 out_of_memory）。
// - 钩子仅通知: 同一次失败可能在内层池与外层分配器各通知一次, 钩子实现应幂等。
// - 容量溢出上报 om_err_capacity_exceeded 后返回失败哨兵, 不 LCF_TRAP。

#include <cstdio>
#include <cstdlib>
#include <cstddef>
#include <source_location>
#include "../force_inline.hpp"
#include "../operating_message.hpp"

namespace memory {

// OOM 通知钩子: OOM 上报时通知一次 (兼容旧接口; 新代码可直接用 om_error_hook)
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

LCF_FORCE_INLINE void handle_oom(
    size_t requested_bytes,
    const char* allocator_name,
    std::source_location loc = std::source_location::current()) noexcept
{
    if (const oom_hook hook = oom_hook_slot()) [[unlikely]]
    {
        hook(requested_bytes, allocator_name);
    }
    ::report_error(om_err_out_of_memory,
                   ::om_error_site{allocator_name, nullptr, requested_bytes, loc},
                   msg_level::error);
}

LCF_FORCE_INLINE void handle_oom(
    size_t requested_bytes,
    const char* allocator_name,
    operating_message& error,
    std::source_location loc = std::source_location::current()) noexcept
{
    error.write_failure(om_err_out_of_memory.code, msg_level::error, loc);
    handle_oom(requested_bytes, allocator_name, loc);
}

[[nodiscard]] inline bool handle_oom_recoverable(
    size_t requested_bytes,
    const char* allocator_name,
    std::source_location loc = std::source_location::current()) noexcept
{
    handle_oom(requested_bytes, allocator_name, loc);
    return false;
}

} // namespace memory
