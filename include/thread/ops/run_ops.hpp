#pragma once
// manager 驱动门面定义：手动单步/运行到空闲、等待空闲、投递一次性调用与区间并行。

#include "../manager.hpp"

namespace thread
{
inline bool manager::run_sequence_one(table_handle table) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return false;
    }
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        if (c->tables_.resolve_active_table(table) == nullptr)
        {
            return false;
        }
    }
    return detail::drive_one_on_table(*c, table.index);
}

inline operating_message manager::run_sequence_until_idle(table_handle table,
                                                          std::chrono::nanoseconds timeout) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        if (c->tables_.resolve_active_table(table) == nullptr)
        {
            return err_message(om_err_not_found);
        }
    }
    const std::uint64_t start_ns = detail::now_ns();
    const std::uint64_t budget_ns = timeout.count() > 0 ? static_cast<std::uint64_t>(timeout.count()) : 0;

    while (true)
    {
        (void)detail::drive_one_on_table(*c, table.index);
        std::uint64_t sleep_ns = 1000000ull;
        {
            std::unique_lock<std::recursive_mutex> lock(c->root_mutex());
            detail::sequence_table* t = c->tables_.raw_table(table.index);
            if (t == nullptr || t->soft_removed || t->hard_pending)
            {
                return err_message(om_err_not_found);
            }
            const bool idle_now = detail::table_is_idle_now(*c, t);
            // 判定表内是否仍有非软删的周期任务：若有且给了时间窗，则在窗口内持续按周期驱动
            bool has_periodic = false;
            std::uint64_t next_period_left = 0;
            const std::uint64_t cur_now = detail::now_ns();
            for (detail::sequence_entry* e = t->head; e != nullptr; e = e->next_in_table)
            {
                if (e->soft_removed || e->hard_pending || !e->in_table)
                {
                    continue;
                }
                detail::task_slot* task = c->tasks_.slot_by_index(e->target_task);
                if (task == nullptr || task->soft_removed || task->hard_pending || task->period_ns == 0)
                {
                    continue;
                }
                has_periodic = true;
                if (e->next_ready_ns > cur_now)
                {
                    const std::uint64_t left = e->next_ready_ns - cur_now;
                    if (next_period_left == 0 || left < next_period_left)
                    {
                        next_period_left = left;
                    }
                }
            }
            if (idle_now && (budget_ns == 0 || !has_periodic))
            {
                lock.unlock();
                c->signals_.dispatch_now();
                return ok_message();
            }
            if (budget_ns != 0)
            {
                const std::uint64_t elapsed = cur_now > start_ns ? (cur_now - start_ns) : 0;
                if (elapsed >= budget_ns)
                {
                    lock.unlock();
                    c->signals_.dispatch_now();
                    return idle_now ? ok_message() : err_message(om_err_timeout);
                }
                const std::uint64_t remain = budget_ns - elapsed;
                if (remain < sleep_ns)
                {
                    sleep_ns = remain;
                }
            }
            if (next_period_left != 0 && next_period_left < sleep_ns)
            {
                sleep_ns = next_period_left;
            }
            if (sleep_ns == 0)
            {
                sleep_ns = 1;
            }
            if (t->in_flight_total != 0 || idle_now || sleep_ns < 1000000ull)
            {
                c->wake_.wait_on_table(lock, table.index, sleep_ns);
            }
        }
    }
}

inline operating_message manager::wait_sequence_idle(table_handle table,
                                                     std::chrono::nanoseconds timeout) noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return err_message(om_err_shutting_down);
    }
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        if (c->tables_.resolve_active_table(table) == nullptr)
        {
            return err_message(om_err_not_found);
        }
    }
    const std::uint64_t start_ns = detail::now_ns();
    const std::uint64_t budget_ns = timeout.count() > 0 ? static_cast<std::uint64_t>(timeout.count()) : 0;

    std::unique_lock<std::recursive_mutex> lock(c->root_mutex());
    while (true)
    {
        detail::sequence_table* t = c->tables_.raw_table(table.index);
        if (t == nullptr || t->soft_removed || t->hard_pending)
        {
            return err_message(om_err_not_found);
        }
        if (detail::table_is_idle_now(*c, t))
        {
            return ok_message();
        }
        if (c->shutting_down_.load(std::memory_order_acquire))
        {
            return err_message(om_err_shutting_down);
        }
        std::uint64_t sleep_ns = 2000000ull;
        if (budget_ns != 0)
        {
            const std::uint64_t now_ns = detail::now_ns();
            const std::uint64_t elapsed = now_ns > start_ns ? (now_ns - start_ns) : 0;
            if (elapsed >= budget_ns)
            {
                return err_message(om_err_timeout);
            }
            const std::uint64_t remain = budget_ns - elapsed;
            if (remain < sleep_ns)
            {
                sleep_ns = remain;
            }
        }
        c->wake_.wait_on_table(lock, table.index, sleep_ns);
    }
}

template <auto func, typename... BoundArgs>
inline operating_message manager::post(table_handle table, BoundArgs&&... args) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        if (c->tables_.resolve_active_table(table) == nullptr)
        {
            return err_message(om_err_not_found);
        }
    }
    task_config cfg{};
    cfg.rounds = 1;
    task_handle th = create_task<func>(cfg, std::forward<BoundArgs>(args)...);
    if (!th.valid())
    {
        return err_message(om_err_out_of_memory);
    }
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        detail::task_slot* t = c->tasks_.resolve_active(th);
        if (t != nullptr)
        {
            t->auto_recycle = true;
        }
    }
    entry_create_result r = bind_to_sequence(table, th, 0, 1);
    if (r.error_code != 0)
    {
        (void)hard_delete_task(th);
        return make_om(r.error_code);
    }
    c->wake_table_id(table.index);
    return ok_message();
}

inline bool manager::parallel_for(table_handle table, std::uint64_t begin, std::uint64_t end, std::uint32_t grain,
                                  void (*fn)(std::uint64_t, std::uint64_t) noexcept) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire) || fn == nullptr || begin >= end)
    {
        return false;
    }
    std::uint32_t g = grain;
    if (g == 0)
    {
        g = static_cast<std::uint32_t>((end - begin) / 128);
        if (g == 0)
        {
            g = 1;
        }
    }

    task_handle th{};
    entry_handle eh{};
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        if (c->tables_.resolve_active_table(table) == nullptr)
        {
            return false;
        }
        function_handle fh = c->funcs_.register_function<&detail::dynamic_range_marker>();
        if (!fh.valid())
        {
            return false;
        }
        th = c->tasks_.create(fh, std::tuple<>{}, true, begin, end);
        if (!th.valid())
        {
            return false;
        }
        detail::task_slot* t = c->tasks_.resolve_active(th);
        if (t == nullptr)
        {
            return false;
        }
        t->grain = g;
        t->dynamic_range = fn;
        t->auto_recycle = true;
        entry_create_result br = c->tables_.bind(table, th, 0, 1);
        if (br.error_code != 0 || !br.entry.valid())
        {
            t->soft_removed = false;
            t->hard_pending = false;
            (void)c->tasks_.hard_remove(th);
            return false;
        }
        eh = br.entry;
        c->wake_table_id(table.index);
    }

    const std::uint64_t deadline = detail::now_ns() + 30000000000ull;
    while (true)
    {
        bool done = false;
        {
            std::unique_lock<std::recursive_mutex> lock(c->root_mutex());
            detail::sequence_entry* e = c->tables_.raw_entry(eh.index);
            if (e == nullptr || e->soft_removed || e->hard_pending || !e->in_table)
            {
                done = true;
            }
            else if (detail::now_ns() >= deadline)
            {
                return false;
            }
            else if (!done && !c->tables_.resolve_active_table(table))
            {
                return false;
            }
            if (done)
            {
                break;
            }
        }
        if (!detail::drive_one_on_table(*c, table.index))
        {
            std::unique_lock<std::recursive_mutex> lock(c->root_mutex());
            if (detail::table_is_idle_now(*c, c->tables_.raw_table(table.index)))
            {
                detail::sequence_entry* e = c->tables_.raw_entry(eh.index);
                if (e != nullptr && !e->soft_removed)
                {
                    // 表暂时空闲但区间仍在收尾，短暂定向等待
                    c->wake_.wait_on_table(lock, table.index, 100000ull);
                }
            }
        }
    }
    (void)eh;
    return true;
}
} // namespace thread
