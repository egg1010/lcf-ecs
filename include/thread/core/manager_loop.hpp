#pragma once
// thread 模块内部实现：调度循环、等待原语与任务登记。

namespace thread
{
namespace detail
{
inline bool stop_requested(const thread_state* state) noexcept
{
    return state != nullptr && state->stop_requested.load(std::memory_order_acquire);
}

inline bool should_finish(core& c, const thread_state* state) noexcept
{
    if (c.shutting_down.load(std::memory_order_acquire))
    {
        return true;
    }
    return stop_requested(state);
}

inline void drain_posts_locked(core& c, std::thread::id self) noexcept;

inline void worker_loop(core& c, thread_state* state) noexcept;

inline void run_loop(core& c, runtime_region* region, double deadline_ns, bool one_unit, bool until_idle) noexcept;
inline bool run_loop_impl(core& c, runtime_region* region, double deadline_ns, bool one_unit, bool until_idle) noexcept;

inline thread_local coroutine_slot* running_coro_slot = nullptr;

inline void coro_wake_raw(void* slot_ptr) noexcept
{
    coroutine_slot* slot = static_cast<coroutine_slot*>(slot_ptr);
    if (slot == nullptr)
    {
        return;
    }
    slot->notified.store(true, std::memory_order_release);
    core* const slot_core = slot->core_ptr.load(std::memory_order_acquire);
    if (slot_core != nullptr)
    {
        notify_core_raw(slot_core);
    }
}

inline bool slot_cancelled(const void* task_ptr) noexcept
{
    const task_record* task = static_cast<const task_record*>(task_ptr);
    return task != nullptr && task->cancelled.load(std::memory_order_acquire);
}

inline bool admit_room_for(void* region_ptr) noexcept
{
    runtime_region* region = static_cast<runtime_region*>(region_ptr);
    if (region == nullptr)
    {
        return true;
    }
    detail::core* const owner_core = current_core;
    std::unique_lock<std::recursive_mutex> lock;
    if (owner_core != nullptr)
    {
        lock = std::unique_lock<std::recursive_mutex>(owner_core->mutex);
    }
    if (region->max_pending == 0)
    {
        return true;
    }
    std::uint64_t pending = region->posts.size();
    for (task_record* task = region_read_head(region); task != nullptr; task = task->next)
    {
        if (task->in_table && !task->removed && task->count_available())
        {
            ++pending;
        }
    }
    return pending < region->max_pending;
}

inline bool admit_room_current() noexcept
{
    if (current_task == nullptr || current_task->region == nullptr)
    {
        return true;
    }
    return admit_room_for(current_task->region);
}

inline bool current_cancelled() noexcept
{
    return current_task != nullptr && current_task->cancelled.load(std::memory_order_acquire);
}

inline tag_capability current_capabilities() noexcept
{
    if (current_task == nullptr || current_task->region == nullptr)
    {
        return tag_capability::none;
    }
    detail::core* const owner_core = current_core;
    std::unique_lock<std::recursive_mutex> lock;
    if (owner_core != nullptr)
    {
        lock = std::unique_lock<std::recursive_mutex>(owner_core->mutex);
    }
    return static_cast<tag_capability>(current_task->region->caps);
}

inline coroutine_slot* current_slot() noexcept
{
    return running_coro_slot;
}

inline std::uint64_t region_pending(runtime_region* region) noexcept
{
    if (region == nullptr)
    {
        return 0;
    }
    std::uint64_t pending = region->posts.size();
    const std::uint64_t now = now_ns();
    for (task_record* task = region_read_head(region); task != nullptr; task = task->next)
    {
        if (!task->in_table || task->removed)
        {
            continue;
        }
        if (task->is_range)
        {
            if (task->count_available())
            {
                pending += (task->chunk_count > task->chunk_done) ? (task->chunk_count - task->chunk_done) : 0;
            }
            continue;
        }
#if LCF_THREAD_COROUTINE
        if (task->coro_active.load(std::memory_order_acquire))
        {
            continue;
        }
#endif
        if (task->running_count > 0)
        {
            pending += task->running_count;
            continue;
        }
        // 只计真正可提取的任务：被前驱挡住的任务在其前驱完成时由 notify_successors 计入，
        // 否则悬空边（前驱已移出）会让 wait_idle / run_until_idle 永远等不到。
        if (task->count_available() && task->ready(now))
        {
            ++pending;
        }
    }
    return pending;
}

inline bool pop_post(core& c, thread_state* state, post_entry& out) noexcept
{
    (void)c;
    if (state == nullptr)
    {
        return false;
    }
    for (std::size_t i = 0; i < state->subscriptions.size(); ++i)
    {
        runtime_region* region = find_region(c, state->subscriptions[i]);
        if (region != nullptr && region->posts.size() != 0)
        {
            out = std::move(region->posts[0]);
            (void)region->posts.erase_at(0);
            return true;
        }
    }
    return false;
}

inline bool pop_region_post(runtime_region* region, post_entry& out) noexcept
{
    if (region == nullptr || region->posts.size() == 0)
    {
        return false;
    }
    out = std::move(region->posts[0]);
    (void)region->posts.erase_at(0);
    return true;
}

inline void drain_posts_locked(core& c, std::thread::id self) noexcept
{
    (void)c;
    (void)self;
}

inline claim pick_claim(core& c, thread_state* state, runtime_region** chosen_region) noexcept
{
    for (std::size_t i = 0; i < state->subscriptions.size(); ++i)
    {
        runtime_region* region = find_region(c, state->subscriptions[i]);
        if (region == nullptr)
        {
            continue;
        }
        claim unit = claim_one(c, region, state, true);
        if (unit.task != nullptr)
        {
            *chosen_region = region;
            return unit;
        }
    }
    return claim{};
}

// 锁内快照并行条件: run_claim_body 在锁外执行, 不能直接读 region 字段。
inline void note_parallel_snapshot(const runtime_region* region, claim& unit) noexcept
{
    unit.parallel_ok = unit.chain_count > 1 && region != nullptr && region->parallel_units && region->threads > 1;
}

inline execute_result run_claim_body(core& c, claim& unit, execute_result* chain_outcomes) noexcept
{
    if (unit.chain_count > 1)
    {
        if (unit.parallel_ok)
        {
            std::thread workers[64];
            std::size_t started = 0;
            for (std::size_t i = 0; i < unit.chain_count; ++i)
            {
                try
                {
                    workers[started] = std::thread([&c, &unit, chain_outcomes, i]() {
                        current_core = &c;
                        current_task = unit.chain[i];
                        chain_outcomes[i] = execute_body(c, unit.chain[i], false);
                        current_task = nullptr;
                        current_core = nullptr;
                    });
                    ++started;
                }
                catch (...)
                {
                    break;
                }
            }
            for (std::size_t i = 0; i < started; ++i)
            {
                workers[i].join();
            }
            for (std::size_t i = started; i < unit.chain_count; ++i)
            {
                chain_outcomes[i] = execute_body(c, unit.chain[i], false);
            }
            return chain_outcomes[0];
        }
        for (std::size_t i = 0; i < unit.chain_count; ++i)
        {
            task_record* task = unit.chain[i];
            task_record* prev = current_task;
            current_task = task;
            chain_outcomes[i] = execute_body(c, task, false);
            current_task = prev;
        }
        return chain_outcomes[0];
    }
    task_record* task = unit.task;
    task_record* prev = current_task;
    current_task = task;
    execute_result outcome = execute_body(c, task, unit.resume_coro);
    current_task = prev;
    return outcome;
}

inline void idle_wait(core& c, std::unique_lock<std::recursive_mutex>& lock) noexcept
{
    // 停帧等待必须有谓词 + 有界兜底: 任何漏掉的 notify 都不能让 worker 永久睡死。
    const std::uint64_t seq = c.idle_epoch.load(std::memory_order_acquire);
    const auto changed = [&c, seq]() noexcept {
        return !c.frame_parked || c.shutting_down.load(std::memory_order_acquire) ||
               c.idle_epoch.load(std::memory_order_acquire) != seq;
    };
    if (c.frame_parked)
    {
        c.cv.wait_for(lock, std::chrono::milliseconds(2), changed);
        return;
    }
    const std::uint64_t start = now_ns();
    lock.unlock();
    bool woke = false;
    while (now_ns() - start < 5000)
    {
        if (c.idle_epoch.load(std::memory_order_acquire) != seq ||
            c.shutting_down.load(std::memory_order_acquire))
        {
            woke = true;
            break;
        }
        std::this_thread::yield();
    }
    while (!woke && now_ns() - start < 55000)
    {
        if (c.idle_epoch.load(std::memory_order_acquire) != seq ||
            c.shutting_down.load(std::memory_order_acquire))
        {
            woke = true;
            break;
        }
        std::this_thread::yield();
    }
    lock.lock();
    if (!woke)
    {
        if (c.frame_parked)
        {
            c.cv.wait_for(lock, std::chrono::milliseconds(2), changed);
        }
        else
        {
#if LCF_THREAD_COROUTINE
            thread_timer_context& tc = timer_context();
            if (tc.wheel.size() != 0)
            {
                const std::uint64_t now = now_ns();
                if (tc.wheel.advance(now) != 0)
                {
                    return;
                }
                const std::uint64_t next = tc.wheel.next_expire_ns();
                if (next != 0)
                {
                    const std::uint64_t delta = next > now ? next - now : 0;
                    c.cv.wait_for(lock, std::chrono::nanoseconds(delta > 1000000000u ? 1000000000u : delta));
                }
                else
                {
                    c.cv.wait_for(lock, std::chrono::microseconds(1000));
                }
            }
            else
            {
                c.cv.wait_for(lock, std::chrono::microseconds(1000));
            }
#else
            c.cv.wait_for(lock, std::chrono::microseconds(1000));
#endif
        }
    }
}

inline void safe_point_all(core& c, thread_state* state) noexcept
{
    if (c.reclaim_pending != 0 || c.reclaim_queue.size() >= 32)
    {
        reclaim_removed_tasks(c);
    }
    for (std::size_t i = 0; i < state->subscriptions.size(); ++i)
    {
        runtime_region* subscribed = find_region(c, state->subscriptions[i]);
        if (subscribed == nullptr || state->thread_index >= subscribed->epoch_capacity)
        {
            continue;
        }
        const std::uint64_t latest_version = subscribed->version.load(std::memory_order_acquire);
        if (latest_version !=
            subscribed->epochs[state->thread_index].active_version.load(std::memory_order_relaxed))
        {
            write_epoch_slot(subscribed, state);
        }
        try_reclaim_retired(c, subscribed);
    }
}

inline void worker_loop(core& c, thread_state* state) noexcept
{
    current_thread = state;
    current_core = &c;
#if LCF_THREAD_COROUTINE
    timer_context_enter(c);
#endif
    if (state->hooks.on_start != nullptr)
    {
        state->hooks.on_start(state->hooks.context);
    }
    execute_result chain_outcomes[64]{};
    std::unique_lock<std::recursive_mutex> lock(c.mutex);
    while (true)
    {
        safe_point_all(c, state);
#if LCF_THREAD_COROUTINE
        if (timer_context().wheel.size() != 0)
        {
            (void)timer_context().wheel.advance(now_ns());
        }
#endif
        if (should_finish(c, state))
        {
            break;
        }
        post_entry post;
        if (pop_post(c, state, post))
        {
            lock.unlock();
            post.body();
            lock.lock();
            continue;
        }
        runtime_region* region = nullptr;
        claim unit = pick_claim(c, state, &region);
        if (unit.task != nullptr)
        {
            note_parallel_snapshot(region, unit);
            lock.unlock();
            if (unit.chain_count > 1)
            {
                (void)run_claim_body(c, unit, chain_outcomes);
            }
            else
            {
                task_record* prev_task = current_task;
                current_task = unit.task;
                const bool prev_slot = false;
                (void)prev_slot;
                coroutine_slot* const prev_running = running_coro_slot;
                if (unit.resume_coro)
                {
                    running_coro_slot = &unit.task->coro;
                }
                else if (unit.task->coro_task)
                {
                    running_coro_slot = &unit.task->coro;
                }
                else
                {
                    running_coro_slot = nullptr;
                }
                const std::uint64_t prev_range_begin = current_range_begin;
                const std::uint64_t prev_range_end = current_range_end;
                if (unit.is_chunk)
                {
                    current_range_begin = unit.chunk_begin;
                    current_range_end = unit.chunk_end;
                }
                execute_result outcome = execute_body(c, unit.task, unit.resume_coro);
                current_range_begin = prev_range_begin;
                current_range_end = prev_range_end;
                running_coro_slot = prev_running;
                current_task = prev_task;
                lock.lock();
                finalize_claim(c, unit, outcome);
                continue;
            }
            lock.lock();
            finalize_chain_claim(c, unit, chain_outcomes);
            continue;
        }
        idle_wait(c, lock);
    }
    lock.unlock();
    if (state->hooks.on_stop != nullptr)
    {
        state->hooks.on_stop(state->hooks.context);
    }
    {
        std::lock_guard<std::recursive_mutex> exit_lock(c.mutex);
        for (std::size_t i = 0; i < state->subscriptions.size(); ++i)
        {
            runtime_region* region = find_region(c, state->subscriptions[i]);
            if (region != nullptr)
            {
                if (region->threads > 0)
                {
                    --region->threads;
                }
                if (state->coroutine_enabled && region->coro_threads > 0)
                {
                    --region->coro_threads;
                }
            }
        }
        state->exited = true;
        notify_all(c);
    }
    current_thread = nullptr;
    current_core = nullptr;
}

inline bool run_loop_impl(core& c, runtime_region* region, double deadline_ns, bool one_unit, bool until_idle) noexcept
{
    if (region == nullptr)
    {
        return false;
    }
    thread_state* prev_thread = current_thread;
    core* prev_core = current_core;
    task_record* prev_task = current_task;
    current_thread = nullptr;
    current_core = &c;
#if LCF_THREAD_COROUTINE
    timer_context_enter(c);
#endif
    execute_result chain_outcomes[64]{};
    bool did = false;
    std::unique_lock<std::recursive_mutex> lock(c.mutex);
    if (region->external_owner)
    {
        current_thread = prev_thread;
        current_core = prev_core;
        return false;
    }
    region->external_owner = true;
    region->driver_slot.active_version.store(region->version.load(std::memory_order_acquire),
                                              std::memory_order_release);
    region->driver_slot.driver_active.store(1, std::memory_order_release);
    const std::uint64_t frame_start = now_ns();
    const double frame_budget = region->frame_budget_ns;
    while (true)
    {
#if LCF_THREAD_COROUTINE
        if (timer_context().wheel.size() != 0)
        {
            (void)timer_context().wheel.advance(now_ns());
        }
#endif
        if (c.shutting_down.load(std::memory_order_acquire))
        {
            break;
        }
        if (deadline_ns > 0.0 && static_cast<double>(now_ns()) >= deadline_ns)
        {
            break;
        }
        if (frame_budget > 0.0 && static_cast<double>(now_ns() - frame_start) >= frame_budget)
        {
            break;
        }
        post_entry post;
        if (pop_region_post(region, post))
        {
            lock.unlock();
            post.body();
            lock.lock();
            did = true;
            continue;
        }
        claim unit = claim_one(c, region, nullptr, true);
        if (unit.task == nullptr)
        {
            if (one_unit)
            {
                break;
            }
            if (until_idle)
            {
                bool suspended_ready = false;
#if LCF_THREAD_COROUTINE
                suspended_ready = region_has_suspended_work(c, region, now_ns());
#endif
                if (region_pending(region) == 0 && !suspended_ready)
                {
                    break;
                }
                c.cv.wait_for(lock, std::chrono::microseconds(200));
                continue;
            }
            idle_wait(c, lock);
            continue;
        }
        note_parallel_snapshot(region, unit);
        lock.unlock();
        if (unit.chain_count > 1)
        {
            (void)run_claim_body(c, unit, chain_outcomes);
            lock.lock();
            finalize_chain_claim(c, unit, chain_outcomes);
        }
        else
        {
            task_record* task = unit.task;
            current_task = task;
            coroutine_slot* const prev_running = running_coro_slot;
            running_coro_slot = (unit.resume_coro || task->coro_task) ? &task->coro : nullptr;
            const std::uint64_t prev_range_begin = current_range_begin;
            const std::uint64_t prev_range_end = current_range_end;
            if (unit.is_chunk)
            {
                current_range_begin = unit.chunk_begin;
                current_range_end = unit.chunk_end;
            }
            execute_result outcome = execute_body(c, task, unit.resume_coro);
            current_range_begin = prev_range_begin;
            current_range_end = prev_range_end;
            running_coro_slot = prev_running;
            current_task = prev_task;
            lock.lock();
            finalize_claim(c, unit, outcome);
        }
        did = true;
        if (one_unit)
        {
            break;
        }
        if (until_idle)
        {
            // 逐单元不再做 O(n) 的 pending 统计：claim 为空时上方会判 region_pending 并收尾。
            continue;
        }
    }
    region->driver_slot.active_version.store(~std::uint64_t{0}, std::memory_order_release);
    region->driver_slot.driver_active.store(0, std::memory_order_release);
    try_reclaim_retired(c, region);
    reclaim_removed_tasks(c);
    region->external_owner = false;
    current_thread = prev_thread;
    current_core = prev_core;
    current_task = prev_task;
    return did;
}

inline void run_loop(core& c, runtime_region* region, double deadline_ns, bool one_unit, bool until_idle) noexcept
{
    (void)run_loop_impl(c, region, deadline_ns, one_unit, until_idle);
}

inline runtime_region* find_or_create_compile_region(core& c, int tag_id) noexcept
{
    runtime_region* region = find_region(c, tag_id);
    if (region == nullptr)
    {
        region = ensure_region(c, tag_id);
    }
    return region;
}

template <auto Func, typename Tuple>
struct direct_member_call
{
    Tuple tuple;

    void operator()() noexcept
    {
        using traits = fn_traits<decltype(Func)>;
        if constexpr (traits::valid)
        {
#if LCF_THREAD_COROUTINE
            if constexpr (std::is_same_v<typename traits::result_type, task>)
            {
                task t = std::apply(Func, tuple);
                if (current_coro_target != nullptr && t.valid())
                {
                    auto handle = t.release();
                    current_coro_target->coro.handle = handle;
                    handle.promise().slot = &current_coro_target->coro;
                }
                return;
            }
            else
#endif
            {
                if constexpr (std::is_void_v<typename traits::result_type>)
                {
                    std::apply(Func, tuple);
                }
                else
                {
                    (void)std::apply(Func, tuple);
                }
            }
        }
        else
        {
            auto invoke = [&]() noexcept { return std::apply(Func, tuple); };
            if constexpr (std::is_void_v<decltype(invoke())>)
            {
                invoke();
            }
            else
            {
                (void)invoke();
            }
        }
    }
};

template <typename Tuple>
struct registry_member_call
{
    function_entry entry{};
    Tuple tuple{};

    void operator()() noexcept
    {
        if (entry.invoke_tuple != nullptr)
        {
            entry.invoke_tuple(&tuple);
        }
    }
};

template <auto Func, typename... BoundArgs>
using body_tuple = typename fn_traits<decltype(Func)>::args_tuple;

template <typename S>
struct function_pointer_args;

template <typename R, typename... A>
struct function_pointer_args<R (*)(A...)>
{
    using tuple_type = std::tuple<std::decay_t<A>...>;
    using result_type = R;
    static constexpr bool valid = true;
};

template <typename R, typename... A>
struct function_pointer_args<R (*)(A...) noexcept>
{
    using tuple_type = std::tuple<std::decay_t<A>...>;
    using result_type = R;
    static constexpr bool valid = true;
};

template <typename F>
struct function_pointer_args
{
    using tuple_type = void;
    using result_type = void;
    static constexpr bool valid = false;
};

template <auto Func>
inline bool make_direct_member(task_member& member, function_id id, auto&&... args) noexcept
{
    using traits = function_pointer_args<decltype(Func)>;
    if constexpr (traits::valid)
    {
        using tuple_type = typename traits::tuple_type;
        tuple_type tuple(std::forward<decltype(args)>(args)...);
        member.function = id;
        using call_type = direct_member_call<Func, tuple_type>;
        return member.body.bind(call_type{std::move(tuple)});
    }
    else
    {
        (void)member;
        (void)id;
        ((void)args, ...);
        return false;
    }
}

inline bool make_registry_member(task_member& member, function_id id, function_entry entry,
                                 auto&&... args) noexcept
{
    using tuple_type = std::tuple<std::decay_t<decltype(args)>...>;
    tuple_type tuple(std::forward<decltype(args)>(args)...);
    member.function = id;
    using call_type = registry_member_call<tuple_type>;
    return member.body.bind(call_type{entry, std::move(tuple)});
}

inline bool coroutine_function(function_id id) noexcept
{
    (void)id;
    return false;
}

template <auto Func, typename... Args>
inline constexpr bool is_coroutine_function_v()
{
#if LCF_THREAD_COROUTINE
    using traits = function_pointer_args<decltype(Func)>;
    if constexpr (traits::valid)
    {
        return std::is_same_v<std::remove_cvref_t<typename traits::result_type>, task>;
    }
    else
    {
        return false;
    }
#else
    return false;
#endif
}

inline operating_message add_task_locked(core& c, runtime_region* region, const task_config& config,
                                         function_id function, std::uint32_t instance,
                                         dyn_array<task_member>&& members, bool coro_task,
                                         async_slot_base* async_target, task_record** out) noexcept
{
    if (c.shutting_down.load(std::memory_order_acquire))
    {
        return make_om(om_err_shutting_down.code);
    }
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    if (config.after_count > 0 && config.after == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    if (config.period_ns > 0 && !config.long_running)
    {
        return make_om(om_err_invalid_argument.code);
    }
    if (region_has_key(c, region, function, instance, nullptr))
    {
        return make_om(om_err_already_exists.code);
    }
    for (std::uint32_t i = 0; i < config.after_count; ++i)
    {
        if (find_any_function(c, config.after[i]) == nullptr)
        {
            return make_om(om_err_not_found.code);
        }
    }
    if (members.size() == 0)
    {
        return make_om(om_err_invalid_argument.code);
    }
    if (region->task_entries >= safety_limits)
    {
        return make_om(om_err_capacity_exceeded.code);
    }
    if (region->mode == execution_mode::ordered && config.order != 0 &&
        config.order > static_cast<std::uint32_t>(region->task_entries) + 1u)
    {
        return make_om(om_err_out_of_range.code);
    }
    task_record* task = c.tasks.allocate();
    if (task == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    task->id = c.next_task_id++;
    task->function = members[0].function;
    task->instance = instance;
    task->tag_id = region->tag_id;
    task->config = config;
    task->members = std::move(members);
    task->region = region;
    task->coro_task = coro_task;
    task->async_target = async_target;
    task->waiting_predecessors = config.after_count;
    if (region->mode == execution_mode::ordered && config.order != 0)
    {
        link_at(region, task, config.order);
    }
    else
    {
        link_tail(region, task);
    }
    for (std::uint32_t i = 0; i < config.after_count; ++i)
    {
        task_record* predecessor = find_any_function(c, config.after[i]);
        if (predecessor != nullptr)
        {
            if (!predecessor->successors.push_back(task))
            {
                detach_task(c, task);
                return make_om(om_err_out_of_memory.code);
            }
            ++c.successor_links;
        }
    }
    if (coro_task)
    {
        region->has_coro_tasks = true;
    }
    if (async_target != nullptr)
    {
        async_ops::assign_producer(*async_target, task->id);
    }
    {
        table_block* draft = clone_active(region);
        if (draft != nullptr)
        {
            capture_region_table(region, draft);
            if (region->block_alloc.push_back(draft))
            {
                publish_region(c, region, draft);
            }
            else
            {
                heap_release_object(draft);
            }
        }
    }
    emit_event(c, task, task_event::added);
    if (out != nullptr)
    {
        *out = task;
    }
    notify_all(c);
    return operating_message{};
}
} // namespace detail
} // namespace thread
