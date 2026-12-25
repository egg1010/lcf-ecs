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
    auto om = spawn<tag_ordered, &spawn_child>(*m);
    (void)om;
    (void)wait_children(*m);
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


int main()
{
    t_begin("test_module_thread — 模块功能测试: thread");

    t_section(1, "线程创建与生命周期");
    {
        manager m;
        auto thread_handle = create_thread<tag_ordered>("w");
        t_check("create_thread 有效", thread_handle.valid());
        t_check("默认非协程线程", !thread_handle.coroutine_enabled());
        t_check("thread identity 名称", thread_handle.identity().name == "w");
        t_check("thread 初始订阅", thread_handle.subscriptions().size() == 1 &&
                                       thread_handle.index_in(thread_handle.identity().tag_id) == 0);
        auto om = add_thread<tag_ordered>(m, "w", std::move(thread_handle));
        t_check("add_thread 成功", om.ok());
        t_check("thread_count==1", thread_count<tag_ordered>(m) == 1);
        auto* found = find_thread<tag_ordered>(m, "w");
        t_check("find_thread 命中", found != nullptr);
        t_check("find_thread 不存在", find_thread<tag_ordered>(m, "none") == nullptr);
        shutdown(m);
        t_check("shutdown 后 add_task 被拒", !add_task<tag_ordered, &log_one>(m, task_config{}).ok());
        shutdown(m);
    }

    t_section(2, "任务添加、查询与顺序");
    {
        manager m;

        reset_log();
        auto o1 = add_task<tag_ordered, &log_one>(m, task_config{});
        auto o2 = add_task<tag_ordered, &log_two>(m, task_config{});
        auto o3 = add_task<tag_ordered, &log_three>(m, task_config{});
        t_check("add_task 三个成功", o1.ok() && o2.ok() && o3.ok());
        t_check("task_count==3", task_count<tag_ordered>(m) == 3);
        int seen = 0;
        std::uint32_t last_pos = 0;
        auto fe = for_each_task<tag_ordered>(m, [&](task_key, std::uint32_t pos) noexcept
        {
            ++seen;
            last_pos = pos;
        });
        t_check("for_each_task 可用", fe.ok() && seen == 3 && last_pos == 3);
        run_until_idle<tag_ordered>(m);
        t_check("default 顺序执行", g_log_count == 3 && g_log[0] == 1 && g_log[1] == 2 && g_log[2] == 3);

        reset_log();
        (void)add_task<tag_ordered, &log_one>(m, task_config{});
        (void)add_task<tag_ordered, &log_two>(m, task_config{});
        (void)add_task<tag_ordered, &log_three>(m, task_config{});
        t_check("adjust_order 成功", adjust_order<tag_ordered, &log_three>(m, 1).ok());
        run_until_idle<tag_ordered>(m);
        t_check("adjust_order 生效", g_log_count == 3 && g_log[0] == 3 && g_log[1] == 1 && g_log[2] == 2);

        reset_log();
        (void)add_task<tag_ordered, &log_one>(m, task_config{});
        (void)add_task<tag_ordered, &log_two>(m, task_config{});
        (void)add_task<tag_ordered, &log_three>(m, task_config{});
        t_check("remove_task 成功", remove_task<tag_ordered, &log_two>(m).ok());
        t_check("remove_task 后数量", task_count<tag_ordered>(m) == 2);
        t_check("remove_task_all 成功", remove_task_all<tag_ordered, &log_one>(m) == 1);
        t_check("remove_task_all 后数量", task_count<tag_ordered>(m) == 1);
        shutdown(m);
    }

    t_section(3, "range、post 与 add_after");
    {
        manager m;

        g_range_sum = 0;
        auto ar = add_range<tag_ordered>(m, "r", range_config{0, 100, 10}, task_config{}, &range_sum);
        auto rid = function_id_of<&range_sum>();
        t_check("add_range 成功", ar.ok());
        t_check("range_remaining 初始", range_remaining<tag_ordered>(m, rid) == 1);
        run_until_idle<tag_ordered>(m);
        t_check("range 总和 100", g_range_sum == 100);
        t_check("range_remaining 归零", range_remaining<tag_ordered>(m, rid) == 0);

        g_post = 0;
        t_check("post 成功", post<tag_ordered>(m, []() noexcept { g_post = 7; }));
        t_check("pending_posts==1", pending_posts<tag_ordered>(m) == 1);
        run_until_idle<tag_ordered>(m);
        t_check("post 已执行", g_post == 7 && pending_posts<tag_ordered>(m) == 0);

        reset_log();
        (void)add_task<tag_ordered, &log_one>(m, task_config{});
        (void)add_task<tag_ordered, &log_two>(m, task_config{});
        function_id pred[1] = {function_id_of<&log_one>()};
        auto add_after_om = add_after<tag_ordered>(m, function_id_of<&log_two>(), std::span<const function_id>(pred, 1));
        t_check("add_after 成功", add_after_om.ok());
        t_check("pending_predecessors==1", pending_predecessors<tag_ordered>(m, function_id_of<&log_two>()) == 1);
        run_until_idle<tag_ordered>(m);
        t_check("add_after 顺序", g_log_count == 2 && g_log[0] == 1 && g_log[1] == 2);
        shutdown(m);
    }

    t_section(4, "bundle、spawn、sliced 与 observer");
    {
        manager m;

        reset_log();
        auto bundle = add_bundle<tag_ordered, &log_one, &log_two, &log_three>(m, task_config{});
        t_check("add_bundle 成功", bundle.ok());
        t_check("bundle 数量 1", task_count<tag_ordered>(m) == 1);
        run_until_idle<tag_ordered>(m);
        t_check("bundle 顺序", g_log_count == 3 && g_log[0] == 1 && g_log[1] == 2 && g_log[2] == 3);

        g_spawn_calls = 0;
        (void)add_task<tag_ordered, &spawn_parent>(m, task_config{}, &m);
        run_until_idle<tag_ordered>(m);
        t_check("spawn 子任务完成", g_spawn_calls == 1);

        g_slice_calls = 0;
        auto sliced = add_sliced<tag_ordered>(m, task_config{}, &slice_job, &g_slice_calls, 3);
        t_check("add_sliced 成功", sliced.ok());
        run_until_idle<tag_ordered>(m);
        t_check("sliced 执行 3 次", g_slice_calls == 3);

        g_obs_count = 0;
        tag_observer::observer ob{&g_obs_count};
        set_observer<tag_observer>(m, &ob);
        (void)add_task<tag_observer, &log_one>(m, task_config{});
        run_until_idle<tag_observer>(m);
        t_check("observer 收到事件", g_obs_count > 0);
        shutdown(m);
    }

    t_section(5, "async_run 与 then");
    {
        manager m;
        async_slot<int> slot;
        auto om = async_run<tag_ordered>(m, slot, []() noexcept { return 7; });
        t_check("async_run 成功", om.ok());
        g_then = 0;
        auto tom = then<tag_ordered>(m, slot, "cont", []() noexcept { g_then = 1; });
        t_check("then 成功", tom.ok());
        run_until_idle<tag_ordered>(m);
        t_check("async 结果 ready", slot.state() == async_state::ready && slot.result() != nullptr && *slot.result() == 7);
        t_check("then 执行", g_then == 1);
        shutdown(m);
    }

    t_section(6, "shutdown 后状态");
    {
        manager m;
        shutdown(m);
        t_check("shutdown 后 run 失败", !run<tag_ordered>(m).ok());
        t_check("shutdown 后 task_count 可读", task_count<tag_ordered>(m) == 0);
    }

    t_section(7, "调度策略注册与默认接线");
    {
        manager m;
        t_check("strategy_id_of 随机策略", strategy_id_of<random_strategy>() != 0);
        g_strategy_calls = 0;
        t_check("random 标签 add_task", add_task<tag_random, &strategy_work>(m, task_config{}).ok());
        run_until_idle<tag_random>(m);
        t_check("random 标签默认策略执行", g_strategy_calls == 1);
        shutdown(m);
    }

    t_section(8, "parallel_units 并行执行");
    {
        manager m;
        auto p1 = create_thread<tag_parallel>("p1");
        auto p2 = create_thread<tag_parallel>("p2");
        g_parallel_calls = 0;
        g_parallel_a.store(0);
        g_parallel_b.store(0);
        g_parallel_inflight.store(0);
        g_parallel_max.store(0);
        task_config cfg{};
        cfg.long_running = true;
        cfg.execution_count = 0;
        t_check("parallel 任务添加", add_task<tag_parallel, &parallel_work_a>(m, cfg).ok() &&
                                          add_task<tag_parallel, &parallel_work_b>(m, cfg).ok());
        t_check("parallel 线程创建", add_thread<tag_parallel>(m, "p1", std::move(p1)).ok() &&
                                          add_thread<tag_parallel>(m, "p2", std::move(p2)).ok());
        for (int i = 0; i < 200 && (g_parallel_a.load() < 1 || g_parallel_b.load() < 1); ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        // long_running 任务会重复执行，只能断言「都跑过」而不是「恰好两次」。
        t_check("parallel 两个任务都执行", g_parallel_a.load() >= 1 && g_parallel_b.load() >= 1);
        t_check("parallel 真并行重叠", g_parallel_max.load() >= 2);
        shutdown(m);
    }

    t_section(9, "帧预算与 planned 策略");
    {
        manager m;
        g_budget_ticks = 0;
        for (int i = 0; i < 5; ++i)
        {
            task_config cfg{};
            cfg.instance = static_cast<std::uint32_t>(i);
            (void)add_task<tag_budget, &budget_work>(m, cfg);
        }
        set_frame_budget<tag_budget>(m, 1000000.0);
        auto budget_om = run<tag_budget>(m);
        t_check("frame budget run 成功", budget_om.ok());
        t_check("frame budget 中途停", g_budget_ticks > 0 && g_budget_ticks < 5);
        set_frame_budget<tag_budget>(m, 0.0);
        (void)run<tag_budget>(m);
        t_check("frame budget 后跑完", g_budget_ticks == 5);

        g_planned_calls = 0;
        (void)add_task<tag_planned, &planned_work>(m, task_config{});
        auto plan_om = set_random_plan<tag_planned>(m, random_plan::planned);
        t_check("set_random_plan 成功", plan_om.ok());
        run_until_idle<tag_planned>(m);
        t_check("planned 策略执行", g_planned_calls == 1);
        shutdown(m);
    }

    t_section(10, "set_tag_mode_runtime ordered 后的 range");
    {
        manager m;
        auto sm = set_tag_mode_runtime(m, "switched_ordered", execution_mode::ordered);
        t_check("set_tag_mode_runtime 成功", sm.ok());
        g_range_sum = 0;
        auto ar = add_range_runtime(m, "switched_ordered", "r2", range_config{0, 100, 10}, task_config{}, &range_sum);
        t_check("ordered 切换后 add_range 成功", ar.ok());
        auto ro = run_runtime(m, "switched_ordered");
        t_check("ordered 切换后 run 成功", ro.ok());
        t_check("ordered 切换后 range 总和 100", g_range_sum == 100);
        g_switch_calls = 0;
        auto at = add_task_runtime<&switch_work>(m, "switched_ordered", task_config{});
        t_check("ordered 切换后 add_task 成功", at.ok());
        auto ro2 = run_runtime(m, "switched_ordered");
        t_check("ordered 切换后普通任务执行", ro2.ok() && g_switch_calls == 1);
        shutdown(m);
    }

    t_section(11, "set_tag_mode_runtime 模式切换后策略归一");
    {
        manager m;
        auto sr = set_tag_mode_runtime(m, "switch_rt", execution_mode::random);
        t_check("switch 模式切 random 成功", sr.ok());
        auto so = set_tag_mode_runtime(m, "switch_rt", execution_mode::ordered);
        t_check("switch 模式切 ordered 成功", so.ok());
        g_switch_calls = 0;
        auto st = add_task_runtime<&switch_work>(m, "switch_rt", task_config{});
        t_check("switch 后 add_task 成功", st.ok());
        auto srun = run_runtime(m, "switch_rt");
        t_check("switch 后任务执行", srun.ok() && g_switch_calls == 1);
        shutdown(m);
    }

    t_section(12, "wait_idle_for、能力与统计");
    {
        manager m;
        t_check("safety_limits==100000", safety_limits == 100000);
        auto sc = set_tag_capability_runtime(m, "cap_rt", tag_capability::cancellable, true);
        t_check("set_tag_capability_runtime 成功", sc.ok());
        g_switch_calls = 0;
        auto at = add_task_runtime<&switch_work>(m, "cap_rt", task_config{});
        t_check("cap_rt add_task 成功", at.ok());
        t_check("wait_idle_for_runtime 成功", wait_idle_for_runtime(m, "cap_rt", 1000000000.0));
        t_check("wait_idle_for 后任务执行", g_switch_calls == 1);
        t_check("pending_count_runtime==0", pending_count_runtime(m, "cap_rt") == 0);
        auto st = stats_runtime(m, "cap_rt");
        t_check("stats_runtime completed>=1", st.completed >= 1);
        auto ms = memory_usage(m);
        t_check("memory_usage block_count>0", ms.block_count > 0);
        auto shr = shrink_runtime(m, "cap_rt");
        t_check("shrink_runtime 成功", shr.ok());
        shutdown(m);
    }

    t_section(13, "其余公共接口覆盖");
    {
        manager m;
        reset_log();
        (void)add_task<tag_ordered, &log_one>(m, task_config{});
        (void)add_task<tag_ordered, &log_two>(m, task_config{});
        t_check("reorder 模板成功", reorder<tag_ordered, &log_two, &log_one>(m).ok());
        t_check("retag_task 成功", retag_task<tag_ordered, tag_other, &log_one>(m).ok());
        t_check("retag_task 后数量", task_count<tag_ordered>(m) == 1 && task_count<tag_other>(m) == 1);
        frame_begin(m);
        frame_end(m);
        memory_policy pol{};
        set_memory_policy(m, pol);
        t_check("shrink_tag 成功", shrink_tag<tag_ordered>(m).ok());
        run_until_idle<tag_other>(m);
        t_check("run_after 成功", run_after<tag_ordered, tag_other>(m).ok());
        set_tag_mode_runtime(m, "rt_strategy", execution_mode::random);
        t_check("set_strategy_runtime 成功",
                set_strategy_runtime(m, "rt_strategy", strategy_id_of<random_strategy>()).ok());
        set_tag_capability_runtime(m, "cap_rt2", tag_capability::backpressure, true);
        t_check("set_max_pending_runtime 成功", set_max_pending_runtime(m, "cap_rt2", 4).ok());
        (void)add_task<tag_ordered, &log_two>(m, task_config{});
        (void)cancel_task<tag_ordered, &log_two>(m);
        t_check("parallel_for 成功", parallel_for<tag_ordered>(m, 0, 20, 5, &range_sum));
        shutdown(m);
    }

    t_section(14, "retag_self 任务内改标签");
    {
        manager m;
        g_retag_self_ok = 0;
        (void)add_task<tag_ordered, &retag_self_work>(m, task_config{});
        run_until_idle<tag_ordered>(m);
        t_check("retag_self 调用成功", g_retag_self_ok == 1);
        shutdown(m);
    }

    t_section(15, "协程 yield 与 sleep_for");
    {
#if LCF_THREAD_COROUTINE
        manager m;
        g_coro_count = 0;
        auto ct = create_thread<tag_coro>("coro", true);
        t_check("协程线程创建成功", ct.valid() && ct.coroutine_enabled());
        t_check("协程线程 add_thread 成功", add_thread<tag_coro>(m, "coro", std::move(ct)).ok());
        (void)add_task<tag_coro, &coro_yield_work>(m, task_config{});
        run_until_idle<tag_coro>(m);
        t_check("协程 yield 两次计数", g_coro_count == 2);
        g_coro_count = 0;
        const auto start = std::chrono::steady_clock::now();
        (void)add_task<tag_coro, &coro_sleep_work>(m, task_config{});
        run_until_idle<tag_coro>(m);
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
        t_check("协程 sleep_for 计数", g_coro_count == 2);
        t_check("协程 sleep_for 等待", elapsed >= 4);
        shutdown(m);
#else
        t_check("协程不可用（跳过）", true);
#endif
    }

    t_section(16, "remove_thread 与 elastic_threads 能力");
    {
        manager m;
        auto bt = create_thread_runtime("elastic_rt", "ew");
        t_check("runtime 线程创建成功", bt.valid());
        t_check("runtime 线程 add_thread 成功", add_thread_runtime(m, "elastic_rt", "ew", std::move(bt)).ok());
        t_check("无 elastic 能力拒绝 remove_thread", !remove_thread_runtime(m, "elastic_rt", "ew").ok());
        set_tag_capability_runtime(m, "elastic_rt", tag_capability::elastic_threads, true);
        t_check("弹性线程 remove_thread 成功", remove_thread_runtime(m, "elastic_rt", "ew").ok());
        for (int i = 0; i < 100 && thread_count_runtime(m, "elastic_rt") != 0; ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        t_check("remove_thread 后线程数归零", thread_count_runtime(m, "elastic_rt") == 0);
        shutdown(m);
    }

    t_section(17, "thread_hooks 回调");
    {
        manager m;
        g_hook_start.store(0, std::memory_order_relaxed);
        g_hook_stop.store(0, std::memory_order_relaxed);
        thread_hooks hooks{&hook_on_start, &hook_on_stop, nullptr};
        auto bt = create_thread<tag_ordered>("hooked", hooks);
        t_check("带 hooks 线程创建成功", bt.valid());
        t_check("带 hooks 线程 add_thread 成功", add_thread<tag_ordered>(m, "hooked", std::move(bt)).ok());
        for (int i = 0; i < 100 && g_hook_start == 0; ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        t_check("on_start 已调用", g_hook_start == 1);
        shutdown(m);
        t_check("on_stop 已调用", g_hook_stop == 1);
    }

    t_section(18, "协程 when_all");
    {
#if LCF_THREAD_COROUTINE
        manager m;
        g_when_all_ok = 0;
        auto ct = create_thread<tag_coro>("coro2", true);
        (void)add_thread<tag_coro>(m, "coro2", std::move(ct));
        async_slot<int> a;
        async_slot<int> b;
        (void)async_run<tag_coro>(m, a, []() noexcept { return 3; });
        (void)async_run<tag_coro>(m, b, []() noexcept { return 4; });
        (void)add_task<tag_coro, &coro_when_all_work>(m, task_config{}, &a, &b);
        run_until_idle<tag_coro>(m);
        t_check("when_all 恢复成功", g_when_all_ok == 1);
        t_check("when_all 槽值", a.ready() && b.ready());
        shutdown(m);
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
        auto ct = create_thread<tag_coro>("coro3", true);
        (void)add_thread<tag_coro>(m, "coro3", std::move(ct));
        async_slot<int> a;
        async_slot<int> b;
        a.set(5);
        (void)add_task<tag_coro, &coro_when_any_work>(m, task_config{}, &a, &b);
        run_until_idle<tag_coro>(m);
        t_check("when_any 返回就绪槽下标", g_when_any_idx == 0);
        async_slot<int> s;
        (void)add_task<tag_coro, &coro_timeout_work>(m, task_config{}, &s);
        run_until_idle<tag_coro>(m);
        t_check("timeout 得到超时结果", g_timeout_seen == 1);
        shutdown(m);
#else
        t_check("协程不可用（跳过）", true);
#endif
    }

    t_section(20, "async wait / wait_for / then_ok");
    {
        manager m;
        async_slot<int> s;
        (void)async_run<tag_ordered>(m, s, []() noexcept { return 5; });
        run_until_idle<tag_ordered>(m);
        t_check("wait 已完成槽成功", wait(s).ok());
        async_slot<int> s2;
        t_check("wait_for 超时失败", !wait_for(s2, std::chrono::milliseconds(1)).ok());
        g_then_ok_called = 0;
        then_ok<tag_ordered>(m, s, "okcont", []() noexcept { ++g_then_ok_called; });
        run_until_idle<tag_ordered>(m);
        t_check("then_ok 成功槽继续执行", g_then_ok_called == 1);
        async_slot<void> fs;
        (void)async_run<tag_ordered>(m, fs, &fail_work);
        g_then_ok_called = 0;
        then_ok<tag_ordered>(m, fs, "failcont", []() noexcept { ++g_then_ok_called; });
        run_until_idle<tag_ordered>(m);
        t_check("then_ok 失败槽跳过", g_then_ok_called == 0 && fs.state() == async_state::failed);
        shutdown(m);
    }

    t_section(21, "错误码矩阵");
    {
        manager m;
        t_check("空线程名 create_thread 无效", !create_thread<tag_ordered>(std::string_view{}).valid());
        t_check("subscribe_tags 后 add_thread 前 可用", [&]
        {
            auto bt = create_thread<tag_other>("sub-before");
            return subscribe_tags<tag_ordered>(bt).ok();
        }());
        t_check("add_thread 身份不符 type_mismatch", [&]
        {
            auto bt = create_thread<tag_ordered>("wrong-tag");
            return add_thread<tag_other>(m, "wrong-tag", std::move(bt)).code() == om_err_type_mismatch.code;
        }());
        t_check("重复线程名 already_exists", [&]
        {
            manager m2;
            auto bt = create_thread<tag_other>("dup");
            (void)add_thread<tag_other>(m2, "dup", std::move(bt));
            auto bt2 = create_thread<tag_other>("dup");
            const bool ok = add_thread<tag_other>(m2, "dup", std::move(bt2)).code() == om_err_already_exists.code;
            shutdown(m2);
            return ok;
        }());
        t_check("find_thread_runtime 不存在 not_found", find_thread_runtime(m, "no_such_tag", "x") == nullptr);
        t_check("adjust_order 越界 out_of_range", [&]
        {
            (void)add_task<tag_ordered, &log_one>(m, task_config{});
            return adjust_order<tag_ordered, &log_one>(m, 0).code() == om_err_out_of_range.code;
        }());
        t_check("adjust_order 不存在 not_found", [&]
        {
            return adjust_order<tag_ordered, &log_two>(m, 1).code() == om_err_not_found.code;
        }());
        t_check("remove_task 不存在 not_found",
                remove_task<tag_ordered, &log_two>(m).code() == om_err_not_found.code);
        t_check("reorder 不存在 not_found", reorder<tag_ordered, &log_two>(m).code() == om_err_not_found.code);
        t_check("add_task 重复 key already_exists", [&]
        {
            return add_task<tag_ordered, &log_one>(m, task_config{}).code() == om_err_already_exists.code;
        }());
        t_check("add_task 越界 order out_of_range", [&]
        {
            return add_task<tag_ordered, &log_three>(m, task_config{9u, 0u}).code() == om_err_out_of_range.code;
        }());
        t_check("add_range begin>=end invalid_argument", [&]
        {
            return add_range<tag_ordered>(m, "bad", range_config{5, 5, 1}, task_config{}, &range_sum).code() == om_err_invalid_argument.code;
        }());
        t_check("add_range 重复 already_exists", [&]
        {
            (void)add_range<tag_ordered>(m, "dup_range", range_config{0, 10, 5}, task_config{}, &range_sum);
            return add_range<tag_ordered>(m, "dup_range", range_config{0, 10, 5}, task_config{}, &range_sum).code() == om_err_already_exists.code;
        }());
        t_check("add_range_runtime 新标签自动创建并重复 already_exists", [&]
        {
            (void)add_range_runtime(m, "rt_new_range", "x", range_config{0, 10, 5}, task_config{}, &range_sum);
            return add_range_runtime(m, "rt_new_range", "x", range_config{0, 10, 5}, task_config{}, &range_sum).code() == om_err_already_exists.code;
        }());
        (void)add_task<tag_err_random, &log_one>(m, task_config{});
        t_check("for_each_task 随机标签 unsupported", [&]
        {
            return for_each_task<tag_err_random>(m, [](task_key, std::uint32_t) noexcept {}).code() == om_err_unsupported_operation.code;
        }());
        t_check("reorder 随机标签 unsupported",
                reorder<tag_err_random, &log_one>(m).code() == om_err_unsupported_operation.code);
        t_check("set_random_plan 有序标签 unsupported",
                set_random_plan<tag_ordered>(m, random_plan::planned).code() == om_err_unsupported_operation.code);
        t_check("set_strategy_runtime 未注册 not_found",
                set_strategy_runtime(m, "rt_strategy", 9999u).code() == om_err_not_found.code);
        t_check("set_tag_mode_runtime 空标签 invalid_argument",
                set_tag_mode_runtime(m, std::string_view{}, execution_mode::random).code() == om_err_invalid_argument.code);
        t_check("adjust_order 随机标签 unsupported", [&]
        {
            (void)set_tag_mode_runtime(m, "rt_adj", execution_mode::random);
            (void)add_task_runtime<&switch_work>(m, "rt_adj", task_config{});
            return adjust_order_runtime(m, "rt_adj", function_id_of<&switch_work>(), 1).code() == om_err_unsupported_operation.code;
        }());
        t_check("add_after 成环 invalid_argument", [&]
        {
            (void)add_task<tag_ordered, &log_two>(m, task_config{});
            function_id self[1] = {function_id_of<&log_two>()};
            return add_after<tag_ordered>(m, function_id_of<&log_two>(), std::span<const function_id>(self, 1)).code() == om_err_invalid_argument.code;
        }());
        t_check("add_after 前驱不存在 not_found", [&]
        {
            function_id missing[1] = {4242u};
            return add_after<tag_ordered>(m, function_id_of<&log_one>(), std::span<const function_id>(missing, 1)).code() == om_err_not_found.code;
        }());
        t_check("add_bundle 成员重复 already_exists",
                add_bundle<tag_ordered, &log_one, &log_one>(m, task_config{}).code() == om_err_already_exists.code);
        t_check("subscribe_tags 重复 already_exists", [&]
        {
            auto bt = create_thread<tag_other>("sub-dup");
            (void)subscribe_tags<tag_ordered>(bt);
            return subscribe_tags<tag_ordered>(bt).code() == om_err_already_exists.code;
        }());
        t_check("unsubscribe 创建标签 unsupported", [&]
        {
            auto bt = create_thread<tag_other>("unsub");
            return unsubscribe_tag<tag_other>(bt).code() == om_err_unsupported_operation.code;
        }());
        t_check("unsubscribe 不存在 not_found", [&]
        {
            auto bt = create_thread<tag_other>("unsub2");
            return unsubscribe_tag_runtime(bt, "rt_adj").code() == om_err_not_found.code;
        }());
        t_check("add_bundle_runtime 空指针 invalid_argument",
                add_bundle_runtime(m, "rt_adj", nullptr, 0, task_config{}).code() == om_err_invalid_argument.code);
        shutdown(m);
        t_check("shutdown 后 add_thread shutting_down", [&]
        {
            auto bt = create_thread_runtime("rt_adj", "late");
            return bt.valid() && add_thread_runtime(m, "rt_adj", "late", std::move(bt)).code() == om_err_shutting_down.code;
        }());
    }

    t_section(22, "能力门禁");
    {
        manager m;
        (void)add_task<tag_ordered, &cancel_probe>(m, task_config{});
        t_check("cancel_task 无能力 unsupported",
                cancel_task<tag_ordered, &cancel_probe>(m).code() == om_err_unsupported_operation.code);
        t_check("set_max_pending 无能力 unsupported",
                set_max_pending<tag_ordered>(m, 4).code() == om_err_unsupported_operation.code);
        t_check("set_max_pending 0 无需能力", set_max_pending<tag_ordered>(m, 0).ok());
        t_check("remove_thread 无能力 unsupported", [&]
        {
            auto bt = create_thread<tag_ordered>("no-elastic");
            (void)add_thread<tag_ordered>(m, "no-elastic", std::move(bt));
            return remove_thread<tag_ordered>(m, "no-elastic").code() == om_err_unsupported_operation.code;
        }());
        (void)add_task<tag_cap_cancel, &cancel_probe>(m, task_config{});
        t_check("cancel_task 有能力成功", cancel_task<tag_cap_cancel, &cancel_probe>(m).ok());
        t_check("cancel_task 幂等再取消 ok", cancel_task<tag_cap_cancel, &cancel_probe>(m).ok());
        t_check("cancel_task 不存在实例 not_found",
                cancel_task<tag_cap_cancel, &cancel_probe>(m, 7).code() == om_err_not_found.code);
        t_check("set_max_pending 无标签 not_found",
                set_max_pending<tag_cap_backpressure>(m, 8).code() == om_err_not_found.code);
        (void)add_task<tag_cap_backpressure, &cancel_probe>(m, task_config{});
        t_check("set_max_pending 有能力成功", set_max_pending<tag_cap_backpressure>(m, 8).ok());
        t_check("set_max_pending 无能力 unsupported",
                set_max_pending<tag_cap_cancel>(m, 8).code() == om_err_unsupported_operation.code);
        shutdown(m);
    }

    t_section(23, "任务槽复用、周期与长任务");
    {
        manager m;
        g_long_running_ticks = 0;
        task_config lr{};
        lr.long_running = true;
        lr.execution_count = 0;
        (void)add_task<tag_ordered, &long_running_work>(m, lr);
        t_check("run_one 执行", run_one<tag_ordered>(m));
        t_check("run_one 再执行", run_one<tag_ordered>(m));
        t_check("long_running 留表", g_long_running_ticks == 2 && task_count<tag_ordered>(m) == 1);
        t_check("remove_task_all 长任务", remove_task_all<tag_ordered, &long_running_work>(m) == 1);

        g_periodic_ticks = 0;
        task_config pc{};
        pc.long_running = true;
        pc.period_ns = 1000000u;
        pc.execution_count = 0;
        (void)add_task<tag_other, &periodic_work>(m, pc);
        t_check("run_one 周期首跑", run_one<tag_other>(m) && g_periodic_ticks == 1);
        t_check("周期未到期不跑", !run_one<tag_other>(m));
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
        t_check("周期到期再跑", run_one<tag_other>(m) && g_periodic_ticks == 2);
        (void)remove_task_all<tag_other, &periodic_work>(m);

        task_config bad{};
        bad.period_ns = 1;
        t_check("period 非 long_running invalid_argument",
                add_task<tag_other, &periodic_work>(m, bad).code() == om_err_invalid_argument.code);
        task_config dangling{};
        dangling.after_count = 1;
        t_check("after_count 无数组 invalid_argument",
                add_task<tag_other, &periodic_work>(m, dangling).code() == om_err_invalid_argument.code);
        shutdown(m);
    }

    t_section(24, "async 边界");
    {
        manager m;
        async_slot<int> s;
        (void)async_run<tag_ordered>(m, s, []() noexcept { return 1; });
        t_check("async_run 非 empty 槽 already_exists",
                async_run<tag_ordered>(m, s, []() noexcept { return 2; }).code() == om_err_already_exists.code);
        run_until_idle<tag_ordered>(m);
        t_check("首个 async 结果 1", s.ready() && *s.result() == 1);
        t_check("take 后 empty", [&]
        {
            const int v = s.take();
            return s.state() == async_state::empty && v == 1;
        }());
        t_check("then 无生产者 invalid_argument",
                then<tag_ordered>(m, s, "x", []() noexcept {}).code() == om_err_invalid_argument.code);
        async_slot<int> s2;
        t_check("async_run 空标签 runtime invalid_argument",
                async_run_runtime(m, std::string_view{}, s2, []() noexcept { return 2; }).code() == om_err_invalid_argument.code);
        t_check("失败槽状态 failed", s2.state() == async_state::failed);
        async_slot<void> s3;
        (void)async_run<tag_ordered>(m, s3, []() noexcept { return fail_work_int(); });
        run_until_idle<tag_ordered>(m);
        t_check("返回失败 om 槽 failed", s3.state() == async_state::failed && !s3.error().ok());
        g_then_after_fail = 0;
        t_check("then 接失败槽仍执行", then<tag_ordered>(m, s3, "afterfail", &then_after_fail_work).ok());
        run_until_idle<tag_ordered>(m);
        t_check("then 失败后续已执行", g_then_after_fail == 1);
        async_slot<int> s4;
        t_check("wait_for 等到结果", [&]
        {
            // wait_for 只轮询不参与执行，需要一个真正在跑的工作线程。
            manager m2;
            auto bt = create_thread<tag_ordered>("async-wait");
            if (!add_thread<tag_ordered>(m2, "async-wait", std::move(bt)).ok())
            {
                return false;
            }
            async_slot<int> slot;
            if (!async_run<tag_ordered>(m2, slot, []() noexcept { return 4; }).ok())
            {
                return false;
            }
            const bool waited = wait_for(slot, std::chrono::seconds(2)).ok();
            const bool got = slot.ready() && *slot.result() == 4;
            shutdown(m2);
            return waited && got;
        }());
        async_slot<int> s5;
        (void)async_run<tag_ordered>(m, s5, []() noexcept { return 5; });
        t_check("运行中槽 cancel 请求生效", [&]
        {
            // 设计 15.8：cancel() 返回「是否由本调用推到 cancelled」；运行中只置请求位。
            const bool c = s5.cancel();
            run_until_idle<tag_ordered>(m);
            return !c && s5.cancel_requested() && s5.state() == async_state::cancelled &&
                   s5.error().code() == om_err_cancelled.code;
        }());
        t_check("空槽 cancel 直接 cancelled", [&]
        {
            async_slot<int> s7;
            const bool c = s7.cancel();
            return c && s7.state() == async_state::cancelled && s7.error().code() == om_err_cancelled.code;
        }());
        shutdown(m);
        t_check("shutdown 后 async_run shutting_down", [&]
        {
            async_slot<int> s6;
            return async_run<tag_ordered>(m, s6, []() noexcept { return 6; }).code() == om_err_shutting_down.code &&
                   s6.state() == async_state::failed;
        }());
    }

    t_section(25, "runtime 系列覆盖");
    {
        manager m;
        auto bt = create_thread_runtime("rt_full", "w0");
        t_check("create_thread_runtime 有效", bt.valid() && bt.identity().name == "w0");
        const std::string_view subs[1] = {"rt_full2"};
        t_check("subscribe_tags_runtime 成功", subscribe_tags_runtime(bt, subs, 1).ok());
        t_check("subscribe_tags_runtime count0 invalid",
                subscribe_tags_runtime(bt, nullptr, 0).code() == om_err_invalid_argument.code);
        g_switch_calls = 0;
        // 任务表操作先在没有工作线程的情况下完成（工作线程会立刻抢走一次性任务，查询结果不确定）。
        t_check("add_task_runtime 成功", add_task_runtime<&switch_work>(m, "rt_full", task_config{}).ok());
        t_check("task_count_runtime==1", task_count_runtime(m, "rt_full") == 1);
        t_check("for_each_task_runtime 成功", for_each_task_runtime(m, "rt_full", [&](task_key, std::uint32_t) noexcept {}).ok());
        function_id order[1] = {function_id_of<&switch_work>()};
        t_check("reorder_runtime 成功", reorder_runtime(m, "rt_full", order, 1).ok());
        t_check("adjust_order_runtime 成功", adjust_order_runtime(m, "rt_full", function_id_of<&switch_work>(), 1).ok());
        t_check("retag_task_runtime 成功", retag_task_runtime(m, "rt_full", function_id_of<&switch_work>(), "rt_full2").ok());
        t_check("retag 后数量", task_count_runtime(m, "rt_full") == 0 && task_count_runtime(m, "rt_full2") == 1);
        t_check("add_thread_runtime 成功", add_thread_runtime(m, "rt_full", "w0", std::move(bt)).ok());
        t_check("find_thread_runtime 命中", find_thread_runtime(m, "rt_full", "w0") != nullptr);
        t_check("thread_count_runtime==1", thread_count_runtime(m, "rt_full") == 1);
        t_check("run_runtime 成功", run_runtime(m, "rt_full2").ok() && g_switch_calls == 1);
        t_check("run_one_runtime 无任务 false", !run_one_runtime(m, "rt_full2"));
        t_check("retag_self_runtime 任务外 unsupported",
                retag_self_runtime("rt_full2").code() == om_err_unsupported_operation.code);
        t_check("spawn 任务外 unsupported",
                spawn<tag_ordered, &spawn_child>(m).code() == om_err_unsupported_operation.code);
        t_check("wait_children 任务外 unsupported",
                wait_children(m).code() == om_err_unsupported_operation.code);
        function_id no_fn[1] = {4242u};
        t_check("remove_task_runtime 不存在 not_found",
                remove_task_runtime(m, "rt_full2", 4242u).code() == om_err_not_found.code);
        t_check("remove_task_all_runtime 不存在 0", remove_task_all_runtime(m, "rt_full2", 4242u) == 0);
        t_check("reorder_runtime 不存在 not_found", [&]
        {
            const operating_message om = reorder_runtime(m, "rt_full2", no_fn, 1);
            return om.code() == om_err_not_found.code;
        }());
        t_check("frame_budget_runtime 默认 0", frame_budget_runtime(m, "rt_full2") == 0.0);
        t_check("set_frame_budget_runtime 成功", [&]
        {
            set_frame_budget_runtime(m, "rt_full2", 5000000.0);
            return frame_budget_runtime(m, "rt_full2") == 5000000.0;
        }());
        t_check("run_for_runtime 成功", run_for_runtime(m, "rt_full2", 1000000.0).ok());
        wait_idle_runtime(m, "rt_full2");
        t_check("wait_idle_runtime 调用", true);
        t_check("pending_count_runtime==0", pending_count_runtime(m, "rt_full2") == 0);
        t_check("wait_idle_for_runtime 成功", wait_idle_for_runtime(m, "rt_full2", 1000000.0));
        t_check("range_remaining_runtime 不存在 0", range_remaining_runtime(m, 4242u) == 0);
        t_check("pending_predecessors_runtime 不存在 0", pending_predecessors_runtime(m, 4242u) == 0);
        t_check("pending_posts_runtime==0", pending_posts_runtime(m, "rt_full2") == 0);
        t_check("post_runtime 成功", post_runtime(m, "rt_full2", []() noexcept {}));
        t_check("stats_runtime threads==1", stats_runtime(m, "rt_full2").threads == 1);
        set_tag_capability_runtime(m, "rt_full2", tag_capability::elastic_threads, true);
        t_check("remove_thread_runtime 成功", remove_thread_runtime(m, "rt_full2", "w0").ok());
        shutdown_runtime(m);
        t_check("shutdown_runtime 调用", true);
    }

    t_section(26, "并发压力与槽复用");
    {
        manager m;
        constexpr int k_workers = 4;
        basic_thread workers[k_workers];
        for (int i = 0; i < k_workers; ++i)
        {
            workers[i] = create_thread<tag_err_random>("stress" + std::to_string(i));
            t_check("stress add_thread", add_thread<tag_err_random>(m, "stress" + std::to_string(i), std::move(workers[i])).ok());
        }
        g_stress_calls = 0;
        constexpr int k_tasks = 2000;
        for (int i = 0; i < k_tasks; ++i)
        {
            task_config cfg{};
            cfg.instance = static_cast<std::uint32_t>(i);
            (void)add_task<tag_err_random, &stress_work>(m, cfg);
        }
        t_check("stress wait_idle_for", wait_idle_for<tag_err_random>(m, 10000000000.0));
        shutdown(m);
        t_check("stress 全部执行", g_stress_calls.load() == k_tasks);
        t_check("stress 槽归零", memory_usage(m).task_slots_used == 0);
    }

    return t_end("test_module_thread");
}
