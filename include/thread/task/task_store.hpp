#pragma once
// 任务表：持有任务实例槽位的创建、软删除、硬删除、覆盖与复活规则；不存任何顺序位置。

#include "task_slot.hpp"
#include "../catalog/function_catalog.hpp"
#include "../base/error_codes.hpp"
#include "../core/stable_slot_pool.hpp"

#include <new>

namespace thread
{
namespace detail
{
class task_store
{
    friend class lifecycle_reclaimer;

public:
    explicit task_store(function_catalog& funcs) noexcept : funcs_(funcs) {}
    task_store(const task_store&) = delete;
    task_store& operator=(const task_store&) = delete;

    ~task_store()
    {
        for (std::uint32_t i = 1; i <= pool_.capacity_slots(); ++i)
        {
            task_slot* s = pool_.raw(i);
            if (s == nullptr)
            {
                continue;
            }
            if (s->args != nullptr)
            {
                arg_header(s->args)->destroy(s->args);
                s->args = nullptr;
            }
#if LCF_THREAD_COROUTINE
            if (s->coro.handle)
            {
                s->coro.handle.destroy();
                s->coro.handle = {};
            }
#endif
        }

    }

    template <typename... BoundArgs>
    task_handle create(function_handle fn, std::tuple<std::decay_t<BoundArgs>...>&& bound_vals, bool is_range,
                       std::uint64_t range_b, std::uint64_t range_e) noexcept
    {
        function_slot* fslot = funcs_.resolve_active(fn);
        if (fslot == nullptr)
        {
            return task_handle{};
        }
        using tuple_t = std::tuple<std::decay_t<BoundArgs>...>;
        void* new_args = alloc_args_block<tuple_t>(std::move(bound_vals));
        if constexpr (sizeof...(BoundArgs) > 0)
        {
            if (new_args == nullptr)
            {
                return task_handle{};
            }
        }

        std::uint32_t idx = 0;
        std::uint32_t gen = 0;
        task_slot* slot = pool_.acquire(idx, gen);
        if (slot == nullptr)
        {
            if (new_args != nullptr)
            {
                arg_header(new_args)->destroy(new_args);
            }
            return task_handle{};
        }
        slot->self_index = idx;
        slot->generation = pool_.generation_of(idx);
        slot->allocated = true;
        slot->soft_removed = false;
        slot->hard_pending = false;
        slot->func_index = fn.index;
        slot->func_generation = fn.generation;
        slot->is_range = is_range;
        slot->args = new_args;
        slot->range_begin = range_b;
        slot->range_end = range_e;
        slot->grain = static_cast<std::uint32_t>(range_b < range_e && range_e - range_b > 0 ? (range_e - range_b) / 64 : 0);
        funcs_.add_task_ref(fn.index);
        return task_handle{idx, slot->generation};
    }

    template <typename... BoundArgs>
    task_handle overwrite_soft(task_handle soft_task, function_handle new_fn,
                                std::tuple<std::decay_t<BoundArgs>...>&& bound_vals, bool is_range,
                                std::uint64_t range_b = 0, std::uint64_t range_e = 0, std::uint32_t grain = 0) noexcept
    {
        task_slot* slot = resolve(soft_task);
        if (slot == nullptr || !slot->soft_removed || slot->hard_pending || slot->active_calls != 0)
        {
            return task_handle{};
        }
        function_slot* fslot = funcs_.resolve_active(new_fn);
        if (fslot == nullptr)
        {
            return task_handle{};
        }
        using tuple_t = std::tuple<std::decay_t<BoundArgs>...>;
        void* new_args = alloc_args_block<tuple_t>(std::move(bound_vals));
        if constexpr (sizeof...(BoundArgs) > 0)
        {
            if (new_args == nullptr)
            {
                return task_handle{};
            }
        }

        // 覆盖写入新值
        void* old_args = slot->args;
        if (slot->func_index != 0)
        {
            funcs_.release_task_ref(slot->func_index);
        }
        const std::uint32_t self_idx = slot->self_index;
        sequence_entry* saved_first = slot->first_entry;
        sequence_entry* saved_last = slot->last_entry;
        std::uint32_t saved_entries = slot->active_entries;
        slot->reset_fields();
        slot->self_index = self_idx;
        slot->first_entry = saved_first;
        slot->last_entry = saved_last;
        slot->active_entries = saved_entries;
        slot->range_begin = range_b;
        slot->range_end = range_e;
        slot->grain = grain;
        slot->generation = pool_.generation_of(soft_task.index);
        slot->allocated = true;
        slot->soft_removed = false;
        slot->func_index = new_fn.index;
        slot->func_generation = new_fn.generation;
        slot->is_range = is_range;
        slot->args = new_args;
        funcs_.add_task_ref(new_fn.index);
        // range 起止参数沿用任务预设，区间入口由调度层覆盖
        pool_.bump_generation(soft_task.index);
        slot->generation = pool_.generation_of(soft_task.index);
        if (old_args != nullptr)
        {
            arg_block_release(old_args);
        }
        return task_handle{soft_task.index, slot->generation};
    }

    task_slot* resolve(task_handle h) noexcept
    {
        if (!h.valid())
        {
            return nullptr;
        }
        return pool_.resolve(h.index, h.generation);
    }

    const task_slot* resolve(task_handle h) const noexcept
    {
        if (!h.valid())
        {
            return nullptr;
        }
        return pool_.resolve(h.index, h.generation);
    }

    std::size_t slot_capacity_count() const noexcept { return pool_.capacity_slots(); }
    std::size_t slot_used_count() const noexcept { return pool_.in_use_count(); }

    task_slot* resolve_active(task_handle h) noexcept
    {
        task_slot* s = resolve(h);
        if (s == nullptr || s->soft_removed || s->hard_pending)
        {
            return nullptr;
        }
        return s;
    }

    task_slot* slot_by_index(std::uint32_t idx) noexcept { return pool_.raw(idx); }
    const task_slot* slot_by_index(std::uint32_t idx) const noexcept { return pool_.raw(idx); }

    task_handle handle_of_index(std::uint32_t idx) const noexcept
    {
        if (idx == 0 || idx > pool_.capacity_slots())
        {
            return task_handle{};
        }
        const task_slot* s = pool_.raw(idx);
        if (s == nullptr)
        {
            return task_handle{};
        }
        return task_handle{idx, pool_.generation_of(idx)};
    }

    operating_message restore_soft(task_handle soft_task) noexcept
    {
        task_slot* slot = resolve(soft_task);
        if (slot == nullptr || !slot->soft_removed || slot->hard_pending)
        {
            return err_message(om_err_not_found);
        }
        slot->soft_removed = false;
        slot->cancel_state.cancelled.store(false, std::memory_order_release);
        return ok_message();
    }

    operating_message soft_remove(task_handle h) noexcept
    {
        task_slot* slot = resolve(h);
        if (slot == nullptr || slot->hard_pending)
        {
            return err_message(om_err_not_found);
        }
        if (!slot->soft_removed)
        {
            slot->soft_removed = true;
            slot->cancel_state.cancelled.store(true, std::memory_order_release);
        }
        return ok_message();
    }

    operating_message hard_remove(task_handle h) noexcept
    {
        task_slot* slot = resolve(h);
        if (slot == nullptr || slot->hard_pending)
        {
            return err_message(om_err_not_found);
        }
        slot->soft_removed = true;
        slot->hard_pending = true;
        slot->cancel_state.cancelled.store(true, std::memory_order_release);
        // generation 立即递增，旧句柄当场失效
        pool_.bump_generation(h.index);
        if (slot->active_calls == 0)
        {
            recycle_physical(h.index);
        }
        return ok_message();
    }

    void enter_call(std::uint32_t task_index) noexcept
    {
        task_slot* slot = pool_.raw(task_index);
        if (slot != nullptr)
        {
            ++slot->active_calls;
        }
    }

    void leave_call(std::uint32_t task_index) noexcept
    {
        task_slot* slot = pool_.raw(task_index);
        if (slot == nullptr || slot->active_calls == 0)
        {
            return;
        }
        --slot->active_calls;
        if (slot->active_calls == 0 && slot->hard_pending)
        {
            recycle_physical(task_index);
        }
    }

    std::size_t live_active_count() const noexcept
    {
        std::size_t n = 0;
        for (std::size_t i = 1; i <= pool_.capacity_slots(); ++i)
        {
            const task_slot* s = pool_.raw(static_cast<std::uint32_t>(i));
            if (s != nullptr && !s->soft_removed && !s->hard_pending)
            {
                ++n;
            }
        }
        return n;
    }

    std::size_t capacity_count() const noexcept
    {
        return pool_.capacity_slots();
    }

    std::uint32_t generation_of_task(std::uint32_t idx) const noexcept
    {
        return pool_.generation_of(idx);
    }

    // 把对象当前字段按指定模板函数配置写入（用于 create_task<func>(...)）
    template <auto func, typename... BoundArgs>
    task_handle create_for_func(std::tuple<std::decay_t<BoundArgs>...>&& bound_vals, bool is_range) noexcept
    {
        function_handle fn = funcs_.register_function<func>();
        if (!fn.valid())
        {
            return task_handle{};
        }
        return create(fn, std::move(bound_vals), is_range, 0, 0);
    }

private:
    template <typename Tuple, typename V>
    static void* alloc_args_block(V&& vals) noexcept
    {
        if constexpr (std::tuple_size_v<Tuple> == 0)
        {
            return nullptr;
        }
        else
        {
            auto* blk = static_cast<bound_arg_block<Tuple>*>(::operator new(sizeof(bound_arg_block<Tuple>), std::nothrow));
            if (blk == nullptr)
            {
                return nullptr;
            }
            new (blk) bound_arg_block<Tuple>{arg_block_header{}, std::forward<V>(vals)};
            blk->header.destroy = &bound_arg_block<Tuple>::destroy_self;
            return static_cast<void*>(blk);
        }
    }
public:
    bool recycle_hard_by_index(std::uint32_t idx) noexcept
    {
        task_slot* slot = pool_.raw(idx);
        if (slot == nullptr)
        {
            return true;
        }
        if (!slot->hard_pending || slot->active_calls != 0)
        {
            return false;
        }
        recycle_physical(idx);
        return true;
    }

private:
    void recycle_physical(std::uint32_t idx) noexcept
    {
        task_slot* slot = pool_.raw(idx);
        if (slot == nullptr)
        {
            return;
        }
        if (slot->args != nullptr)
        {
            arg_block_release(slot->args);
            slot->args = nullptr;
        }
#if LCF_THREAD_COROUTINE
        if (slot->coro.handle)
        {
            slot->coro.handle.destroy();
            slot->coro.handle = {};
        }
        slot->coro_started = false;
        slot->coro_running = false;
#endif
        if (slot->func_index != 0)
        {
            funcs_.release_task_ref(slot->func_index);
            slot->func_index = 0;
        }
        pool_.push_free(idx);
    }

private:
    function_catalog& funcs_;
    stable_slot_pool<task_slot> pool_;
};
} // namespace detail
} // namespace thread
