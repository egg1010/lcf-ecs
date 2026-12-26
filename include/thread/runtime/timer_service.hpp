#pragma once
#include <thread>
// 定时服务：提供单调时钟与下次到期的建议睡眠窗口（与周期任务、协程睡眠共用）。

#include <chrono>
#include <cstdint>

namespace thread
{
namespace detail
{
class timer_service
{
public:
    [[nodiscard]] std::uint64_t now() const noexcept
    {
        return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    }

    static void sleep_short() noexcept { std::this_thread::yield(); }
};
} // namespace detail
} // namespace thread
