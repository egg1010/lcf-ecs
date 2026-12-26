#pragma once

// 顺序表集合：管理多张顺序表与顺序映射项。
// 状态自管：只有 link_entry / unlink_from_table 维护 in_table、counted_active 与 unfinished_entries，
// 杜绝多路径摘链导致的计数错位。

#include "../base/thread_types.hpp"
#include "../base/error_codes.hpp"
#include "../base/coroutine_hooks.hpp"
#include "../core/stable_slot_pool.hpp"
#include "../task/task_store.hpp"

#include <cstring>
#include <cstdio>
#include <cstdlib>



namespace thread
{
struct entry_create_result
{
    entry_handle entry{};
    std::uint32_t error_code = 0;
    [[nodiscard]] bool ok() const noexcept { return entry.valid() && error_code == 0; }
};
}

namespace thread
{
namespace detail
{

struct sequence_entry
{
    std::uint32_t self_index = 0;
    std::uint32_t owner_table = 0;

    std::uint32_t target_task = 0;
    bool soft_removed = false;
    bool hard_pending = false;

    sequence_entry* prev_in_table = nullptr;
    sequence_entry* next_in_table = nullptr;
    bool in_table = false;
    bool counted_active = false;
    bool in_suspended = false;

    sequence_entry* prev_for_task = nullptr;
    sequence_entry* next_for_task = nullptr;
    bool in_task_chain = false;

    std::uint64_t rounds = 1;
    std::uint64_t executed = 0;
    std::uint32_t in_flight = 0;
    bool coro_suspended = false;

    std::uint64_t range_begin = 0;
    std::uint64_t range_cursor = 0;
    std::uint64_t range_end = 0;
    std::uint64_t range_completed = 0;
    std::uint32_t grain = 1;
    std::uint64_t next_ready_ns = 0;
    std::uint32_t waiting_deps = 0;

    void reset_fields() noexcept
    {
#if defined(LCF_LIST_DBG_HOOK)
        if (in_table)
        {
            lcf_list_dbg_bt("sequence_entry::reset_fields on in_table=true", self_index);
        }
#endif

        self_index = 0;
        owner_table = 0;
        target_task = 0;
        soft_removed = false;
        hard_pending = false;
        prev_in_table = nullptr;
        next_in_table = nullptr;
        in_table = false;
        counted_active = false;
        in_suspended = false;
        prev_for_task = nullptr;
        next_for_task = nullptr;
        in_task_chain = false;
        rounds = 1;
        executed = 0;
        in_flight = 0;
        coro_suspended = false;
        range_begin = 0;
        range_cursor = 0;
        range_end = 0;
        range_completed = 0;
        grain = 1;
        next_ready_ns = 0;
        waiting_deps = 0;
    }
};

struct sequence_table
{
    static constexpr std::size_t name_cap = 64;

    std::uint32_t self_index = 0;
    bool allocated = false;
    bool soft_removed = false;
    bool hard_pending = false;

    char name[name_cap]{};
    execution_profile profile{};
    std::uint32_t profile_id = 0;
    runtime_region coro_region{};
    tag_capability capabilities = tag_capability::none;

    sequence_entry* head = nullptr;
    sequence_entry* tail = nullptr;
    sequence_entry* cursor_hint = nullptr;

    std::uint64_t unfinished_entries = 0;
    std::uint32_t suspended_count = 0;
    std::uint32_t running_ordered = 0;
    std::uint32_t in_flight_total = 0;
    std::uint64_t completed = 0;
    std::uint64_t round_serial = 1;
    dense<posted_call> posts;
    std::size_t post_head = 0;
    std::atomic<std::uint32_t> post_count{0};
    std::atomic<std::uint32_t> executing_posts{0};

    void reset_fields() noexcept
    {
        self_index = 0;
        allocated = false;
        soft_removed = false;
        hard_pending = false;
        std::memset(name, 0, sizeof(name));
        profile = execution_profile{};
        profile_id = 0;
        capabilities = tag_capability::none;
        head = nullptr;
        tail = nullptr;
        cursor_hint = nullptr;
        unfinished_entries = 0;
        suspended_count = 0;
        running_ordered = 0;
        in_flight_total = 0;
        completed = 0;
        round_serial = 1;
        posts.clear();
        post_head = 0;
        post_count.store(0, std::memory_order_relaxed);
        executing_posts.store(0, std::memory_order_relaxed);
    }

    std::string_view name_view() const noexcept { return std::string_view(name); }

    void set_name(std::string_view n) noexcept
    {
        const std::size_t len = n.size() < (name_cap - 1) ? n.size() : (name_cap - 1);
        if (len > 0)
        {
            std::memcpy(name, n.data(), len);
        }
        name[len] = '\0';
    }
};



class sequence_tables
{
public:
    explicit sequence_tables(task_store& tasks) noexcept : tasks_(tasks) {}
    sequence_tables(const sequence_tables&) = delete;
    sequence_tables& operator=(const sequence_tables&) = delete;

    ~sequence_tables()
    {
        for (std::uint32_t ti = 1; ti <= tables_pool_.capacity_slots(); ++ti)
        {
            sequence_table* t = tables_pool_.raw(ti);
            if (t == nullptr || t->hard_pending)
            {
                continue;
            }
            for (sequence_entry* e = t->head; e != nullptr;)
            {
                sequence_entry* next = e->next_in_table;
                detach_from_task_chain(e);
                e = next;
            }
            t->head = nullptr;
            t->tail = nullptr;
        }
    }

    sequence_table* resolve_table(table_handle h) noexcept
    {
        return tables_pool_.resolve(h.index, h.generation);
    }

    sequence_table* resolve_active_table(table_handle h) noexcept
    {
        sequence_table* t = resolve_table(h);
        if (t == nullptr || t->soft_removed || t->hard_pending)
        {
            return nullptr;
        }
        return t;
    }

    sequence_table* table_by_index(std::uint32_t i) noexcept { return tables_pool_.raw(i); }

    sequence_table* raw_table(std::uint32_t idx) noexcept { return tables_pool_.raw(idx); }

    sequence_entry* resolve_entry(entry_handle h) noexcept
    {
        return entry_pool_.resolve(h.index, h.generation);
    }

    sequence_entry* raw_entry(std::uint32_t idx) noexcept { return entry_pool_.raw(idx); }

    std::uint32_t table_gen(std::uint32_t idx) const noexcept { return tables_pool_.generation_of(idx); }
    std::uint32_t entry_gen(std::uint32_t idx) const noexcept { return entry_pool_.generation_of(idx); }

    table_handle table_handle_of(std::uint32_t idx) const noexcept
    {
        if (idx == 0 || idx > tables_pool_.capacity_slots() || tables_pool_.raw(idx) == nullptr)
        {
            return table_handle{};
        }
        return table_handle{idx, tables_pool_.generation_of(idx)};
    }

    entry_handle entry_handle_of(std::uint32_t idx) const noexcept
    {
        if (idx == 0 || idx > entry_pool_.capacity_slots() || entry_pool_.raw(idx) == nullptr)
        {
            return entry_handle{};
        }
        return entry_handle{idx, entry_pool_.generation_of(idx)};
    }

    table_handle find_table_by_name(std::string_view name, bool include_soft = false) noexcept
    {
        if (name.empty())
        {
            return table_handle{};
        }
        for (std::uint32_t i = 1; i <= tables_pool_.capacity_slots(); ++i)
        {
            sequence_table* t = tables_pool_.raw(i);
            if (t == nullptr || t->hard_pending || (!include_soft && t->soft_removed))
            {
                continue;
            }
            if (t->name_view() == name)
            {
                return table_handle{i, tables_pool_.generation_of(i)};
            }
        }
        return table_handle{};
    }

    table_handle create_table(const sequence_table_config& cfg) noexcept
    {
        std::uint32_t idx = 0;
        std::uint32_t gen = 0;
        sequence_table* t = tables_pool_.acquire(idx, gen);
        if (t == nullptr)
        {
            return table_handle{};
        }
        t->reset_fields();
        t->self_index = idx;
        t->allocated = true;
        t->set_name(cfg.name);
        t->profile = profile_from_cfg(cfg);
        t->capabilities = cfg.capabilities;
        return table_handle{idx, gen};
    }

    table_handle overwrite_table_soft(table_handle soft_table, const sequence_table_config& cfg) noexcept
    {
        sequence_table* t = resolve_table(soft_table);
        if (t == nullptr || !t->soft_removed || t->hard_pending || t->in_flight_total != 0)
        {
            return table_handle{};
        }
        for (std::uint32_t eidx = 1; eidx <= entry_pool_.capacity_slots(); ++eidx)
        {
            sequence_entry* e = entry_pool_.raw(eidx);
            if (e != nullptr && e->owner_table == soft_table.index && !e->hard_pending)
            {
                hard_remove_entry_internal(e);
            }
        }
        t->reset_fields();
        t->self_index = soft_table.index;
        t->allocated = true;
        t->set_name(cfg.name);
        t->profile = profile_from_cfg(cfg);
        t->capabilities = cfg.capabilities;
        tables_pool_.bump_generation(soft_table.index);
        return table_handle{soft_table.index, tables_pool_.generation_of(soft_table.index)};
    }

    operating_message restore_soft_table(table_handle soft_table) noexcept
    {
        sequence_table* t = resolve_table(soft_table);
        if (t == nullptr || !t->soft_removed || t->hard_pending)
        {
            return err_message(om_err_not_found);
        }
        if (!t->name_view().empty())
        {
            table_handle other = find_table_by_name(t->name_view(), false);
            if (other.valid() && other.index != soft_table.index)
            {
                return err_message(om_err_already_exists);
            }
        }
        t->soft_removed = false;
        return ok_message();
    }

    operating_message soft_remove_table(table_handle h) noexcept
    {
        sequence_table* t = resolve_table(h);
        if (t == nullptr || t->hard_pending)
        {
            return err_message(om_err_not_found);
        }
        if (!t->soft_removed)
        {
            t->soft_removed = true;
        }
        return ok_message();
    }

    operating_message hard_remove_table(table_handle h) noexcept
    {
        sequence_table* t = resolve_table(h);
        if (t == nullptr || t->hard_pending)
        {
            return err_message(om_err_not_found);
        }
        t->soft_removed = true;
        t->hard_pending = true;
        for (std::uint32_t eidx = 1; eidx <= entry_pool_.capacity_slots(); ++eidx)
        {
            sequence_entry* e = entry_pool_.raw(eidx);
            if (e != nullptr && e->owner_table == h.index && !e->hard_pending)
            {
                hard_remove_entry_internal(e);
            }
        }
        t->name[0] = '\0';
        t->head = nullptr;
        t->tail = nullptr;
        t->cursor_hint = nullptr;
        t->unfinished_entries = 0;
        tables_pool_.bump_generation(h.index);
        if (t->in_flight_total == 0)
        {
            tables_pool_.push_free(h.index);
        }
        return ok_message();
    }

    entry_create_result bind(table_handle table_h, task_handle task_h, std::uint32_t order, std::uint64_t rounds) noexcept
    {
        entry_create_result out{};
        sequence_table* t = resolve_active_table(table_h);
        task_slot* task = tasks_.resolve_active(task_h);
        if (t == nullptr || task == nullptr)
        {
            out.error_code = om_err_not_found.code;
            return out;
        }
        if (order != 0)
        {
            const std::uint32_t count = static_cast<std::uint32_t>(active_count(*t));
            if (order > count + 1)
            {
                out.error_code = om_err_out_of_range.code;
                return out;
            }
        }
        for (sequence_entry* cur = task->first_entry; cur != nullptr; cur = cur->next_for_task)
        {
            if (cur->owner_table == t->self_index && cur->in_table && !cur->soft_removed &&
                !cur->hard_pending && cur->target_task == task->self_index)
            {
                out.error_code = om_err_already_exists.code;
                return out;
            }
        }
        if (t->profile.max_pending != 0 && t->unfinished_entries >= t->profile.max_pending)
        {
            out.error_code = om_err_capacity_exceeded.code;
            return out;
        }
        std::uint32_t idx = 0;
        std::uint32_t gen = 0;
        sequence_entry* e = entry_pool_.acquire(idx, gen);
        if (e == nullptr)
        {
            out.error_code = om_err_out_of_memory.code;
            return out;
        }
        fill_entry(e, idx, t->self_index, task->self_index, rounds);
        if (task->is_range)
        {
            e->range_begin = task->range_begin;
            e->range_cursor = task->range_begin;
            e->range_end = task->range_end;
            e->grain = task->grain != 0 ? task->grain : 1;
        }
        link_entry(*t, e, order);
        attach_to_task_chain(e, task);
        out.entry = entry_handle{idx, gen};
        out.error_code = 0;
        return out;
    }

    operating_message restore_soft_entry(entry_handle soft_entry) noexcept
    {
        sequence_entry* e = resolve_entry(soft_entry);
        if (e == nullptr || !e->soft_removed || e->hard_pending || e->in_flight != 0)
        {
            return err_message(om_err_not_found);
        }
        sequence_table* t = tables_pool_.raw(e->owner_table);
        task_slot* task = tasks_.slot_by_index(e->target_task);
        if (t == nullptr || t->soft_removed || t->hard_pending || task == nullptr ||
            task->soft_removed || task->hard_pending)
        {
            return err_message(om_err_unsupported_operation);
        }
        if (e->rounds != 0 && e->executed >= e->rounds)
        {
            e->executed = 0;
            if (task->is_range)
            {
                e->range_cursor = e->range_begin;
                e->range_completed = 0;
            }
        }
        (void)entry_pool_.claim_soft_specific(soft_entry.index, soft_entry.generation);
        e->soft_removed = false;
        link_entry(*t, e, 0);
        attach_to_task_chain(e, task);
        return ok_message();
    }

    operating_message soft_remove_entry(entry_handle entry) noexcept
    {
        sequence_entry* e = resolve_entry(entry);
        if (e == nullptr || e->hard_pending)
        {
            return err_message(om_err_not_found);
        }
        soft_remove_entry_internal(e);
        return ok_message();
    }

    operating_message soft_remove_entry_by_pair(table_handle table_h, task_handle task_h) noexcept
    {
        sequence_table* t = resolve_active_table(table_h);
        task_slot* ts = tasks_.resolve(task_h);
        if (t == nullptr || ts == nullptr)
        {
            return err_message(om_err_not_found);
        }
        bool found = false;
        for (sequence_entry* e = ts->first_entry; e != nullptr; )
        {
            sequence_entry* next = e->next_for_task;
            if (!e->soft_removed && !e->hard_pending && e->in_table &&
                e->owner_table == t->self_index && e->target_task == task_h.index)
            {
                soft_remove_entry_internal(e);
                found = true;
            }
            e = next;
        }
        return found ? ok_message() : err_message(om_err_not_found);
    }

    operating_message hard_remove_entry(entry_handle entry) noexcept
    {
        sequence_entry* e = resolve_entry(entry);
        if (e == nullptr || e->hard_pending)
        {
            return err_message(om_err_not_found);
        }
        hard_remove_entry_internal(e);
        return ok_message();
    }

    operating_message overwrite_entry(entry_handle soft_entry, task_handle new_task_h,
                                      std::uint32_t order, std::uint64_t rounds) noexcept
    {

        sequence_entry* e = resolve_entry(soft_entry);
        if (e == nullptr || !e->soft_removed || e->hard_pending || e->in_flight != 0)
        {
            return err_message(om_err_busy);
        }
        task_slot* task = tasks_.resolve_active(new_task_h);
        if (task == nullptr)
        {
            return err_message(om_err_not_found);
        }
        sequence_table* t = tables_pool_.raw(e->owner_table);
        if (t == nullptr || t->soft_removed || t->hard_pending)
        {
            return err_message(om_err_not_found);
        }
        if (e->in_table)
        {
            unlink_from_table(*t, e);
        }
        detach_from_task_chain(e);
        (void)entry_pool_.claim_soft_specific(soft_entry.index, soft_entry.generation);
        const std::uint32_t self_idx = e->self_index;
        const std::uint32_t table_idx = t->self_index;
        e->reset_fields();
        entry_pool_.bump_generation(soft_entry.index);
        e->self_index = self_idx;
        e->owner_table = table_idx;
        e->target_task = task->self_index;
        e->rounds = rounds;
        if (task->is_range)
        {
            e->range_begin = task->range_begin;
            e->range_cursor = task->range_begin;
            e->range_end = task->range_end;
            e->grain = task->grain != 0 ? task->grain : 1;
        }
        link_entry(*t, e, order);
        attach_to_task_chain(e, task);
        return ok_message();
    }

    operating_message move_between_tables(table_handle from_h, table_handle to_h, task_handle task_h,
                                          std::uint32_t order) noexcept
    {
        sequence_table* from = resolve_table(from_h);
        sequence_table* to = resolve_active_table(to_h);
        task_slot* task = tasks_.resolve(task_h);
        if (from == nullptr || to == nullptr || task == nullptr)
        {
            return err_message(om_err_not_found);
        }
        sequence_entry* target_e = nullptr;
        for (sequence_entry* e = from->head; e != nullptr; e = e->next_in_table)
        {
            if (e->target_task == task->self_index && !e->soft_removed && !e->hard_pending)
            {
                target_e = e;
                break;
            }
        }
        if (target_e == nullptr)
        {
            return err_message(om_err_not_found);
        }
        return move_entry_internal(to, target_e, order);
    }

    operating_message move_entry(entry_handle entry_h, table_handle to_h, std::uint32_t order) noexcept
    {
        sequence_entry* e = resolve_entry(entry_h);
        sequence_table* to = resolve_active_table(to_h);
        if (e == nullptr || to == nullptr || e->soft_removed || e->hard_pending)
        {
            return err_message(om_err_not_found);
        }
        sequence_table* from = tables_pool_.raw(e->owner_table);
        if (from == to)
        {
            const std::uint32_t cur_n = static_cast<std::uint32_t>(active_count(*to));
            if (order != 0 && order > cur_n)
            {
                return err_message(om_err_out_of_range);
            }
            relink_position(*from, e, order);
            return ok_message();
        }
        return move_entry_internal(to, e, order);
    }

    operating_message reorder_entry(table_handle table_h, task_handle task_h, std::uint32_t new_order) noexcept
    {
        sequence_table* t = resolve_active_table(table_h);
        if (t == nullptr || task_h.index == 0 || tasks_.generation_of_task(task_h.index) != task_h.generation)
        {
            return err_message(om_err_not_found);
        }
        if (t->profile.mode != execution_mode::ordered)
        {
            return err_message(om_err_unsupported_operation);
        }
        if (new_order == 0 || new_order > active_count(*t))
        {
            return err_message(om_err_out_of_range);
        }
        const std::uint32_t cur_n = static_cast<std::uint32_t>(active_count(*t));
        if (new_order > cur_n)
        {
            return err_message(om_err_out_of_range);
        }
        task_slot* ts_for_order = tasks_.resolve(task_h);
        if (ts_for_order != nullptr)
        {
            for (sequence_entry* e = ts_for_order->first_entry; e != nullptr; e = e->next_for_task)
            {
                if (e->owner_table == t->self_index && e->in_table && !e->soft_removed && !e->hard_pending &&
                    e->target_task == task_h.index)
                {
                    relink_position(*t, e, new_order);
                    return ok_message();
                }
            }
        }
        return err_message(om_err_not_found);
    }

    std::uint32_t position_of(sequence_entry* e) const noexcept
    {
        if (e == nullptr)
        {
            return 0;
        }
        const sequence_table* t = tables_pool_.raw(e->owner_table);
        if (t == nullptr)
        {
            return 0;
        }
        std::uint32_t pos = 0;
        for (sequence_entry* cur = t->head; cur != nullptr; cur = cur->next_in_table)
        {
            ++pos;
            if (cur == e)
            {
                return pos;
            }
        }
        return 0;
    }

    std::size_t active_count(const sequence_table& t) const noexcept
    {
        std::size_t n = 0;
        for (const sequence_entry* cur = t.head; cur != nullptr; cur = cur->next_in_table)
        {
            if (!cur->soft_removed && !cur->hard_pending)
            {
                ++n;
            }
        }
        return n;
    }

    std::size_t active_table_count() const noexcept
    {
        std::size_t n = 0;
        for (std::uint32_t i = 1; i <= tables_pool_.capacity_slots(); ++i)
        {
            const sequence_table* t = tables_pool_.raw(i);
            if (t != nullptr && !t->soft_removed && !t->hard_pending)
            {
                ++n;
            }
        }
        return n;
    }

    std::size_t entry_capacity_count() const noexcept { return entry_pool_.capacity_slots(); }
    std::size_t entry_live_count() const noexcept { return entry_pool_.live_slots(); }

    // 调度器专用便捷原语（均在根锁内调用）
    void detach_active_entry_direct(sequence_entry* e) noexcept
    {
        soft_remove_entry_internal(e);
    }

    void relink_entry_direct(sequence_entry* e, std::uint32_t order) noexcept
    {
        if (e == nullptr || e->soft_removed || e->hard_pending)
        {
            return;
        }
        sequence_table* t = tables_pool_.raw(e->owner_table);
        if (t != nullptr)
        {
            relink_position(*t, e, order);
        }
    }

    void leave_entry_flight_on(sequence_entry* e, std::uint32_t flight_table_index) noexcept
    {
        if (e == nullptr)
        {
            return;
        }
        if (e->in_flight != 0)
        {
            --e->in_flight;
        }
        sequence_table* t_flight = tables_pool_.raw(flight_table_index != 0 ? flight_table_index : e->owner_table);
        if (t_flight != nullptr && t_flight->in_flight_total != 0)
        {
            --t_flight->in_flight_total;
        }
        sequence_table* t = tables_pool_.raw(e->owner_table);
        if (e->in_flight != 0)
        {
            return;
        }
        if (e->hard_pending)
        {
            finalize_hard_entry(e);
        }
        else if (e->soft_removed)
        {
            // 完成在途后归入覆盖池：确保已离链、脱离反向链（unfinished_entries 由 unlink_from_table 扣减）
            if (t != nullptr && e->in_table)
            {
                unlink_from_table(*t, e);
            }
            detach_from_task_chain(e);
            entry_pool_.push_soft_overwrite(e->self_index);
        }
        if (t != nullptr && t->hard_pending && t->in_flight_total == 0)
        {
            bool still_entries = false;
            for (std::uint32_t i = 1; i <= entry_pool_.capacity_slots(); ++i)
            {
                sequence_entry* se = entry_pool_.raw(i);
                if (se != nullptr && se->owner_table == t->self_index)
                {
                    still_entries = true;
                    break;
                }
            }
            if (!still_entries)
            {
                tables_pool_.push_free(t->self_index);
            }
        }
    }

    void leave_entry_flight(sequence_entry* e) noexcept
    {
        leave_entry_flight_on(e, 0);
    }

    void soft_finish_entry(sequence_entry* e) noexcept
    {
        soft_remove_entry_internal(e);
    }

private:
static execution_profile profile_from_cfg(const sequence_table_config& cfg) noexcept
    {
        execution_profile p{};
        p.mode = cfg.mode;
        p.strategy = cfg.strategy;
        p.frame_budget_ns = cfg.frame_budget_ns;
        p.max_pending = cfg.max_pending;
        p.parallel_limit = cfg.parallel_limit;
        p.parallel_units = cfg.parallel_units;
        return p;
    }

    using tables_pool_type = stable_slot_pool<sequence_table>;

    static void fill_entry(sequence_entry* e, std::uint32_t idx, std::uint32_t table_idx,
                           std::uint32_t task_idx, std::uint64_t rounds) noexcept
    {
        e->reset_fields();
        e->self_index = idx;
        e->owner_table = table_idx;
        e->target_task = task_idx;
        e->rounds = rounds;
        e->grain = 1;
    }

void link_entry(sequence_table& t, sequence_entry* e, std::uint32_t order) noexcept
    {
        if (e == nullptr)
        {
            return;
        }
        if (e->in_table)
        {
            sequence_table* prev_t = tables_pool_.raw(e->owner_table);
            if (prev_t != nullptr)
            {
                unlink_from_table(*prev_t, e);
            }
            else
            {
                e->in_table = false;
                e->prev_in_table = nullptr;
                e->next_in_table = nullptr;
            }
        }
        e->owner_table = t.self_index;
        e->in_table = true;
        e->prev_in_table = nullptr;
        e->next_in_table = nullptr;

        if (order == 0 || t.head == nullptr)
        {
            e->prev_in_table = t.tail;
            if (t.tail != nullptr)
            {
                t.tail->next_in_table = e;
            }
            else
            {
                t.head = e;
            }
            t.tail = e;
        }
        else
        {
            std::uint32_t pos = 1;
            sequence_entry* cur = t.head;
            sequence_entry* before = nullptr;
            while (cur != nullptr && pos < order)
            {
                before = cur;
                cur = cur->next_in_table;
                ++pos;
            }
            if (before == nullptr)
            {
                e->next_in_table = t.head;
                t.head->prev_in_table = e;
                t.head = e;
            }
            else
            {
                e->prev_in_table = before;
                e->next_in_table = before->next_in_table;
                if (before->next_in_table != nullptr)
                {
                    before->next_in_table->prev_in_table = e;
                }
                else
                {
                    t.tail = e;
                }
                before->next_in_table = e;
            }
        }
        if (t.cursor_hint == nullptr)
        {
            t.cursor_hint = t.head;
        }
        if (!e->counted_active && !e->soft_removed && !e->hard_pending)
        {
            e->counted_active = true;
            ++t.unfinished_entries;
        }
    }

void unlink_from_table(sequence_table& t, sequence_entry* e) noexcept
    {
        if (e == nullptr || !e->in_table)
        {
            return;
        }
        sequence_entry* prev = e->prev_in_table;
        sequence_entry* next = e->next_in_table;
        bool hint_hit = (t.cursor_hint == e);
        if (prev != nullptr)
        {
            prev->next_in_table = next;
        }
        else
        {
            t.head = next;
        }
        if (next != nullptr)
        {
            next->prev_in_table = prev;
        }
        else
        {
            t.tail = prev;
        }
        e->prev_in_table = nullptr;
        e->next_in_table = nullptr;
        e->in_table = false;
        if (hint_hit)
        {
            t.cursor_hint = next;
        }
        else if (t.cursor_hint != nullptr && !t.cursor_hint->in_table)
        {
            t.cursor_hint = t.head;
        }
        if (t.cursor_hint != nullptr && !t.cursor_hint->in_table)
        {
            t.cursor_hint = t.head;
        }
        if (e->counted_active)
        {
            e->counted_active = false;
            if (t.unfinished_entries != 0)
            {
                --t.unfinished_entries;
            }
        }
    }

    void relink_position(sequence_table& t, sequence_entry* e, std::uint32_t order) noexcept
    {
        const bool was_active = e->counted_active;
        unlink_from_table(t, e);
        link_entry(t, e, order);
        (void)was_active;
    }

    void attach_to_task_chain(sequence_entry* e, task_slot* task) noexcept
    {
        if (e == nullptr || e->in_task_chain || task == nullptr)
        {
            return;
        }
        e->in_task_chain = true;
        e->prev_for_task = task->last_entry;
        e->next_for_task = nullptr;
        if (task->last_entry != nullptr)
        {
            task->last_entry->next_for_task = e;
        }
        else
        {
            task->first_entry = e;
        }
        task->last_entry = e;
        ++task->active_entries;
    }

    void detach_from_task_chain(sequence_entry* e) noexcept
    {
        if (e == nullptr || !e->in_task_chain)
        {
            return;
        }
        task_slot* task = tasks_.slot_by_index(e->target_task);
        if (task != nullptr)
        {
            if (e->prev_for_task != nullptr)
            {
                e->prev_for_task->next_for_task = e->next_for_task;
            }
            else
            {
                task->first_entry = e->next_for_task;
            }
            if (e->next_for_task != nullptr)
            {
                e->next_for_task->prev_for_task = e->prev_for_task;
            }
            else
            {
                task->last_entry = e->prev_for_task;
            }
            if (task->active_entries != 0)
            {
                --task->active_entries;
            }
        }
        e->prev_for_task = nullptr;
        e->next_for_task = nullptr;
        e->in_task_chain = false;
    }

    void soft_remove_entry_internal(sequence_entry* e) noexcept
    {
        if (e == nullptr || e->hard_pending)
        {
            return;
        }
        sequence_table* t = tables_pool_.raw(e->owner_table);
        if (t != nullptr && e->in_table)
        {
            unlink_from_table(*t, e);
        }
        detach_from_task_chain(e);
        e->soft_removed = true;
        if (e->in_flight == 0)
        {
            entry_pool_.push_soft_overwrite(e->self_index);
        }
    }

    void hard_remove_entry_internal(sequence_entry* e) noexcept
    {
        if (e == nullptr || e->hard_pending)
        {
            return;
        }
        sequence_table* t = tables_pool_.raw(e->owner_table);
        if (t != nullptr && e->in_table)
        {
            unlink_from_table(*t, e);
        }
        e->soft_removed = true;
        e->hard_pending = true;
        detach_from_task_chain(e);
        entry_pool_.bump_generation(e->self_index);
        if (e->in_flight == 0)
        {
            finalize_hard_entry(e);
        }
    }

    void finalize_hard_entry(sequence_entry* e) noexcept
    {
        if (e == nullptr)
        {
            return;
        }
        sequence_table* t = tables_pool_.raw(e->owner_table);
        if (t != nullptr && e->in_table)
        {
            unlink_from_table(*t, e);
        }
        detach_from_task_chain(e);
        entry_pool_.push_free(e->self_index);
    }

    operating_message move_entry_internal(sequence_table* to, sequence_entry* e, std::uint32_t order) noexcept
    {

        if (to == nullptr || e == nullptr)
        {
            return err_message(om_err_not_found);
        }
        if (to->profile.max_pending != 0 && to->unfinished_entries >= to->profile.max_pending)
        {
            return err_message(om_err_capacity_exceeded);
        }
        const std::uint32_t to_n = static_cast<std::uint32_t>(active_count(*to));
        if (order != 0 && order > to_n + 1u)
        {
            return err_message(om_err_out_of_range);
        }
        sequence_table* from = tables_pool_.raw(e->owner_table);
        if (from == nullptr)
        {
            return err_message(om_err_not_found);
        }
        unlink_from_table(*from, e);
        e->owner_table = to->self_index;
        link_entry(*to, e, order);
        if (e->in_suspended)
        {
            // 保持 in_suspended 标志，仅把挂起计数归属从源表转移到目标表
            if (from->suspended_count != 0)
            {
                --from->suspended_count;
            }
            ++to->suspended_count;
        }
        return ok_message();
    }

private:


    task_store& tasks_;
    tables_pool_type tables_pool_;
    stable_slot_pool<sequence_entry> entry_pool_;
};
} // namespace detail
} // namespace thread
