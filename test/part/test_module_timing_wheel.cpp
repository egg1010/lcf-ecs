// test_module_timing_wheel.cpp - 模块功能测试: timing_wheel 大跳跃/取消/回绕 + scheduler 空任务守卫
#include "test_common.hpp"
#include "include/part/time/timing_wheel.hpp"
#include "include/part/time/timer_scheduler.hpp"
#include <cstdint>

namespace
{
std::uint32_t g_fired = 0;

void count_callback(void*, timer_node*) noexcept
{
    ++g_fired;
}

void empty_probe() noexcept
{
}
}

int main()
{
    t_begin("test_module_timing_wheel — 模块功能测试: timing_wheel / scheduler 守卫");

    constexpr std::uint64_t tick = timing_wheel_tick_ns;
    constexpr std::uint64_t wrap = 1ull << (timing_wheel_slot_bits * timing_wheel_levels);

    t_section(1, "基本触发");
    {
        g_fired = 0;
        timing_wheel wheel;
        t_check("create", wheel.create(8, count_callback, nullptr, 0));
        timer_node nodes[2]{};
        t_check("add 5ms", wheel.add(nodes[0], 5 * tick));
        t_check("add 10ms", wheel.add(nodes[1], 10 * tick));
        t_check("6ms 触发 1", wheel.advance(6 * tick) == 1);
        t_check("11ms 触发 1", wheel.advance(11 * tick) == 1);
        t_check("全部清空", wheel.size() == 0 && g_fired == 2);
    }

    t_section(2, "取消边界");
    {
        g_fired = 0;
        timing_wheel wheel;
        (void)wheel.create(8, count_callback, nullptr, 0);
        timer_node nodes[3]{};
        (void)wheel.add(nodes[0], 5 * tick);
        (void)wheel.add(nodes[1], 6 * tick);
        (void)wheel.add(nodes[2], 7 * tick);
        t_check("取消中间节点", wheel.cancel(nodes[1]));
        t_check("重复取消失败", !wheel.cancel(nodes[1]));
        t_check("推进只触发 2", wheel.advance(10 * tick) == 2 && g_fired == 2);
        t_check("已触发节点取消失败", !wheel.cancel(nodes[0]));
        t_check("取消后可重新 add", wheel.add(nodes[1], tick));
    }

    t_section(3, "回绕: delay 超过一圈不丢任务 (T1)");
    {
        g_fired = 0;
        timing_wheel wheel;
        (void)wheel.create(8, count_callback, nullptr, 0);
        timer_node nodes[2]{};
        t_check("add 一圈+10 tick", wheel.add(nodes[0], (wrap + 10) * tick));
        t_check("add 两圈+5 tick", wheel.add(nodes[1], (2 * wrap + 5) * tick));
        t_check("大跳跃全部触发", wheel.advance((2 * wrap + 11) * tick) == 2);
        t_check("计数归零", wheel.size() == 0 && g_fired == 2);
    }

    t_section(4, "大跳跃保留未过期任务 (T1)");
    {
        g_fired = 0;
        timing_wheel wheel;
        (void)wheel.create(8, count_callback, nullptr, 0);
        timer_node node{};
        t_check("add 三圈", wheel.add(node, 3 * wrap * tick));
        t_check("跳一圈不触发", wheel.advance((wrap + 1) * tick) == 0);
        t_check("任务仍在轮中", wheel.size() == 1 && node.active_);
        t_check("再跳到过期触发", wheel.advance((3 * wrap + 1) * tick) == 1);
        t_check("计数归零", wheel.size() == 0 && g_fired == 1);
    }

    t_section(5, "空轮大跳跃后可继续使用");
    {
        g_fired = 0;
        timing_wheel wheel;
        (void)wheel.create(8, count_callback, nullptr, 0);
        t_check("空轮跳 2^40 ns", wheel.advance(1ull << 40) == 0);
        timer_node node{};
        t_check("跳跃后 add", wheel.add(node, tick));
        t_check("跳跃后触发", wheel.advance((1ull << 40) + 2 * tick) == 1);
    }

    t_section(6, "容量边界");
    {
        timing_wheel wheel;
        (void)wheel.create(2, count_callback, nullptr, 0);
        timer_node nodes[3]{};
        t_check("add 2 个", wheel.add(nodes[0], tick) && wheel.add(nodes[1], tick));
        t_check("超容量拒绝", !wheel.add(nodes[2], tick));
        t_check("取消后可 add", wheel.cancel(nodes[0]) && wheel.add(nodes[2], tick));
        t_check("重复 add 拒绝", !wheel.add(nodes[1], tick));
        wheel.destroy();
        t_check("destroy 清空", wheel.size() == 0 && !nodes[1].active_ && !nodes[2].active_);
    }

    t_section(7, "scheduler 空任务守卫 (T3)");
    {
        timer::scheduler sched;
        t_fun<void()> empty_task(nullptr);
        t_check("空任务 once 拒绝",
                sched.schedule_after(1.0, empty_task) == timer::scheduler::invalid_id);
        t_check("空任务周期拒绝",
                sched.schedule_every(1.0, empty_task) == timer::scheduler::invalid_id);
        t_check("拒绝后无挂起", sched.pending_count() == 0);
        t_check("合法任务接受",
                sched.schedule_after(1.0, t_fun<void()>(empty_probe))
                    != timer::scheduler::invalid_id);
    }

    return t_end("timing_wheel ");
}