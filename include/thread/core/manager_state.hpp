#pragma once
// thread 模块内部实现：标签区域、任务记录查找、事件与改标签。

namespace thread
{
namespace detail
{
inline std::atomic<int>& tag_counter() noexcept
{
    static std::atomic<int> counter{1};
    return counter;
}

template <typename Tag>
inline int tag_id_of() noexcept
{
    static const int id = tag_counter().fetch_add(1, std::memory_order_relaxed);
    return id;
}

inline runtime_region* region_by_id(core& c, int tag_id, bool create) noexcept
{
    runtime_region* region = find_region(c, tag_id);
    if (region == nullptr && create)
    {
        region = ensure_region(c, tag_id);
    }
    return region;
}

template <typename Tag>
inline runtime_region* region_for_tag(core& c, bool create) noexcept
{
    const int id = tag_id_of<Tag>();
    runtime_region* region = find_region(c, id);
    if (region == nullptr)
    {
        if (!create)
        {
            return nullptr;
        }
        region = ensure_region(c, id, tag_mode<Tag>(), static_cast<std::uint32_t>(tag_capabilities<Tag>()),
                               tag_auto_merge<Tag>(), tag_max_pending<Tag>());
        if (region == nullptr)
        {
            return nullptr;
        }
        region->parallel_units = tag_parallel_units<Tag>();
        if constexpr (requires { typename tag_traits<Tag>::policy_type::strategy_type; } &&
                      !std::is_void_v<typename tag_traits<Tag>::policy_type::strategy_type>)
        {
            using strategy_type = typename tag_traits<Tag>::policy_type::strategy_type;
            if constexpr (!std::is_void_v<strategy_type>)
            {
                region->strategy = strategy_id_of<strategy_type>();
            }
        }
        if (region->strategy == 0 && tag_mode<Tag>() == execution_mode::random)
        {
            region->strategy = strategy_id_of<random_strategy>();
        }
        return region;
    }
    region->mode = tag_mode<Tag>();
    region->caps = static_cast<std::uint32_t>(tag_capabilities<Tag>());
    region->auto_merge = tag_auto_merge<Tag>();
    region->parallel_units = tag_parallel_units<Tag>();
    region->max_pending = tag_max_pending<Tag>();
    if (region->strategy == 0 && tag_mode<Tag>() == execution_mode::random)
    {
        region->strategy = strategy_id_of<random_strategy>();
    }
    return region;
}

inline bool contains_subscription(const thread_state* state, int tag_id) noexcept
{
    for (std::size_t i = 0; i < state->subscriptions.size(); ++i)
    {
        if (state->subscriptions[i] == tag_id)
        {
            return true;
        }
    }
    return false;
}

// 待迁移任务登记表：键集合快路径下仍要保留「迁入本标签的冲突」语义。
inline void retag_pending_add(core& c, task_record* task) noexcept
{
    for (std::size_t i = 0; i < c.retag_pending.size(); ++i)
    {
        if (c.retag_pending[i] == task)
        {
            return;
        }
    }
    (void)c.retag_pending.push_back(task);
}

inline void retag_pending_remove(core& c, task_record* task) noexcept
{
    for (std::size_t i = 0; i < c.retag_pending.size(); ++i)
    {
        if (c.retag_pending[i] == task)
        {
            c.retag_pending.erase_at(i);
            return;
        }
    }
}

inline task_record* find_task(runtime_region* region, function_id function, std::uint32_t instance) noexcept
{
    if (region == nullptr)
    {
        return nullptr;
    }
    if (region->key_tasks == region->task_entries)
    {
        task_record* hit = region_key_find(region, function, instance);
        return (hit != nullptr && hit->in_table && !hit->removed) ? hit : nullptr;
    }
    for (task_record* task = region_read_head(region); task != nullptr; task = task->next)
    {
        if (task->in_table && !task->removed && task->has_key(function, instance))
        {
            return task;
        }
    }
    return nullptr;
}

inline task_record* find_task_any(runtime_region* region, function_id function) noexcept
{
    if (region == nullptr)
    {
        return nullptr;
    }
    if (region->key_tasks == region->task_entries)
    {
        task_record* hit = region_key_find(region, function, 0);
        if (hit != nullptr && hit->in_table && !hit->removed)
        {
            return hit;
        }
    }
    task_record* fallback = nullptr;
    for (task_record* task = region_read_head(region); task != nullptr; task = task->next)
    {
        if (task->in_table && !task->removed && task->has_function(function))
        {
            if (task->instance == 0)
            {
                return task;
            }
            if (fallback == nullptr)
            {
                fallback = task;
            }
        }
    }
    return fallback;
}

inline task_record* find_task_by_id(core& c, task_id id) noexcept
{
    for (std::size_t i = 0; i < c.tasks.size(); ++i)
    {
        if (c.tasks[i] != nullptr && c.tasks[i]->id == id)
        {
            return c.tasks[i];
        }
    }
    return nullptr;
}

inline task_record* find_any_function(core& c, function_id function) noexcept
{
    task_record* fallback = nullptr;
    for (std::size_t i = 0; i < c.tasks.size(); ++i)
    {
        task_record* task = c.tasks[i];
        if (task == nullptr || !task->in_table || task->removed || !task->has_function(function))
        {
            continue;
        }
        if (task->instance == 0)
        {
            return task;
        }
        if (fallback == nullptr)
        {
            fallback = task;
        }
    }
    return fallback;
}

inline void emit_event(core& c, task_record* task, task_event event, std::uint32_t detail_value = 0) noexcept
{
    (void)c;
    runtime_region* region = task->region;
    if (region == nullptr || region->observer_fn == nullptr)
    {
        return;
    }
    task_event_record record;
    record.event = event;
    record.id = task->function;
    record.thread_index = current_thread != nullptr ? current_thread->thread_index : 0xFFFFFFFFu;
    record.timestamp_ns = timer::now_nanoseconds();
    record.detail = detail_value;
    region->observer_fn(region->observer_ctx, record);
}

inline void notify_successors(core& c, task_record* task) noexcept
{

    for (std::size_t i = 0; i < task->successors.size(); ++i)
    {
        task_record* successor = task->successors[i];
        if (successor == nullptr || successor->removed)
        {
            continue;
        }
        if (successor->waiting_predecessors > 0)
        {
            --successor->waiting_predecessors;
            if (successor->region != nullptr)
            {
                refresh_pending_contrib(successor->region, successor);
                if (successor->waiting_predecessors == 0)
                {
                    notify_region_work(c, successor->region);
                }
            }
        }
    }
}

inline void release_parent(task_record* task) noexcept
{
    if (task->parent_released)
    {
        return;
    }
    task->parent_released = true;
    task_record* parent = task->parent;
    if (parent != nullptr && parent->children_remaining > 0)
    {
        --parent->children_remaining;
    }
}

inline void destroy_coro_frame(task_record* task) noexcept
{
#if LCF_THREAD_COROUTINE
    if (task->coro_active.load(std::memory_order_acquire))
    {
        // 定时节点只允许由挂它的那条线程摘除, 否则会破坏别的线程的轮。
        if (task->coro.timer_owner.load(std::memory_order_acquire) ==
            static_cast<void*>(&timer_context()))
        {
            (void)timer_context().wheel.cancel(task->coro.timer_link);
            task->coro.timer_owner.store(nullptr, std::memory_order_release);
        }
        if (task->coro.handle)
        {
            task->coro.handle.destroy();
            task->coro.handle = std::coroutine_handle<>{};
        }
        task->coro_active.store(false, std::memory_order_release);
        task->coro_started.store(false, std::memory_order_release);
    }
#else
    (void)task;
#endif
}

inline bool region_has_key(core& c, runtime_region* region, function_id function, std::uint32_t instance,
                           const task_record* exclude) noexcept
{
    if (region == nullptr)
    {
        return false;
    }
    if (region->key_tasks == region->task_entries)
    {
        task_record* hit = region_key_find(region, function, instance);
        if (hit != nullptr && hit != exclude && hit->in_table && !hit->removed)
        {
            return true;
        }
        for (std::size_t i = 0; i < c.retag_pending.size(); ++i)
        {
            task_record* task = c.retag_pending[i];
            if (task == nullptr || task == exclude || !task->in_table || task->removed)
            {
                continue;
            }
            if (task->has_pending_retag && task->pending_tag_id == region->tag_id &&
                task->has_key(function, instance))
            {
                return true;
            }
        }
        return false;
    }
    for (std::size_t i = 0; i < c.tasks.size(); ++i)
    {
        task_record* task = c.tasks[i];
        if (task == nullptr || task == exclude || !task->in_table || task->removed)
        {
            continue;
        }
        if (task->region == region && task->has_key(function, instance))
        {
            return true;
        }
        if (task->has_pending_retag && task->pending_tag_id == region->tag_id &&
            task->has_key(function, instance))
        {
            return true;
        }
    }
    return false;
}

inline void apply_retag(core& c, task_record* task) noexcept;
inline void complete_execution(core& c, task_record* task, bool cancelled_run) noexcept;

inline std::uint32_t current_owner_index() noexcept
{
    return current_thread != nullptr ? current_thread->thread_index : 0xFFFFFFFEu;
}

inline bool subscription_capability(runtime_region* region, tag_capability bit) noexcept
{
    return region != nullptr && (region->caps & static_cast<std::uint32_t>(bit)) != 0u;
}

inline bool task_available(const task_config& config, std::uint64_t executed) noexcept
{
    if (config.execution_count == 0)
    {
        return true;
    }
    return executed < config.execution_count;
}

inline void remove_task_locked(core& c, runtime_region* region, task_record* task) noexcept;

inline bool retag_conflict(core& c, runtime_region* target, const task_record* task) noexcept
{
    for (std::size_t i = 0; i < task->members.size(); ++i)
    {
        if (region_has_key(c, target, task->members[i].function, task->instance, task))
        {
            return true;
        }
    }
    return false;
}

inline void apply_retag(core& c, task_record* task) noexcept
{
    if (!task->has_pending_retag)
    {
        return;
    }
    runtime_region* target = find_region(c, task->pending_tag_id);
    runtime_region* old = task->region;
    const std::uint32_t order = task->pending_order;
    const bool was_in = task->in_table && !task->removed;
    if (target == nullptr || task->removed)
    {
        task->has_pending_retag = false;
        retag_pending_remove(c, task);
        task->pending_tag_id = 0;
        task->pending_order = 0;
        return;
    }
    if (was_in)
    {
        unlink_task(old, task);
    }
    task->region = target;
    task->tag_id = target->tag_id;
    if (was_in)
    {
        if (target->mode == execution_mode::ordered && order != 0)
        {
            std::uint32_t pos = order;
            if (pos > static_cast<std::uint32_t>(target->task_entries) + 1u)
            {
                pos = static_cast<std::uint32_t>(target->task_entries) + 1u;
            }
            link_at(target, task, pos);
        }
        else
        {
            link_tail(target, task);
        }
    }
#if LCF_THREAD_COROUTINE
    task->coro.region.store(target, std::memory_order_release);
#endif
    emit_event(c, task, task_event::retagged, static_cast<std::uint32_t>(target->tag_id));
    task->has_pending_retag = false;
    retag_pending_remove(c, task);
    task->pending_tag_id = 0;
    task->pending_order = 0;
    task->last_round = 0;
    // 只唤醒源与目标标签的等待者，不打扰无关标签。
    notify_region_work(c, target);
    if (old != nullptr && old != target)
    {
        notify_region_work(c, old);
    }
}

inline bool request_retag_locked(core& c, task_record* task, runtime_region* target, std::uint32_t order) noexcept
{
    runtime_region* old = task->region;
    if (old == nullptr || target == nullptr)
    {
        return false;
    }
    if (old == target)
    {
        if (target->mode == execution_mode::random)
        {
            return false;
        }
        if (order != 0 && order > static_cast<std::uint32_t>(target->task_entries))
        {
            return false;
        }
        if (task->running_count > 0)
        {
            task->pending_tag_id = target->tag_id;
            task->pending_order = order;
            task->has_pending_retag = true;
            // 同标签重排本就在键索引内，无需占跨标签冲突登记表。
            retag_pending_remove(c, task);
        }
        else
        {
            if (task->in_table && !task->removed)
            {
                unlink_task(target, task);
                if (order != 0)
                {
                    std::uint32_t pos = order;
                    if (pos > static_cast<std::uint32_t>(target->task_entries) + 1u)
                    {
                        pos = static_cast<std::uint32_t>(target->task_entries) + 1u;
                    }
                    link_at(target, task, pos);
                }
                else
                {
                    link_tail(target, task);
                }
            }
            task->last_round = 0;
        }
        // 改序 + 轮次复位让任务重新可领取, 只唤醒目标标签。
        notify_region_work(c, target);
        return true;
    }
    if (retag_conflict(c, target, task))
    {
        return false;
    }
    if (target->mode == execution_mode::ordered && order != 0 &&
        order > static_cast<std::uint32_t>(target->task_entries) + 1u)
    {
        return false;
    }
#if LCF_THREAD_COROUTINE
    if (task->coro_task && target->threads > 0 && target->coro_threads == 0)
    {
        return false;
    }
#endif
    task->pending_tag_id = target->tag_id;
    task->pending_order = order;
    task->has_pending_retag = true;
    retag_pending_add(c, task);
    if (task->running_count == 0)
    {
        apply_retag(c, task);
    }
    return true;
}

// 统一改标签落账与错误码转换；调用方需已持有 c.mutex。
inline operating_message retag_execute_locked(core& c, task_record* task, runtime_region* target,
                                              std::uint32_t order) noexcept
{
    if (task == nullptr || target == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    if (request_retag_locked(c, task, target, order))
    {
        return operating_message{};
    }
    if (task->region != target && retag_conflict(c, target, task))
    {
        return make_om(om_err_already_exists.code);
    }
    if (target->mode == execution_mode::ordered && order != 0 &&
        order > (target == task->region ? static_cast<std::uint32_t>(target->task_entries)
                                        : static_cast<std::uint32_t>(target->task_entries) + 1u))
    {
        return make_om(om_err_out_of_range.code);
    }
    return make_om(om_err_unsupported_operation.code);
}

} // namespace detail
} // namespace thread
