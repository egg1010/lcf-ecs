// test_perf_thread.cpp - 性能测试: thread 模块
#include "test_common.hpp"
#include "include/thread/manager.hpp"

#include <cstdint>
#include <memory>

using namespace thread;

namespace
{
struct perf_tag
{
    static constexpr execution_mode mode = execution_mode::ordered;
};

struct perf_tag_dst
{
    static constexpr execution_mode mode = execution_mode::ordered;
};

volatile std::uint64_t g_sink = 0;

void empty_task() noexcept { g_sink = g_sink + 1; }

void range_sum(std::uint64_t begin, std::uint64_t end) noexcept
{
    std::uint64_t sum = 0;
    for (std::uint64_t i = begin; i < end; ++i)
    {
        sum += i;
    }
    g_sink = g_sink + sum;
}
} // namespace

int main()
{
    t_begin("test_perf_thread — 性能测试: thread 模块 (百万为单位)");

    constexpr std::uint64_t N = 20000;

    t_section(1, "add_task 入表");
    {
        std::unique_ptr<manager> m;
        double ms = t_bench_best_ms([&]() { m = std::make_unique<manager>(); },
                                    [&]() {
            for (std::uint64_t i = 0; i < N; ++i)
            {
                task_config config{};
                config.instance = static_cast<std::uint32_t>(i);
                (void)m->add_task<perf_tag, &empty_task>(config);
            }
        }, 3);
        t_perf("add_task 同函数多实例 2e4", N, ms);
        t_check("add_task 入表数量", m->task_count<perf_tag>() == N);
    }

    t_section(2, "run_until_idle 调度");
    {
        std::unique_ptr<manager> m;
        double ms = t_bench_best_ms([&]() {
            m = std::make_unique<manager>();
            for (std::uint64_t i = 0; i < N; ++i)
            {
                task_config config{};
                config.instance = static_cast<std::uint32_t>(i);
                (void)m->add_task<perf_tag, &empty_task>(config);
            }
        }, [&]() { m->run_until_idle<perf_tag>(); }, 1);
        t_perf("run_until_idle 2e4 任务", N, ms);
        t_check("run_until_idle 后 pending 0", m->pending_count<perf_tag>() == 0);
    }

    t_section(3, "parallel_for");
    {
        std::unique_ptr<manager> m;
        constexpr std::uint64_t M = 1000000;
        bool ok = false;
        double ms = t_bench_best_ms([&]() { m = std::make_unique<manager>(); },
                                    [&]() { ok = m->parallel_for<perf_tag>(0, M, 1000, &range_sum); }, 3);
        t_perf("parallel_for 1e6 元素", M, ms);
        t_check("parallel_for 成功", ok);
    }

    t_section(4, "改标签 retag_task 跨编译期标签迁移");
    {
        std::unique_ptr<manager> m;
        double ms = t_bench_best_ms([&]() {
            m = std::make_unique<manager>();
            for (std::uint64_t i = 0; i < N; ++i)
            {
                task_config config{};
                config.instance = static_cast<std::uint32_t>(i);
                (void)m->add_task<perf_tag, &empty_task>(config);
            }
        }, [&]() {
            for (std::uint64_t i = 0; i < N; ++i)
            {
                (void)m->retag_task<perf_tag, perf_tag_dst, &empty_task>(0, static_cast<std::uint32_t>(i));
            }
        }, 3);
        t_perf("retag_task 跨编译期标签迁移 2e4", N, ms);
        t_check("retag_task 迁移后目标数量 2e4", m->task_count<perf_tag_dst>() == N);
    }

    t_section(5, "改标签 retag_task_runtime 运行时标签迁移");
    {
        std::unique_ptr<manager> m;
        const function_id fid = function_id_of<&empty_task>();
        double ms = t_bench_best_ms([&]() {
            m = std::make_unique<manager>();
            for (std::uint64_t i = 0; i < N; ++i)
            {
                task_config config{};
                config.instance = static_cast<std::uint32_t>(i);
                (void)m->add_task_runtime<&empty_task>("perf_rt_src", config);
            }
        }, [&]() {
            for (std::uint64_t i = 0; i < N; ++i)
            {
                (void)m->retag_task_runtime("perf_rt_src", fid, "perf_rt_dst", 0, static_cast<std::uint32_t>(i));
            }
        }, 3);
        t_perf("retag_task_runtime 运行时标签迁移 2e4", N, ms);
        t_check("retag_task_runtime 迁移后目标数量 2e4", m->task_count_runtime("perf_rt_dst") == N);
    }

    t_section(6, "改标签 retag_task_to_runtime 跨体系迁移");
    {
        std::unique_ptr<manager> m;
        double ms = t_bench_best_ms([&]() {
            m = std::make_unique<manager>();
            for (std::uint64_t i = 0; i < N; ++i)
            {
                task_config config{};
                config.instance = static_cast<std::uint32_t>(i);
                (void)m->add_task<perf_tag, &empty_task>(config);
            }
        }, [&]() {
            for (std::uint64_t i = 0; i < N; ++i)
            {
                (void)m->retag_task_to_runtime<perf_tag, &empty_task>("perf_rt_cross", 0, static_cast<std::uint32_t>(i));
            }
        }, 3);
        t_perf("retag_task_to_runtime 跨体系迁移 2e4", N, ms);
        t_check("retag_task_to_runtime 迁移后目标数量 2e4", m->task_count_runtime("perf_rt_cross") == N);
    }

    return t_end("test_perf_thread");
}
