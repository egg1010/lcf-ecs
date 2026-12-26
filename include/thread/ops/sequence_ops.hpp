#pragma once
// manager 顺序表门面定义：顺序表生命周期、映射绑定/覆盖/移动、双向映射查询。

#include "../manager.hpp"

namespace thread
{
namespace detail
{
inline sequence_entry* find_active_entry_in_table(sequence_tables& tables, std::uint32_t table_index,
                                                  std::uint32_t task_index) noexcept
{
    sequence_table* t = tables.raw_table(table_index);
    if (t == nullptr || t->soft_removed || t->hard_pending)
    {
        return nullptr;
    }
    for (sequence_entry* e = t->head; e != nullptr; e = e->next_in_table)
    {
        if (e->in_table && !e->soft_removed && !e->hard_pending && e->target_task == task_index)
        {
            return e;
        }
    }
    return nullptr;
}
} // namespace detail

inline table_handle manager::create_sequence_table(const sequence_table_config& cfg) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return table_handle{};
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    if (!cfg.name.empty() && c->tables_.find_table_by_name(cfg.name, false).valid())
    {
        return table_handle{};
    }
    table_handle th = c->tables_.create_table(cfg);
    if (!th.valid() || !c->wake_.ensure_slot(th.index))
    {
        return table_handle{};
    }
    return th;
}

inline table_handle manager::find_sequence_table(std::string_view name) const noexcept
{
    detail::core* c = core_;
    if (c == nullptr || name.empty())
    {
        return table_handle{};
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    return c->tables_.find_table_by_name(name, false);
}

inline operating_message manager::set_sequence_profile(table_handle h, const sequence_table_config& cfg) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    detail::sequence_table* t = c->tables_.resolve_active_table(h);
    if (t == nullptr)
    {
        return err_message(om_err_not_found);
    }
    t->profile.mode = cfg.mode;
    t->profile.strategy = cfg.strategy;
    t->profile.frame_budget_ns = cfg.frame_budget_ns;
    t->profile.max_pending = cfg.max_pending;
    t->profile.parallel_limit = cfg.parallel_limit;
    t->profile.parallel_units = cfg.parallel_units == 0 ? 1 : cfg.parallel_units;
    if (cfg.capabilities != tag_capability::none)
    {
        t->capabilities = cfg.capabilities;
    }
    if (!t->name_view().empty() && !cfg.name.empty() && cfg.name != t->name_view())
    {
        table_handle other = c->tables_.find_table_by_name(cfg.name, false);
        if (other.valid() && other.index != h.index)
        {
            return err_message(om_err_already_exists);
        }
        t->set_name(cfg.name);
    }
    c->wake_table_id(t->self_index);
    return ok_message();
}

inline operating_message manager::set_sequence_capabilities(table_handle h, tag_capability caps) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    detail::sequence_table* t = c->tables_.resolve_active_table(h);
    if (t == nullptr)
    {
        return err_message(om_err_not_found);
    }
    t->capabilities = caps;
    c->wake_table_id(t->self_index);
    return ok_message();
}

inline operating_message manager::soft_delete_sequence(table_handle h) noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return err_message(om_err_not_found);
    }
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        const std::uint32_t tidx = h.index;
        operating_message om = c->tables_.soft_remove_table(h);
        if (om.ok())
        {
            c->emit_event(task_event::removed, tidx, 0, 0, 0);
        }
        c->wake_all_tables();
        return om;
    }
}

inline operating_message manager::hard_delete_sequence(table_handle h) noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return err_message(om_err_not_found);
    }
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        const std::uint32_t tidx = h.index;
        if (c->tables_.resolve_table(h) == nullptr)
        {
            return err_message(om_err_not_found);
        }
        // 从所有执行流订阅中移除该顺序表，避免复用表槽后误跑新表
        const std::size_t scap = c->streams_.capacity_count();
        for (std::size_t i = 1; i <= scap; ++i)
        {
            detail::stream_record* sr = c->streams_.raw_record(static_cast<std::uint32_t>(i));
            if (sr != nullptr && sr->allocated)
            {
                c->streams_.remove_sub(*sr, tidx);
            }
        }
        operating_message om = c->tables_.hard_remove_table(h);
        c->emit_event(task_event::removed, tidx, 0, 0, 0);
        c->wake_all_tables();
        return om;
    }
}

inline operating_message manager::restore_soft_sequence(table_handle h) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        operating_message om = c->tables_.restore_soft_table(h);
        if (om.ok())
        {
            c->wake_all_tables();
        }
        return om;
    }
}

inline table_handle manager::overwrite_sequence(table_handle soft_h, const sequence_table_config& cfg) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return table_handle{};
    }
    table_handle new_h{};
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        new_h = c->tables_.overwrite_table_soft(soft_h, cfg);
        if (!new_h.valid() || !c->wake_.ensure_slot(new_h.index))
        {
            return table_handle{};
        }
    }
    return new_h;
}

inline bool manager::sequence_valid(table_handle h) const noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return false;
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    return c->tables_.resolve_active_table(h) != nullptr;
}

inline entry_create_result manager::bind_to_sequence(table_handle table, task_handle task,
                                                     std::uint32_t order, std::uint64_t rounds) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        entry_create_result out{};
        out.error_code = om_err_shutting_down.code;
        return out;
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    entry_create_result res = c->tables_.bind(table, task, order, rounds);
    if (res.error_code == 0)
    {
        c->emit_event(task_event::bound, table.index, task.index, 0, 0);
        c->wake_table_id(table.index);
    }
    return res;
}

inline entry_create_result manager::bind_persistent_to_sequence(table_handle table, task_handle task,
                                                                std::uint32_t order) noexcept
{
    return bind_to_sequence(table, task, order, 0);
}

inline operating_message manager::soft_delete_entry(entry_handle e) noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return err_message(om_err_not_found);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    detail::sequence_entry* raw = c->tables_.resolve_entry(e);
    if (raw == nullptr || raw->hard_pending)
    {
        return err_message(om_err_not_found);
    }
    const std::uint32_t tidx = raw->owner_table;
    operating_message om = c->tables_.soft_remove_entry(e);
    if (om.ok())
    {
        c->emit_event(task_event::removed, tidx, raw->target_task, 0, 0);
        c->wake_all_tables();
    }
    return om;
}

inline operating_message manager::hard_delete_entry(entry_handle e) noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return err_message(om_err_not_found);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    detail::sequence_entry* raw = c->tables_.resolve_entry(e);
    if (raw == nullptr || raw->hard_pending)
    {
        return err_message(om_err_not_found);
    }
    const std::uint32_t tidx = raw->owner_table;
    const std::uint32_t task_idx = raw->target_task;
    operating_message om = c->tables_.hard_remove_entry(e);
    if (om.ok())
    {
        c->emit_event(task_event::removed, tidx, task_idx, 0, 0);
        c->wake_all_tables();
    }
    return om;
}

inline operating_message manager::restore_soft_entry(entry_handle soft_e) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    operating_message om = c->tables_.restore_soft_entry(soft_e);
    if (om.ok())
    {
        detail::sequence_entry* raw = c->tables_.resolve_entry(soft_e);
        if (raw != nullptr)
        {
            c->emit_event(task_event::added, raw->owner_table, raw->target_task, 0, 0);
        }
        c->wake_all_tables();
    }
    return om;
}

inline entry_handle manager::overwrite_entry(entry_handle soft_e, task_handle new_task,
                                             std::uint32_t order, std::uint64_t rounds) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return entry_handle{};
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    operating_message om = c->tables_.overwrite_entry(soft_e, new_task, order, rounds);
    if (!om.ok())
    {
        return entry_handle{};
    }
    entry_handle new_h = c->tables_.entry_handle_of(soft_e.index);
    if (new_h.valid())
    {
        c->wake_table_id(c->tables_.raw_entry(soft_e.index)->owner_table);
    }
    return new_h;
}

inline operating_message manager::move_to_sequence(entry_handle entry, table_handle to_table,
                                                   std::uint32_t order) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    operating_message om = c->tables_.move_entry(entry, to_table, order);
    if (om.ok())
    {
        c->emit_event(task_event::retagged, to_table.index, 0, 0, 0);
        c->wake_all_tables();
    }
    return om;
}

inline operating_message manager::move_task_to_sequence(table_handle from_table, table_handle to_table,
                                                        task_handle task, std::uint32_t order) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    operating_message om = c->tables_.move_between_tables(from_table, to_table, task, order);
    if (om.ok())
    {
        c->emit_event(task_event::retagged, to_table.index, task.index, 0, 0);
        c->wake_all_tables();
    }
    return om;
}

inline operating_message manager::set_entry_order(table_handle table, task_handle task,
                                                  std::uint32_t new_order) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    operating_message om = c->tables_.reorder_entry(table, task, new_order);
    if (om.ok())
    {
        c->wake_table_id(table.index);
    }
    return om;
}

inline operating_message manager::remove_from_sequence(table_handle table, task_handle task) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    detail::sequence_table* tbl = c->tables_.resolve_active_table(table);
    detail::task_slot* ts = c->tasks_.resolve(task);
    if (tbl == nullptr || ts == nullptr)
    {
        return err_message(om_err_not_found);
    }
    operating_message om = c->tables_.soft_remove_entry_by_pair(table, task);
    if (om.ok() || om.code() == om_err_not_found.code)
    {
        c->emit_event(task_event::unbound, table.index, task.index, 0, 0);
        c->wake_table_id(table.index);
        return ok_message();
    }
    return om;
}

inline std::uint32_t manager::sequence_position(table_handle table, task_handle task) const noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    if (c->tables_.resolve_active_table(table) == nullptr)
    {
        return 0;
    }
    detail::sequence_entry* e = detail::find_active_entry_in_table(c->tables_, table.index, task.index);
    return c->tables_.position_of(e);
}

inline task_handle manager::task_at_position(table_handle table, std::uint32_t position) const noexcept
{
    detail::core* c = core_;
    if (c == nullptr || position == 0)
    {
        return task_handle{};
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    detail::sequence_table* t = c->tables_.resolve_active_table(table);
    if (t == nullptr)
    {
        return task_handle{};
    }
    std::uint32_t pos = 0;
    for (detail::sequence_entry* e = t->head; e != nullptr; e = e->next_in_table)
    {
        ++pos;
        if (pos == position)
        {
            return c->tasks_.handle_of_index(e->target_task);
        }
    }
    return task_handle{};
}

inline std::size_t manager::sequences_of_task(task_handle task, table_handle* out_tables,
                                              std::size_t cap) const noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    detail::task_slot* t = c->tasks_.resolve(task);
    if (t == nullptr)
    {
        return 0;
    }
    std::size_t total = 0;
    std::uint32_t last_table = 0;
    for (detail::sequence_entry* e = t->first_entry; e != nullptr; e = e->next_for_task)
    {
        if (e->soft_removed || e->hard_pending || !e->in_table)
        {
            continue;
        }
        if (e->owner_table == last_table)
        {
            continue;
        }
        detail::sequence_table* st = c->tables_.raw_table(e->owner_table);
        if (st == nullptr || st->soft_removed || st->hard_pending)
        {
            continue;
        }
        last_table = e->owner_table;
        if (out_tables != nullptr && total < cap)
        {
            out_tables[total] = c->tables_.table_handle_of(st->self_index);
        }
        ++total;
    }
    return total;
}

inline std::size_t manager::task_count(table_handle table) const noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    detail::sequence_table* t = c->tables_.resolve_active_table(table);
    return t == nullptr ? 0 : c->tables_.active_count(*t);
}

inline std::uint64_t manager::pending_count(table_handle table) const noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    detail::sequence_table* t = c->tables_.resolve_active_table(table);
    if (t == nullptr)
    {
        return 0;
    }
    std::uint64_t sum = 0;
    for (detail::sequence_entry* e = t->head; e != nullptr; e = e->next_in_table)
    {
        if (e->soft_removed || e->hard_pending || !e->in_table)
        {
            continue;
        }
        if (e->rounds == 0)
        {
            sum += 1;
        }
        else if (e->executed < e->rounds)
        {
            sum += (e->rounds - e->executed);
        }
    }
    return sum;
}

inline std::uint64_t manager::completed_count(table_handle table) const noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    detail::sequence_table* t = c->tables_.resolve_active_table(table);
    return t == nullptr ? 0 : t->completed;
}
} // namespace thread
