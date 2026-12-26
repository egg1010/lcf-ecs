#pragma once
// manager 任务门面定义：函数注册、任务创建、软/硬删除、覆盖、前置依赖与查询。

#include "../manager.hpp"

namespace thread
{

template <auto func>
inline function_handle manager::register_function() noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return function_handle{};
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    return c->funcs_.register_function<func>();
}

template <auto func, typename... BoundArgs>
    requires(sizeof...(BoundArgs) == 0 || (!std::is_same_v<std::remove_cvref_t<BoundArgs>, task_config> && ...))
inline task_handle manager::create_task(BoundArgs&&... args) noexcept
{
    return create_task<func>(task_config{}, std::forward<BoundArgs>(args)...);
}

template <auto func, typename... BoundArgs>
inline task_handle manager::create_task(const task_config& cfg, BoundArgs&&... args) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return task_handle{};
    }
    if (cfg.period_ns > 0 && !cfg.long_running)
    {
        return task_handle{};
    }

    function_handle fn{};
    task_handle th{};
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        fn = c->funcs_.register_function<func>();
        if (!fn.valid())
        {
            return task_handle{};
        }
        std::tuple<std::decay_t<BoundArgs>...> bound_vals(std::forward<BoundArgs>(args)...);
        th = c->tasks_.template create<BoundArgs...>(fn, std::move(bound_vals),
                                                     detail::func_sig<decltype(func)>::is_range, 0, 0);
        if (!th.valid())
        {
            return task_handle{};
        }
        detail::task_slot* task = c->tasks_.resolve_active(th);
        if (task == nullptr)
        {
            return task_handle{};
        }
        task->period_ns = cfg.period_ns;
        task->long_running = cfg.long_running;
        task->global_run_limit = cfg.execution_count;
        if (cfg.after != nullptr && cfg.after_count > 0)
        {
            (void)c->deps_.set_predecessors(task->self_index, cfg.after, cfg.after_count);
        }
        c->emit_event(task_event::added, 0, task->self_index, task->func_index, 0);
        c->wake_all_tables();
    }
    return th;
}

template <auto func>
inline task_handle manager::create_range_task(std::uint64_t begin, std::uint64_t end, std::uint32_t grain,
                                              const task_config& cfg) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire) || begin >= end)
    {
        return task_handle{};
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    function_handle fn = c->funcs_.register_function<func>();
    if (!fn.valid())
    {
        return task_handle{};
    }
    task_handle th = c->tasks_.create(fn, std::tuple<>{}, true, begin, end);
    if (!th.valid())
    {
        return task_handle{};
    }
    detail::task_slot* task = c->tasks_.resolve_active(th);
    if (task == nullptr)
    {
        return task_handle{};
    }
    std::uint32_t g = grain;
    if (g == 0)
    {
        g = static_cast<std::uint32_t>((end - begin) / 64);
        if (g == 0)
        {
            g = 1;
        }
    }
    task->grain = g;
    task->period_ns = cfg.period_ns;
    task->long_running = cfg.long_running;
    task->global_run_limit = cfg.execution_count;
    if (cfg.after != nullptr && cfg.after_count > 0)
    {
        (void)c->deps_.set_predecessors(task->self_index, cfg.after, cfg.after_count);
    }
    c->emit_event(task_event::added, 0, task->self_index, task->func_index, 0);
    c->wake_all_tables();
    return th;
}

template <auto func, typename... BoundArgs>
inline task_handle manager::overwrite_task(task_handle soft_task, BoundArgs&&... args) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return task_handle{};
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    function_handle fn = c->funcs_.register_function<func>();
    if (!fn.valid())
    {
        return task_handle{};
    }
    std::tuple<std::decay_t<BoundArgs>...> bound_vals(std::forward<BoundArgs>(args)...);
    task_handle new_h = c->tasks_.template overwrite_soft<BoundArgs...>(
        soft_task, fn, std::move(bound_vals),
        detail::func_sig<decltype(func)>::is_range);
    if (new_h.valid())
    {
        detail::task_slot* task = c->tasks_.resolve(new_h);
        if (task != nullptr)
        {
            c->emit_event(task_event::added, 0, task->self_index, task->func_index, 0);
        }
        c->wake_all_tables();
    }
    return new_h;
}

inline operating_message manager::soft_delete_task(task_handle h) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        operating_message om = c->tasks_.soft_remove(h);
        if (om.ok())
        {
            detail::task_slot* s = c->tasks_.resolve(h);
            if (s != nullptr)
            {
                c->emit_event(task_event::removed, 0, s->self_index, s->func_index, 0);
            }
            c->wake_all_tables();
        }
        return om;
    }
}

inline operating_message manager::hard_delete_task(task_handle h) noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return err_message(om_err_not_found);
    }
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        detail::task_slot* slot = c->tasks_.resolve(h);
        if (slot == nullptr || slot->hard_pending)
        {
            return err_message(om_err_not_found);
        }
        const std::uint32_t tidx = slot->self_index;
        c->deps_.clear_task(tidx);
        // 硬删任务：硬删所有仍指向它的顺序映射项（含软隐藏项），并清理依赖边
        const std::size_t ecap = c->tables_.entry_capacity_count();
        for (std::size_t i = 1; i <= ecap; ++i)
        {
            detail::sequence_entry* e = c->tables_.raw_entry(static_cast<std::uint32_t>(i));
            if (e != nullptr && e->target_task == tidx && !e->hard_pending)
            {
                e->soft_removed = false;
                (void)c->tables_.hard_remove_entry(entry_handle{e->self_index, c->tables_.entry_gen(e->self_index)});
            }
        }
        c->deps_.clear_task(tidx);
        operating_message om = c->tasks_.hard_remove(h);
        if (slot->active_calls != 0)
        {
            c->reclaimer_.schedule_hard_task(tidx);
        }
        c->reclaimer_.drain(c->tasks_);
        c->emit_event(task_event::removed, 0, tidx, 0, 0);
        c->wake_all_tables();
        return om;
    }
}

inline operating_message manager::set_task_period(task_handle h, std::uint64_t period_ns, bool long_running) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    if (period_ns > 0 && !long_running)
    {
        return err_message(om_err_invalid_argument);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    detail::task_slot* s = c->tasks_.resolve_active(h);
    if (s == nullptr)
    {
        return err_message(om_err_not_found);
    }
    s->period_ns = period_ns;
    s->long_running = long_running;
    // 刷新绑定映射项的就绪时刻：立即按新周期到期
    for (detail::sequence_entry* e = s->first_entry; e != nullptr; e = e->next_for_task)
    {
        e->next_ready_ns = 0;
    }
    c->wake_all_tables();
    return ok_message();
}

inline operating_message manager::set_task_execution_limit(task_handle h, std::uint64_t execution_count) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    detail::task_slot* s = c->tasks_.resolve_active(h);
    if (s == nullptr)
    {
        return err_message(om_err_not_found);
    }
    s->global_run_limit = execution_count;
    c->wake_all_tables();
    return ok_message();
}

inline operating_message manager::set_task_after(task_handle h, std::span<const task_handle> predecessors) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    detail::task_slot* s = c->tasks_.resolve_active(h);
    if (s == nullptr)
    {
        return err_message(om_err_not_found);
    }
    if (!predecessors.empty() && predecessors.data() == nullptr)
    {
        return err_message(om_err_invalid_argument);
    }
    if (!c->deps_.set_predecessors(s->self_index, predecessors.data(), predecessors.size()))
    {
        return err_message(om_err_invalid_argument);
    }
    c->wake_all_tables();
    return ok_message();
}

inline bool manager::task_valid(task_handle h) const noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return false;
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    return c->tasks_.resolve_active(h) != nullptr;
}

inline bool manager::task_soft_deleted(task_handle h) const noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return false;
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    const detail::task_slot* s = c->tasks_.resolve(h);
    return s != nullptr && s->soft_removed && !s->hard_pending;
}

inline function_handle manager::task_function(task_handle h) const noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return function_handle{};
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    const detail::task_slot* s = c->tasks_.resolve(h);
    if (s == nullptr)
    {
        return function_handle{};
    }
    return c->funcs_.handle_of_index(s->func_index);
}

inline std::uint64_t manager::task_executed_rounds(task_handle h) const noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    const detail::task_slot* s = c->tasks_.resolve(h);
    return s == nullptr ? 0 : s->global_executed;
}
inline operating_message manager::cancel_task(task_handle h) noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return err_message(om_err_not_found);
    }
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        detail::task_slot* t = c->tasks_.resolve_active(h);
        if (t == nullptr)
        {
            return err_message(om_err_not_found);
        }
        t->cancel_state.cancelled.store(true, std::memory_order_release);
#if LCF_THREAD_COROUTINE
        t->coro.notified.store(true, std::memory_order_release);
#endif
    }
    c->wake_all_tables();
    return ok_message();
}

template <auto func>
inline function_handle manager::overwrite_function(function_handle soft_fn) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return function_handle{};
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    return c->funcs_.overwrite_soft<func>(soft_fn);
}

} // namespace thread

namespace thread
{
inline operating_message manager::restore_soft_task(task_handle task) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    operating_message om = c->tasks_.restore_soft(task);
    if (om.ok())
    {
        c->wake_all_tables();
    }
    return om;
}

inline operating_message manager::soft_delete_function(function_handle func) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    return c->funcs_.soft_remove(func);
}

inline operating_message manager::restore_soft_function(function_handle func) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    return c->funcs_.restore_soft(func);
}

inline operating_message manager::hard_delete_function(function_handle func) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    return c->funcs_.hard_remove(func, false);
}
} // namespace thread
