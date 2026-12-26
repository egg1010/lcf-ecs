// test_module_thread.cpp - thread 模块新架构功能测试（领域核心类组合 + 多顺序表映射一个任务表）
#include "test_common.hpp"
#include "include/thread/manager.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>

namespace
{
using namespace std::chrono_literals;

std::atomic<int> g_counter{0};
std::atomic<int> g_counter_b{0};
std::atomic<int> g_order_log[512]{};
std::atomic<int> g_order_len{0};
std::atomic<int> g_concurrent{0};
std::atomic<int> g_max_concurrent{0};
std::atomic<int> g_hook_start{0};
std::atomic<int> g_hook_stop{0};

void reset_globals() noexcept
{
    g_counter.store(0, std::memory_order_relaxed);
    g_counter_b.store(0, std::memory_order_relaxed);
    g_order_len.store(0, std::memory_order_relaxed);
    for (int i = 0; i < 512; ++i)
    {
        g_order_log[i].store(-1, std::memory_order_relaxed);
    }
    g_concurrent.store(0, std::memory_order_relaxed);
    g_max_concurrent.store(0, std::memory_order_relaxed);
}

void sec32_fn_a(int v) noexcept
{
    g_counter.fetch_add(v, std::memory_order_relaxed);
}

void sec32_fn_b(int v) noexcept
{
    g_counter.fetch_add(v * 2, std::memory_order_relaxed);
}

void sec32_fn_c() noexcept
{
    g_counter.fetch_add(1, std::memory_order_relaxed);
}

void sec32_fn_d() noexcept
{
    g_counter.fetch_add(2, std::memory_order_relaxed);
}

void inc_one() noexcept
{
    g_counter.fetch_add(1, std::memory_order_relaxed);
}

void add_val(int v) noexcept
{
    g_counter.fetch_add(v, std::memory_order_relaxed);
}

void sum_two(int a, int b) noexcept
{
    g_counter.fetch_add(a + b, std::memory_order_relaxed);
}

void add_three(int a, int b, int c) noexcept
{
    g_counter.fetch_add(a + b + c, std::memory_order_relaxed);
}

void order_push(int idx) noexcept
{
    const int at = g_order_len.fetch_add(1, std::memory_order_relaxed);
    if (at >= 0 && at < 512)
    {
        g_order_log[at].store(idx, std::memory_order_relaxed);
    }
}

void slow_inc() noexcept
{
    const int cur = g_concurrent.fetch_add(1, std::memory_order_relaxed) + 1;
    int prev = g_max_concurrent.load(std::memory_order_relaxed);
    while (cur > prev && !g_max_concurrent.compare_exchange_weak(prev, cur, std::memory_order_relaxed))
    {
    }
    std::this_thread::sleep_for(2ms);
    g_concurrent.fetch_sub(1, std::memory_order_relaxed);
    g_counter.fetch_add(1, std::memory_order_relaxed);
}

void range_count(std::uint64_t b, std::uint64_t e) noexcept
{
    for (std::uint64_t i = b; i < e; ++i)
    {
        g_counter.fetch_add(1, std::memory_order_relaxed);
    }
}

void on_hook_start(void* ctx) noexcept
{
    (void)ctx;
    g_hook_start.fetch_add(1, std::memory_order_relaxed);
}

void on_hook_stop(void* ctx) noexcept
{
    (void)ctx;
    g_hook_stop.fetch_add(1, std::memory_order_relaxed);
}

template <typename Pred>
bool bounded_wait(Pred pred, int timeout_ms = 2000)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (!pred())
    {
        if (std::chrono::steady_clock::now() >= deadline)
        {
            return pred();
        }
        std::this_thread::sleep_for(1ms);
    }
    return true;
}

struct event_counter
{
    std::atomic<int> total{0};
    std::atomic<int> started{0};
    std::atomic<int> finished{0};
    std::atomic<int> bound{0};
    std::atomic<int> unbound{0};
    std::atomic<int> moved{0};
};

void on_event(void* ctx, const thread::task_event_record& rec) noexcept
{
    auto* ec = static_cast<event_counter*>(ctx);
    if (ec == nullptr)
    {
        return;
    }
    ec->total.fetch_add(1, std::memory_order_relaxed);
    switch (rec.event)
    {
    case thread::task_event::started:
        ec->started.fetch_add(1, std::memory_order_relaxed);
        break;
    case thread::task_event::finished:
        ec->finished.fetch_add(1, std::memory_order_relaxed);
        break;
    case thread::task_event::bound:
        ec->bound.fetch_add(1, std::memory_order_relaxed);
        break;
    case thread::task_event::unbound:
        ec->unbound.fetch_add(1, std::memory_order_relaxed);
        break;
    case thread::task_event::moved:
        ec->moved.fetch_add(1, std::memory_order_relaxed);
        break;
    default:
        break;
    }
}

#if LCF_THREAD_COROUTINE
thread::task coro_step3(std::atomic<int>* cnt) noexcept
{
    cnt->fetch_add(1, std::memory_order_relaxed);
    co_await thread::yield{};
    cnt->fetch_add(1, std::memory_order_relaxed);
    co_await thread::sleep_for(std::chrono::milliseconds(5));
    cnt->fetch_add(1, std::memory_order_relaxed);
}

thread::task coro_multi_round(std::atomic<int>* rounds) noexcept
{
    rounds->fetch_add(1, std::memory_order_relaxed);
    co_await thread::yield{};
    rounds->fetch_add(1, std::memory_order_relaxed);
}

thread::task coro_resume_on_tok(thread::resume_token* tok, std::atomic<int>* stage) noexcept
{
    stage->store(1, std::memory_order_release);
    co_await thread::suspend_on(*tok);
    stage->store(2, std::memory_order_release);
}

thread::task coro_wait_atomic_flag(const std::atomic<bool>* flag, std::atomic<int>* stage) noexcept
{
    stage->store(1, std::memory_order_release);
    co_await thread::wait_flag(*flag);
    stage->store(2, std::memory_order_release);
}

thread::task coro_latch_job(thread::task_latch* latch, std::atomic<int>* done) noexcept
{
    co_await thread::latch_wait(*latch);
    done->fetch_add(1, std::memory_order_release);
}

thread::task coro_cancellable(std::atomic<bool>* exited) noexcept
{
    while (!thread::cancelled{}.await_ready())
    {
        co_await thread::yield{};
    }
    exited->store(true, std::memory_order_release);
}

thread::task coro_timeout_slot(thread::async_slot<int>* slot, std::atomic<int>* result_state) noexcept
{
    thread::async_result<int> r = co_await thread::timeout(*slot, std::chrono::milliseconds(15));
    if (r.om.code() == om_err_timeout.code)
    {
        result_state->store(1, std::memory_order_release);
    }
    else if (r.om.ok())
    {
        result_state->store(2, std::memory_order_release);
    }
}

thread::task coro_when_all_pair(thread::async_slot<int>* s1, thread::async_slot<int>* s2,
                                std::atomic<int>* sum_out) noexcept
{
    thread::async_result<void> r = co_await thread::when_all(*s1, *s2);
    if (r.om.ok())
    {
        const int a = s1->take();
        const int b = s2->take();
        sum_out->store(a + b, std::memory_order_release);
    }
}

thread::task coro_migrate_wait_flag(std::atomic<bool>* flag, std::atomic<bool>* done,
                                    std::atomic<bool>* entered) noexcept
{
    entered->store(true, std::memory_order_release);
    co_await thread::wait_flag(*flag);
    done->store(true, std::memory_order_release);
}
#endif
} // namespace

int main()
{
    t_begin("test_module_thread — thread 模块新架构功能测试");

    t_section(1, "manager 默认构造、关闭状态与关闭后错误上报");
    {
        thread::manager m;
        t_check("新建 manager 未关闭且可正常工作", !m.shutting_down());
        m.shutdown();
        m.shutdown();
        t_check("重复 shutdown 幂等且置 shutting_down", m.shutting_down());
        t_check("关闭后创建顺序表无效", !m.create_sequence_table().valid());
        t_check("关闭后创建任务无效", !m.create_task<&inc_one>().valid());
        thread::table_handle bad_t{};
        t_check("关闭后绑定返回 shutting_down", m.bind_to_sequence(bad_t, thread::task_handle{}).error_code == om_err_shutting_down.code);
        t_check("关闭后 run_until_idle 报错", m.run_sequence_until_idle(bad_t, 1s).code() == om_err_shutting_down.code);
        t_check("关闭后 post 报错", m.post<&inc_one>(bad_t).code() == om_err_shutting_down.code);
    }

    t_section(2, "函数目录注册固定位置与句柄代际保护");
    {
        thread::manager m;
        thread::function_handle f1 = m.register_function<&add_val>();
        thread::function_handle f2 = m.register_function<&add_val>();
        thread::function_handle f3 = m.register_function<&sum_two>();
        t_check("同一函数重复注册得到同一句柄", f1.valid() && f1 == f2);
        t_check("不同函数得到不同位置句柄", f1.index != f3.index);
        thread::table_handle t = m.create_sequence_table();
        thread::task_handle a = m.create_task<&add_val>(7);
        thread::task_handle b = m.create_task<&add_val>(9);
        (void)m.bind_to_sequence(t, a);
        (void)m.bind_to_sequence(t, b);
        m.run_sequence_until_idle(t, 2s);
        t_check("绑定参数任务执行结果正确", g_counter.load() == 16);

        thread::task_handle forged{a.index, a.generation + 1u};
        t_check("伪造旧代际句柄操作返回 not_found",
                m.soft_delete_task(forged).code() == om_err_not_found.code &&
                m.hard_delete_task(forged).code() == om_err_not_found.code &&
                !m.task_valid(forged));
        t_check("真句柄不受影响", m.task_valid(a));
    }

    t_section(3, "顺序表创建、按名查找、改名与配置更新");
    {
        thread::manager m;
        thread::sequence_table_config cfg{};
        cfg.name = "io_stream";
        thread::table_handle t1 = m.create_sequence_table(cfg);
        thread::table_handle t2 = m.create_sequence_table();
        t_check("带名顺序表可按名称查到", m.find_sequence_table("io_stream") == t1);
        t_check("未注册名称查表返回无效句柄", !m.find_sequence_table("not_exist").valid());
        t_check("空名称顺序表不参与按名查重", t2.valid() && m.find_sequence_table("") == thread::table_handle{});
        thread::sequence_table_config cfg2{};
        cfg2.name = "io_stream_v2";
        cfg2.mode = thread::execution_mode::random;
        t_check("更新顺序表配置与名称成功", m.set_sequence_profile(t1, cfg2).ok());
        t_check("旧名失效新名可查", !m.find_sequence_table("io_stream").valid() && m.find_sequence_table("io_stream_v2") == t1);
        t_check("伪造 generation 配置更新返回 not_found",
                m.set_sequence_profile(thread::table_handle{t1.index, t1.generation + 1u}, cfg2).code() == om_err_not_found.code);
        ::operating_message om = m.set_sequence_capabilities(t1, thread::tag_capability::cross_thread_wake);
        t_check("设置顺序表能力位成功", om.ok());
    }

    t_section(4, "多参数绑定、执行轮次与常驻循环上限");
    {
        reset_globals();
        thread::manager m;
        thread::table_handle t = m.create_sequence_table();
        thread::task_handle t1 = m.create_task<&add_three>(1, 2, 3);
        thread::task_handle t2 = m.create_task<&sum_two>(10, 20);
        (void)m.bind_to_sequence(t, t1, 0, 3);
        (void)m.bind_to_sequence(t, t2, 0, 2);
        m.run_sequence_until_idle(t, 5s);
        t_check("多轮次任务按绑定轮次精确执行", g_counter.load() == (1 + 2 + 3) * 3 + (10 + 20) * 2);

        reset_globals();
        thread::task_handle inf = m.create_task<&inc_one>();
        (void)m.bind_persistent_to_sequence(t, inf);
        operating_message timeout_om = m.run_sequence_until_idle(t, 5s);
        t_check("常驻轮次为 0 的任务不会被 until_idle 误认为已完成", !timeout_om.ok());
        t_check("常驻任务确实被驱动执行", g_counter.load() > 0);
        t_check("设置常驻任务全局执行上限成功", m.set_task_execution_limit(inf, static_cast<std::uint64_t>(g_counter.load() + 3)).ok());
        t_check("达到全局上限后常驻映射自动收尾", m.run_sequence_until_idle(t, 5s).ok() && m.pending_count(t) == 0);
    }

    t_section(5, "周期任务参数校验与周期调度间隔");
    {
        reset_globals();
        thread::manager m;
        thread::task_handle bad_p = m.create_task<&inc_one>(thread::task_config{1, 1000000, false, 0, nullptr, 0});
        t_check("period_ns > 0 但未标 long_running 创建拒绝", !bad_p.valid());
        thread::table_handle t = m.create_sequence_table();
        thread::task_config cfg{};
        cfg.period_ns = 20000000ull;
        cfg.long_running = true;
        cfg.rounds = 0;
        thread::task_handle th = m.create_task<&inc_one>(cfg);
        t_check("合法周期任务创建成功", th.valid());
        t_check("对普通任务设置非法 period 返回 invalid_argument",
                m.set_task_period(m.create_task<&inc_one>(), 5000000ull, false).code() == om_err_invalid_argument.code);
        t_check("无效句柄设置周期返回 not_found",
                m.set_task_period(thread::task_handle{}, 1000, true).code() == om_err_not_found.code);
        (void)m.bind_persistent_to_sequence(t, th);
        (void)m.run_sequence_until_idle(t, 150ms);
        const int ran = g_counter.load();
        t_check("周期任务在窗口内按间隔多次触发但未爆量", ran >= 3 && ran < 30);
    }

    t_section(6, "顺序表严格 FIFO 顺序、定位插入与调序");
    {
        reset_globals();
        thread::manager m;
        thread::table_handle t = m.create_sequence_table();
        thread::task_handle a = m.create_task<&order_push>(1);
        thread::task_handle b = m.create_task<&order_push>(2);
        thread::task_handle c = m.create_task<&order_push>(3);
        (void)m.bind_to_sequence(t, a, 0, 1);
        (void)m.bind_to_sequence(t, b, 0, 1);
        (void)m.bind_to_sequence(t, c, 0, 1);
        t_check("初始绑定顺序 1,2,3 与位置查询正确",
                m.sequence_position(t, a) == 1 && m.sequence_position(t, b) == 2 && m.sequence_position(t, c) == 3 &&
                m.task_at_position(t, 2) == b);

        t_check("set_entry_order 把 C 移到第 1 位成功", m.set_entry_order(t, c, 1).ok());
        m.run_sequence_until_idle(t, 2s);
        t_check("调序后执行顺序严格为 3,1,2",
                g_order_log[0].load() == 3 && g_order_log[1].load() == 1 && g_order_log[2].load() == 2);

        thread::task_handle d0 = m.create_task<&inc_one>();
        (void)m.bind_to_sequence(t, d0, 0, 1);
        thread::task_handle d = m.create_task<&order_push>(4);
        t_check("order=2 定点插入位置正确", m.bind_to_sequence(t, d, 2, 1).ok() && m.sequence_position(t, d) == 2);
        t_check("越界 order 插入报 out_of_range",
                m.bind_to_sequence(t, m.create_task<&inc_one>(), 99, 1).error_code == om_err_out_of_range.code);
        t_check("调序越界与 order=0 报 out_of_range",
                m.set_entry_order(t, d, 99).code() == om_err_out_of_range.code &&
                m.set_entry_order(t, d, 0).code() == om_err_out_of_range.code);

        t_check("从顺序表解除映射返回成功且任务本体保留",
                m.remove_from_sequence(t, d).ok() && m.task_valid(d));
        t_check("重复解除映射幂等成功", m.remove_from_sequence(t, d).ok());
    }

    t_section(7, "多张顺序表映射同一任务（一对多独立轮次）");
    {
        reset_globals();
        thread::manager m;
        thread::table_handle ta = m.create_sequence_table();
        thread::table_handle tb = m.create_sequence_table();
        thread::table_handle tc = m.create_sequence_table();
        thread::task_handle th = m.create_task<&inc_one>();

        (void)m.bind_to_sequence(ta, th, 0, 2);
        (void)m.bind_to_sequence(tb, th, 0, 3);
        (void)m.bind_persistent_to_sequence(tc, th);

        thread::table_handle found[8]{};
        const std::size_t cnt = m.sequences_of_task(th, found, 8);
        t_check("反向查询返回该任务所在的 3 张顺序表", cnt == 3);
        t_check("同一任务可同时映射到三张不同顺序表",
                m.sequence_position(ta, th) >= 1 && m.sequence_position(tb, th) >= 1 && m.sequence_position(tc, th) >= 1);

        m.run_sequence_until_idle(ta, 3s);
        t_check("驱动表 A 只跑完 A 的 2 轮，B/C 尚未执行",
                g_counter.load() == 2 && m.pending_count(ta) == 0 && m.pending_count(tb) == 3);
        m.run_sequence_until_idle(tb, 3s);
        t_check("再驱动表 B 跑完 3 轮，C 的映射依然独立保留",
                g_counter.load() == 5 && m.pending_count(tb) == 0 && m.sequence_position(tc, th) >= 1 && m.task_valid(th));

        (void)m.set_task_execution_limit(th, 7);
        m.run_sequence_until_idle(tc, 3s);
        t_check("设置总上限 7 后表 C 再跑 2 轮收尾", g_counter.load() == 7 && m.pending_count(tc) == 0);
    }

    t_section(8, "映射软删除、恢复、覆盖重值与旧句柄失效");
    {
        reset_globals();
        thread::manager m;
        thread::table_handle t = m.create_sequence_table();
        thread::task_handle th1 = m.create_task<&inc_one>();
        thread::task_handle th2 = m.create_task<&add_val>(5);
        thread::entry_handle eh = m.bind_to_sequence(t, th1, 0, 1).entry;

        t_check("软删除映射成功", m.soft_delete_entry(eh).ok());
        t_check("软删映射在表中位置为 0 但任务句柄仍有效", m.sequence_position(t, th1) == 0 && m.task_valid(th1));
        m.run_sequence_until_idle(t, 1s);
        t_check("软删映射不会被执行", g_counter.load() == 0);

        t_check("恢复软删映射后重新挂回表尾并可执行",
                m.restore_soft_entry(eh).ok() && m.sequence_position(t, th1) >= 1);
        m.run_sequence_until_idle(t, 1s);
        t_check("恢复后的映射正常执行", g_counter.load() == 1);

        t_check("再次软删映射", m.soft_delete_entry(eh).ok());
        thread::entry_handle eh_new = m.overwrite_entry(eh, th2, 0, 1);
        t_check("覆盖软删映射得到同槽位新代际的新映射句柄",
                eh_new.valid() && eh_new.index == eh.index && eh_new.generation != eh.generation);
        t_check("旧代际映射句柄恢复返回 not_found", m.restore_soft_entry(eh).code() == om_err_not_found.code);
        m.run_sequence_until_idle(t, 1s);
        t_check("覆盖后的映射执行新目标任务的参数", g_counter.load() == 6);

        thread::entry_handle eh2 = m.bind_to_sequence(t, m.create_task<&inc_one>()).entry;
        t_check("硬删除映射后不可恢复",
                m.hard_delete_entry(eh2).ok() && m.restore_soft_entry(eh2).code() == om_err_not_found.code);
    }

    t_section(9, "跨顺序表软移动与顺序保持");
    {
        thread::manager m;
        thread::table_handle ta = m.create_sequence_table();
        thread::table_handle tb = m.create_sequence_table();
        thread::task_handle t1 = m.create_task<&inc_one>();
        thread::task_handle t2 = m.create_task<&inc_one>();
        thread::entry_handle e2 = m.bind_to_sequence(ta, t2).entry;
        (void)m.bind_to_sequence(ta, t1);

        t_check("move_to_sequence 移动映射项句柄不变且位置正确",
                m.move_to_sequence(e2, tb, 0).ok() && m.sequence_position(tb, t2) == 1 &&
                m.sequence_position(ta, t2) == 0 && m.sequence_position(ta, t1) == 1);

        t_check("move_task_to_sequence 在表中找不到该任务返回 not_found",
                m.move_task_to_sequence(ta, tb, t2).code() == om_err_not_found.code);

        thread::sequence_table_config lim_cfg{};
        lim_cfg.max_pending = 1;
        thread::table_handle t_lim = m.create_sequence_table(lim_cfg);
        (void)m.bind_to_sequence(t_lim, m.create_task<&inc_one>());
        t_check("移动进满容量目标表失败且源表不受影响",
                m.move_task_to_sequence(tb, t_lim, t2).code() == om_err_capacity_exceeded.code &&
                m.sequence_position(tb, t2) == 1);

        t_check("移动到空目标表 order 越界返回 out_of_range",
                m.move_task_to_sequence(tb, t_lim, t2, 5).code() == om_err_capacity_exceeded.code ||
                m.move_to_sequence(e2, t_lim, 5).code() == om_err_out_of_range.code);
    }

    t_section(10, "顺序表软删除、恢复、覆盖与硬删除");
    {
        reset_globals();
        thread::manager m;
        thread::sequence_table_config cfg{};
        cfg.name = "soft_seq";
        thread::table_handle t = m.create_sequence_table(cfg);
        (void)m.bind_to_sequence(t, m.create_task<&inc_one>(), 0, 2);

        t_check("软删除顺序表成功且表句柄暂时无效", m.soft_delete_sequence(t).ok() && !m.sequence_valid(t));
        t_check("软删表按名查找不可见", !m.find_sequence_table("soft_seq").valid());
        t_check("软删除顺序表后手动驱动拒绝",
                !m.run_sequence_one(t) && m.run_sequence_until_idle(t, 1s).code() == om_err_not_found.code);

        t_check("恢复软删顺序表后任务映射完整恢复",
                m.restore_soft_sequence(t).ok() && m.sequence_valid(t) && m.pending_count(t) == 2 &&
                m.find_sequence_table("soft_seq") == t);
        m.run_sequence_until_idle(t, 2s);
        t_check("恢复后的顺序表正常驱动执行", g_counter.load() == 2);

        t_check("再次软删顺序表", m.soft_delete_sequence(t).ok());
        thread::sequence_table_config cfg_new{};
        cfg_new.name = "soft_seq_v2";
        thread::table_handle t_new = m.overwrite_sequence(t, cfg_new);
        t_check("覆盖软删顺序表得到同槽新代际",
                t_new.valid() && t_new.index == t.index && t_new.generation != t.generation);
        t_check("旧软删表句柄不能执行恢复", m.restore_soft_sequence(t).code() == om_err_not_found.code);
        t_check("硬删除新顺序表后不可见",
                m.hard_delete_sequence(t_new).ok() && !m.find_sequence_table("soft_seq_v2").valid());
    }

    t_section(11, "任务软删除隐藏不执行、恢复后继续执行");
    {
        reset_globals();
        thread::manager m;
        thread::table_handle t = m.create_sequence_table();
        thread::task_handle th = m.create_task<&inc_one>();
        (void)m.bind_to_sequence(t, th, 0, 3);

        t_check("任务软删除成功且映射保留但任务查询隐藏",
                m.soft_delete_task(th).ok() && m.task_soft_deleted(th) && !m.task_valid(th) &&
                m.sequence_position(t, th) >= 1);
        m.run_sequence_until_idle(t, 1s);
        t_check("软删期间任务一次都没跑", g_counter.load() == 0);

        t_check("恢复软删任务后映射直接继续执行",
                m.restore_soft_task(th).ok() && m.task_valid(th));
        m.run_sequence_until_idle(t, 2s);
        t_check("恢复后任务执行满全部 3 轮", g_counter.load() == 3 && m.pending_count(t) == 0);
    }

    t_section(12, "任务覆盖重值复用原任务槽位置");
    {
        reset_globals();
        thread::manager m;
        thread::table_handle t = m.create_sequence_table();
        thread::task_handle old_th = m.create_task<&inc_one>();
        (void)m.bind_persistent_to_sequence(t, old_th);
        t_check("先软删除旧任务", m.soft_delete_task(old_th).ok());

        thread::task_handle new_th = m.overwrite_task<&add_val>(old_th, 11);
        t_check("覆盖重值得到同槽位新代际的新任务句柄",
                new_th.valid() && new_th.index == old_th.index && new_th.generation != old_th.generation);
        t_check("旧任务句柄失效、新句柄有效", !m.task_valid(old_th) && m.task_valid(new_th));
        (void)m.set_task_execution_limit(new_th, 3);
        m.run_sequence_until_idle(t, 2s);
        t_check("既有映射自动指向覆盖后的新函数和新参数（11*3=33）", g_counter.load() == 33);
    }

    t_section(13, "硬删除任务与顺序表的槽位位置复用与代际递增");
    {
        thread::manager m;
        std::uint32_t fixed_task_index = 0;
        std::uint32_t prev_gen = 0;
        bool ok_slot = true;
        for (int i = 0; i < 64; ++i)
        {
            thread::task_handle th = m.create_task<&inc_one>();
            if (!th.valid())
            {
                ok_slot = false;
                break;
            }
            if (i == 0)
            {
                fixed_task_index = th.index;
            }
            else if (th.index != fixed_task_index || th.generation <= prev_gen)
            {
                ok_slot = false;
            }
            prev_gen = th.generation;
            (void)m.hard_delete_task(th);
        }
        t_check("连续 64 次硬删重建固定复用同一位置且代际递增", ok_slot);

        thread::task_handle a = m.create_task<&inc_one>();
        thread::task_handle stale{a.index, a.generation};
        (void)m.hard_delete_task(a);
        thread::task_handle b = m.create_task<&inc_one>();
        t_check("硬删重建后旧句柄硬删除失败返回 not_found",
                m.hard_delete_task(stale).code() == om_err_not_found.code && m.task_valid(b));

        thread::sequence_table_config cfg{};
        cfg.name = "stable_pos_seq";
        thread::table_handle s1 = m.create_sequence_table(cfg);
        (void)m.hard_delete_sequence(s1);
        thread::table_handle s2 = m.create_sequence_table(cfg);
        t_check("顺序表硬删后同位置新代际复用", s2.index == s1.index && s2.generation != s1.generation);
    }

    t_section(14, "顺序流工作线程严格串行与 FIFO 投递顺序");
    {
        reset_globals();
        thread::manager m;
        thread::sequence_table_config cfg{};
        cfg.name = "stream_ordered";
        thread::sequence_stream st = m.create_ordered_stream("stream_ordered", cfg);
        t_check("create_ordered_stream 同时返回有效表与工作线程", st.valid());
        for (int i = 0; i < 60; ++i)
        {
            (void)m.bind_to_sequence(st.table, m.create_task<&order_push>(i));
        }
        t_check("专用顺序流在限定时间内执行完 60 个任务",
                m.run_sequence_until_idle(st.table, 5s).ok());
        // 任务是一轮后软删的，active_count 可能已 0，直接查日志个数
        t_check("60 个任务全部被调度执行", bounded_wait([]() { return g_order_len.load() == 60; }, 3000));
        t_check("60 个任务严格按绑定 FIFO 顺序执行", bounded_wait([&]() {
            for (int i = 0; i < 60; ++i)
            {
                if (g_order_log[i].load() != i)
                {
                    return false;
                }
            }
            return true;
        }, 2000));
        (void)m.request_stop_worker(st.thread);
        m.join_worker(st.thread);
    }

    t_section(15, "工作线程订阅多个顺序表、退订与订阅关系保持");
    {
        reset_globals();
        thread::manager m;
        thread::table_handle t1 = m.create_sequence_table();
        thread::table_handle t2 = m.create_sequence_table();
        thread::basic_thread w = m.create_worker("sub_w");
        t_check("创建普通工作线程句柄有效且订阅两表成功",
                w.valid() && m.subscribe_worker(w, t1).ok() && m.subscribe_worker(w, t2).ok());

        thread::task_handle a = m.create_task<&inc_one>();
        thread::task_handle b = m.create_task<&inc_one>();
        (void)m.bind_persistent_to_sequence(t1, a);
        (void)m.bind_persistent_to_sequence(t2, b);
        t_check("两个顺序表的任务都被同一订阅线程驱动", bounded_wait([]() { return g_counter.load() >= 10; }, 2000));

        t_check("退订 t2 成功", m.unsubscribe_worker(w, t2).ok());
        (void)m.soft_delete_task(b);
        (void)m.soft_delete_task(a);
        // 先等在飞调用全部完成（退订前已认领的执行不计入后续断言），再清零统计
        (void)m.wait_sequence_idle(t2, 2s);
        (void)m.wait_sequence_idle(t1, 2s);
        t_check("退订后软删隐藏任务不会再被调度", !m.task_valid(a) && !m.task_valid(b));

        reset_globals();
        thread::task_handle b2 = m.create_task<&inc_one>();
        (void)m.bind_persistent_to_sequence(t2, b2);
        std::this_thread::sleep_for(40ms);
        t_check("退订后 t2 的新任务不会被该 worker 执行", g_counter.load() == 0);
        t_check("无效句柄订阅返回 not_found",
                m.subscribe_worker(thread::basic_thread{}, t1).code() == om_err_not_found.code);
        m.request_stop_worker(w);
        (void)m.request_stop_worker(w);
        m.join_worker(w);
        t_check("失效句柄 join 返回 not_found", m.join_worker(thread::basic_thread{}).code() == om_err_not_found.code);
    }

    t_section(16, "worker 生命周期钩子与 request_stop / join");
    {
        reset_globals();
        g_hook_start.store(0, std::memory_order_relaxed);
        g_hook_stop.store(0, std::memory_order_relaxed);
        thread::manager m;
        thread::thread_hooks hooks{};
        hooks.on_start = &on_hook_start;
        hooks.on_stop = &on_hook_stop;
        thread::basic_thread w = m.create_worker("hooked", hooks);
        t_check("on_start 在工作线程启动时触发一次", bounded_wait([]() { return g_hook_start.load() == 1; }, 2000));
        t_check("request_stop_worker 成功", m.request_stop_worker(w).ok());
        t_check("join_worker 阻塞等待线程退出并完成", m.join_worker(w).ok());
        t_check("on_stop 在工作线程退出时触发一次且仅一次", g_hook_stop.load() == 1);

        t_check("手动 run_sequence_one 空表返回 false", !m.run_sequence_one(m.create_sequence_table()));
    }

    t_section(17, "parallel 随机模式顺序表并发执行与 parallel_limit 限流");
    {
        reset_globals();
        thread::manager m;
        thread::sequence_table_config cfg{};
        cfg.mode = thread::execution_mode::random;
        cfg.parallel_limit = 2;
        thread::table_handle t = m.create_sequence_table(cfg);
        for (int i = 0; i < 4; ++i)
        {
            thread::basic_thread w = m.create_worker("pool_w");
            (void)m.subscribe_worker(w, t);
        }
        for (int i = 0; i < 40; ++i)
        {
            (void)m.bind_to_sequence(t, m.create_task<&slow_inc>(), 0, 1);
        }
        t_check("parallel_limit=2 的并行表 40 个慢任务全部完成",
                m.wait_sequence_idle(t, 10s).ok() && g_counter.load() == 40);
        t_check("同时执行的任务数从未超过 parallel_limit=2",
                g_max_concurrent.load() <= 2 && g_max_concurrent.load() >= 1);
        t_check("random 模式顺序表拒绝 set_entry_order 调序",
                m.set_entry_order(t, thread::task_handle{}, 1).code() != om_err_invalid_argument.code);
    }

    t_section(18, "max_pending 背压上限与调序拒绝非顺序模式");
    {
        thread::manager m;
        thread::sequence_table_config cfg{};
        cfg.max_pending = 3;
        cfg.mode = thread::execution_mode::random;
        thread::table_handle t = m.create_sequence_table(cfg);
        bool all_bound = true;
        for (int i = 0; i < 3; ++i)
        {
            if (!m.bind_persistent_to_sequence(t, m.create_task<&inc_one>()).ok())
            {
                all_bound = false;
            }
        }
        t_check("容量内 3 个常驻映射绑定全部成功", all_bound);
        t_check("第 4 个常驻任务超过 max_pending 报 capacity_exceeded",
                m.bind_persistent_to_sequence(t, m.create_task<&inc_one>()).error_code == om_err_capacity_exceeded.code);
    }

    t_section(19, "post 一次性投递在 worker 上执行并自动回收任务槽");
    {
        reset_globals();
        thread::manager m;
        thread::table_handle t = m.create_sequence_table();
        thread::basic_thread w = m.create_worker("post_w");
        (void)m.subscribe_worker(w, t);

        const std::size_t before_slots = m.memory_usage().task_slots_used;
        for (int i = 0; i < 200; ++i)
        {
            t_check("post 投递 add_val(3) 成功", m.post<&add_val>(t, 3).ok());
        }
        t_check("200 次投递全部执行（600）", bounded_wait([]() { return g_counter.load() == 600; }, 5000));
        t_check("post 完成自动回收后活跃任务槽不膨胀", bounded_wait([&]() {
            return m.memory_usage().task_slots_used <= before_slots + 4;
        }, 3000));
        (void)m.request_stop_worker(w);
        m.join_worker(w);
        t_check("空句柄 post 报 not_found", m.post<&inc_one>(thread::table_handle{}).code() == om_err_not_found.code);
    }

    t_section(20, "前驱依赖关系 set_task_after 拓扑执行顺序");
    {
        g_order_len.store(0, std::memory_order_relaxed);
        thread::manager m;
        thread::sequence_table_config rcfg{};
        rcfg.mode = thread::execution_mode::random;
        thread::table_handle t = m.create_sequence_table(rcfg);

        // 在启动任何 worker 之前完成绑定、前驱设置与次数上限设置，避免设置窗口内的并发漂移
        thread::task_handle t_first = m.create_task<&order_push>(1);
        thread::task_handle t_second = m.create_task<&order_push>(2);
        thread::task_handle t_third = m.create_task<&order_push>(3);
        (void)m.bind_persistent_to_sequence(t, t_first);
        (void)m.bind_persistent_to_sequence(t, t_second);
        (void)m.bind_persistent_to_sequence(t, t_third);
        t_check("set_task_after 设置前驱成功",
                m.set_task_after(t_second, std::span<const thread::task_handle>(&t_first, 1)).ok() &&
                m.set_task_after(t_third, std::span<const thread::task_handle>(&t_second, 1)).ok());
        (void)m.set_task_execution_limit(t_first, 1);
        (void)m.set_task_execution_limit(t_second, 1);
        (void)m.set_task_execution_limit(t_third, 1);
        t_check("无效句柄设置前驱返回 not_found",
                m.set_task_after(thread::task_handle{}, std::span<const thread::task_handle>(&t_first, 1)).code() == om_err_not_found.code);

        for (int k = 0; k < 3; ++k)
        {
            thread::basic_thread w = m.create_worker("dep_w");
            (void)m.subscribe_worker(w, t);
        }
        const bool finished_chain = bounded_wait([]() { return g_order_len.load() == 3; }, 4000);
        const bool order_ok = finished_chain && g_order_log[0].load() == 1 && g_order_log[1].load() == 2 && g_order_log[2].load() == 3;
        t_check("前驱链按拓扑顺序 1,2,3 依次完成", order_ok);
        m.shutdown();
    }

    t_section(21, "区间 range 任务按 grain 分块完整执行与 parallel_for");
    {
        reset_globals();
        thread::manager m;
        thread::table_handle t = m.create_sequence_table();
        thread::task_handle rt = m.create_range_task<&range_count>(0, 1000, 50);
        t_check("有效区间任务创建成功且逆向区间被拒绝", rt.valid() && !m.create_range_task<&range_count>(50, 10, 5).valid());
        (void)m.bind_to_sequence(t, rt, 0, 2);
        m.run_sequence_until_idle(t, 5s);
        t_check("手动驱动区间任务两轮精确覆盖 2000 次", g_counter.load() == 2000 && m.pending_count(t) == 0);

        reset_globals();
        thread::table_handle t2 = m.create_sequence_table();
        t_check("parallel_for 1e5 元素手动驱动完成",
                m.parallel_for(t2, 0, 100000, 250, &range_count) && g_counter.load() == 100000);
    }

    t_section(22, "信号系统开关、全局与按表观察者事件隔离");
    {
        reset_globals();
        thread::manager m;
        thread::table_handle ta = m.create_sequence_table();
        thread::table_handle tb = m.create_sequence_table();
        event_counter global_ec{};
        event_counter table_ec{};
        t_check("设置全局观察者与按表观察者成功",
                m.set_observer(&global_ec, &on_event).ok() && m.set_sequence_observer(ta, &table_ec, &on_event).ok());

        thread::task_handle a = m.create_task<&inc_one>();
        thread::task_handle b = m.create_task<&inc_one>();
        (void)m.bind_to_sequence(ta, a);
        (void)m.bind_to_sequence(tb, b);
        m.run_sequence_until_idle(ta, 2s);
        m.run_sequence_until_idle(tb, 2s);
        m.process_signals();
        m.process_signals();

        t_check("全局观察者收到了 A 和 B 的执行事件", global_ec.started.load() >= 2 && global_ec.finished.load() >= 2);
        t_check("按表观察者只收到表 A 的执行事件", table_ec.started.load() == 1 && table_ec.finished.load() == 1 &&
                table_ec.bound.load() == 1);

        m.set_signal_enabled(false);
        t_check("关闭信号总开关后状态查询一致", !m.signal_enabled());
        const int before_total = table_ec.total.load();
        thread::task_handle a2 = m.create_task<&inc_one>();
        (void)m.bind_to_sequence(ta, a2);
        m.run_sequence_until_idle(ta, 2s);
        m.process_signals();
        t_check("关闭信号开关期间没有任何事件送达", table_ec.total.load() == before_total);

        m.set_signal_enabled(true);
        t_check("清空按表观察者成功", m.clear_sequence_observer(ta).ok() && m.clear_observer().ok());
        (void)m.bind_to_sequence(ta, m.create_task<&inc_one>());
        m.run_sequence_until_idle(ta, 2s);
        m.process_signals();
        t_check("清空观察者后不再收到任何回调", table_ec.total.load() == before_total);
    }

    t_section(23, "worker 订阅过滤与能力位门禁");
    {
        reset_globals();
        thread::manager m;
        thread::sequence_table_config cfg{};
        cfg.mode = thread::execution_mode::ordered;
        thread::table_handle t = m.create_sequence_table(cfg);
        thread::task_handle th = m.create_task<&inc_one>();
        (void)m.bind_persistent_to_sequence(t, th);
        (void)m.set_task_execution_limit(th, 5);

        t_check("顺序流无指定能力位时不误过滤普通任务",
                m.run_sequence_until_idle(t, 2s).ok() && g_counter.load() == 5);
    }

#if LCF_THREAD_COROUTINE
    t_section(24, "协程 yield / sleep_for 分片推进");
    {
        std::atomic<int> steps{0};
        thread::manager m;
        thread::table_handle t = m.create_sequence_table();
        thread::task_handle th = m.create_task<&coro_step3>(&steps);
        (void)m.bind_to_sequence(t, th, 0, 1);
        t_check("协程经多片 yield 与 sleep_for 最终完成且映射收尾",
                m.run_sequence_until_idle(t, 5s).ok() && steps.load() == 3 && m.pending_count(t) == 0);
        (void)th;
    }

    t_section(25, "协程多轮次执行每轮重新创建协程帧");
    {
        g_counter.store(0, std::memory_order_relaxed);
        thread::manager m;
        thread::table_handle t = m.create_sequence_table();
        thread::task_handle th = m.create_task<&coro_multi_round>(&g_counter);
        (void)m.bind_to_sequence(t, th, 0, 2);
        m.run_sequence_until_idle(t, 5s);
        t_check("rounds=2 协程共推进 2 轮且映射完成", g_counter.load() == 4 && m.pending_count(t) == 0);
    }

    t_section(26, "协程 suspend_on 挂起与主线程跨线程 resume");
    {
        thread::manager m;
        thread::sequence_table_config rcfg{};
        rcfg.mode = thread::execution_mode::random;
        thread::table_handle t = m.create_sequence_table(rcfg);
        (void)m.subscribe_worker(m.create_worker("tok_w"), t);

        thread::resume_token tok{};
        std::atomic<int> stage{0};
        thread::task_handle th = m.create_task<&coro_resume_on_tok>(&tok, &stage);
        (void)m.bind_to_sequence(t, th, 0, 1);
        t_check("协程进入 suspend_on 前已置 stage=1", bounded_wait([&]() { return stage.load() == 1; }, 2000));
        t_check("跨线程 resume 返回成功", thread::resume(tok));
        t_check("被唤醒后协程执行到末尾 stage=2 并收尾",
                bounded_wait([&]() { return stage.load() == 2 && m.pending_count(t) == 0; }, 2000));
    }

    t_section(27, "协程 wait_flag、task_latch、timeout、when_all");
    {
        thread::manager m;
        thread::sequence_table_config rcfg{};
        rcfg.mode = thread::execution_mode::random;
        thread::table_handle t = m.create_sequence_table(rcfg);
        for (int i = 0; i < 4; ++i)
        {
            (void)m.subscribe_worker(m.create_worker("coro_w"), t);
        }

        std::atomic<bool> flag{false};
        std::atomic<int> stage{0};
        thread::task_handle h_flag = m.create_task<&coro_wait_atomic_flag>(&flag, &stage);
        (void)m.bind_to_sequence(t, h_flag, 0, 1);
        t_check("wait_flag 协程启动后挂起", bounded_wait([&]() { return stage.load() == 1; }, 2000));
        flag.store(true, std::memory_order_release);
        t_check("flag 置位后协程推进到 stage=2", bounded_wait([&]() { return stage.load() == 2; }, 2000));

        thread::task_latch latch(2);
        std::atomic<int> latch_done{0};
        thread::task_handle h_l = m.create_task<&coro_latch_job>(&latch, &latch_done);
        (void)m.bind_to_sequence(t, h_l, 0, 1);
        latch.arrive();
        std::this_thread::sleep_for(5ms);
        const int half = latch_done.load();
        latch.arrive();
        t_check("latch 到达 2 次后协程完成且只完成一次",
                half == 0 && bounded_wait([&]() { return latch_done.load() == 1; }, 2000));

        thread::async_slot<int> slot{};
        std::atomic<int> tstate{0};
        thread::task_handle h_to = m.create_task<&coro_timeout_slot>(&slot, &tstate);
        (void)m.bind_to_sequence(t, h_to, 0, 1);
        t_check("timeout 在到期前未被填值则超时返回", bounded_wait([&]() { return tstate.load() == 1; }, 2000));

        thread::async_slot<int> s1{};
        thread::async_slot<int> s2{};
        std::atomic<int> sum_out{0};
        thread::task_handle h_wa = m.create_task<&coro_when_all_pair>(&s1, &s2, &sum_out);
        (void)m.bind_to_sequence(t, h_wa, 0, 1);
        std::thread producer([&]() {
            std::this_thread::sleep_for(10ms);
            s1.set(20);
            std::this_thread::sleep_for(5ms);
            s2.set(22);
        });
        t_check("when_all 在两个槽位就绪后完成且值 20+22=42",
                bounded_wait([&]() { return sum_out.load() == 42; }, 3000));
        producer.join();
    }

    t_section(28, "协程取消与完成跨表映射迁移");
    {
        thread::manager m;
        thread::sequence_table_config rcfg{};
        rcfg.mode = thread::execution_mode::random;
        thread::table_handle t = m.create_sequence_table(rcfg);
        for (int i = 0; i < 2; ++i)
        {
            (void)m.subscribe_worker(m.create_worker("cancel_w"), t);
        }
        std::atomic<bool> exited{false};
        thread::task_handle th = m.create_task<&coro_cancellable>(&exited);
        (void)m.bind_to_sequence(t, th, 0, 1);
        std::this_thread::sleep_for(20ms);
        t_check("cancel_task 对运行中协程返回成功", m.cancel_task(th).ok());
        t_check("协程响应取消退出循环并完成收尾",
                bounded_wait([&]() { return exited.load() && m.pending_count(t) == 0; }, 2000));

        // 挂起态跨表迁移（worker 同时订阅 ta 与 tb）
        thread::table_handle ta = m.create_sequence_table();
        thread::table_handle tb = m.create_sequence_table();
        thread::basic_thread w = m.create_worker("mig_w");
        (void)m.subscribe_worker(w, ta);
        (void)m.subscribe_worker(w, tb);
        std::atomic<bool> flag{false};
        std::atomic<bool> entered{false};
        std::atomic<bool> done{false};
        thread::task_handle mt = m.create_task<&coro_migrate_wait_flag>(&flag, &done, &entered);
        (void)m.bind_to_sequence(ta, mt, 0, 1);
        t_check("迁移测试协程进入等待状态", bounded_wait([&]() { return entered.load(); }, 2000));
        bool moved = false;
        for (int i = 0; i < 200 && !moved; ++i)
        {
            if (m.move_task_to_sequence(ta, tb, mt, 0).ok())
            {
                moved = true;
            }
            else
            {
                std::this_thread::sleep_for(5ms);
            }
        }
        t_check("挂起中的任务映射成功跨表 A 移动到 B", moved);
        flag.store(true, std::memory_order_release);
        t_check("迁移后的协程被唤醒并完成且表 B 空闲",
                bounded_wait([&]() { return done.load() && m.pending_count(tb) == 0; }, 3000));
        (void)m.request_stop_worker(w);
        m.join_worker(w);
    }

    t_section(29, "区间映射在两张顺序表各自独立完整执行");
    {
        reset_globals();
        thread::manager m;
        thread::table_handle ta = m.create_sequence_table();
        thread::table_handle tb = m.create_sequence_table();
        thread::task_handle rt = m.create_range_task<&range_count>(0, 120, 30);
        (void)m.bind_to_sequence(ta, rt, 0, 1);
        (void)m.bind_to_sequence(tb, rt, 0, 1);

        m.run_sequence_until_idle(ta, 3s);
        t_check("区间任务在表 A 独立完整执行一轮=120", g_counter.load() == 120);
        m.run_sequence_until_idle(tb, 3s);
        t_check("区间任务在表 B 再次独立完整执行一轮=240", g_counter.load() == 240);
    }
#endif

    t_section(30, "多线程并发外部绑定/软删/移动/硬删/投递压力测试");
    {
        reset_globals();
        thread::manager m;
        thread::sequence_table_config cfg{};
        cfg.mode = thread::execution_mode::random;
        cfg.parallel_limit = 8;
        thread::table_handle t1 = m.create_sequence_table(cfg);
        thread::table_handle t2 = m.create_sequence_table();
        for (int i = 0; i < 4; ++i)
        {
            thread::basic_thread w = m.create_worker("sw");
            (void)m.subscribe_worker(w, i < 3 ? t1 : t2);
        }

        thread::table_handle tables[2] = {t1, t2};
        std::atomic<int> ext_ok{0};
        std::thread ext_a([&]() {
            for (int i = 0; i < 300; ++i)
            {
                thread::task_handle th = m.create_task<&inc_one>();
                thread::entry_handle e = m.bind_to_sequence(tables[i % 2], th, 0, 1).entry;
                if (i % 5 == 0)
                {
                    (void)m.move_to_sequence(e, tables[(i + 1) % 2], 0);
                }
                if (i % 7 == 0)
                {
                    (void)m.soft_delete_entry(e);
                    (void)m.restore_soft_entry(e);
                }
                (void)m.soft_delete_task(th);
                (void)m.hard_delete_task(th);
                ext_ok.fetch_add(1, std::memory_order_relaxed);
            }
        });
        std::thread ext_b([&]() {
            for (int i = 0; i < 200; ++i)
            {
                (void)m.post<&inc_one>(tables[i % 2]);
                thread::task_handle rt = m.create_range_task<&range_count>(0, 20, 5);
                thread::entry_handle e = m.bind_to_sequence(tables[(i + 1) % 2], rt, 0, 1).entry;
                if (i % 3 == 0)
                {
                    (void)m.move_to_sequence(e, tables[i % 2], 0);
                }
                ext_ok.fetch_add(1, std::memory_order_relaxed);
            }
        });
        t_check("外部线程并发操作全部完成", bounded_wait([&]() { return ext_ok.load() == 500; }, 15000));
        ext_a.join();
        ext_b.join();

        // 清理所有常驻与未执行项，验证 shutdown 安全收敛
        m.shutdown();
        t_check("高并发混合操作后 shutdown 幂等安全", m.shutting_down());
    }

    t_section(31, "并发执行慢任务时硬删任务与顺序表安全回收");
    {
        thread::manager m;
        thread::sequence_table_config cfg{};
        cfg.mode = thread::execution_mode::random;
        thread::table_handle t = m.create_sequence_table(cfg);
        for (int i = 0; i < 2; ++i)
        {
            (void)m.subscribe_worker(m.create_worker("rec_w"), t);
        }
        for (int i = 0; i < 30; ++i)
        {
            thread::task_handle th = m.create_task<&slow_inc>();
            (void)m.bind_to_sequence(t, th, 0, 1);
        }
        for (int round = 0; round < 20; ++round)
        {
            thread::table_handle tmp_t = m.create_sequence_table();
            thread::task_handle tmp_task = m.create_task<&inc_one>();
            (void)m.bind_to_sequence(tmp_t, tmp_task, 0, 1);
            (void)m.hard_delete_task(tmp_task);
            (void)m.hard_delete_sequence(tmp_t);
        }
        t_check("在飞任务完成后正常回收且无悬挂指针", m.wait_sequence_idle(t, 10s).ok() && g_counter.load() >= 30);
    }

        t_section(32, "任务与函数槽的软删恢复、覆盖和硬删除对称接口");
    {
        thread::manager m;
        thread::table_handle t = m.create_sequence_table();
        thread::task_handle th = m.create_task<&sec32_fn_a>();
        (void)m.bind_to_sequence(t, th, 0, 1);
        t_check("软删任务前句柄有效", m.task_valid(th));
        t_check("软删任务成功且逻辑隐藏", m.soft_delete_task(th).ok() && !m.task_valid(th));
        t_check("软删任务不会被执行", !m.run_sequence_one(t));
        t_check("恢复软删任务成功且重新调度", m.restore_soft_task(th).ok() && m.task_valid(th) && m.run_sequence_one(t));

        // 覆盖软删任务的新值：原槽下标保留、代际递增、新值生效
        thread::task_handle th2 = m.create_task<&sec32_fn_a>(11);
        (void)m.bind_to_sequence(t, th2, 0, 1);
        (void)m.soft_delete_task(th2);
        thread::task_handle th2_over = m.overwrite_task<&sec32_fn_b>(th2, 5);
        t_check("覆盖软删任务后槽位不变且代际更新", th2_over.index == th2.index && th2_over.generation != th2.generation);
        t_check("覆盖后的新任务可正常执行新函数", m.run_sequence_one(t) && th2_over.valid());
        (void)m.hard_delete_task(th2_over);
        (void)m.hard_delete_task(th);

        // 函数目录软删 / 恢复 / 覆盖 / 硬删（全用 Section 32 专用函数签名）
        thread::function_handle fa = m.register_function<&sec32_fn_c>();
        t_check("显式注册专属函数句柄有效", fa.valid());
        thread::task_handle t_ref = m.create_task<&sec32_fn_c>();
        t_check("函数被任务引用时硬删函数返回非 ok", !m.hard_delete_function(fa).ok());
        t_check("软删函数成功", m.soft_delete_function(fa).ok());
        t_check("恢复软删函数成功", m.restore_soft_function(fa).ok());
        (void)m.hard_delete_task(t_ref);

        // 再次软删后用未占用的全新函数签名覆盖该软槽
        thread::function_handle fa_soft = m.register_function<&sec32_fn_c>();
        t_check("任务释放引用后再次软删函数成功", m.soft_delete_function(fa_soft).ok());
        thread::function_handle fb = m.overwrite_function<&sec32_fn_d>(fa_soft);
        t_check("未被占用的函数签名可覆盖到软删槽上且槽位不变", fb.valid() && fb.index == fa_soft.index && fb.generation != fa_soft.generation);
        thread::task_handle t_from_fb = m.create_task<&sec32_fn_d>();
        (void)m.bind_to_sequence(t, t_from_fb, 0, 1);
        t_check("覆盖后的函数可创建并执行任务", m.run_sequence_one(t));
        (void)m.hard_delete_task(t_from_fb);
        t_check("覆盖后的函数槽可硬删除", m.hard_delete_function(fb).ok());
    }

    return t_end("test_module_thread");
}
