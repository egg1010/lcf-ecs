#pragma once
// 调度核心：统一负责顺序表认领、执行切片、完成落账、协程步进、投递消费与执行流主循环。
// 锁约定：根锁内只做数据结构变更与快照认领；用户函数体与协程 resume 一律在根锁外执行。

#include "engine_core.hpp"
#include "../stream/capability_matcher.hpp"

#include <chrono>
#include <coroutine>
#include <cstring>

namespace thread
{
namespace detail
{
enum claim_kind : int
{
    claim_none = 0,
    claim_normal = 1,
    claim_range = 2,
    claim_coro_start = 3,
    claim_coro_resume = 4,
    claim_post = 5
};

struct claim_snapshot
{
    sequence_table* table = nullptr;    // 认领时的表指针（槽位地址稳定，生命周期覆盖本次执行）
    sequence_entry* entry = nullptr;
    task_slot* task = nullptr;
    function_slot* func = nullptr;
    int kind = claim_none;
    std::uint64_t chunk_b = 0;
    std::uint64_t chunk_e = 0;
    std::uint64_t sleep_ns = 1000000;   // 本轮无可立即认领项时的建议睡眠窗口
    bool has_coro_after = false;
    std::uint64_t task_slot_id = 0;     // 认领时任务槽下标（完成时校验防句柄失效误判）
};

inline bool wake_predicate_met_locked(task_slot* task) noexcept
{
#if LCF_THREAD_COROUTINE
    coroutine_slot& cs = task->coro;
    if (cs.notified.load(std::memory_order_acquire))
    {
        return true;
    }
    const std::uint64_t dl = cs.deadline_ns.load(std::memory_order_acquire);
    const std::uint64_t now = now_ns();
    if (dl != 0)
    {
        return now >= dl;
    }
    coro_check_fn chk = cs.check.load(std::memory_order_acquire);
    if (chk != nullptr)
    {
        return chk(cs.check_state.load(std::memory_order_acquire), &cs);
    }
#else
    (void)task;
#endif
    return false;
}

inline bool entry_deps_blocked_locked(core& c, const task_slot& task) noexcept
{
    return c.deps_.is_blocked(c.tasks_, task);
}

// 计算该表当前对调用线程而言是否已“直到空闲”（非周期未完成项归零且锁外在途归零）
inline bool table_idle_for_until_idle_locked(core& c, const sequence_table& t) noexcept
{
    if (t.post_count.load(std::memory_order_acquire) != 0)
    {
        return false;
    }
    for (sequence_entry* e = t.head; e != nullptr; e = e->next_in_table)
    {
        if (e->soft_removed || e->hard_pending)
        {
            continue;
        }
        task_slot* task = c.tasks_.slot_by_index(e->target_task);
        if (task == nullptr || task->soft_removed || task->hard_pending)
        {
            continue;
        }
        if (task->period_ns != 0)
        {
            // 周期任务本轮已排入未来则不阻塞 run_until_idle；若已到期待跑仍继续
            if (e->next_ready_ns != 0 && now_ns() < e->next_ready_ns)
            {
                continue;
            }
        }
        return false;
    }
    // 没有非周期未完成项，但可能有正在锁外执行的非周期任务
    if (t.in_flight_total != 0)
    {
        // 检查剩余在途是否只有“未来周期项”：周期在途不占 next_ready_ns 阻塞
        for (sequence_entry* e = t.head; e != nullptr; e = e->next_in_table)
        {
            if (e->soft_removed || e->hard_pending || e->in_flight == 0)
            {
                continue;
            }
            task_slot* task = c.tasks_.slot_by_index(e->target_task);
            if (task != nullptr && task->period_ns == 0)
            {
                return false;
            }
        }
    }
    return true;
}

inline bool pick_post_locked(core& c, sequence_table* t, claim_snapshot& out) noexcept
{
    (void)c;
    if (t->post_head >= t->posts.size())
    {
        return false;
    }
    posted_call pc = t->posts[t->post_head];
    t->posts[t->post_head] = posted_call{};
    ++t->post_head;
    if (t->post_count.load(std::memory_order_acquire) != 0)
    {
        t->post_count.fetch_sub(1, std::memory_order_acq_rel);
    }
    ++t->in_flight_total;
    out.table = t;
    out.entry = nullptr;
    out.task = nullptr;
    out.func = nullptr;
    out.kind = claim_post;
    out.chunk_b = reinterpret_cast<std::uint64_t>(pc.block);
    out.chunk_e = reinterpret_cast<std::uint64_t>(pc.destroy);
    return true;
}

// 尝试从指定顺序表认领一个可立即执行单元（内部加根锁，返回后已释放根锁）
inline bool try_claim_from_table(core& c, sequence_table* t, stream_record* worker,
                                 std::uint32_t thread_index, claim_snapshot& out) noexcept
{
    out = claim_snapshot{};
    if (t == nullptr)
    {
        return false;
    }
    std::lock_guard<std::recursive_mutex> lock(c.root_mutex());
    if (t->soft_removed || t->hard_pending || c.shutting_down_.load(std::memory_order_acquire))
    {
        return false;
    }
    const execution_profile& prof = c.effective_profile(*t);
    t->coro_region.limit = prof.parallel_limit;
    t->coro_region.in_flight.store(t->in_flight_total, std::memory_order_relaxed);

    // 1) 投递任务优先按 FIFO 处理（非阻塞顺序表自然先消费投递再扫映射项）
    if (t->post_head < t->posts.size())
    {
        return pick_post_locked(c, t, out);
    }

    const std::uint64_t now = now_ns();
    const tag_capability worker_caps = worker != nullptr ? worker->capabilities : tag_capability::all;
    const bool ordered = (prof.mode == execution_mode::ordered);
    const bool random_scan = (prof.mode == execution_mode::random);

    sequence_entry* start_node = (random_scan && t->cursor_hint != nullptr) ? t->cursor_hint : t->head;
    if (start_node == nullptr)
    {
        start_node = t->head;
    }

    // 两段扫描：从 start_node 到尾，再从头扫到 start_node（仅比较指针值不解引用旧 start_node）
    int pass_count = (start_node != nullptr && start_node != t->head) ? 2 : 1;
    for (int pass = 0; pass < pass_count; ++pass)
    {
        sequence_entry* e = (pass == 0) ? start_node : t->head;
        while (e != nullptr)
        {
            sequence_entry* next_e = e->next_in_table; // 先存后继，防本轮内软删除导致断链
            const bool stop_pass = (pass == 1 && e == start_node);
            if (stop_pass)
            {
                break;
            }
            if (!e->soft_removed && !e->hard_pending && e->in_table)
            {
                task_slot* task = c.tasks_.slot_by_index(e->target_task);
                if (task != nullptr && !task->soft_removed && !task->hard_pending)
                {
                    const tag_capability req_caps = task->required_caps;
                    if (capability_matcher::has_all(worker_caps, req_caps))
                    {
                        // 协程挂起恢复分支
#if LCF_THREAD_COROUTINE
                        if (e->coro_suspended)
                        {
                            if (!task->coro_running && task->coro_started &&
                                !(ordered && t->running_ordered != 0))
                            {
                                if (wake_predicate_met_locked(task))
                                {
                                    task->coro.notified.store(false, std::memory_order_release);
                                    task->coro_running = true;
                                    if (e->in_suspended)
                                    {
                                        e->in_suspended = false;
                                        if (t->suspended_count != 0) --t->suspended_count;
                                    }
                                    ++t->running_ordered;
                                    out.table = t;
                                    out.entry = e;
                                    out.task = task;
                                    out.func = c.funcs_.slot_by_index(task->func_index);
                                    out.kind = claim_coro_resume;
                                    out.sleep_ns = 0;
                                    if (random_scan)
                                    {
                                        t->cursor_hint = next_e != nullptr ? next_e : t->head;
                                    }
                                    return true;
                                }
                                const std::uint64_t dl = task->coro.deadline_ns.load(std::memory_order_acquire);
                                if (dl != 0 && dl > now)
                                {
                                    const std::uint64_t left = dl - now;
                                    if (left < out.sleep_ns)
                                    {
                                        out.sleep_ns = left;
                                    }
                                }
                                else if (out.sleep_ns > 200000)
                                {
                                    out.sleep_ns = 200000;
                                }
                            }
                        }
                        else
#endif
                        if (task->is_range)
                        {
                            if (!entry_deps_blocked_locked(c, *task) && e->range_cursor < e->range_end)
                            {
                                if (!(prof.parallel_limit != 0 && t->in_flight_total >= prof.parallel_limit))
                                {
                                    if (prof.parallel_limit != 0)
                                    {
                                        t->coro_region.in_flight.store(t->in_flight_total, std::memory_order_relaxed);
                                    }
                                    const std::uint64_t b = e->range_cursor;
                                    const std::uint64_t remain = e->range_end - b;
                                    const std::uint64_t g = e->grain != 0 ? e->grain : 1;
                                    const std::uint64_t span = remain < g ? remain : g;
                                    out.table = t;
                                    out.entry = e;
                                    out.task = task;
                                    out.func = c.funcs_.slot_by_index(task->func_index);
                                    out.kind = claim_range;
                                    out.chunk_b = b;
                                    out.chunk_e = b + span;
                                    e->range_cursor = b + span;
                                    ++e->in_flight;
                                    ++t->in_flight_total;
                                    ++task->active_calls;
                                    c.funcs_.enter_call(task->func_index);
                                    out.sleep_ns = 0;
                                    if (random_scan)
                                    {
                                        t->cursor_hint = next_e != nullptr ? next_e : t->head;
                                    }
                                    return true;
                                }
                            }
                        }
                        else
                        {
                            bool ready = true;
                            if (e->next_ready_ns != 0)
                            {
                                if (now < e->next_ready_ns)
                                {
                                    ready = false;
                                    const std::uint64_t left = e->next_ready_ns - now;
                                    if (left < out.sleep_ns)
                                    {
                                        out.sleep_ns = left;
                                    }
                                }
                                else
                                {
                                    e->next_ready_ns = 0;
                                }
                            }
                            if (ready && !entry_deps_blocked_locked(c, *task))
                            {
                                const bool global_limit_hit = (task->global_run_limit != 0 &&
                                                               task->global_executed >= task->global_run_limit);
                                if (global_limit_hit)
                                {
                                    c.tables_.soft_finish_entry(e);
                                }
                                else if (e->in_flight == 0 && !(ordered && t->running_ordered != 0) &&
                                         !(prof.parallel_limit != 0 && t->in_flight_total >= prof.parallel_limit))
                                {
                                    ++e->in_flight;
                                    ++t->in_flight_total;
                                    ++t->running_ordered;
                                    ++task->active_calls;
                                    c.funcs_.enter_call(task->func_index);
                                    out.table = t;
                                    out.entry = e;
                                    out.task = task;
                                    out.func = c.funcs_.slot_by_index(task->func_index);
#if LCF_THREAD_COROUTINE
                                    out.kind = (out.func != nullptr && out.func->is_coroutine) ? claim_coro_start : claim_normal;
#else
                                    out.kind = claim_normal;
#endif
                                    out.chunk_b = 0;
                                    out.chunk_e = 0;
                                    out.sleep_ns = 0;
                                    if (random_scan)
                                    {
                                        t->cursor_hint = next_e != nullptr ? next_e : t->head;
                                    }
                                    return true;
                                }
                            }
                        }
                    }
                }
            }
            e = next_e;
        }
    }
    (void)thread_index;
    return false;
}

// 完成映射项一轮后的任务/节点计数更新（在根锁内调用；in_flight 尚未扣减，内部先扣减再决定软删除）
inline void finalize_entry_round_locked(core& c, sequence_entry* e, task_slot* task,
                                        std::uint64_t round_inc, bool is_range_chunk = false,
                                        std::uint32_t flight_table_index = 0) noexcept
{
    if (e == nullptr || task == nullptr)
    {
        return;
    }
    const std::uint32_t ft_idx = flight_table_index != 0 ? flight_table_index : e->owner_table;
    (void)is_range_chunk;
    sequence_table* t = c.tables_.raw_table(e->owner_table);
    ++task->global_executed;
    task->completed_rounds += round_inc;
    e->executed += round_inc;

    const bool global_limit_hit = (task->global_run_limit != 0 &&
                                   task->global_executed >= task->global_run_limit);
    const bool rounds_done = (e->rounds != 0 && e->executed >= e->rounds);
    const bool task_soft_removed = task->soft_removed || task->hard_pending;

    if (global_limit_hit || rounds_done || task_soft_removed)
    {
        e->soft_removed = true; // leave_entry_flight 负责在在途归零时统一摘链、扣 unfinished_entries、入覆盖池
    }
    else if (task->period_ns != 0)
    {
        e->next_ready_ns = now_ns() + task->period_ns;
    }
    c.emit_event(task_event::finished, e->owner_table, task->self_index, task->func_index, tls_exec.thread_index);
    c.tables_.leave_entry_flight_on(e, ft_idx);
    if (task->auto_recycle && task->active_entries == 0 && task->active_calls == 0)
    {
        task->hard_pending = true;
        task->soft_removed = true;
        c.reclaimer_.schedule_hard_task(task->self_index);
    }
    if (t != nullptr)
    {
        ++t->completed;
    }
}

// 协程一个切片执行完毕后处理（在锁外 resume 之后调用）
inline void tasks_leave_call_safe(core& c, task_slot* task) noexcept
{
    if (task->active_calls != 0) --task->active_calls;
    (void)c;
}

inline void tasks_leave_flight_safe(core& c, task_slot* task, sequence_entry* e) noexcept
{
    (void)task;
    if (e != nullptr) c.tables_.leave_entry_flight(e);
}

inline void finish_coro_slice(core& c, sequence_entry* e, task_slot* task, sequence_table* exec_t, bool worker_thread) noexcept
{
#if LCF_THREAD_COROUTINE

    (void)worker_thread;
    bool finished = false;
    sequence_table* cur_t_out = nullptr;
    std::unique_lock<std::recursive_mutex> lock(c.root_mutex(), std::defer_lock);
    lock.lock();
    {
        sequence_table* cur_t = e != nullptr ? c.tables_.raw_table(e->owner_table) : nullptr;
        cur_t_out = cur_t;
        sequence_table* dec_t = cur_t != nullptr ? cur_t : exec_t;
        if (dec_t != nullptr && dec_t->running_ordered != 0)
        {
            --dec_t->running_ordered;
        }
        task->coro_running = false;
        if (task->coro.handle)
        {
            finished = task->coro.handle.done();
        }
        else
        {
            finished = true;
        }
        if (finished)
        {
            task->coro_started = false;
            if (e != nullptr)
            {
                e->coro_suspended = false;
                if (e->in_suspended)
                {
                    e->in_suspended = false;
                    if (cur_t != nullptr && cur_t->suspended_count != 0)
                    {
                        --cur_t->suspended_count;
                    }
                }
            }
            if (task->coro.handle)
            {
                task->coro.handle.destroy();
                task->coro.handle = {};
            }
            tasks_leave_call_safe(c, task);
            if (task->func_index != 0) c.funcs_.leave_call(task->func_index);
            c.emit_event(task_event::finished, cur_t != nullptr ? cur_t->self_index : exec_t->self_index,
                         task->self_index, task->func_index, tls_exec.thread_index);
            if (e != nullptr)
            {
                finalize_entry_round_locked(c, e, task, 1, false, exec_t->self_index);
            }
            else
            {
                tasks_leave_flight_safe(c, task, e);
            }
        }
        else
        {
            task->coro_started = true;
            if (e != nullptr) e->coro_suspended = true;
            if (cur_t != nullptr && !e->in_suspended)
            {
                e->in_suspended = true;
                ++cur_t->suspended_count;
            }
            // 仍在 in_flight 中，单线程持锁外重新认领前均已完成状态落盘
        }
    }
    lock.unlock();
    if (!finished)
    {
        // 挂起态不立即唤醒其它执行流重复 resume；只由唤醒原语/定时到期触发
        (void)exec_t;
        if (cur_t_out != nullptr) c.wake_table_id(cur_t_out->self_index);
    }
#else
    (void)c; (void)e; (void)task; (void)exec_t; (void)worker_thread;
#endif
}

// 执行一个已认领单元（在根锁外运行用户代码），内部负责全部完成落账
inline void execute_claim(core& c, const claim_snapshot& snap, stream_record* worker,
                          std::uint32_t thread_index, bool worker_thread) noexcept
{
    if (snap.kind == claim_post)
    {
        auto* blk = reinterpret_cast<void*>(snap.chunk_b);
        auto* dtor_fn = reinterpret_cast<void (*)(void*) noexcept>(snap.chunk_e);
        if (blk != nullptr)
        {
            dtor_fn(blk); // destroy 回调负责执行并析构释放（封装见 manager post）
        }
        std::lock_guard<std::recursive_mutex> lock(c.root_mutex());
        sequence_table* t = snap.table;
        if (t != nullptr && t->in_flight_total != 0)
        {
            --t->in_flight_total;
        }
        if (t != nullptr)
        {
            ++t->completed;
            if (t->post_head >= 64 && t->post_head * 2 >= t->posts.size())
            {
                c.compact_table_posts(*t);
            }
        }
        c.wake_table_id(snap.table != nullptr ? snap.table->self_index : 0);
        c.signals_.dispatch_now();
        return;
    }

    task_slot* task = snap.task;
    sequence_entry* e = snap.entry;
    sequence_table* exec_t = snap.table;
    function_slot* f = snap.func;
    if (task == nullptr || e == nullptr || exec_t == nullptr || f == nullptr || f->invoke == nullptr)
    {
        return;
    }

    execution_tls next_tls{};
    next_tls.c = &c;
    next_tls.stream_record = worker;
    next_tls.table = exec_t;
    next_tls.entry = e;
    next_tls.task = task;
    next_tls.thread_index = thread_index;

    if (snap.kind == claim_normal || snap.kind == claim_range)
    {
        c.emit_event(task_event::started, exec_t->self_index, task->self_index, task->func_index, thread_index);
        tls_restore_guard guard(next_tls, false, coro_tls{});
        call_context cc{};
        cc.dynamic_range = (snap.kind == claim_range) ? task->dynamic_range : nullptr;
        f->invoke(task->args, snap.chunk_b, snap.chunk_e, &cc);

        std::lock_guard<std::recursive_mutex> lock(c.root_mutex());
        if (task->active_calls != 0)
        {
            --task->active_calls;
        }
        c.funcs_.leave_call(task->func_index);
        if (snap.kind == claim_range)
        {
            sequence_table* ft = c.tables_.raw_table(exec_t->self_index);
            c.emit_event(task_event::finished, exec_t->self_index, task->self_index, task->func_index, thread_index);
            c.tables_.leave_entry_flight_on(e, ft != nullptr ? ft->self_index : exec_t->self_index);
            if (ft != nullptr)
            {
                ++ft->completed;
            }
            if (e->range_cursor >= e->range_end && e->in_flight == 0 && !e->soft_removed)
            {
                task->completed_rounds += 1;
                ++task->global_executed;
                const std::uint64_t next_done = e->executed + 1;
                e->executed = next_done;
                if (e->rounds == 0 || next_done < e->rounds)
                {
                    e->range_cursor = e->range_begin;
                }
                else
                {
                    c.tables_.soft_finish_entry(e);
                }
            }
        }
        else
        {
            sequence_table* ft = c.tables_.raw_table(exec_t->self_index);
            if (ft != nullptr && ft->running_ordered != 0)
            {
                --ft->running_ordered;
            }
            finalize_entry_round_locked(c, e, task, 1, false, exec_t->self_index);
        }
        if (task->active_calls == 0 && task->hard_pending)
        {
            c.reclaimer_.schedule_hard_task(task->self_index);
        }
        if (task->auto_recycle && task->active_entries == 0 && task->active_calls == 0)
        {
            task->hard_pending = true;
            task->soft_removed = true;
            c.reclaimer_.schedule_hard_task(task->self_index);
        }
        c.reclaimer_.drain(c.tasks_);
        c.wake_table_id(e->owner_table);
        c.wake_table_id(exec_t->self_index);
        (void)worker_thread;
    }
#if LCF_THREAD_COROUTINE
    else if (snap.kind == claim_coro_start)
    {
        call_context ctx{};
        ctx.dynamic_range = task->dynamic_range;
        {
            coro_tls ctls{};
            ctls.slot = &task->coro;
            ctls.cancel_anchor = &task->cancel_state;
            ctls.caps = tag_capability::all;
            tls_restore_guard guard(next_tls, true, ctls);

            f->invoke(task->args, 0, 0, &ctx);
            std::coroutine_handle<> h = ctx.coro_handle;
            {
                std::lock_guard<std::recursive_mutex> lock(c.root_mutex());
                if (h)
                {
                    task->coro.handle = h;
                    task::handle_type::from_address(task->coro.handle.address()).promise().slot = &task->coro;
                    task->coro.core_ptr.store(&c, std::memory_order_release);
                    task->coro.region.store(&exec_t->coro_region, std::memory_order_release);
                    task->coro.task.store(&task->cancel_state, std::memory_order_release);
                    task->coro.notified.store(false, std::memory_order_release);
                }
            }
            // 在锁外首次 resume，仍在同一 TLS 保护域内
            if (h)
            {
                h.resume();
            }
        }
        finish_coro_slice(c, e, task, exec_t, worker_thread);
    }
    else if (snap.kind == claim_coro_resume)
    {
        {
            coro_tls ctls{};
            ctls.slot = &task->coro;
            ctls.cancel_anchor = &task->cancel_state;
            ctls.caps = tag_capability::all;
            tls_restore_guard guard(next_tls, true, ctls);

            sequence_table* t_cur = c.tables_.raw_table(e->owner_table);
            std::coroutine_handle<> h{};
            {
                std::lock_guard<std::recursive_mutex> lock(c.root_mutex());
                h = task->coro.handle;
                if (h)
                {
                    task::handle_type::from_address(task->coro.handle.address()).promise().slot = &task->coro;
                    task->coro.region.store(t_cur != nullptr ? &t_cur->coro_region : &exec_t->coro_region,
                                            std::memory_order_release);
                    task->coro.task.store(&task->cancel_state, std::memory_order_release);
                }
            }
            if (h)
            {
                h.resume();
            }
        }
        finish_coro_slice(c, e, task, exec_t, worker_thread);
    }
#endif
}

// 非持有根锁版本：按订阅轮转逐表尝试认领，返回 true 表示已成功认领
inline bool try_claim_for_stream(core& c, stream_record* sr, std::uint32_t thread_index,
                                 claim_snapshot& out, std::uint64_t& out_sleep_ns) noexcept
{
    out_sleep_ns = 1000000;
    std::size_t n = 0;
    std::size_t start = 0;
    std::uint32_t first_table = 0;
    {
        std::lock_guard<std::recursive_mutex> lock(c.root_mutex());
        n = sr->subs.size();
        if (n == 0 || c.shutting_down_.load(std::memory_order_acquire) ||
            sr->stop_requested.load(std::memory_order_acquire))
        {
            return false;
        }
        start = sr->sub_cursor % n;
        sr->sub_cursor = (sr->sub_cursor + 1) % n;
        first_table = sr->subs[start].table_index;
    }
    for (std::size_t k = 0; k < n; ++k)
    {
        std::uint32_t tidx = 0;
        sequence_table* tptr = nullptr;
        {
            std::lock_guard<std::recursive_mutex> lock(c.root_mutex());
            if (n != sr->subs.size())
            {
                break;
            }
            tidx = sr->subs[(start + k) % n].table_index;
            tptr = c.tables_.raw_table(tidx);
        }
        if (try_claim_from_table(c, tptr, sr, thread_index, out))
        {
            return true;
        }
        if (out.sleep_ns != 0 && out.sleep_ns < out_sleep_ns)
        {
            out_sleep_ns = out.sleep_ns;
        }
    }
    (void)first_table;
    return false;
}

// 执行流工作线程主循环
inline void run_stream_worker(core& c, stream_handle sh, std::uint32_t thread_index) noexcept
{
    stream_record* sr = nullptr;
    thread_hooks hooks{};
    {
        std::lock_guard<std::recursive_mutex> lock(c.root_mutex());
        sr = c.streams_.resolve(sh);
        if (sr == nullptr)
        {
            return;
        }
        hooks = sr->hooks;
    }
    if (hooks.on_start != nullptr)
    {
        hooks.on_start(hooks.context);
    }

    // 线程内缓存的 TLS 基础指针
    tls_exec.c = &c;
    tls_exec.thread_index = thread_index;
    tls_exec.stream_record = sr;

    while (!c.shutting_down_.load(std::memory_order_acquire) &&
           !sr->stop_requested.load(std::memory_order_acquire))
    {
        claim_snapshot snap{};
        std::uint64_t sleep_ns = 1000000;
        if (try_claim_for_stream(c, sr, thread_index, snap, sleep_ns) && snap.kind != claim_none)
        {
            execute_claim(c, snap, sr, thread_index, true);
            continue;
        }
        c.signals_.dispatch_now();

        if (c.shutting_down_.load(std::memory_order_acquire) ||
            sr->stop_requested.load(std::memory_order_acquire))
        {
            break;
        }

        // 空闲睡眠：只订阅一张活跃顺序表用表级 CV 定向睡眠，多订阅用全局 CV
        std::unique_lock<std::recursive_mutex> lock(c.root_mutex());
        if (c.shutting_down_.load(std::memory_order_acquire) ||
            sr->stop_requested.load(std::memory_order_acquire))
        {
            break;
        }
        std::uint32_t only_table = 0;
        std::size_t active_subs = 0;
        for (std::size_t i = 0; i < sr->subs.size(); ++i)
        {
            sequence_table* t = c.tables_.raw_table(sr->subs[i].table_index);
            if (t != nullptr && !t->soft_removed && !t->hard_pending)
            {
                ++active_subs;
                only_table = sr->subs[i].table_index;
            }
        }
        if (active_subs == 1)
        {
            c.wake_.wait_on_table(lock, only_table, sleep_ns);
        }
        else
        {
            c.wake_.wait_global(lock, sleep_ns);
        }
    }

    // 收尾清理本流相关上下文（不在流退出时自动软删除任务，任务是否继续留给用户/其他表决定）
    if (hooks.on_stop != nullptr)
    {
        hooks.on_stop(hooks.context);
    }
    tls_exec = execution_tls{};
    {
        std::lock_guard<std::recursive_mutex> lock(c.root_mutex());
        sr->exited.store(true, std::memory_order_release);
    }
    c.wake_all_tables();
    c.signals_.dispatch_now();
}
} // namespace detail
} // namespace thread
namespace thread
{
namespace detail
{
// 外部调用者（非 worker）认领并执行表中一个单元；执行了返回 true。
inline bool drive_one_on_table(core& c, std::uint32_t table_index) noexcept
{
    if (table_index == 0)
    {
        return false;
    }
    claim_snapshot snap{};
    {
        std::lock_guard<std::recursive_mutex> lock(c.root_mutex());
        sequence_table* t = c.tables_.raw_table(table_index);
        if (t == nullptr || t->soft_removed || t->hard_pending || c.shutting_down_.load(std::memory_order_acquire))
        {
            return false;
        }
        (void)try_claim_from_table(c, t, nullptr, tls_exec.thread_index, snap);
        c.reclaimer_.drain(c.tasks_);
    }
    if (snap.kind != claim_none)
    {
        execute_claim(c, snap, nullptr, tls_exec.thread_index, false);
        c.signals_.dispatch_now();
        return true;
    }
    return false;
}
} // namespace detail
} // namespace thread

namespace thread
{
namespace detail
{
inline bool table_is_idle_now(core& c, sequence_table* t) noexcept
{
    if (t == nullptr)
    {
        return true;
    }
    if (t->in_flight_total != 0 || t->running_ordered != 0 ||
        t->executing_posts.load(std::memory_order_acquire) != 0)
    {
        return false;
    }
    for (sequence_entry* e = t->head; e != nullptr; e = e->next_in_table)
    {
        if (e->soft_removed || e->hard_pending || !e->in_table)
        {
            continue;
        }
        task_slot* task = c.tasks_.slot_by_index(e->target_task);
        if (task == nullptr || task->soft_removed || task->hard_pending)
        {
            continue;
        }
        if (task->is_range)
        {
            if (e->range_cursor < e->range_end && (e->rounds == 0 || e->executed < e->rounds))
            {
                return false;
            }
            continue;
        }
        if (e->rounds != 0 && e->executed >= e->rounds)
        {
            continue;
        }
        if (task->global_run_limit != 0 && task->global_executed >= task->global_run_limit)
        {
            continue;
        }
        if (task->period_ns != 0 && e->next_ready_ns != 0 && now_ns() < e->next_ready_ns)
        {
            continue;
        }
        return false;
    }
    return true;
}
} // namespace detail
} // namespace thread
