#pragma once
// thread 模块内部实现：任务完成、提取认领、执行与收尾。

namespace thread
{
namespace detail
{
inline void detach_task(core& c, task_record* task) noexcept
{
    if (task->in_table && task->region != nullptr)
    {
        unlink_task(task->region, task);
        task->in_table = false;
    }
    if (task->removed)
    {
        return;
    }
    task->removed = true;
    retag_pending_remove(c, task);
    if (!task->reclaim_queued)
    {
        task->reclaim_queued = true;
        if (!c.reclaim_queue.push_back(task))
        {
            task->reclaim_queued = false;
            ++c.reclaim_pending;
        }
    }
    emit_event(c, task, task_event::removed);
    if (!task->edges_released)
    {
        task->edges_released = true;
        notify_successors(c, task);
    }
    release_parent(task);
    if (task->region != nullptr)
    {
        notify_region_work(c, task->region);
    }
}

inline void remove_task_locked(core& c, runtime_region* region, task_record* task) noexcept
{
    (void)region;
    if (task == nullptr || !task->in_table || task->removed)
    {
        return;
    }
    detach_task(c, task);
}

inline void complete_execution(core& c, task_record* task, bool cancelled_run) noexcept
{
    runtime_region* region = task->region;
    if (task->running_count > 0)
    {
        --task->running_count;
    }
    task->running = false;
    task->executed += 1;
    task->waiting_predecessors = task->config.after_count;
    task->edges_released = false;
    const bool remove = task->removed || !task_available(task->config, task->executed);
    if (region != nullptr && task->in_table)
    {
        if (remove)
        {
            detach_task(c, task);
        }
        else
        {
            task->last_round = 0;
            if (task->config.period_ns > 0)
            {
                task->ready_at_ns = now_ns() + task->config.period_ns;
            }
            else
            {
                task->ready_at_ns = 0;
            }
            notify_successors(c, task);
            task->edges_released = true;
        }
    }
    release_parent(task);
    if (task->has_pending_retag)
    {
        apply_retag(c, task);
    }
    if (region != nullptr)
    {
        region->completed += 1;
    }
    if (region != nullptr)
    {
        refresh_pending_contrib(region, task);
        sync_active_table(region);
    }
    emit_event(c, task, cancelled_run ? task_event::cancelled : task_event::finished, 0);
    if (region != nullptr)
    {
        notify_region_work(c, region);
    }
}

inline void complete_range(core& c, task_record* task) noexcept
{
    runtime_region* region = task->region;
    task->executed += 1;
    task->waiting_predecessors = task->config.after_count;
    task->edges_released = false;
    const bool remove = task->removed || !task_available(task->config, task->executed);
    if (region != nullptr && task->in_table)
    {
        if (remove)
        {
            detach_task(c, task);
        }
        else
        {
            task->next_chunk = 0;
            task->chunk_done = 0;
            task->last_round = 0;
            task->ready_at_ns = task->config.period_ns > 0 ? now_ns() + task->config.period_ns : 0;
            notify_successors(c, task);
            task->edges_released = true;
        }
    }
    release_parent(task);
    if (task->has_pending_retag)
    {
        apply_retag(c, task);
    }
    if (region != nullptr)
    {
        region->completed += 1;
    }
    if (region != nullptr)
    {
        refresh_pending_contrib(region, task);
        sync_active_table(region);
    }
    emit_event(c, task, task_event::finished, 0);
    if (region != nullptr)
    {
        notify_region_work(c, region);
    }
}

// 归还已移除任务的槽位：只回收没有任何引用者的记录。
// 调用方必须持有 c.mutex（安全点 / run 收尾 / shutdown join 之后）。
inline void reclaim_removed_tasks(core& c) noexcept
{
    if (c.reclaim_queue.size() == 0 && c.reclaim_pending == 0)
    {
        return;
    }
    std::lock_guard<std::recursive_mutex> lock(c.mutex);
    if (c.reclaim_pending != 0)
    {
        // 队列写入失败的兜底：全量补齐一次。
        for (std::size_t i = 0; i < c.tasks.size(); ++i)
        {
            task_record* task = c.tasks[i];
            if (task != nullptr && task->removed && !task->in_table && !task->reclaim_queued)
            {
                task->reclaim_queued = true;
                if (!c.reclaim_queue.push_back(task))
                {
                    task->reclaim_queued = false;
                }
            }
        }
        c.reclaim_pending = 0;
    }
    std::size_t keep = 0;
    bool released = false;
    for (std::size_t i = 0; i < c.reclaim_queue.size(); ++i)
    {
        task_record* task = c.reclaim_queue[i];
        bool reclaim = task != nullptr && !task->in_table && task_reclaimable(task);
#if LCF_THREAD_COROUTINE
        if (reclaim && (task->coro_active.load(std::memory_order_acquire) || task->coro.handle ||
                        task->coro.timer_owner.load(std::memory_order_acquire) != nullptr))
        {
            // 挂起帧或仍挂在某个时间轮上的定时节点, 等 finalize 销毁后再回收。
            reclaim = false;
        }
#endif
        if (!reclaim)
        {
            c.reclaim_queue[keep++] = task;
            continue;
        }
        if (task->region != nullptr && task->region->planned_snapshot != nullptr)
        {
            planned_invalidate(task->region);
        }
        runtime_region* owner = task->key_region;
        if (owner != nullptr && owner->cursor_task == task)
        {
            owner->cursor_task = nullptr;
            owner->cursor = -1;
        }
        region_key_unindex(owner, task);
        retag_pending_remove(c, task);
        if (c.successor_links != 0)
        {
            scrub_task_references(c, task);
        }
        c.tasks.release(task);
        released = true;
    }
    c.reclaim_queue.resize(keep);
    if (released)
    {
        for (std::size_t i = 0; i < c.regions.size(); ++i)
        {
            sync_active_table(c.regions[i]);
        }
    }
}

struct claim
{
    task_record* task = nullptr;
    task_record* chain[64]{};
    std::size_t chain_count = 0;
    bool is_chunk = false;
    // 整段区间一次认领（ordered / 策略路径），收尾时一次计完所有块。
    bool whole_range = false;
    bool resume_coro = false;
    bool ordered = false;
    // 锁内快照: 链成员能否并行执行。
    bool parallel_ok = false;
    std::uint64_t chunk_begin = 0;
    std::uint64_t chunk_end = 0;
};

inline bool task_base_ready(core& c, task_record* task, std::uint64_t now) noexcept
{
    (void)c;
    if (task == nullptr || !task->in_table || task->removed)
    {
        return false;
    }
    if (!task_available(task->config, task->executed))
    {
        return false;
    }
    if (task->waiting_predecessors > 0)
    {
        return false;
    }
    if (task->ready_at_ns > now)
    {
        return false;
    }
    return true;
}

inline bool task_mergeable(const task_record* task) noexcept
{
    if (task->config.execution_count != 0 || !task->config.long_running)
    {
        return false;
    }
    if (task->config.after_count != 0 || task->config.period_ns != 0)
    {
        return false;
    }
    if (task->has_pending_retag || task->is_range || task->is_sliced)
    {
        return false;
    }
#if LCF_THREAD_COROUTINE
    if (task->coro_task)
    {
        return false;
    }
#endif
    return task->members.size() == 1;
}

// 区域内是否仍有在飞执行（含被移出表但仍在跑的任务）。
inline bool region_ordered_owner_active(core& c, runtime_region* region) noexcept
{
    for (task_record* task = region_read_head(region); task != nullptr; task = task->next)
    {
        if (task->running || task->running_count > 0)
        {
            return true;
        }
#if LCF_THREAD_COROUTINE
        if (task->coro_active.load(std::memory_order_acquire))
        {
            return true;
        }
#endif
    }
    if (c.reclaim_queue.size() == 0 && c.reclaim_pending == 0)
    {
        return false;
    }
    for (std::size_t i = 0; i < c.tasks.size(); ++i)
    {
        const task_record* task = c.tasks[i];
        if (task != nullptr && task->removed && (task->running || task->running_count > 0))
        {
            return true;
        }
    }
    return false;
}

inline claim claim_ordered(core& c, runtime_region* region, bool allow_merge) noexcept
{
    claim out;
    if (region->ordered_running > 0)
    {
        // 认领标志残留兜底: 区域内没有任何在飞执行时它只能是残留, 否则后续 claim 永久等待。
        if (region_ordered_owner_active(c, region))
        {
            return out;
        }
        region->ordered_running = 0;
        notify_all(c);
    }
    const std::uint64_t now = now_ns();
    task_record* task = region_read_head(region);
    std::uint32_t index = 0;
    task_record* first_pass = nullptr;
    std::uint32_t first_pass_index = 0;
    if (region->cursor >= 0)
    {
        // 从游标位置本身开始扫（而不是它的后继）：长效任务执行后仍留在原表位，
        // 表长为 1 时后继为空，若不扫游标处的任务就永远不会触发回绕重扫。
        index = static_cast<std::uint32_t>(region->cursor);
        task = (region->cursor_task != nullptr && region->cursor_task->in_table) ? region->cursor_task
                                                                               : region->at_index(region->cursor);
    }
    bool blocked_by_round = false;
    while (task != nullptr)
    {
        if (task_base_ready(c, task, now) && !task->running &&
#if LCF_THREAD_COROUTINE
            !task->coro_active.load(std::memory_order_acquire) &&
#endif
            true)
        {
            if (task->last_round == region->round)
            {
                // 本轮已执行过的长效任务：游标走到表尾后要推进轮次才能再次提取。
                blocked_by_round = true;
            }
            else
            {
                bool eligible = true;
                if (task->config.after_count > 0 && task->waiting_predecessors > 0)
                {
                    eligible = false;
                }
                if (eligible)
                {
                    // 记录首个就绪任务：它可能位于游标之前（长效任务执行后仍在原表位），
                    // 扫描到表尾都没有可取项时要回绕重扫，否则 run_one 第二次永远取不到。
                    if (first_pass == nullptr)
                    {
                        first_pass = task;
                        first_pass_index = index;
                    }
                    if (region->cursor < 0 || index > static_cast<std::uint32_t>(region->cursor))
                    {
                        if (task->is_range)
                        {
                            task->last_round = region->round;
                            region->cursor = static_cast<std::int64_t>(index);
                            region->cursor_task = task;
                            out.task = task;
                            out.is_chunk = true;
                            out.whole_range = true;
                            out.ordered = true;
                            out.chunk_begin = task->range.begin;
                            out.chunk_end = task->range.end;
                            task->next_chunk = task->chunk_count;
                            task->running_count += 1;
                            refresh_pending_contrib(region, task);
                            region->ordered_running = 1;
                            return out;
                        }
                        task->last_round = region->round;
                        task->running = true;
                        task->running_count += 1;
                        refresh_pending_contrib(region, task);
                        region->cursor = static_cast<std::int64_t>(index);
                        region->cursor_task = task;
                        out.task = task;
                        region->ordered_running = 1;
                        out.ordered = true;
                        if (allow_merge && region->auto_merge && task_mergeable(task))
                        {
                            std::uint32_t chain_index = index;
                            out.chain[out.chain_count++] = task;
                            task_record* next = task->next;
                            while (next != nullptr && out.chain_count < 64 && task_mergeable(next) &&
                                   task_base_ready(c, next, now) && next->last_round != region->round &&
                                   !next->running && !next->is_range)
                            {
                                next->last_round = region->round;
                                next->running = true;
                                next->running_count += 1;
                                refresh_pending_contrib(region, next);
                                out.chain[out.chain_count++] = next;
                                ++chain_index;
                                region->cursor = static_cast<std::int64_t>(chain_index);
                                region->cursor_task = next;
                                next = next->next;
                            }
                            return out;
                        }
                        out.chain[0] = task;
                        out.chain_count = 1;
                        return out;
                    }
                }
            }
        }
        task = task->next;
        ++index;
    }
    if (first_pass != nullptr || blocked_by_round)
    {
        // 表尾之后仍有被游标或轮次挡住的就绪任务：推进轮次并从头重扫。
        region->round += 1;
        region->cursor = -1;
        region->cursor_task = nullptr;
        region->ordered_running = 0;
        return claim_ordered(c, region, allow_merge);
    }
    (void)first_pass_index;
    return out;
}

inline bool resume_coro_ready(core& c, runtime_region* region, task_record* task, std::uint64_t now) noexcept
{
    (void)c;
    (void)region;
#if LCF_THREAD_COROUTINE
    if (!task->coro_active.load(std::memory_order_acquire) || task->removed)
    {
        return false;
    }
    if (task->coro.worker_owner.load(std::memory_order_acquire) != current_owner_index())
    {
        return false;
    }
    if (task->coro.notified.load(std::memory_order_acquire))
    {
        return true;
    }
    const coro_check_fn coro_check = task->coro.check.load(std::memory_order_acquire);
    if (coro_check != nullptr &&
        coro_check(task->coro.check_state.load(std::memory_order_acquire), &task->coro))
    {
        return true;
    }
    const std::uint64_t coro_deadline = task->coro.deadline_ns.load(std::memory_order_acquire);
    if (coro_deadline != 0 && now >= coro_deadline)
    {
        return true;
    }
#else
    (void)task;
    (void)now;
#endif
    return false;
}

inline claim claim_random(core& c, runtime_region* region) noexcept
{
    claim out;
    const std::uint64_t now = now_ns();
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        task_record* best = nullptr;
        for (task_record* task = region_read_head(region); task != nullptr; task = task->next)
        {
            if (!task_base_ready(c, task, now) || task->last_round == region->round)
            {
                continue;
            }
            if (task->is_range)
            {
                continue;
            }
#if LCF_THREAD_COROUTINE
            if (task->coro_active.load(std::memory_order_acquire))
            {
                continue;
            }
#endif
            if (task->running)
            {
                continue;
            }
            if (best == nullptr || task->cost_ewma > best->cost_ewma)
            {
                best = task;
            }
        }
        if (best != nullptr)
        {
            best->last_round = region->round;
            best->running = true;
            best->running_count += 1;
            refresh_pending_contrib(region, best);
            out.task = best;
            out.chain[0] = best;
            out.chain_count = 1;
            return out;
        }
        bool has_any = false;
        for (task_record* task = region_read_head(region); task != nullptr; task = task->next)
        {
            if (task_base_ready(c, task, now) && !task->is_range)
            {
                has_any = true;
                break;
            }
        }
        if (!has_any)
        {
            return out;
        }
        region->round += 1;
    }
    return out;
}

inline claim claim_range_chunk(core& c, runtime_region* region) noexcept
{
    claim out;
    if (region == nullptr || region->range_count == 0)
    {
        return out;
    }
    const std::uint64_t now = now_ns();
    for (task_record* task = region_read_head(region); task != nullptr; task = task->next)
    {
        if (!task->is_range || !task_base_ready(c, task, now))
        {
            continue;
        }
        if (task->cancelled.load(std::memory_order_acquire))
        {
            continue;
        }
        if (task->next_chunk >= task->chunk_count)
        {
            continue;
        }
        if (task->has_pending_retag || task->waiting_predecessors > 0)
        {
            continue;
        }
        const std::uint64_t chunk = task->next_chunk;
        task->next_chunk += 1;
        task->last_round = region->round;
        task->running_count += 1;
        refresh_pending_contrib(region, task);
        out.task = task;
        out.is_chunk = true;
        out.chunk_begin = task->range.begin + chunk * task->chunk_size;
        const std::uint64_t end = out.chunk_begin + task->chunk_size;
        out.chunk_end = end < task->range.end ? end : task->range.end;
        return out;
    }
    return out;
}

inline bool region_has_work(core& c, runtime_region* region, std::uint64_t now) noexcept
{
    const table_block* active = region->active.load(std::memory_order_acquire);
    for (task_record* task = active != nullptr ? active->head : region->head; task != nullptr; task = task->next)
    {
        if (task->is_range)
        {
            if (task_base_ready(c, task, now) && task->next_chunk < task->chunk_count)
            {
                return true;
            }
            continue;
        }
        if (task_base_ready(c, task, now) &&
#if LCF_THREAD_COROUTINE
            !task->coro_active.load(std::memory_order_acquire) &&
#endif
            !task->running)
        {
            return true;
        }
    }
    return false;
}

inline bool region_has_suspended_work(core& c, runtime_region* region, std::uint64_t now) noexcept
{
    (void)c;
    const table_block* active = region->active.load(std::memory_order_acquire);
    for (task_record* task = active != nullptr ? active->head : region->head; task != nullptr; task = task->next)
    {
#if LCF_THREAD_COROUTINE
        if (task->coro_active.load(std::memory_order_acquire))
        {
            return true;
        }
        if (resume_coro_ready(c, region, task, now))
        {
            return true;
        }
#endif
        if (task->running_count > 0 || task->running)
        {
            return true;
        }
    }
    return false;
}

inline claim claim_resume_coro(core& c, runtime_region* region, std::uint64_t now) noexcept
{
    claim out;
    for (task_record* task = region_read_head(region); task != nullptr; task = task->next)
    {
        if (resume_coro_ready(c, region, task, now))
        {
            task->coro.notified.store(false, std::memory_order_release);
#if LCF_THREAD_COROUTINE
            if (task->coro.timer_owner.load(std::memory_order_acquire) ==
                static_cast<void*>(&timer_context()))
            {
                (void)timer_context().wheel.cancel(task->coro.timer_link);
                task->coro.timer_owner.store(nullptr, std::memory_order_release);
            }
#endif
            task->coro.deadline_ns.store(0, std::memory_order_release);
            task->running = true;
            task->running_count += 1;
            refresh_pending_contrib(region, task);
            out.task = task;
            out.resume_coro = true;
            out.chain[0] = task;
            out.chain_count = 1;
            return out;
        }
    }
    return out;
}

inline bool responsible_thread(const runtime_region* region, const thread_state* state) noexcept
{
    if (state == nullptr)
    {
        return false;
    }
    for (std::size_t i = 0; i < state->subscriptions.size(); ++i)
    {
        if (state->subscriptions[i] == region->tag_id)
        {
            return true;
        }
    }
    return false;
}

inline bool all_epochs_reached(const core& c, const runtime_region* region, std::uint64_t retire_version) noexcept
{
    for (std::size_t i = 0; i < c.threads.size(); ++i)
    {
        const thread_entry* entry = c.threads[i];
        if (entry == nullptr)
        {
            continue;
        }
        const thread_state* state = entry->thread.state_ptr();
        if (!responsible_thread(region, state))
        {
            continue;
        }
        if (state->thread_index < region->epoch_capacity)
        {
            const std::uint64_t epoch =
                region->epochs[state->thread_index].active_version.load(std::memory_order_acquire);
            if (epoch != ~std::uint64_t{0} && epoch < retire_version)
            {
                return false;
            }
            continue;
        }
        if (state->epoch < retire_version)
        {
            return false;
        }
    }
    if (region->driver_slot.driver_active.load(std::memory_order_acquire) != 0 &&
        region->driver_slot.active_version.load(std::memory_order_acquire) < retire_version)
    {
        return false;
    }
    return true;
}

inline bool all_epochs_reached(const core& c, const runtime_region* region) noexcept
{
    return region != nullptr && all_epochs_reached(c, region, region->retire_version);
}

inline void write_epoch_slot(runtime_region* region, thread_state* state) noexcept
{
    if (region == nullptr)
    {
        return;
    }
    const std::uint64_t version = region->version.load(std::memory_order_acquire);
    if (state != nullptr)
    {
        if (state->thread_index < region->epoch_capacity)
        {
            region->epochs[state->thread_index].active_version.store(version, std::memory_order_release);
        }
        // 超出 epoch 容量时 all_epochs_reached 只看 state->epoch, 必须同步推进。
        state->epoch = version;
    }
    else
    {
        region->driver_slot.active_version.store(version, std::memory_order_release);
    }
}

inline void try_reclaim_retired(core& c, runtime_region* region) noexcept
{
    if (region == nullptr)
    {
        return;
    }
    block_retire** link = &region->retired;
    while (*link != nullptr)
    {
        block_retire* node = *link;
        if (!all_epochs_reached(c, region, node->retire_version))
        {
            link = &node->next;
            continue;
        }
        *link = node->next;
        release_block(region, static_cast<table_block*>(node->block));
        heap_release_object(node);
    }
}

inline void push_retired_block(runtime_region* region, void* block) noexcept
{
    if (region == nullptr || block == nullptr)
    {
        return;
    }
    block_retire* node = heap_allocate_object<block_retire>(block, region->version.load(std::memory_order_acquire), region->retired);
    if (node != nullptr)
    {
        region->retired = node;
    }
}

inline claim claim_via_strategy(core& c, runtime_region* region, thread_state* state) noexcept
{
    claim out;
    strategy_entry entry{};
    if (!strategy_lookup(region->strategy, entry) || entry.next == nullptr || entry.make_plan == nullptr)
    {
        return out;
    }
    const std::uint64_t version = region->version.load(std::memory_order_acquire);

    struct plan_slot
    {
        const runtime_region* region = nullptr;
        strategy_id strategy = 0;
        std::uint64_t version = 0;
        extraction_plan plan{};
        bool has_plan = false;
    };
    thread_local plan_slot plan_slots[16]{};
    thread_local std::size_t next_plan_slot = 0;
    plan_slot* slot = nullptr;
    for (std::size_t i = 0; i < 16; ++i)
    {
        if (plan_slots[i].region == region && plan_slots[i].strategy == region->strategy &&
            plan_slots[i].version == version)
        {
            slot = &plan_slots[i];
            break;
        }
    }
    if (slot == nullptr)
    {
        for (std::size_t i = 0; i < 16; ++i)
        {
            if (plan_slots[i].region == nullptr)
            {
                slot = &plan_slots[i];
                break;
            }
        }
        if (slot == nullptr)
        {
            slot = &plan_slots[next_plan_slot++ % 16];
        }
        slot->region = region;
        slot->strategy = region->strategy;
        slot->version = version;
        slot->plan = extraction_plan{};
        slot->has_plan = false;
    }
    const bool planned = region->strategy == strategy_id_of_impl<random_planned_strategy>();
    if (planned &&
        (region->planned_snapshot == nullptr ||
         ((++region->planned_probe_count & 255u) == 0u && planned_should_rebuild(c, region))))
    {
        planned_rebuild(c, region);
    }
    const std::uint32_t thread_index = state == nullptr ? 0 : state->thread_index;
    // 计划必须在本临界区内现算: 复用缓存计划时中间任务可能已被别的线程认领,
    // 链成员不再连续, 会把别人的在飞任务重复执行。
    (void)entry.make_plan(region_view(&c, region), thread_index, slot->plan);
    slot->has_plan = true;
    extraction_unit unit{};
    bool got = entry.next(region_view(&c, region), slot->plan, unit);
    if (!got)
    {
        if (planned)
        {
            planned_rebuild(c, region);
        }
        (void)entry.make_plan(region_view(&c, region), thread_index, slot->plan);
        got = entry.next(region_view(&c, region), slot->plan, unit);
    }
    if (!got || unit.first == nullptr)
    {
        return out;
    }
    if (state != nullptr)
    {
        state->epoch = version;
    }
        out.task = unit.first;
        out.chain[0] = unit.first;
        out.chain_count = 1;
    if (out.task->is_range)
    {
        out.is_chunk = true;
        out.whole_range = true;
        out.chunk_begin = out.task->range.begin;
        out.chunk_end = out.task->range.end;
        out.task->next_chunk = out.task->chunk_count;
        refresh_pending_contrib(region, out.task);
        // next() 内部已经 try_claim 过, running_count 不能再加一次, 否则收尾只减一次永远归不了零。
        region->ordered_running = 1;
        out.ordered = true;
        return out;
    }
    task_record* next = unit.first->next;
    while (out.chain_count < 64 && out.chain_count < unit.count && next != nullptr)
    {
        out.chain[out.chain_count++] = next;
        next = next->next;
    }
    if (region->mode == execution_mode::ordered)
    {
        region->ordered_running = 1;
        out.ordered = true;
    }
    return out;
}

inline claim claim_one(core& c, runtime_region* region, thread_state* state, bool ordered_owner) noexcept
{
    (void)state;
    const std::uint64_t now = now_ns();
    if (region->has_coro_tasks && (region->mode != execution_mode::ordered || region->ordered_running == 0))
    {
        claim awake = claim_resume_coro(c, region, now);
        if (awake.task != nullptr)
        {
            if (region->mode == execution_mode::ordered)
            {
                region->ordered_running = 1;
                awake.ordered = true;
            }
            return awake;
        }
    }
    if (region->strategy != 0)
    {
        if (region->mode == execution_mode::random)
        {
            claim range = claim_range_chunk(c, region);
            if (range.task != nullptr)
            {
                return range;
            }
        }
        return claim_via_strategy(c, region, state);
    }
    if (region->mode == execution_mode::ordered)
    {
        if (!ordered_owner)
        {
            return claim{};
        }
        claim result = claim_ordered(c, region, true);
        if (result.task != nullptr)
        {
            return result;
        }
        return claim{};
    }
    claim result = claim_range_chunk(c, region);
    if (result.task != nullptr)
    {
        return result;
    }
    result = claim_random(c, region);
    if (result.task != nullptr)
    {
        return result;
    }
    if (region->has_coro_tasks)
    {
        return claim_resume_coro(c, region, now);
    }
    return claim{};
}

struct execute_result
{
    bool completed = false;
    bool cancelled = false;
    bool slice_continue = true;
    double elapsed_ns = 0;
    bool failed = false;
};

inline void sample_cost_ewma(task_record* task, double elapsed_ns) noexcept
{
    if (task == nullptr || task->measured == 0xFFFFFFFFu)
    {
        return;
    }
    if (elapsed_ns < 200.0 && task->measured < 8)
    {
        task->measured = 0xFFFFFFFFu;
        return;
    }
    if (task->measured < 8 || (task->measured & 63u) == 0u)
    {
        const double value = elapsed_ns <= 1.0 ? 0.0 : std::log2(elapsed_ns);
        if (task->measured == 0)
        {
            task->cost_ewma = value;
        }
        else
        {
            task->cost_ewma += (value - task->cost_ewma) / 8.0;
        }
    }
    ++task->measured;
}

inline execute_result execute_body(core& c, task_record* task, bool coro_resume) noexcept
{
    execute_result result;
    const std::uint64_t start = now_ns();
    if (coro_resume)
    {
#if LCF_THREAD_COROUTINE
        task->coro.core_ptr.store(&c, std::memory_order_release);
        task->coro.region.store(task->region, std::memory_order_release);
        task->coro.task.store(task, std::memory_order_release);
        task->coro.worker_owner.store(current_owner_index(), std::memory_order_release);
        if (task->coro.handle && !task->coro.handle.done())
        {
            task->coro.handle.resume();
        }
        result.completed = task->coro.handle && task->coro.handle.done();
#endif
        result.elapsed_ns = static_cast<double>(now_ns() - start);
        return result;
    }
    if (task->is_sliced)
    {
        slice slice_value;
        const std::uint64_t slice_ns = task->slice_ns != 0 ? task->slice_ns : 1000000ull;
        const std::uint64_t limit = now_ns() + slice_ns;
        slice_value.deadline_ns = limit;
        slice_value.should_stop = task->removed || task->cancelled.load(std::memory_order_acquire) ||
                                  c.shutting_down.load(std::memory_order_acquire) ||
                                  (current_thread != nullptr &&
                                   current_thread->stop_requested.load(std::memory_order_acquire));
        slice* const previous = current_slice;
        const bool previous_result = current_slice_result;
        current_slice = &slice_value;
        current_slice_result = true;
        task->members[0].body();
        result.slice_continue = current_slice_result;
        current_slice = previous;
        current_slice_result = previous_result;
        result.elapsed_ns = static_cast<double>(now_ns() - start);
        result.completed = result.slice_continue;
        return result;
    }
#if LCF_THREAD_COROUTINE
    if (task->coro_task && !task->coro_active.load(std::memory_order_acquire))
    {
        task->coro.core_ptr.store(&c, std::memory_order_release);
        task->coro.region.store(task->region, std::memory_order_release);
        task->coro.task.store(task, std::memory_order_release);
        task->coro.worker_owner.store(current_owner_index(), std::memory_order_release);
        current_coro_target = task;
        task->members[0].body();
        current_coro_target = nullptr;
        const bool coro_active_now = task->coro.handle != nullptr;
        task->coro_active.store(coro_active_now, std::memory_order_release);
        task->coro_started.store(coro_active_now, std::memory_order_release);
        if (task->coro.handle && !task->coro.handle.done())
        {
            task->coro.handle.resume();
        }
        result.completed = coro_active_now && task->coro.handle && task->coro.handle.done();
        result.elapsed_ns = static_cast<double>(now_ns() - start);
        return result;
    }
#endif
    for (std::size_t i = 0; i < task->members.size(); ++i)
    {
        task->members[i].body();
    }
    result.completed = true;
    result.elapsed_ns = static_cast<double>(now_ns() - start);
    return result;
}

inline void finalize_claim(core& c, claim& unit, execute_result& outcome) noexcept
{
    task_record* task = unit.task;
    if (task == nullptr)
    {
        return;
    }
    if (!unit.is_chunk)
    {
        sample_cost_ewma(task, outcome.elapsed_ns);
    }
    if (unit.is_chunk)
    {
        if (task->running_count > 0)
        {
            --task->running_count;
        }
        // 整段认领一次跑完所有块，否则多块区间永远等不到 chunk_done 追上 chunk_count。
        task->chunk_done = unit.whole_range ? task->chunk_count : task->chunk_done + 1;
        if (unit.ordered && task->region != nullptr && task->region->ordered_running > 0)
        {
            --task->region->ordered_running;
        }
        if (task->chunk_done >= task->chunk_count)
        {
            // 策略路径的 try_claim 置了 running, 区间跑完必须清掉, 否则该任务再也无法被认领。
            task->running = false;
            complete_range(c, task);
        }
        else
        {
            // 区间块在飞时改标签会被推迟, 这里在块边界落账, 免得剩余块被 has_pending_retag 卡住。
            if (task->has_pending_retag)
            {
                apply_retag(c, task);
            }
            refresh_pending_contrib(task->region, task);
            if (task->region != nullptr)
            {
                notify_region_work(c, task->region);
            }
        }
        return;
    }
    const auto finish_ordered = [&]() noexcept {
        if (unit.ordered && task->region != nullptr && task->region->ordered_running > 0)
        {
            --task->region->ordered_running;
        }
    };
#if LCF_THREAD_COROUTINE
    if (task->coro_task)
    {
        const bool cancelled = task->cancelled.load(std::memory_order_acquire);
        if (task->removed)
        {
            destroy_coro_frame(task);
            if (task->running_count > 0)
            {
                --task->running_count;
            }
            task->running = false;
            finish_ordered();
            if (task->region != nullptr)
            {
                refresh_pending_contrib(task->region, task);
                notify_region_work(c, task->region);
            }
            return;
        }
        if (!task->coro_active.load(std::memory_order_acquire) || outcome.completed || cancelled)
        {
            if (task->coro_suspension_counted)
            {
                --c.active_suspended;
                task->coro_suspension_counted = false;
            }
            destroy_coro_frame(task);
            if (unit.ordered && task->region != nullptr && task->region->ordered_running > 0)
            {
                --task->region->ordered_running;
            }
            complete_execution(c, task, cancelled && !outcome.completed);
            return;
        }
        if (task->running_count > 0)
        {
            --task->running_count;
        }
        task->running = false;
        finish_ordered();
        if (task->coro.handle)
        {
            task->coro.notified.store(false, std::memory_order_release);
        }
        if (!task->coro_suspension_counted)
        {
            task->coro_suspension_counted = true;
            ++c.active_suspended;
        }
#if LCF_THREAD_COROUTINE
        const std::uint64_t coro_deadline = task->coro.deadline_ns.load(std::memory_order_acquire);
        if (coro_deadline != 0)
        {
            thread_timer_context& tc = timer_context();
            void* const timer_owner_now = task->coro.timer_owner.load(std::memory_order_acquire);
            // 节点只允许由挂它的那条线程操作; 别的线程的轮上还挂着时不能碰。
            if (timer_owner_now == nullptr || timer_owner_now == static_cast<void*>(&tc))
            {
                if (!task->coro.timer_link.active_)
                {
                    const std::uint64_t now = now_ns();
                    (void)tc.wheel.advance(now);
                    const std::uint64_t delay = coro_deadline > now ? coro_deadline - now : 0;
                    if (tc.wheel.add(task->coro.timer_link, delay))
                    {
                        task->coro.timer_owner.store(static_cast<void*>(&tc), std::memory_order_release);
                    }
                }
            }
        }
#endif
        if (task->region != nullptr)
        {
            refresh_pending_contrib(task->region, task);
            notify_region_work(c, task->region);
        }
        return;
    }
#else
    (void)outcome;
#endif
    if (task->is_sliced)
    {
        if (!outcome.slice_continue)
        {
            if (task->removed)
            {
                detach_task(c, task);
            }
            if (task->running_count > 0)
            {
                --task->running_count;
            }
            task->running = false;
            task->last_round = 0;
            if (unit.ordered && task->region != nullptr)
            {
                task->region->cursor = -1;
                task->region->cursor_task = nullptr;
            }
            finish_ordered();
            if (task->region != nullptr)
            {
                refresh_pending_contrib(task->region, task);
                notify_region_work(c, task->region);
            }
            return;
        }
        if (unit.ordered && task->region != nullptr && task->region->ordered_running > 0)
        {
            --task->region->ordered_running;
        }
        complete_execution(c, task, false);
        return;
    }
    if (unit.ordered && task->region != nullptr && task->region->ordered_running > 0)
    {
        --task->region->ordered_running;
    }
    complete_execution(c, task, false);
}

inline bool finalize_chain_claim(core& c, claim& unit, execute_result* outcomes) noexcept
{
    // 链成员收尾时可能被改标签迁走, 认领时的区域必须先记下来。
    runtime_region* const claimed_region = unit.task != nullptr ? unit.task->region : nullptr;
    for (std::size_t i = 0; i < unit.chain_count; ++i)
    {
        task_record* task = unit.chain[i];
        if (task == nullptr)
        {
            continue;
        }
        sample_cost_ewma(task, outcomes[i].elapsed_ns);
        if (task->is_sliced)
        {
            if (!outcomes[i].slice_continue)
            {
                if (task->running_count > 0)
                {
                    --task->running_count;
                }
                task->running = false;
                task->last_round = 0;
                if (unit.ordered && task->region != nullptr)
                {
                    task->region->cursor = -1;
                    task->region->cursor_task = nullptr;
                }
                continue;
            }
        }
        complete_execution(c, task, false);
    }
    if (unit.ordered && claimed_region != nullptr && claimed_region->ordered_running > 0)
    {
        --claimed_region->ordered_running;
    }
    // 上面 complete_execution 已逐任务唤醒本标签；这里兜底唤醒本标签覆盖 sliced 未结分支。
    if (claimed_region != nullptr)
    {
        notify_region_work(c, claimed_region);
    }
    return true;
}



} // namespace detail
} // namespace thread
