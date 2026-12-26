// test_module_thread.cpp - 模块功能测试: thread 任务调度与管理
#include "test_common.hpp"
#include "include/thread/manager.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <thread>

using namespace thread;

namespace
{
struct tag_ordered
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::ordered;
};

struct tag_random
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::random;
};

struct tag_other
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::ordered;
};

struct tag_coro
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::ordered;
};

struct tag_coro_policy : thread::tag_policy<>
{
    [[maybe_unused]] static constexpr tag_capability capabilities = tag_capability::cross_thread_wake;
};

struct tag_observer
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::ordered;

    struct observer
    {
        int* count;
        void on_task_event(const task_event_record&) { ++*count; }
    };
};

struct tag_parallel
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::ordered;
    [[maybe_unused]] static constexpr bool parallel_units = true;
};

struct tag_budget
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::ordered;
};

struct tag_planned
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::random;
};

struct tag_err_random
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::random;
};

struct tag_cap_cancel
{
};

struct tag_cap_cancel_policy : thread::tag_policy<>
{
    [[maybe_unused]] static constexpr tag_capability capabilities = tag_capability::cancellable;
};

struct tag_cap_backpressure
{
};

struct tag_cap_backpressure_policy : thread::tag_policy<>
{
    [[maybe_unused]] static constexpr tag_capability capabilities = tag_capability::backpressure;
};

int g_log[64];
int g_log_count = 0;

void reset_log() noexcept { g_log_count = 0; }
void log_one() noexcept { if (g_log_count < 64) { g_log[g_log_count++] = 1; } }
void log_two() noexcept { if (g_log_count < 64) { g_log[g_log_count++] = 2; } }
void log_three() noexcept { if (g_log_count < 64) { g_log[g_log_count++] = 3; } }

std::uint64_t g_range_sum = 0;
void range_sum(std::uint64_t begin, std::uint64_t end) noexcept { g_range_sum += end - begin; }

int g_post = 0;
int g_then = 0;
int g_obs_count = 0;
int g_slice_calls = 0;
int g_spawn_calls = 0;
int g_strategy_calls = 0;
std::atomic<int> g_parallel_calls{0};
std::atomic<int> g_parallel_a{0};
std::atomic<int> g_parallel_b{0};
std::atomic<int> g_parallel_inflight{0};
std::atomic<int> g_parallel_max{0};
int g_switch_calls = 0;
void switch_work() noexcept { ++g_switch_calls; }
int g_retag_self_ok = 0;
void retag_self_work() noexcept { g_retag_self_ok = retag_self<tag_other>().ok() ? 1 : 0; }
std::atomic<int> g_hook_start{0};
std::atomic<int> g_hook_stop{0};
void hook_on_start(void*) noexcept { g_hook_start.fetch_add(1, std::memory_order_relaxed); }
void hook_on_stop(void*) noexcept { g_hook_stop.fetch_add(1, std::memory_order_relaxed); }

void parallel_enter() noexcept
{
    const int cur = g_parallel_inflight.fetch_add(1, std::memory_order_acq_rel) + 1;
    int seen = g_parallel_max.load(std::memory_order_relaxed);
    while (cur > seen && !g_parallel_max.compare_exchange_weak(seen, cur, std::memory_order_acq_rel))
    {
        // 竞争失败时 seen 已被刷新，继续比较
    }
}

void parallel_work_a() noexcept
{
    parallel_enter();
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    g_parallel_inflight.fetch_sub(1, std::memory_order_acq_rel);
    g_parallel_a.fetch_add(1, std::memory_order_relaxed);
    ++g_parallel_calls;
}

void parallel_work_b() noexcept
{
    parallel_enter();
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    g_parallel_inflight.fetch_sub(1, std::memory_order_acq_rel);
    g_parallel_b.fetch_add(1, std::memory_order_relaxed);
    ++g_parallel_calls;
}

bool slice_job(slice, int* calls, int limit) noexcept
{
    ++*calls;
    return *calls >= limit;
}

void spawn_child() noexcept { ++g_spawn_calls; }
void strategy_work() noexcept { ++g_strategy_calls; }
int g_budget_ticks = 0;
void budget_work() noexcept
{
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    ++g_budget_ticks;
}
int g_planned_calls = 0;
void planned_work() noexcept { ++g_planned_calls; }
void spawn_parent(manager* m) noexcept
{
    auto om = m->spawn<tag_ordered, &spawn_child>();
    (void)om;
    (void)m->wait_children();
}

#if LCF_THREAD_COROUTINE
int g_coro_count = 0;
thread::task coro_yield_work()
{
    ++g_coro_count;
    co_await thread::yield{};
    ++g_coro_count;
}
thread::task coro_sleep_work()
{
    ++g_coro_count;
    co_await thread::sleep_for(std::chrono::milliseconds(5));
    ++g_coro_count;
}
int g_when_all_ok = 0;
thread::task coro_when_all_work(async_slot<int>* a, async_slot<int>* b)
{
    auto r = co_await thread::when_all(*a, *b);
    if (r) { g_when_all_ok = 1; }
}
int g_when_any_idx = -1;
thread::task coro_when_any_work(async_slot<int>* a, async_slot<int>* b)
{
    g_when_any_idx = static_cast<int>(co_await thread::when_any(*a, *b));
}
int g_timeout_seen = 0;
thread::task coro_timeout_work(async_slot<int>* s)
{
    auto r = co_await s->timeout(std::chrono::milliseconds(2));
    g_timeout_seen = r ? 0 : 1;
}
#endif
int g_then_ok_called = 0;
operating_message fail_work() noexcept { return make_om(om_err_invalid_argument.code); }

std::atomic<int> g_stress_calls{0};
void stress_work() noexcept { g_stress_calls.fetch_add(1, std::memory_order_relaxed); }
int g_cancel_seen = 0;
void cancel_probe() noexcept { ++g_cancel_seen; }
int g_long_running_ticks = 0;
void long_running_work() noexcept { ++g_long_running_ticks; }
int g_periodic_ticks = 0;
void periodic_work() noexcept { ++g_periodic_ticks; }
int g_then_after_fail = 0;
void then_after_fail_work() noexcept { ++g_then_after_fail; }
operating_message fail_work_int() noexcept { return make_om(om_err_invalid_argument.code); }
} // namespace

template <>
struct thread::tag_traits<tag_coro>
{
    using policy_type = tag_coro_policy;
};

template <>
struct thread::tag_traits<tag_cap_cancel>
{
    using policy_type = tag_cap_cancel_policy;
};

template <>
struct thread::tag_traits<tag_cap_backpressure>
{
    using policy_type = tag_cap_backpressure_policy;
};

namespace
{
struct contention_random_tag
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::random;
};

struct contention_range_tag
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::random;
};

struct contention_busy_tag
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::random;
};

struct contention_idle_tag
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::random;
};

struct contention_multi_tag
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::random;
};

struct contention_after_tag
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::random;
};

struct contention_post_tag
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::random;
};

struct contention_post_shrink_tag
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::random;
};

struct contention_churn_tag
{
    [[maybe_unused]] static constexpr execution_mode mode = execution_mode::random;
};

std::atomic<int> g_cont_once{0};
std::atomic<int> g_cont_long{0};
std::atomic<int> g_cont_range_sum{0};
std::atomic<int> g_cont_busy_count{0};
std::atomic<int> g_cont_multi_hits[600];
std::atomic<int> g_cont_pred_done{0};
std::atomic<std::uint64_t> g_cont_seq_counter{0};
std::atomic<std::uint64_t> g_cont_pred_stamp{0};
std::atomic<int> g_cont_after_ran{0};
std::atomic<int> g_cont_after_bad{0};
std::atomic<int> g_cont_post_total{0};
std::atomic<int> g_cont_post_tail{0};
std::atomic<int> g_cont_post_seen[200];
std::atomic<int> g_cont_gate_entered{0};
std::atomic<bool> g_cont_gate_open{false};
std::atomic<int> g_cont_churn_hits[1500];
std::atomic<int> g_cont_victim_ran{0};

void cont_once_inc() noexcept { g_cont_once.fetch_add(1, std::memory_order_relaxed); }
void cont_long_inc() noexcept { g_cont_long.fetch_add(1, std::memory_order_relaxed); }
void cont_range_add(std::uint64_t begin, std::uint64_t end) noexcept
{
    g_cont_range_sum.fetch_add(static_cast<int>(end - begin), std::memory_order_relaxed);
}
void cont_busy_inc() noexcept { g_cont_busy_count.fetch_add(1, std::memory_order_relaxed); }
void cont_multi_exec(std::uint32_t index) noexcept
{
    if (index < 600u)
    {
        g_cont_multi_hits[index].fetch_add(1, std::memory_order_relaxed);
    }
}
void cont_after_pred() noexcept
{
    std::this_thread::sleep_for(std::chrono::milliseconds(8));
    g_cont_pred_stamp.store(g_cont_seq_counter.fetch_add(1, std::memory_order_seq_cst),
                            std::memory_order_release);
    g_cont_pred_done.store(1, std::memory_order_release);
}
void cont_after_succ() noexcept
{
    const std::uint64_t my_stamp = g_cont_seq_counter.fetch_add(1, std::memory_order_seq_cst);
    const bool pred_done = g_cont_pred_done.load(std::memory_order_acquire) != 0;
    const std::uint64_t pred_stamp = g_cont_pred_stamp.load(std::memory_order_acquire);
    g_cont_after_ran.fetch_add(1, std::memory_order_relaxed);
    if (!pred_done || pred_stamp == 0 || my_stamp <= pred_stamp)
    {
        g_cont_after_bad.fetch_add(1, std::memory_order_relaxed);
    }
}
void cont_gate_body() noexcept
{
    g_cont_gate_entered.store(1, std::memory_order_release);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!g_cont_gate_open.load(std::memory_order_acquire) && std::chrono::steady_clock::now() < deadline)
    {
        std::this_thread::yield();
    }
}
void cont_churn_once(std::uint32_t index) noexcept
{
    if (index < 1500u)
    {
        g_cont_churn_hits[index].fetch_add(1, std::memory_order_relaxed);
    }
}
void cont_churn_victim() noexcept { g_cont_victim_ran.fetch_add(1, std::memory_order_relaxed); }

bool cont_all_post_seen_once() noexcept
{
    for (int i = 0; i < 200; ++i)
    {
        if (g_cont_post_seen[i].load(std::memory_order_relaxed) != 1)
        {
            return false;
        }
    }
    return true;
}

struct tag_rt_a
{
    static constexpr execution_mode mode = execution_mode::ordered;
};

struct tag_rt_b
{
    static constexpr execution_mode mode = execution_mode::ordered;
};

struct tag_rt_r
{
    static constexpr execution_mode mode = execution_mode::random;
};

struct tag_rt_obs_a
{
    static constexpr execution_mode mode = execution_mode::ordered;
};

struct tag_rt_obs_b
{
    static constexpr execution_mode mode = execution_mode::ordered;

    struct observer
    {
        int* retagged_count;
        void on_task_event(const task_event_record& rec) noexcept
        {
            if (rec.event == task_event::retagged)
            {
                ++*retagged_count;
            }
        }
    };
};

std::atomic<int> g_rt_hits{0};
std::atomic<int> g_rt_calls{0};
std::atomic<int> g_rt_live_ticks{0};
int g_rt_err_code = 0;

void rt_fn_inc() noexcept { g_rt_hits.fetch_add(1, std::memory_order_relaxed); }

void rt_fn_noop() noexcept {}

void rt_fn_self_b()
{
    g_rt_calls.fetch_add(1, std::memory_order_relaxed);
    (void)thread::retag_self<tag_rt_b>();
}

void rt_fn_self_b_obs()
{
    g_rt_calls.fetch_add(1, std::memory_order_relaxed);
    (void)thread::retag_self<tag_rt_obs_b>();
}

void rt_fn_self_oor_self()
{
    g_rt_err_code = static_cast<int>(thread::retag_self<tag_rt_a>(99).code());
}

void rt_fn_live_tick() noexcept
{
    g_rt_live_ticks.fetch_add(1, std::memory_order_relaxed);
}
} // namespace

void test_retag_regression()
{
    const std::size_t pass_before = t_stats::pass;
    const std::size_t fail_before = t_stats::fail;
    const auto t0 = std::chrono::steady_clock::now();

    t_section(32, "回归6: 改标签接口、实例定位、错误码与生命周期一致性");
    {
        manager m;
        task_config cfg{};
        for (std::uint32_t i = 0; i < 4u; ++i)
        {
            cfg.instance = i;
            t_check("retag 测试 add_task 成功", m.add_task<tag_rt_a, &rt_fn_inc>(cfg).ok());
        }
        t_check("retag_task 迁移 instance=3 成功", m.retag_task<tag_rt_a, tag_rt_b, &rt_fn_inc>(0, 3).ok());
        t_check("retag_task 后源标签剩 3 个", m.task_count<tag_rt_a>() == 3u);
        t_check("retag_task 后目标标签为 1 个", m.task_count<tag_rt_b>() == 1u);
        m.run_until_idle<tag_rt_b>();
        t_check("新标签可独立驱动执行", g_rt_hits.load(std::memory_order_relaxed) == 1);
        m.run_until_idle<tag_rt_a>();
        t_check("源标签剩余任务随后执行完", g_rt_hits.load(std::memory_order_relaxed) == 4);

        (void)m.add_task_runtime<&rt_fn_inc>("rt_reg_src", task_config{});
        task_config cfg7{};
        cfg7.instance = 7u;
        (void)m.add_task_runtime<&rt_fn_inc>("rt_reg_src", cfg7);
        t_check("retag_task_runtime 指定 instance=7 成功",
                m.retag_task_runtime("rt_reg_src", function_id_of<&rt_fn_inc>(), "rt_reg_dst", 0, 7u).ok());
        t_check("retag_task_runtime 后源剩 1 目标为 1",
                m.task_count_runtime("rt_reg_src") == 1u && m.task_count_runtime("rt_reg_dst") == 1u);
        t_check("retag_task_runtime 默认 instance=0 成功",
                m.retag_task_runtime("rt_reg_src", function_id_of<&rt_fn_inc>(), "rt_reg_dst").ok());
        t_check("retag_task_runtime 默认实例也迁走", m.task_count_runtime("rt_reg_src") == 0u);
        t_check("run_runtime 驱动迁移结果", m.run_runtime("rt_reg_dst").ok() &&
                                          g_rt_hits.load(std::memory_order_relaxed) == 6);

        for (std::uint32_t i = 0; i < 3u; ++i)
        {
            cfg.instance = i;
            (void)m.add_task<tag_rt_a, &rt_fn_inc>(cfg);
        }
        t_check("retag_task_to_runtime 迁移 instance=1 成功",
                m.retag_task_to_runtime<tag_rt_a, &rt_fn_inc>("rt_cross_pool", 0, 1u).ok());
        t_check("retag_task_to_runtime 计数正确",
                m.task_count<tag_rt_a>() == 2u && m.task_count_runtime("rt_cross_pool") == 1u);
        t_check("retag_task_from_runtime 迁回编译期标签成功",
                m.retag_task_from_runtime<tag_rt_b, &rt_fn_inc>("rt_cross_pool", 0, 1u).ok());
        t_check("retag_task_from_runtime 计数正确",
                m.task_count<tag_rt_b>() == 1u && m.task_count_runtime("rt_cross_pool") == 0u);
        t_check("retag_task_to_runtime 空目标标签 invalid_argument",
                m.retag_task_to_runtime<tag_rt_a, &rt_fn_inc>("", 0, 0u).is_code(om_err_invalid_argument.code));
        t_check("retag_task_from_runtime 不存在源标签 not_found",
                m.retag_task_from_runtime<tag_rt_b, &rt_fn_inc>("rt_no_such_pool", 0, 0u).is_code(om_err_not_found.code));
        t_check("retag_task_from_runtime 不存在实例 not_found",
                m.retag_task_to_runtime<tag_rt_a, &rt_fn_inc>("rt_cross_pool", 0, 99u).is_code(om_err_not_found.code));

        (void)m.add_task<tag_rt_b, &rt_fn_noop>(task_config{});
        t_check("retag_task ordered 越界 out_of_range",
                m.retag_task<tag_rt_a, tag_rt_b, &rt_fn_inc>(999, 0u).is_code(om_err_out_of_range.code));
        (void)m.add_task<tag_rt_a, &rt_fn_noop>(task_config{});
        t_check("retag_task 同键冲突优先 already_exists",
                m.retag_task<tag_rt_a, tag_rt_b, &rt_fn_noop>(999, 0u).is_code(om_err_already_exists.code));
        (void)m.add_task_runtime<&rt_fn_noop>("rt_reg_src", task_config{});
        t_check("retag_task_runtime ordered 越界 out_of_range",
                m.retag_task_runtime("rt_reg_src", function_id_of<&rt_fn_noop>(), "rt_reg_dst", 999).is_code(om_err_out_of_range.code));
        (void)m.add_task<tag_rt_r, &rt_fn_noop>(task_config{});
        t_check("random 同标签指定非 0 order unsupported",
                m.retag_task<tag_rt_r, tag_rt_r, &rt_fn_noop>(3).is_code(om_err_unsupported_operation.code));
        t_check("任务体外 retag_self unsupported",
                thread::retag_self<tag_rt_b>().is_code(om_err_unsupported_operation.code));

        g_rt_err_code = 0;
        (void)m.add_task<tag_rt_a, &rt_fn_self_oor_self>(task_config{});
        m.run_until_idle<tag_rt_a>();
        t_check("任务体内 retag_self 同标签越界 out_of_range",
                g_rt_err_code == static_cast<int>(om_err_out_of_range.code));

        {
            manager m2;
            g_rt_calls.store(0, std::memory_order_relaxed);
            task_config cfg3{};
            cfg3.execution_count = 3u;
            (void)m2.add_task<tag_rt_a, &rt_fn_self_b>(cfg3);
            t_check("run_one 执行第 1 次并自迁", m2.run_one<tag_rt_a>());
            t_check("第 1 次后源空目标 1",
                    m2.task_count<tag_rt_a>() == 0u && m2.task_count<tag_rt_b>() == 1u);
            m2.run_until_idle<tag_rt_b>();
            t_check("剩余 2 次在新标签执行完", g_rt_calls.load(std::memory_order_relaxed) == 3);
        }
        m.shutdown();
        t_check("shutdown 后 retag_task_to_runtime 返回 shutting_down",
                m.retag_task_to_runtime<tag_rt_a, &rt_fn_inc>("rt_cross_pool").is_code(om_err_shutting_down.code));
    }

    {
        manager m;
        int retagged_on_b = 0;
        tag_rt_obs_b::observer ob{&retagged_on_b};
        m.set_observer<tag_rt_obs_b>(&ob);
        g_rt_calls.store(0, std::memory_order_relaxed);
        for (int i = 0; i < 20; ++i)
        {
            task_config cfg{};
            cfg.instance = static_cast<std::uint32_t>(i);
            (void)m.add_task<tag_rt_obs_a, &rt_fn_self_b_obs>(cfg);
            m.run_until_idle<tag_rt_obs_a>();
        }
        t_check("默认 execution_count=1 跑完即移除", m.task_count<tag_rt_obs_a>() == 0u &&
                                                       m.task_count<tag_rt_obs_b>() == 0u);
        t_check("已移除任务不向目标发出 retagged 事件", retagged_on_b == 0);
        t_check("20 次自迁调用均执行了任务体", g_rt_calls.load(std::memory_order_relaxed) == 20);
        m.shutdown();
        t_check("自迁回归后槽位全部回收", m.memory_usage().task_slots_used == 0u);
    }

    {
        manager m;
        for (int w = 0; w < 2; ++w)
        {
            std::string na = "rta-w" + std::to_string(w);
            std::string nb = "rtb-w" + std::to_string(w);
            auto wa = basic_thread::create<tag_rt_a>(na);
            auto wb = basic_thread::create<tag_rt_b>(nb);
            (void)m.add_thread<tag_rt_a>(na, std::move(wa));
            (void)m.add_thread<tag_rt_b>(nb, std::move(wb));
        }
        task_config cfg{};
        cfg.execution_count = 0;
        for (std::uint32_t i = 0; i < 16u; ++i)
        {
            cfg.instance = i;
            (void)m.add_task<tag_rt_a, &rt_fn_live_tick>(cfg);
        }
        bool codes_valid = true;
        for (int round = 0; round < 100; ++round)
        {
            for (std::uint32_t i = 0; i < 8u; ++i)
            {
                auto om = (round % 2 == 0)
                              ? m.retag_task<tag_rt_a, tag_rt_b, &rt_fn_live_tick>(0, i)
                              : m.retag_task<tag_rt_b, tag_rt_a, &rt_fn_live_tick>(0, i);
                codes_valid = codes_valid && (om.ok() || om.is_code(om_err_not_found.code));
            }
        }
        t_check("并发运行中外部改标签错误码合法（无冲突/参数错误）", codes_valid);
        t_check("并发工作线程持续执行迁移任务", g_rt_live_ticks.load(std::memory_order_relaxed) > 0);
        (void)m.remove_task_all<tag_rt_a, &rt_fn_live_tick>();
        (void)m.remove_task_all<tag_rt_b, &rt_fn_live_tick>();
        t_check("并发改标签后 wait_idle_for 成功", m.wait_idle_for<tag_rt_a>(5000000000.0) &&
                                                   m.wait_idle_for<tag_rt_b>(5000000000.0));
        m.shutdown();
        t_check("并发改标签回归后槽位全部回收", m.memory_usage().task_slots_used == 0u);
    }

    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("\n  [retag-regression] 改标签回归段汇总: 通过 %zu / 失败 %zu / 耗时 %.2f ms\n\n",
                t_stats::pass - pass_before, t_stats::fail - fail_before, ms);
}

void test_concurrency_regression()
{
    const std::size_t pass_before = t_stats::pass;
    const std::size_t fail_before = t_stats::fail;
    const auto t_begin_reg = std::chrono::steady_clock::now();

    t_section(27, "回归1: O(1) pending_count 一致性");
    {
        manager m;
        bool add_ok = true;
        task_config cfg{};
        cfg.execution_count = 1;
        for (std::uint32_t i = 0; i < 128u; ++i)
        {
            cfg.instance = i;
            add_ok = m.add_task<contention_random_tag, &cont_once_inc>(cfg).ok() && add_ok;
        }
        task_config lr{};
        lr.long_running = true;
        lr.execution_count = 0;
        for (std::uint32_t i = 0; i < 4u; ++i)
        {
            lr.instance = i;
            add_ok = m.add_task<contention_random_tag, &cont_long_inc>(lr).ok() && add_ok;
        }
        t_check("回归1 普通+long_running 全部加入成功", add_ok);
        const std::uint64_t p0 = m.pending_count<contention_random_tag>();
        t_check("回归1 加入后 pending_count 非零", p0 != 0u);
        t_check("回归1 pending_count 与 stats().pending 一致", p0 == m.stats<contention_random_tag>().pending);
        (void)m.run_one<contention_random_tag>();
        const std::uint64_t p1 = m.pending_count<contention_random_tag>();
        t_check("回归1 run_one 后 pending_count 仍与 stats 一致且非零",
                p1 != 0u && p1 == m.stats<contention_random_tag>().pending);
        t_check("回归1 remove_task 移除单个长任务",
                m.remove_task<contention_random_tag, &cont_long_inc>(0u).ok());
        t_check("回归1 remove_task_all 移除剩余长任务",
                m.remove_task_all<contention_random_tag, &cont_long_inc>() == 3u);
        m.run_until_idle<contention_random_tag>();
        t_check("回归1 run_until_idle 后普通任务精确执行 128 次", g_cont_once.load(std::memory_order_relaxed) == 128);
        t_check("回归1 跑完 pending_count==0 且 stats().pending==0",
                m.pending_count<contention_random_tag>() == 0u &&
                m.stats<contention_random_tag>().pending == 0u &&
                m.task_count<contention_random_tag>() == 0u);

        g_cont_range_sum.store(0, std::memory_order_relaxed);
        task_config rcfg{};
        auto ar = m.add_range<contention_range_tag>("cont_range", range_config{0, 6400, 64}, rcfg,
                                                   &cont_range_add);
        t_check("回归1 add_range 成功", ar.ok());
        const auto rid = function_id_of<&cont_range_add>();
        t_check("回归1 range 加入后 range_remaining 与 pending_count 非零",
                m.range_remaining<contention_range_tag>(rid) != 0u &&
                m.pending_count<contention_range_tag>() != 0u);
        m.run_until_idle<contention_range_tag>();
        t_check("回归1 range 精确覆盖 6400 区间", g_cont_range_sum.load(std::memory_order_relaxed) == 6400);
        t_check("回归1 range_remaining 与 pending_count 归零",
                m.range_remaining<contention_range_tag>(rid) == 0u &&
                m.pending_count<contention_range_tag>() == 0u);
        m.shutdown();
        t_check("回归1 shutdown 干净完成", true);
    }

    t_section(28, "回归2: 跨标签唤醒隔离与空闲 worker 不干扰");
    for (int round = 0; round < 3; ++round)
    {
        manager m;
        bool idle_threads_ok = true;
        for (int k = 0; k < 8; ++k)
        {
            const std::string name = "cont-idle-" + std::to_string(k);
            thread::basic_thread th = thread::basic_thread::create<contention_idle_tag>(name);
            idle_threads_ok = th.valid() && idle_threads_ok;
            if (th.valid())
            {
                idle_threads_ok = m.add_thread<contention_idle_tag>(name, std::move(th)).ok() && idle_threads_ok;
            }
        }
        bool busy_threads_ok = true;
        for (int k = 0; k < 4; ++k)
        {
            const std::string name = "cont-busy-" + std::to_string(k);
            thread::basic_thread th = thread::basic_thread::create<contention_busy_tag>(name);
            busy_threads_ok = th.valid() && busy_threads_ok;
            if (th.valid())
            {
                busy_threads_ok = m.add_thread<contention_busy_tag>(name, std::move(th)).ok() && busy_threads_ok;
            }
        }
        t_check("回归2 8 个 idle worker 加入成功且 0 任务",
                idle_threads_ok && m.thread_count<contention_idle_tag>() == 8u &&
                m.pending_count<contention_idle_tag>() == 0u);
        t_check("回归2 4 个 busy worker 加入成功",
                busy_threads_ok && m.thread_count<contention_busy_tag>() == 4u);

        // 先让 idle 线程进入睡眠，再只向 busy 标签投递任务。
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
        g_cont_busy_count.store(0, std::memory_order_relaxed);
        bool add_ok = true;
        for (std::uint32_t i = 0; i < 2000u; ++i)
        {
            task_config cfg{};
            cfg.instance = i;
            cfg.execution_count = 1;
            add_ok = m.add_task<contention_busy_tag, &cont_busy_inc>(cfg).ok() && add_ok;
        }
        t_check("回归2 2000 个计数任务加入成功", add_ok);
        const auto w0 = std::chrono::steady_clock::now();
        const bool woke = m.wait_idle_for<contention_busy_tag>(5e9);
        const double elapsed_s =
            std::chrono::duration<double>(std::chrono::steady_clock::now() - w0).count();
        m.run_until_idle<contention_busy_tag>();
        t_check("回归2 wait_idle_for 在远小于 5 秒内完成", woke && elapsed_s < 1.5);
        t_check("回归2 计数精确 2000 且 pending 归零",
                g_cont_busy_count.load(std::memory_order_relaxed) == 2000 &&
                m.pending_count<contention_busy_tag>() == 0u);
        t_check("回归2 idle 标签始终 0 任务不受干扰",
                m.pending_count<contention_idle_tag>() == 0u && m.task_count<contention_idle_tag>() == 0u);
        m.shutdown();
        t_check("回归2 shutdown 干净退出不挂死", true);
    }

    t_section(29, "回归3: random 多实例精确次数与 after 依赖");
    {
        manager m;
        for (int i = 0; i < 600; ++i)
        {
            g_cont_multi_hits[i].store(0, std::memory_order_relaxed);
        }
        bool add_ok = true;
        task_config cfg{};
        cfg.execution_count = 3;
        for (std::uint32_t i = 0; i < 600u; ++i)
        {
            cfg.instance = i;
            add_ok = m.add_task<contention_multi_tag, &cont_multi_exec>(
                         cfg, static_cast<std::uint32_t>(i))
                         .ok() &&
                     add_ok;
        }
        t_check("回归3 600 个多实例任务加入成功且 task_count==600",
                add_ok && m.task_count<contention_multi_tag>() == 600u);
        t_check("回归3 起跑前 pending_count 非零且与 stats 一致",
                m.pending_count<contention_multi_tag>() != 0u &&
                m.pending_count<contention_multi_tag>() == m.stats<contention_multi_tag>().pending);

        bool threads_ok = true;
        for (int k = 0; k < 6; ++k)
        {
            const std::string name = "cont-multi-" + std::to_string(k);
            thread::basic_thread th = thread::basic_thread::create<contention_multi_tag>(name);
            threads_ok = th.valid() && threads_ok;
            if (th.valid())
            {
                threads_ok = m.add_thread<contention_multi_tag>(name, std::move(th)).ok() && threads_ok;
            }
        }
        t_check("回归3 6 个 worker 加入成功", threads_ok && m.thread_count<contention_multi_tag>() == 6u);
        const bool idle = m.wait_idle_for<contention_multi_tag>(5e9);
        m.run_until_idle<contention_multi_tag>();

        int wrong_instances = 0;
        long long total_hits = 0;
        for (int i = 0; i < 600; ++i)
        {
            const int hits = g_cont_multi_hits[i].load(std::memory_order_relaxed);
            total_hits += hits;
            if (hits != 3)
            {
                ++wrong_instances;
            }
        }
        t_check("回归3 每个 instance 恰好执行 3 次", idle && wrong_instances == 0);
        t_check("回归3 总执行次数恰好 1800", total_hits == 1800);
        t_check("回归3 跑完 task_count==0 且 pending_count==0",
                m.task_count<contention_multi_tag>() == 0u &&
                m.pending_count<contention_multi_tag>() == 0u);
        m.shutdown();
    }
    {
        manager m;
        bool threads_ok = true;
        for (int k = 0; k < 6; ++k)
        {
            const std::string name = "cont-after-" + std::to_string(k);
            thread::basic_thread th = thread::basic_thread::create<contention_after_tag>(name);
            threads_ok = th.valid() && threads_ok;
            if (th.valid())
            {
                threads_ok = m.add_thread<contention_after_tag>(name, std::move(th)).ok() && threads_ok;
            }
        }
        t_check("回归3 after 测试 6 个 worker 就绪", threads_ok);
        const function_id pred_fid = function_id_of<&cont_after_pred>();
        bool all_ok = true;
        bool all_done = true;
        bool all_quiescent = true;
        for (int r = 0; r < 3; ++r)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
            g_cont_pred_done.store(0, std::memory_order_relaxed);
            g_cont_pred_stamp.store(0, std::memory_order_relaxed);
            g_cont_seq_counter.store(1, std::memory_order_seq_cst);
            g_cont_after_ran.store(0, std::memory_order_relaxed);
            g_cont_after_bad.store(0, std::memory_order_relaxed);

            task_config pc{};
            pc.instance = 0;
            pc.execution_count = 1;
            all_ok = m.add_task<contention_after_tag, &cont_after_pred>(pc).ok() && all_ok;

            for (std::uint32_t j = 1; j <= 50u; ++j)
            {
                task_config sc{};
                sc.instance = j;
                sc.execution_count = 1;
                sc.after = &pred_fid;
                sc.after_count = 1;
                all_ok = m.add_task<contention_after_tag, &cont_after_succ>(sc).ok() && all_ok;
            }
            const bool idle = m.wait_idle_for<contention_after_tag>(5e9);
            m.run_until_idle<contention_after_tag>();
            all_done = all_done && idle &&
                       g_cont_after_ran.load(std::memory_order_relaxed) == 50 &&
                       g_cont_after_bad.load(std::memory_order_relaxed) == 0;
            all_quiescent = all_quiescent &&
                            m.task_count<contention_after_tag>() == 0u &&
                            m.pending_count<contention_after_tag>() == 0u;
        }
        t_check("回归3 after=task_config 依赖边全部加入成功", all_ok);
        t_check("回归3 后继 150 次均晚于前驱完成执行(原子序号验证)", all_done);
        t_check("回归3 after 各轮结束后表与 pending 清空", all_quiescent);
        m.shutdown();
    }

    t_section(30, "回归4: post 游标、pending_posts 与 shrink");
    {
        manager m;
        g_cont_post_total.store(0, std::memory_order_relaxed);
        bool post_ok = true;
        for (int i = 0; i < 200; ++i)
        {
            post_ok = m.post<contention_post_tag>([]() noexcept {
                          g_cont_post_total.fetch_add(1, std::memory_order_relaxed);
                      }) && post_ok;
        }
        t_check("回归4 首波 200 个 post 成功且 pending_posts==200",
                post_ok && m.pending_posts<contention_post_tag>() == 200u);

        bool threads_ok = true;
        for (int k = 0; k < 4; ++k)
        {
            const std::string name = "cont-post-" + std::to_string(k);
            thread::basic_thread th = thread::basic_thread::create<contention_post_tag>(name);
            threads_ok = th.valid() && threads_ok;
            if (th.valid())
            {
                threads_ok = m.add_thread<contention_post_tag>(name, std::move(th)).ok() && threads_ok;
            }
        }
        t_check("回归4 4 个 post 消费 worker 加入成功", threads_ok);
        bool waves_ok = m.wait_idle_for<contention_post_tag>(5e9);
        m.run_until_idle<contention_post_tag>();
        waves_ok = waves_ok && g_cont_post_total.load(std::memory_order_relaxed) == 200 &&
                   m.pending_posts<contention_post_tag>() == 0u;
        t_check("回归4 首波 200 个 post 全部执行且 pending_posts 归零", waves_ok);

        // 队列已空（游标已前移）时连续收缩再投递，验证 post_head / shrink_to_fit 不错位。
        t_check("回归4 空队列 shrink_tag 成功", m.shrink_tag<contention_post_tag>().ok());
        t_check("回归4 空队列 shrink 后 pending_posts 仍 0",
                m.shrink().ok() && m.pending_posts<contention_post_tag>() == 0u);

        bool two_more_ok = true;
        for (int wave = 0; wave < 2; ++wave)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            bool wave_post_ok = true;
            for (int i = 0; i < 200; ++i)
            {
                wave_post_ok = m.post<contention_post_tag>([]() noexcept {
                                   g_cont_post_total.fetch_add(1, std::memory_order_relaxed);
                               }) && wave_post_ok;
            }
            const std::size_t pend_after_post = m.pending_posts<contention_post_tag>();
            two_more_ok = two_more_ok && wave_post_ok && pend_after_post <= 200u;
            two_more_ok = m.wait_idle_for<contention_post_tag>(5e9) && two_more_ok;
            m.run_until_idle<contention_post_tag>();
            two_more_ok = two_more_ok &&
                          g_cont_post_total.load(std::memory_order_relaxed) == (wave + 2) * 200 &&
                          m.pending_posts<contention_post_tag>() == 0u;
            two_more_ok = m.shrink_tag<contention_post_tag>().ok() && two_more_ok;
        }
        t_check("回归4 再分两波各 200 个 post 全部精确执行且 shrink 正常", two_more_ok);

        // 收缩后再次验证不丢不重：再投 200 个消费确认累计 800。
        for (int i = 0; i < 200; ++i)
        {
            (void)m.post<contention_post_tag>([]() noexcept {
                g_cont_post_total.fetch_add(1, std::memory_order_relaxed);
            });
        }
        (void)m.wait_idle_for<contention_post_tag>(5e9);
        m.run_until_idle<contention_post_tag>();
        t_check("回归4 收缩后继续 post 200 个累计精确 800",
                g_cont_post_total.load(std::memory_order_relaxed) == 800 &&
                m.pending_posts<contention_post_tag>() == 0u);
        m.shutdown();
        t_check("回归4 shutdown 干净退出", true);
    }
    {
        // 非空且游标非零收缩：阻塞第 1 个 post，使后续 200 个留在队列、游标已前移。
        for (int i = 0; i < 200; ++i)
        {
            g_cont_post_seen[i].store(0, std::memory_order_relaxed);
        }
        g_cont_gate_entered.store(0, std::memory_order_relaxed);
        g_cont_gate_open.store(false, std::memory_order_relaxed);
        g_cont_post_tail.store(0, std::memory_order_relaxed);

        manager m;
        thread::basic_thread th = thread::basic_thread::create<contention_post_shrink_tag>("cont-post-gate");
        const bool added = th.valid() &&
                           m.add_thread<contention_post_shrink_tag>("cont-post-gate", std::move(th)).ok();
        t_check("回归4 非空 shrink 门控 worker 就绪", added);
        (void)m.post<contention_post_shrink_tag>([]() noexcept { cont_gate_body(); });
        const auto gate_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (g_cont_gate_entered.load(std::memory_order_acquire) == 0 &&
               std::chrono::steady_clock::now() < gate_deadline)
        {
            std::this_thread::yield();
        }
        bool tail_post_ok = true;
        for (int i = 0; i < 200; ++i)
        {
            tail_post_ok = m.post<contention_post_shrink_tag>([i]() noexcept {
                              g_cont_post_seen[i].fetch_add(1, std::memory_order_relaxed);
                              g_cont_post_tail.fetch_add(1, std::memory_order_relaxed);
                          }) && tail_post_ok;
        }
        const std::size_t before_shrink = m.pending_posts<contention_post_shrink_tag>();
        t_check("回归4 游标前移后队列仍非空且 200 个后续 post 成功",
                tail_post_ok && before_shrink != 0u && before_shrink <= 200u);
        const bool s1 = m.shrink_tag<contention_post_shrink_tag>().ok();
        const bool s2 = m.shrink().ok();
        t_check("回归4 非空 shrink_tag 与 shrink 成功且 pending_posts 不变",
                s1 && s2 && m.pending_posts<contention_post_shrink_tag>() == before_shrink);

        g_cont_gate_open.store(true, std::memory_order_release);
        const bool idle = m.wait_idle_for<contention_post_shrink_tag>(5e9);
        m.run_until_idle<contention_post_shrink_tag>();
        t_check("回归4 非空收缩后全部 200 个 post 各执行恰好一次(不重放死前缀)",
                idle && g_cont_post_tail.load(std::memory_order_relaxed) == 200 &&
                cont_all_post_seen_once() && m.pending_posts<contention_post_shrink_tag>() == 0u);
        m.shutdown();
    }

    t_section(31, "回归5: 槽池 churn 与 allocate/release 复用");
    {
        manager m;
        for (int i = 0; i < 1500; ++i)
        {
            g_cont_churn_hits[i].store(0, std::memory_order_relaxed);
        }
        g_cont_victim_ran.store(0, std::memory_order_relaxed);

        bool add_ok = true;
        bool victim_remove_ok = true;
        bool rounds_exact = true;
        bool rounds_quiescent = true;
        bool shrink_ok = true;
        int first_bad_round = -1;
        int first_bad_inst = -1;
        int first_bad_val = -1;

        for (int r = 0; r < 20; ++r)
        {
            if (r % 2 == 0)
            {
                for (std::uint32_t i = 0; i < 300u; ++i)
                {
                    task_config vc{};
                    vc.instance = 100000u + i;
                    vc.execution_count = 1;
                    victim_remove_ok =
                        m.add_task<contention_churn_tag, &cont_churn_victim>(vc).ok() && victim_remove_ok;
                }
                // 跑前移除这 300 个牺牲品，触发槽释放但不执行它们。
                victim_remove_ok =
                    (m.remove_task_all<contention_churn_tag, &cont_churn_victim>() == 300u) &&
                    victim_remove_ok;
            }

            task_config cfg{};
            cfg.execution_count = 1;
            for (std::uint32_t i = 0; i < 1500u; ++i)
            {
                cfg.instance = i;
                add_ok = m.add_task<contention_churn_tag, &cont_churn_once>(
                             cfg, static_cast<std::uint32_t>(i))
                             .ok() &&
                         add_ok;
            }
            m.run_until_idle<contention_churn_tag>();

            for (std::uint32_t i = 0; i < 1500u; ++i)
            {
                const int hits = g_cont_churn_hits[i].load(std::memory_order_relaxed);
                if (hits != r + 1)
                {
                    if (first_bad_round < 0)
                    {
                        first_bad_round = r;
                        first_bad_inst = static_cast<int>(i);
                        first_bad_val = hits;
                    }
                    rounds_exact = false;
                }
            }
            rounds_quiescent = rounds_quiescent &&
                               m.task_count<contention_churn_tag>() == 0u &&
                               m.pending_count<contention_churn_tag>() == 0u;

            if (r % 2 == 0)
            {
                shrink_ok = m.shrink().ok() && shrink_ok;
            }
            else
            {
                shrink_ok = m.shrink_tag<contention_churn_tag>().ok() && shrink_ok;
            }
        }

        if (first_bad_round >= 0)
        {
            std::printf("    [churn 诊断] 首轮错位 round=%d instance=%d hits=%d\n",
                        first_bad_round, first_bad_inst, first_bad_val);
        }
        t_check("回归5 20 轮 1500 实例一次性任务全部加入成功", add_ok);
        t_check("回归5 牺牲品 remove_task_all 精确移除 300 且从未执行",
                victim_remove_ok && g_cont_victim_ran.load(std::memory_order_relaxed) == 0);
        t_check("回归5 每轮每个 instance 累计次数严格 == round+1(无丢失/重复/串槽)", rounds_exact);
        t_check("回归5 每轮跑完 task_count 与 pending_count 均归零", rounds_quiescent);
        t_check("回归5 交替 shrink / shrink_tag 全部成功", shrink_ok);
        m.shutdown();
        t_check("回归5 shutdown 后 task_slots_used 归零",
                m.memory_usage().task_slots_used == 0u);
    }

    const double reg_ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t_begin_reg).count();
    std::printf("\n  [regression] 新增竞争回归段汇总: 通过 %zu / 失败 %zu / 耗时 %.2f ms\n\n",
                t_stats::pass - pass_before, t_stats::fail - fail_before, reg_ms);
}

int main()
{
    t_begin("test_module_thread — 模块功能测试: thread");

    t_section(1, "线程创建与生命周期");
    {
        manager m;
        auto thread_handle = thread::basic_thread::create<tag_ordered>("w");
        t_check("create_thread 有效", thread_handle.valid());
        t_check("默认非协程线程", !thread_handle.coroutine_enabled());
        t_check("thread identity 名称", thread_handle.identity().name == "w");
        t_check("thread 初始订阅", thread_handle.subscriptions().size() == 1 &&
                                       thread_handle.index_in(thread_handle.identity().tag_id) == 0);
        auto om = m.add_thread<tag_ordered>("w", std::move(thread_handle));
        t_check("add_thread 成功", om.ok());
        t_check("thread_count==1", m.thread_count<tag_ordered>() == 1);
        auto* found = m.find_thread<tag_ordered>("w");
        t_check("find_thread 命中", found != nullptr);
        t_check("find_thread 不存在", m.find_thread<tag_ordered>("none") == nullptr);
        m.shutdown();
        t_check("shutdown 后 add_task 被拒", !m.add_task<tag_ordered, &log_one>(task_config{}).ok());
        m.shutdown();
    }

    t_section(2, "任务添加、查询与顺序");
    {
        manager m;

        reset_log();
        auto o1 = m.add_task<tag_ordered, &log_one>(task_config{});
        auto o2 = m.add_task<tag_ordered, &log_two>(task_config{});
        auto o3 = m.add_task<tag_ordered, &log_three>(task_config{});
        t_check("add_task 三个成功", o1.ok() && o2.ok() && o3.ok());
        t_check("task_count==3", m.task_count<tag_ordered>() == 3);
        int seen = 0;
        std::uint32_t last_pos = 0;
        auto fe = m.for_each_task<tag_ordered>([&](task_key, std::uint32_t pos) noexcept
        {
            ++seen;
            last_pos = pos;
        });
        t_check("for_each_task 可用", fe.ok() && seen == 3 && last_pos == 3);
        m.run_until_idle<tag_ordered>();
        t_check("default 顺序执行", g_log_count == 3 && g_log[0] == 1 && g_log[1] == 2 && g_log[2] == 3);

        reset_log();
        (void)m.add_task<tag_ordered, &log_one>(task_config{});
        (void)m.add_task<tag_ordered, &log_two>(task_config{});
        (void)m.add_task<tag_ordered, &log_three>(task_config{});
        t_check("adjust_order 成功", m.adjust_order<tag_ordered, &log_three>(1).ok());
        m.run_until_idle<tag_ordered>();
        t_check("adjust_order 生效", g_log_count == 3 && g_log[0] == 3 && g_log[1] == 1 && g_log[2] == 2);

        reset_log();
        (void)m.add_task<tag_ordered, &log_one>(task_config{});
        (void)m.add_task<tag_ordered, &log_two>(task_config{});
        (void)m.add_task<tag_ordered, &log_three>(task_config{});
        t_check("remove_task 成功", m.remove_task<tag_ordered, &log_two>().ok());
        t_check("remove_task 后数量", m.task_count<tag_ordered>() == 2);
        t_check("remove_task_all 成功", m.remove_task_all<tag_ordered, &log_one>() == 1);
        t_check("remove_task_all 后数量", m.task_count<tag_ordered>() == 1);
        m.shutdown();
    }

    t_section(3, "range、post 与 add_after");
    {
        manager m;

        g_range_sum = 0;
        auto ar = m.add_range<tag_ordered>("r", range_config{0, 100, 10}, task_config{}, &range_sum);
        auto rid = function_id_of<&range_sum>();
        t_check("add_range 成功", ar.ok());
        t_check("range_remaining 初始", m.range_remaining<tag_ordered>(rid) == 1);
        m.run_until_idle<tag_ordered>();
        t_check("range 总和 100", g_range_sum == 100);
        t_check("range_remaining 归零", m.range_remaining<tag_ordered>(rid) == 0);

        g_post = 0;
        t_check("post 成功", m.post<tag_ordered>([]() noexcept { g_post = 7; }));
        t_check("pending_posts==1", m.pending_posts<tag_ordered>() == 1);
        m.run_until_idle<tag_ordered>();
        t_check("post 已执行", g_post == 7 && m.pending_posts<tag_ordered>() == 0);

        reset_log();
        (void)m.add_task<tag_ordered, &log_one>(task_config{});
        (void)m.add_task<tag_ordered, &log_two>(task_config{});
        function_id pred[1] = {function_id_of<&log_one>()};
        auto add_after_om = m.add_after<tag_ordered>(function_id_of<&log_two>(), std::span<const function_id>(pred, 1));
        t_check("add_after 成功", add_after_om.ok());
        t_check("pending_predecessors==1", m.pending_predecessors<tag_ordered>(function_id_of<&log_two>()) == 1);
        m.run_until_idle<tag_ordered>();
        t_check("add_after 顺序", g_log_count == 2 && g_log[0] == 1 && g_log[1] == 2);
        m.shutdown();
    }

    t_section(4, "bundle、spawn、sliced 与 observer");
    {
        manager m;

        reset_log();
        auto bundle = m.add_bundle<tag_ordered, &log_one, &log_two, &log_three>(task_config{});
        t_check("add_bundle 成功", bundle.ok());
        t_check("bundle 数量 1", m.task_count<tag_ordered>() == 1);
        m.run_until_idle<tag_ordered>();
        t_check("bundle 顺序", g_log_count == 3 && g_log[0] == 1 && g_log[1] == 2 && g_log[2] == 3);

        g_spawn_calls = 0;
        (void)m.add_task<tag_ordered, &spawn_parent>(task_config{}, &m);
        m.run_until_idle<tag_ordered>();
        t_check("spawn 子任务完成", g_spawn_calls == 1);

        g_slice_calls = 0;
        auto sliced = m.add_sliced<tag_ordered>(task_config{}, &slice_job, &g_slice_calls, 3);
        t_check("add_sliced 成功", sliced.ok());
        m.run_until_idle<tag_ordered>();
        t_check("sliced 执行 3 次", g_slice_calls == 3);

        g_obs_count = 0;
        tag_observer::observer ob{&g_obs_count};
        m.set_observer<tag_observer>(&ob);
        (void)m.add_task<tag_observer, &log_one>(task_config{});
        m.run_until_idle<tag_observer>();
        t_check("observer 收到事件", g_obs_count > 0);
        m.shutdown();
    }

    t_section(5, "async_run 与 then");
    {
        manager m;
        async_slot<int> slot;
        auto om = m.async_run<tag_ordered>(slot, []() noexcept { return 7; });
        t_check("async_run 成功", om.ok());
        g_then = 0;
        auto tom = m.then<tag_ordered>(slot, "cont", []() noexcept { g_then = 1; });
        t_check("then 成功", tom.ok());
        m.run_until_idle<tag_ordered>();
        t_check("async 结果 ready", slot.state() == async_state::ready && slot.result() != nullptr && *slot.result() == 7);
        t_check("then 执行", g_then == 1);
        m.shutdown();
    }

    t_section(6, "shutdown 后状态");
    {
        manager m;
        m.shutdown();
        t_check("shutdown 后 run 失败", !m.run<tag_ordered>().ok());
        t_check("shutdown 后 task_count 可读", m.task_count<tag_ordered>() == 0);
    }

    t_section(7, "调度策略注册与默认接线");
    {
        manager m;
        t_check("strategy_id_of 随机策略", strategy_id_of<random_strategy>() != 0);
        g_strategy_calls = 0;
        t_check("random 标签 add_task", m.add_task<tag_random, &strategy_work>(task_config{}).ok());
        m.run_until_idle<tag_random>();
        t_check("random 标签默认策略执行", g_strategy_calls == 1);
        m.shutdown();
    }

    t_section(8, "parallel_units 并行执行");
    {
        manager m;
        auto p1 = thread::basic_thread::create<tag_parallel>("p1");
        auto p2 = thread::basic_thread::create<tag_parallel>("p2");
        g_parallel_calls = 0;
        g_parallel_a.store(0);
        g_parallel_b.store(0);
        g_parallel_inflight.store(0);
        g_parallel_max.store(0);
        task_config cfg{};
        cfg.long_running = true;
        cfg.execution_count = 0;
        t_check("parallel 任务添加", m.add_task<tag_parallel, &parallel_work_a>(cfg).ok() &&
                                          m.add_task<tag_parallel, &parallel_work_b>(cfg).ok());
        t_check("parallel 线程创建", m.add_thread<tag_parallel>("p1", std::move(p1)).ok() &&
                                          m.add_thread<tag_parallel>("p2", std::move(p2)).ok());
        for (int i = 0; i < 200 && (g_parallel_a.load() < 1 || g_parallel_b.load() < 1); ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        // long_running 任务会重复执行，只能断言「都跑过」而不是「恰好两次」。
        t_check("parallel 两个任务都执行", g_parallel_a.load() >= 1 && g_parallel_b.load() >= 1);
        t_check("parallel 真并行重叠", g_parallel_max.load() >= 2);
        m.shutdown();
    }

    t_section(9, "帧预算与 planned 策略");
    {
        manager m;
        g_budget_ticks = 0;
        for (int i = 0; i < 5; ++i)
        {
            task_config cfg{};
            cfg.instance = static_cast<std::uint32_t>(i);
            (void)m.add_task<tag_budget, &budget_work>(cfg);
        }
        m.set_frame_budget<tag_budget>(1000000.0);
        auto budget_om = m.run<tag_budget>();
        t_check("frame budget run 成功", budget_om.ok());
        t_check("frame budget 中途停", g_budget_ticks > 0 && g_budget_ticks < 5);
        m.set_frame_budget<tag_budget>(0.0);
        (void)m.run<tag_budget>();
        t_check("frame budget 后跑完", g_budget_ticks == 5);

        g_planned_calls = 0;
        (void)m.add_task<tag_planned, &planned_work>(task_config{});
        auto plan_om = m.set_random_plan<tag_planned>(random_plan::planned);
        t_check("set_random_plan 成功", plan_om.ok());
        m.run_until_idle<tag_planned>();
        t_check("planned 策略执行", g_planned_calls == 1);
        m.shutdown();
    }

    t_section(10, "set_tag_mode_runtime ordered 后的 range");
    {
        manager m;
        auto sm = m.set_tag_mode_runtime("switched_ordered", execution_mode::ordered);
        t_check("set_tag_mode_runtime 成功", sm.ok());
        g_range_sum = 0;
        auto ar = m.add_range_runtime("switched_ordered", "r2", range_config{0, 100, 10}, task_config{}, &range_sum);
        t_check("ordered 切换后 add_range 成功", ar.ok());
        auto ro = m.run_runtime("switched_ordered");
        t_check("ordered 切换后 run 成功", ro.ok());
        t_check("ordered 切换后 range 总和 100", g_range_sum == 100);
        g_switch_calls = 0;
        auto at = m.add_task_runtime<&switch_work>("switched_ordered", task_config{});
        t_check("ordered 切换后 add_task 成功", at.ok());
        auto ro2 = m.run_runtime("switched_ordered");
        t_check("ordered 切换后普通任务执行", ro2.ok() && g_switch_calls == 1);
        m.shutdown();
    }

    t_section(11, "set_tag_mode_runtime 模式切换后策略归一");
    {
        manager m;
        auto sr = m.set_tag_mode_runtime("switch_rt", execution_mode::random);
        t_check("switch 模式切 random 成功", sr.ok());
        auto so = m.set_tag_mode_runtime("switch_rt", execution_mode::ordered);
        t_check("switch 模式切 ordered 成功", so.ok());
        g_switch_calls = 0;
        auto st = m.add_task_runtime<&switch_work>("switch_rt", task_config{});
        t_check("switch 后 add_task 成功", st.ok());
        auto srun = m.run_runtime("switch_rt");
        t_check("switch 后任务执行", srun.ok() && g_switch_calls == 1);
        m.shutdown();
    }

    t_section(12, "wait_idle_for、能力与统计");
    {
        manager m;
        t_check("safety_limits==100000", safety_limits == 100000);
        auto sc = m.set_tag_capability_runtime("cap_rt", tag_capability::cancellable, true);
        t_check("set_tag_capability_runtime 成功", sc.ok());
        g_switch_calls = 0;
        auto at = m.add_task_runtime<&switch_work>("cap_rt", task_config{});
        t_check("cap_rt add_task 成功", at.ok());
        t_check("wait_idle_for_runtime 成功", m.wait_idle_for_runtime("cap_rt", 1000000000.0));
        t_check("wait_idle_for 后任务执行", g_switch_calls == 1);
        t_check("pending_count_runtime==0", m.pending_count_runtime("cap_rt") == 0);
        auto st = m.stats_runtime("cap_rt");
        t_check("stats_runtime completed>=1", st.completed >= 1);
        auto ms = m.memory_usage();
        t_check("memory_usage block_count>0", ms.block_count > 0);
        auto shr = m.shrink_runtime("cap_rt");
        t_check("shrink_runtime 成功", shr.ok());
        m.shutdown();
    }

    t_section(13, "其余公共接口覆盖");
    {
        manager m;
        reset_log();
        (void)m.add_task<tag_ordered, &log_one>(task_config{});
        (void)m.add_task<tag_ordered, &log_two>(task_config{});
        t_check("reorder 模板成功", m.reorder<tag_ordered, &log_two, &log_one>().ok());
        t_check("retag_task 成功", m.retag_task<tag_ordered, tag_other, &log_one>().ok());
        t_check("retag_task 后数量", m.task_count<tag_ordered>() == 1 && m.task_count<tag_other>() == 1);
        m.frame_begin();
        m.frame_end();
        memory_policy pol{};
        m.set_memory_policy(pol);
        t_check("shrink_tag 成功", m.shrink_tag<tag_ordered>().ok());
        m.run_until_idle<tag_other>();
        t_check("run_after 成功", m.run_after<tag_ordered, tag_other>().ok());
        m.set_tag_mode_runtime("rt_strategy", execution_mode::random);
        t_check("set_strategy_runtime 成功",
                m.set_strategy_runtime("rt_strategy", strategy_id_of<random_strategy>()).ok());
        m.set_tag_capability_runtime("cap_rt2", tag_capability::backpressure, true);
        t_check("set_max_pending_runtime 成功", m.set_max_pending_runtime("cap_rt2", 4).ok());
        (void)m.add_task<tag_ordered, &log_two>(task_config{});
        (void)m.cancel_task<tag_ordered, &log_two>();
        t_check("parallel_for 成功", m.parallel_for<tag_ordered>(0, 20, 5, &range_sum));
        m.shutdown();
    }

    t_section(14, "retag_self 任务内改标签");
    {
        manager m;
        g_retag_self_ok = 0;
        (void)m.add_task<tag_ordered, &retag_self_work>(task_config{});
        m.run_until_idle<tag_ordered>();
        t_check("retag_self 调用成功", g_retag_self_ok == 1);
        m.shutdown();
    }

    t_section(15, "协程 yield 与 sleep_for");
    {
#if LCF_THREAD_COROUTINE
        manager m;
        g_coro_count = 0;
        auto ct = thread::basic_thread::create<tag_coro>("coro", true);
        t_check("协程线程创建成功", ct.valid() && ct.coroutine_enabled());
        t_check("协程线程 add_thread 成功", m.add_thread<tag_coro>("coro", std::move(ct)).ok());
        (void)m.add_task<tag_coro, &coro_yield_work>(task_config{});
        m.run_until_idle<tag_coro>();
        t_check("协程 yield 两次计数", g_coro_count == 2);
        g_coro_count = 0;
        const auto start = std::chrono::steady_clock::now();
        (void)m.add_task<tag_coro, &coro_sleep_work>(task_config{});
        m.run_until_idle<tag_coro>();
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
        t_check("协程 sleep_for 计数", g_coro_count == 2);
        t_check("协程 sleep_for 等待", elapsed >= 4);
        m.shutdown();
#else
        t_check("协程不可用（跳过）", true);
#endif
    }

    t_section(16, "remove_thread 与 elastic_threads 能力");
    {
        manager m;
        auto bt = thread::basic_thread::create_runtime("elastic_rt", "ew");
        t_check("runtime 线程创建成功", bt.valid());
        t_check("runtime 线程 add_thread 成功", m.add_thread_runtime("elastic_rt", "ew", std::move(bt)).ok());
        t_check("无 elastic 能力拒绝 remove_thread", !m.remove_thread_runtime("elastic_rt", "ew").ok());
        m.set_tag_capability_runtime("elastic_rt", tag_capability::elastic_threads, true);
        t_check("弹性线程 remove_thread 成功", m.remove_thread_runtime("elastic_rt", "ew").ok());
        for (int i = 0; i < 100 && m.thread_count_runtime("elastic_rt") != 0; ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        t_check("remove_thread 后线程数归零", m.thread_count_runtime("elastic_rt") == 0);
        m.shutdown();
    }

    t_section(17, "thread_hooks 回调");
    {
        manager m;
        g_hook_start.store(0, std::memory_order_relaxed);
        g_hook_stop.store(0, std::memory_order_relaxed);
        thread_hooks hooks{&hook_on_start, &hook_on_stop, nullptr};
        auto bt = thread::basic_thread::create<tag_ordered>("hooked", hooks);
        t_check("带 hooks 线程创建成功", bt.valid());
        t_check("带 hooks 线程 add_thread 成功", m.add_thread<tag_ordered>("hooked", std::move(bt)).ok());
        for (int i = 0; i < 100 && g_hook_start == 0; ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        t_check("on_start 已调用", g_hook_start == 1);
        m.shutdown();
        t_check("on_stop 已调用", g_hook_stop == 1);
    }

    t_section(18, "协程 when_all");
    {
#if LCF_THREAD_COROUTINE
        manager m;
        g_when_all_ok = 0;
        auto ct = thread::basic_thread::create<tag_coro>("coro2", true);
        (void)m.add_thread<tag_coro>("coro2", std::move(ct));
        async_slot<int> a;
        async_slot<int> b;
        (void)m.async_run<tag_coro>(a, []() noexcept { return 3; });
        (void)m.async_run<tag_coro>(b, []() noexcept { return 4; });
        (void)m.add_task<tag_coro, &coro_when_all_work>(task_config{}, &a, &b);
        m.run_until_idle<tag_coro>();
        t_check("when_all 恢复成功", g_when_all_ok == 1);
        t_check("when_all 槽值", a.ready() && b.ready());
        m.shutdown();
#else
        t_check("协程不可用（跳过）", true);
#endif
    }

    t_section(19, "协程 when_any 与 async_slot::timeout");
    {
#if LCF_THREAD_COROUTINE
        manager m;
        g_when_any_idx = -1;
        g_timeout_seen = 0;
        auto ct = thread::basic_thread::create<tag_coro>("coro3", true);
        (void)m.add_thread<tag_coro>("coro3", std::move(ct));
        async_slot<int> a;
        async_slot<int> b;
        a.set(5);
        (void)m.add_task<tag_coro, &coro_when_any_work>(task_config{}, &a, &b);
        m.run_until_idle<tag_coro>();
        t_check("when_any 返回就绪槽下标", g_when_any_idx == 0);
        async_slot<int> s;
        (void)m.add_task<tag_coro, &coro_timeout_work>(task_config{}, &s);
        m.run_until_idle<tag_coro>();
        t_check("timeout 得到超时结果", g_timeout_seen == 1);
        m.shutdown();
#else
        t_check("协程不可用（跳过）", true);
#endif
    }

    t_section(20, "async wait / wait_for / then_ok");
    {
        manager m;
        async_slot<int> s;
        (void)m.async_run<tag_ordered>(s, []() noexcept { return 5; });
        m.run_until_idle<tag_ordered>();
        t_check("wait 已完成槽成功", wait(s).ok());
        async_slot<int> s2;
        t_check("wait_for 超时失败", !wait_for(s2, std::chrono::milliseconds(1)).ok());
        g_then_ok_called = 0;
        m.then_ok<tag_ordered>(s, "okcont", []() noexcept { ++g_then_ok_called; });
        m.run_until_idle<tag_ordered>();
        t_check("then_ok 成功槽继续执行", g_then_ok_called == 1);
        async_slot<void> fs;
        (void)m.async_run<tag_ordered>(fs, &fail_work);
        g_then_ok_called = 0;
        m.then_ok<tag_ordered>(fs, "failcont", []() noexcept { ++g_then_ok_called; });
        m.run_until_idle<tag_ordered>();
        t_check("then_ok 失败槽跳过", g_then_ok_called == 0 && fs.state() == async_state::failed);
        m.shutdown();
    }

    t_section(21, "错误码矩阵");
    {
        manager m;
        t_check("空线程名 create_thread 无效", !thread::basic_thread::create<tag_ordered>(std::string_view{}).valid());
        t_check("subscribe_tags 后 add_thread 前 可用", [&]
        {
            auto bt = thread::basic_thread::create<tag_other>("sub-before");
            return bt.subscribe_tags<tag_ordered>().ok();
        }());
        t_check("add_thread 身份不符 type_mismatch", [&]
        {
            auto bt = thread::basic_thread::create<tag_ordered>("wrong-tag");
            return m.add_thread<tag_other>("wrong-tag", std::move(bt)).code() == om_err_type_mismatch.code;
        }());
        t_check("重复线程名 already_exists", [&]
        {
            manager m2;
            auto bt = thread::basic_thread::create<tag_other>("dup");
            (void)m2.add_thread<tag_other>("dup", std::move(bt));
            auto bt2 = thread::basic_thread::create<tag_other>("dup");
            const bool ok = m2.add_thread<tag_other>("dup", std::move(bt2)).code() == om_err_already_exists.code;
            m2.shutdown();
            return ok;
        }());
        t_check("find_thread_runtime 不存在 not_found", m.find_thread_runtime("no_such_tag", "x") == nullptr);
        t_check("adjust_order 越界 out_of_range", [&]
        {
            (void)m.add_task<tag_ordered, &log_one>(task_config{});
            return m.adjust_order<tag_ordered, &log_one>(0).code() == om_err_out_of_range.code;
        }());
        t_check("adjust_order 不存在 not_found", [&]
        {
            return m.adjust_order<tag_ordered, &log_two>(1).code() == om_err_not_found.code;
        }());
        t_check("remove_task 不存在 not_found",
                m.remove_task<tag_ordered, &log_two>().code() == om_err_not_found.code);
        t_check("reorder 不存在 not_found", m.reorder<tag_ordered, &log_two>().code() == om_err_not_found.code);
        t_check("add_task 重复 key already_exists", [&]
        {
            return m.add_task<tag_ordered, &log_one>(task_config{}).code() == om_err_already_exists.code;
        }());
        t_check("add_task 越界 order out_of_range", [&]
        {
            return m.add_task<tag_ordered, &log_three>(task_config{9u, 0u}).code() == om_err_out_of_range.code;
        }());
        t_check("add_range begin>=end invalid_argument", [&]
        {
            return m.add_range<tag_ordered>("bad", range_config{5, 5, 1}, task_config{}, &range_sum).code() == om_err_invalid_argument.code;
        }());
        t_check("add_range 重复 already_exists", [&]
        {
            (void)m.add_range<tag_ordered>("dup_range", range_config{0, 10, 5}, task_config{}, &range_sum);
            return m.add_range<tag_ordered>("dup_range", range_config{0, 10, 5}, task_config{}, &range_sum).code() == om_err_already_exists.code;
        }());
        t_check("add_range_runtime 新标签自动创建并重复 already_exists", [&]
        {
            (void)m.add_range_runtime("rt_new_range", "x", range_config{0, 10, 5}, task_config{}, &range_sum);
            return m.add_range_runtime("rt_new_range", "x", range_config{0, 10, 5}, task_config{}, &range_sum).code() == om_err_already_exists.code;
        }());
        (void)m.add_task<tag_err_random, &log_one>(task_config{});
        t_check("for_each_task 随机标签 unsupported", [&]
        {
            return m.for_each_task<tag_err_random>([](task_key, std::uint32_t) noexcept {}).code() == om_err_unsupported_operation.code;
        }());
        t_check("reorder 随机标签 unsupported",
                m.reorder<tag_err_random, &log_one>().code() == om_err_unsupported_operation.code);
        t_check("set_random_plan 有序标签 unsupported",
                m.set_random_plan<tag_ordered>(random_plan::planned).code() == om_err_unsupported_operation.code);
        t_check("set_strategy_runtime 未注册 not_found",
                m.set_strategy_runtime("rt_strategy", 9999u).code() == om_err_not_found.code);
        t_check("set_tag_mode_runtime 空标签 invalid_argument",
                m.set_tag_mode_runtime(std::string_view{}, execution_mode::random).code() == om_err_invalid_argument.code);
        t_check("adjust_order 随机标签 unsupported", [&]
        {
            (void)m.set_tag_mode_runtime("rt_adj", execution_mode::random);
            (void)m.add_task_runtime<&switch_work>("rt_adj", task_config{});
            return m.adjust_order_runtime("rt_adj", function_id_of<&switch_work>(), 1).code() == om_err_unsupported_operation.code;
        }());
        t_check("add_after 成环 invalid_argument", [&]
        {
            (void)m.add_task<tag_ordered, &log_two>(task_config{});
            function_id self[1] = {function_id_of<&log_two>()};
            return m.add_after<tag_ordered>(function_id_of<&log_two>(), std::span<const function_id>(self, 1)).code() == om_err_invalid_argument.code;
        }());
        t_check("add_after 前驱不存在 not_found", [&]
        {
            function_id missing[1] = {4242u};
            return m.add_after<tag_ordered>(function_id_of<&log_one>(), std::span<const function_id>(missing, 1)).code() == om_err_not_found.code;
        }());
        t_check("add_bundle 成员重复 already_exists",
                m.add_bundle<tag_ordered, &log_one, &log_one>(task_config{}).code() == om_err_already_exists.code);
        t_check("subscribe_tags 重复 already_exists", [&]
        {
            auto bt = thread::basic_thread::create<tag_other>("sub-dup");
            (void)bt.subscribe_tags<tag_ordered>();
            return bt.subscribe_tags<tag_ordered>().code() == om_err_already_exists.code;
        }());
        t_check("unsubscribe 创建标签 unsupported", [&]
        {
            auto bt = thread::basic_thread::create<tag_other>("unsub");
            return bt.unsubscribe_tag<tag_other>().code() == om_err_unsupported_operation.code;
        }());
        t_check("unsubscribe 不存在 not_found", [&]
        {
            auto bt = thread::basic_thread::create<tag_other>("unsub2");
            return bt.unsubscribe_tag_runtime("rt_adj").code() == om_err_not_found.code;
        }());
        t_check("add_bundle_runtime 空指针 invalid_argument",
                m.add_bundle_runtime("rt_adj", nullptr, 0, task_config{}).code() == om_err_invalid_argument.code);
        m.shutdown();
        t_check("shutdown 后 add_thread shutting_down", [&]
        {
            auto bt = thread::basic_thread::create_runtime("rt_adj", "late");
            return bt.valid() && m.add_thread_runtime("rt_adj", "late", std::move(bt)).code() == om_err_shutting_down.code;
        }());
    }

    t_section(22, "能力门禁");
    {
        manager m;
        (void)m.add_task<tag_ordered, &cancel_probe>(task_config{});
        t_check("cancel_task 无能力 unsupported",
                m.cancel_task<tag_ordered, &cancel_probe>().code() == om_err_unsupported_operation.code);
        t_check("set_max_pending 无能力 unsupported",
                m.set_max_pending<tag_ordered>(4).code() == om_err_unsupported_operation.code);
        t_check("set_max_pending 0 无需能力", m.set_max_pending<tag_ordered>(0).ok());
        t_check("remove_thread 无能力 unsupported", [&]
        {
            auto bt = thread::basic_thread::create<tag_ordered>("no-elastic");
            (void)m.add_thread<tag_ordered>("no-elastic", std::move(bt));
            return m.remove_thread<tag_ordered>("no-elastic").code() == om_err_unsupported_operation.code;
        }());
        (void)m.add_task<tag_cap_cancel, &cancel_probe>(task_config{});
        t_check("cancel_task 有能力成功", m.cancel_task<tag_cap_cancel, &cancel_probe>().ok());
        t_check("cancel_task 幂等再取消 ok", m.cancel_task<tag_cap_cancel, &cancel_probe>().ok());
        t_check("cancel_task 不存在实例 not_found",
                m.cancel_task<tag_cap_cancel, &cancel_probe>(7).code() == om_err_not_found.code);
        t_check("set_max_pending 无标签 not_found",
                m.set_max_pending<tag_cap_backpressure>(8).code() == om_err_not_found.code);
        (void)m.add_task<tag_cap_backpressure, &cancel_probe>(task_config{});
        t_check("set_max_pending 有能力成功", m.set_max_pending<tag_cap_backpressure>(8).ok());
        t_check("set_max_pending 无能力 unsupported",
                m.set_max_pending<tag_cap_cancel>(8).code() == om_err_unsupported_operation.code);
        m.shutdown();
    }

    t_section(23, "任务槽复用、周期与长任务");
    {
        manager m;
        g_long_running_ticks = 0;
        task_config lr{};
        lr.long_running = true;
        lr.execution_count = 0;
        (void)m.add_task<tag_ordered, &long_running_work>(lr);
        t_check("run_one 执行", m.run_one<tag_ordered>());
        t_check("run_one 再执行", m.run_one<tag_ordered>());
        t_check("long_running 留表", g_long_running_ticks == 2 && m.task_count<tag_ordered>() == 1);
        t_check("remove_task_all 长任务", m.remove_task_all<tag_ordered, &long_running_work>() == 1);

        g_periodic_ticks = 0;
        task_config pc{};
        pc.long_running = true;
        pc.period_ns = 1000000u;
        pc.execution_count = 0;
        (void)m.add_task<tag_other, &periodic_work>(pc);
        t_check("run_one 周期首跑", m.run_one<tag_other>() && g_periodic_ticks == 1);
        t_check("周期未到期不跑", !m.run_one<tag_other>());
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
        t_check("周期到期再跑", m.run_one<tag_other>() && g_periodic_ticks == 2);
        (void)m.remove_task_all<tag_other, &periodic_work>();

        task_config bad{};
        bad.period_ns = 1;
        t_check("period 非 long_running invalid_argument",
                m.add_task<tag_other, &periodic_work>(bad).code() == om_err_invalid_argument.code);
        task_config dangling{};
        dangling.after_count = 1;
        t_check("after_count 无数组 invalid_argument",
                m.add_task<tag_other, &periodic_work>(dangling).code() == om_err_invalid_argument.code);
        m.shutdown();
    }

    t_section(24, "async 边界");
    {
        manager m;
        async_slot<int> s;
        (void)m.async_run<tag_ordered>(s, []() noexcept { return 1; });
        t_check("async_run 非 empty 槽 already_exists",
                m.async_run<tag_ordered>(s, []() noexcept { return 2; }).code() == om_err_already_exists.code);
        m.run_until_idle<tag_ordered>();
        t_check("首个 async 结果 1", s.ready() && *s.result() == 1);
        t_check("take 后 empty", [&]
        {
            const int v = s.take();
            return s.state() == async_state::empty && v == 1;
        }());
        t_check("then 无生产者 invalid_argument",
                m.then<tag_ordered>(s, "x", []() noexcept {}).code() == om_err_invalid_argument.code);
        async_slot<int> s2;
        t_check("async_run 空标签 runtime invalid_argument",
                m.async_run_runtime(std::string_view{}, s2, []() noexcept { return 2; }).code() == om_err_invalid_argument.code);
        t_check("失败槽状态 failed", s2.state() == async_state::failed);
        async_slot<void> s3;
        (void)m.async_run<tag_ordered>(s3, []() noexcept { return fail_work_int(); });
        m.run_until_idle<tag_ordered>();
        t_check("返回失败 om 槽 failed", s3.state() == async_state::failed && !s3.error().ok());
        g_then_after_fail = 0;
        t_check("then 接失败槽仍执行", m.then<tag_ordered>(s3, "afterfail", &then_after_fail_work).ok());
        m.run_until_idle<tag_ordered>();
        t_check("then 失败后续已执行", g_then_after_fail == 1);
        t_check("wait_for 等到结果", [&]
        {
            // wait_for 只轮询不参与执行，需要一个真正在跑的工作线程。
            manager m2;
            auto bt = thread::basic_thread::create<tag_ordered>("async-wait");
            if (!m2.add_thread<tag_ordered>("async-wait", std::move(bt)).ok())
            {
                return false;
            }
            async_slot<int> slot;
            if (!m2.async_run<tag_ordered>(slot, []() noexcept { return 4; }).ok())
            {
                return false;
            }
            const bool waited = wait_for(slot, std::chrono::seconds(2)).ok();
            const bool got = slot.ready() && *slot.result() == 4;
            m2.shutdown();
            return waited && got;
        }());
        async_slot<int> s5;
        (void)m.async_run<tag_ordered>(s5, []() noexcept { return 5; });
        t_check("运行中槽 cancel 请求生效", [&]
        {
            // 设计 15.8：cancel() 返回「是否由本调用推到 cancelled」；运行中只置请求位。
            const bool c = s5.cancel();
            m.run_until_idle<tag_ordered>();
            return !c && s5.cancel_requested() && s5.state() == async_state::cancelled &&
                   s5.error().code() == om_err_cancelled.code;
        }());
        t_check("空槽 cancel 直接 cancelled", [&]
        {
            async_slot<int> s7;
            const bool c = s7.cancel();
            return c && s7.state() == async_state::cancelled && s7.error().code() == om_err_cancelled.code;
        }());
        m.shutdown();
        t_check("shutdown 后 async_run shutting_down", [&]
        {
            async_slot<int> s6;
            return m.async_run<tag_ordered>(s6, []() noexcept { return 6; }).code() == om_err_shutting_down.code &&
                   s6.state() == async_state::failed;
        }());
    }

    t_section(25, "runtime 系列覆盖");
    {
        manager m;
        auto bt = thread::basic_thread::create_runtime("rt_full", "w0");
        t_check("create_thread_runtime 有效", bt.valid() && bt.identity().name == "w0");
        const std::string_view subs[1] = {"rt_full2"};
        t_check("subscribe_tags_runtime 成功", bt.subscribe_tags_runtime(subs, 1).ok());
        t_check("subscribe_tags_runtime count0 invalid",
                bt.subscribe_tags_runtime(nullptr, 0).code() == om_err_invalid_argument.code);
        g_switch_calls = 0;
        // 任务表操作先在没有工作线程的情况下完成（工作线程会立刻抢走一次性任务，查询结果不确定）。
        t_check("add_task_runtime 成功", m.add_task_runtime<&switch_work>("rt_full", task_config{}).ok());
        t_check("task_count_runtime==1", m.task_count_runtime("rt_full") == 1);
        t_check("for_each_task_runtime 成功", m.for_each_task_runtime("rt_full", [&](task_key, std::uint32_t) noexcept {}).ok());
        function_id order[1] = {function_id_of<&switch_work>()};
        t_check("reorder_runtime 成功", m.reorder_runtime("rt_full", order, 1).ok());
        t_check("adjust_order_runtime 成功", m.adjust_order_runtime("rt_full", function_id_of<&switch_work>(), 1).ok());
        t_check("retag_task_runtime 成功", m.retag_task_runtime("rt_full", function_id_of<&switch_work>(), "rt_full2").ok());
        t_check("retag 后数量", m.task_count_runtime("rt_full") == 0 && m.task_count_runtime("rt_full2") == 1);
        t_check("add_thread_runtime 成功", m.add_thread_runtime("rt_full", "w0", std::move(bt)).ok());
        t_check("find_thread_runtime 命中", m.find_thread_runtime("rt_full", "w0") != nullptr);
        t_check("thread_count_runtime==1", m.thread_count_runtime("rt_full") == 1);
        t_check("run_runtime 成功", m.run_runtime("rt_full2").ok() && g_switch_calls == 1);
        t_check("run_one_runtime 无任务 false", !m.run_one_runtime("rt_full2"));
        t_check("retag_self_runtime 任务外 unsupported",
                retag_self_runtime("rt_full2").code() == om_err_unsupported_operation.code);
        t_check("spawn 任务外 unsupported",
                m.spawn<tag_ordered, &spawn_child>().code() == om_err_unsupported_operation.code);
        t_check("wait_children 任务外 unsupported",
                m.wait_children().code() == om_err_unsupported_operation.code);
        function_id no_fn[1] = {4242u};
        t_check("remove_task_runtime 不存在 not_found",
                m.remove_task_runtime("rt_full2", 4242u).code() == om_err_not_found.code);
        t_check("remove_task_all_runtime 不存在 0", m.remove_task_all_runtime("rt_full2", 4242u) == 0);
        t_check("reorder_runtime 不存在 not_found", [&]
        {
            const operating_message om = m.reorder_runtime("rt_full2", no_fn, 1);
            return om.code() == om_err_not_found.code;
        }());
        t_check("frame_budget_runtime 默认 0", m.frame_budget_runtime("rt_full2") == 0.0);
        t_check("set_frame_budget_runtime 成功", [&]
        {
            m.set_frame_budget_runtime("rt_full2", 5000000.0);
            return m.frame_budget_runtime("rt_full2") == 5000000.0;
        }());
        t_check("run_for_runtime 成功", m.run_for_runtime("rt_full2", 1000000.0).ok());
        m.wait_idle_runtime("rt_full2");
        t_check("wait_idle_runtime 调用", true);
        t_check("pending_count_runtime==0", m.pending_count_runtime("rt_full2") == 0);
        t_check("wait_idle_for_runtime 成功", m.wait_idle_for_runtime("rt_full2", 1000000.0));
        t_check("range_remaining_runtime 不存在 0", m.range_remaining_runtime(4242u) == 0);
        t_check("pending_predecessors_runtime 不存在 0", m.pending_predecessors_runtime(4242u) == 0);
        t_check("pending_posts_runtime==0", m.pending_posts_runtime("rt_full2") == 0);
        t_check("post_runtime 成功", m.post_runtime("rt_full2", []() noexcept {}));
        t_check("stats_runtime threads==1", m.stats_runtime("rt_full2").threads == 1);
        m.set_tag_capability_runtime("rt_full2", tag_capability::elastic_threads, true);
        t_check("remove_thread_runtime 成功", m.remove_thread_runtime("rt_full2", "w0").ok());
        m.shutdown_runtime();
        t_check("shutdown_runtime 调用", true);
    }

    t_section(26, "并发压力与槽复用");
    {
        manager m;
        constexpr int k_workers = 4;
        basic_thread workers[k_workers];
        for (int i = 0; i < k_workers; ++i)
        {
            workers[i] = thread::basic_thread::create<tag_err_random>("stress" + std::to_string(i));
            t_check("stress add_thread", m.add_thread<tag_err_random>("stress" + std::to_string(i), std::move(workers[i])).ok());
        }
        g_stress_calls = 0;
        constexpr int k_tasks = 2000;
        for (int i = 0; i < k_tasks; ++i)
        {
            task_config cfg{};
            cfg.instance = static_cast<std::uint32_t>(i);
            (void)m.add_task<tag_err_random, &stress_work>(cfg);
        }
        t_check("stress wait_idle_for", m.wait_idle_for<tag_err_random>(10000000000.0));
        m.shutdown();
        t_check("stress 全部执行", g_stress_calls.load() == k_tasks);
        t_check("stress 槽归零", m.memory_usage().task_slots_used == 0);
    }

    test_concurrency_regression();
    test_retag_regression();

    return t_end("test_module_thread");
}
