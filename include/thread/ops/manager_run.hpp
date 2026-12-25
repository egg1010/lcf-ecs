#pragma once
// thread 模块公开接口：运行、帧预算、随机计划与内存统计。

namespace thread
{
inline operating_message manager::set_tag_mode_runtime(std::string_view tag_name,
                                                        execution_mode mode) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::ensure_runtime_tag(*c, tag_name, mode, true);
    if (region == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    region->mode = mode;
    if (mode != execution_mode::ordered)
    {
        // 切到非 ordered 时清残留认领标志, 否则切回 ordered 后 claim_ordered 永久空转。
        region->ordered_running = 0;
    }
    if (region->strategy == 0 ||
        (mode == execution_mode::ordered && region->strategy == detail::strategy_id_of_impl<random_strategy>()) ||
        (mode == execution_mode::random && region->strategy == detail::strategy_id_of_impl<ordered_strategy>()))
    {
        region->strategy = mode == execution_mode::ordered ? detail::strategy_id_of_impl<ordered_strategy>()
                                                            : detail::strategy_id_of_impl<random_strategy>();
    }
    detail::planned_invalidate(region);
    // 模式/策略/计划变更让工作重新可领取, 必须唤醒。
    detail::notify_all(*c);
    return operating_message{};
}

template <typename Tag>
inline operating_message manager::run() noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    detail::runtime_region* region = nullptr;
    {
        std::lock_guard<std::recursive_mutex> lock(c->mutex);
        if (detail::is_shutting_down(*c))
        {
            return make_om(om_err_shutting_down.code);
        }
        region = detail::region_for_tag<Tag>(*c, false);
        if (region == nullptr)
        {
            return make_om(om_err_not_found.code);
        }
        if (region->external_owner)
        {
            return make_om(om_err_busy.code);
        }
    }
    detail::run_loop_impl(*c, region, 0.0, false, true);
    return operating_message{};
}

template <typename Tag>
inline bool manager::run_one() noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return false;
    }
    std::unique_lock<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return false;
    }
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, false);
    if (region == nullptr || region->external_owner)
    {
        return false;
    }
    lock.unlock();
    return detail::run_loop_impl(*c, region, 0.0, true, false);
}

inline operating_message manager::run_runtime(std::string_view tag_name) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    detail::runtime_region* region = nullptr;
    {
        std::lock_guard<std::recursive_mutex> lock(c->mutex);
        if (detail::is_shutting_down(*c))
        {
            return make_om(om_err_shutting_down.code);
        }
        const int id = detail::runtime_tag_id_global(tag_name, false);
        region = id == 0 ? nullptr : detail::find_region(*c, id);
        if (region == nullptr)
        {
            return make_om(om_err_not_found.code);
        }
        if (region->external_owner)
        {
            return make_om(om_err_busy.code);
        }
    }
    detail::run_loop_impl(*c, region, 0.0, false, true);
    return operating_message{};
}

inline bool manager::run_one_runtime(std::string_view tag_name) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return false;
    }
    std::unique_lock<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return false;
    }
    const int id = detail::runtime_tag_id_global(tag_name, false);
    detail::runtime_region* region = id == 0 ? nullptr : detail::find_region(*c, id);
    if (region == nullptr || region->external_owner)
    {
        return false;
    }
    lock.unlock();
    return detail::run_loop_impl(*c, region, 0.0, true, false);
}

template <typename Tag, typename Prev>
inline operating_message manager::run_after() noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    for (;;)
    {
        {
            std::lock_guard<std::recursive_mutex> lock(c->mutex);
            if (detail::is_shutting_down(*c))
            {
                return make_om(om_err_shutting_down.code);
            }
            detail::runtime_region* prev = detail::region_for_tag<Prev>(*c, false);
            if (prev == nullptr || detail::region_pending(prev) == 0)
            {
                break;
            }
        }
        std::unique_lock<std::recursive_mutex> lock(c->mutex);
        c->cv.wait_for(lock, std::chrono::microseconds(200));
    }
    return this->run<Tag>();
}

inline operating_message manager::run_after_runtime(std::string_view tag_name,
                                                    std::string_view prev_tag_name) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty() || prev_tag_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    for (;;)
    {
        {
            std::lock_guard<std::recursive_mutex> lock(c->mutex);
            if (detail::is_shutting_down(*c))
            {
                return make_om(om_err_shutting_down.code);
            }
            const int prev_id = detail::runtime_tag_id_global(prev_tag_name, false);
            detail::runtime_region* prev = prev_id == 0 ? nullptr : detail::find_region(*c, prev_id);
            if (prev == nullptr || detail::region_pending(prev) == 0)
            {
                break;
            }
        }
        std::unique_lock<std::recursive_mutex> lock(c->mutex);
        c->cv.wait_for(lock, std::chrono::microseconds(200));
    }
    return this->run_runtime(tag_name);
}

inline void manager::frame_end() noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    c->frame_parked = true;
    if (c->policy.auto_shrink && c->policy.min_interval_frames > 0)
    {
        ++c->frame_counter;
        if (c->frame_counter >= c->policy.min_interval_frames)
        {
            c->frame_counter = 0;
            const bool low = c->tasks.capacity() != 0 &&
                             static_cast<double>(c->tasks.size()) <
                                 c->policy.low_water * static_cast<double>(c->tasks.capacity());
            if (low)
            {
                ++c->shrink_low_streak;
            }
            else
            {
                c->shrink_low_streak = 0;
            }
            if (c->shrink_low_streak >= 2)
            {
                c->shrink_low_streak = 0;
                c->tasks.shrink_to_fit();
                c->regions.shrink_to_fit();
                c->threads.shrink_to_fit();
                c->runtime_tags.shrink_to_fit();
            }
        }
    }
    detail::notify_all(*c);
}

inline void manager::frame_begin() noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    c->frame_parked = false;
    detail::notify_all(*c);
}

inline void manager::frame_end_runtime() noexcept
{
    this->frame_end();
}

inline void manager::frame_begin_runtime() noexcept
{
    this->frame_begin();
}

template <typename Tag>
inline operating_message manager::set_random_plan(random_plan plan) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, false);
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    if (region->mode != execution_mode::random)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    region->plan = plan;
    region->strategy = plan == random_plan::planned ? detail::strategy_id_of_impl<random_planned_strategy>() : 0;
    detail::planned_invalidate(region);
    // 模式/策略/计划变更让工作重新可领取, 必须唤醒。
    detail::notify_all(*c);
    return operating_message{};
}

inline operating_message manager::set_random_plan_runtime(std::string_view tag_name,
                                                           random_plan plan) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    const int id = detail::runtime_tag_id_global(tag_name, false);
    detail::runtime_region* region = id == 0 ? nullptr : detail::find_region(*c, id);
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    if (region->mode != execution_mode::random)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    region->plan = plan;
    region->strategy = plan == random_plan::planned ? detail::strategy_id_of_impl<random_planned_strategy>() : 0;
    detail::planned_invalidate(region);
    // 模式/策略/计划变更让工作重新可领取, 必须唤醒。
    detail::notify_all(*c);
    return operating_message{};
}

inline operating_message manager::set_strategy_runtime(std::string_view tag_name,
                                                        strategy_id strategy) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    if (!detail::strategy_registered(strategy))
    {
        return make_om(om_err_not_found.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::ensure_runtime_tag(*c, tag_name, execution_mode::ordered, true);
    if (region == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    region->strategy = strategy;
    detail::planned_invalidate(region);
    // 模式/策略/计划变更让工作重新可领取, 必须唤醒。
    detail::notify_all(*c);
    return operating_message{};
}

inline operating_message manager::set_tag_capability_runtime(std::string_view tag_name,
                                                              tag_capability capability, bool enabled) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::ensure_runtime_tag(*c, tag_name, execution_mode::ordered, true);
    if (region == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    const std::uint32_t bit = static_cast<std::uint32_t>(capability);
    if (enabled)
    {
        region->caps |= bit;
    }
    else
    {
        region->caps &= ~bit;
    }
    return operating_message{};
}

template <typename Tag>
inline operating_message manager::set_max_pending(std::uint32_t max_pending) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, false);
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    if (max_pending != 0 &&
        !has_capability(static_cast<tag_capability>(region->caps), tag_capability::backpressure))
    {
        return make_om(om_err_unsupported_operation.code);
    }
    region->max_pending = max_pending;
    return operating_message{};
}

inline operating_message manager::set_max_pending_runtime(std::string_view tag_name,
                                                           std::uint32_t max_pending) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::ensure_runtime_tag(*c, tag_name, execution_mode::ordered, true);
    if (region == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    if (max_pending != 0 &&
        !has_capability(static_cast<tag_capability>(region->caps), tag_capability::backpressure))
    {
        return make_om(om_err_unsupported_operation.code);
    }
    region->max_pending = max_pending;
    return operating_message{};
}

template <typename Tag, auto Func>
inline operating_message manager::cancel_task(std::uint32_t instance) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, false);
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    if (!has_capability(static_cast<tag_capability>(region->caps), tag_capability::cancellable))
    {
        return make_om(om_err_unsupported_operation.code);
    }
    detail::task_record* task = detail::find_task(region, detail::function_id_of<Func>(), instance);
    if (task == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    task->cancelled.store(true, std::memory_order_release);
    detail::notify_all(*c);
    return operating_message{};
}

inline operating_message manager::cancel_task_runtime(std::string_view tag_name, function_id function) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    const int id = detail::runtime_tag_id_global(tag_name, false);
    detail::runtime_region* region = id == 0 ? nullptr : detail::find_region(*c, id);
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    if (!has_capability(static_cast<tag_capability>(region->caps), tag_capability::cancellable))
    {
        return make_om(om_err_unsupported_operation.code);
    }
    detail::task_record* task = detail::find_task(region, function, 0);
    if (task == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    task->cancelled.store(true, std::memory_order_release);
    detail::notify_all(*c);
    return operating_message{};
}

inline bool is_cancelled() noexcept
{
    return detail::current_task != nullptr && detail::current_task->cancelled.load(std::memory_order_acquire);
}

template <typename Tag>
inline tag_stats manager::stats() noexcept
{
    tag_stats out{};
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return out;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, false);
    if (region == nullptr)
    {
        return out;
    }
    out.threads = region->threads;
    out.pending = static_cast<std::uint32_t>(detail::region_pending(region));
    const detail::table_block* active = region->active.load(std::memory_order_acquire);
    out.completed = active != nullptr ? active->completed : region->completed;
    return out;
}

inline tag_stats manager::stats_runtime(std::string_view tag_name) noexcept
{
    tag_stats out{};
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return out;
    }
    const int id = detail::runtime_tag_id_global(tag_name, false);
    if (id == 0)
    {
        return out;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::find_region(*c, id);
    if (region == nullptr)
    {
        return out;
    }
    out.threads = region->threads;
    out.pending = static_cast<std::uint32_t>(detail::region_pending(region));
    const detail::table_block* active = region->active.load(std::memory_order_acquire);
    out.completed = active != nullptr ? active->completed : region->completed;
    return out;
}

template <typename Tag>
inline std::uint32_t manager::thread_count() noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, false);
    return region == nullptr ? 0 : region->threads;
}

inline std::uint32_t manager::thread_count_runtime(std::string_view tag_name) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return 0;
    }
    const int id = detail::runtime_tag_id_global(tag_name, false);
    if (id == 0)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::find_region(*c, id);
    return region == nullptr ? 0 : region->threads;
}

template <typename Tag>
inline operating_message manager::remove_thread(std::string_view thread_name) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || thread_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    const int tag_id = detail::tag_id_of<Tag>();
    detail::runtime_region* region = detail::find_region(*c, tag_id);
    if (region != nullptr &&
        !has_capability(static_cast<tag_capability>(region->caps), tag_capability::elastic_threads))
    {
        return make_om(om_err_unsupported_operation.code);
    }
    for (std::size_t i = 0; i < c->threads.size(); ++i)
    {
        detail::thread_state* state = c->threads[i]->thread.state_ptr();
        if (state != nullptr && state->name == thread_name && detail::contains_subscription(state, tag_id))
        {
            state->stop_requested.store(true, std::memory_order_release);
            detail::notify_all(*c);
            return operating_message{};
        }
    }
    return make_om(om_err_not_found.code);
}

inline operating_message manager::remove_thread_runtime(std::string_view tag_name,
                                                         std::string_view thread_name) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty() || thread_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    const int tag_id = detail::runtime_tag_id_global(tag_name, false);
    if (tag_id == 0)
    {
        return make_om(om_err_not_found.code);
    }
    detail::runtime_region* region = detail::find_region(*c, tag_id);
    if (region != nullptr &&
        !has_capability(static_cast<tag_capability>(region->caps), tag_capability::elastic_threads))
    {
        return make_om(om_err_unsupported_operation.code);
    }
    for (std::size_t i = 0; i < c->threads.size(); ++i)
    {
        detail::thread_state* state = c->threads[i]->thread.state_ptr();
        if (state != nullptr && state->name == thread_name &&
            detail::contains_subscription(state, tag_id))
        {
            state->stop_requested.store(true, std::memory_order_release);
            detail::notify_all(*c);
            return operating_message{};
        }
    }
    return make_om(om_err_not_found.code);
}

inline operating_message manager::shrink() noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    c->tasks.shrink_to_fit();
    c->regions.shrink_to_fit();
    c->threads.shrink_to_fit();
    c->runtime_tags.shrink_to_fit();
    for (std::size_t i = 0; i < c->regions.size(); ++i)
    {
        if (c->regions[i] != nullptr)
        {
            c->regions[i]->posts.shrink_to_fit();
        }
    }
    return operating_message{};
}

template <typename Tag>
inline operating_message manager::shrink_tag() noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    detail::runtime_region* region = detail::find_region(*c, detail::tag_id_of<Tag>());
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    region->posts.shrink_to_fit();
    return operating_message{};
}

inline operating_message manager::shrink_runtime(std::string_view tag_name) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    const int tag_id = detail::runtime_tag_id_global(tag_name, false);
    detail::runtime_region* region = tag_id == 0 ? nullptr : detail::find_region(*c, tag_id);
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    region->posts.shrink_to_fit();
    return operating_message{};
}

inline void manager::set_memory_policy(memory_policy policy) noexcept
{
    detail::core* c = this->core_ptr();
    if (c != nullptr)
    {
        std::lock_guard<std::recursive_mutex> lock(c->mutex);
        c->policy = policy;
    }
}

inline memory_stats manager::memory_usage() noexcept
{
    memory_stats out{};
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return out;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    out.task_slots_used = c->tasks.size();
    out.task_slots_capacity = c->tasks.capacity();
    out.region_bytes = c->regions.size() * sizeof(detail::runtime_region);
    out.side_bytes = c->threads.size() * sizeof(detail::thread_entry) +
                     c->runtime_tags.size() * sizeof(detail::runtime_tag_entry) + sizeof(detail::core);
    out.block_count = c->regions.size() + c->threads.size();
    return out;
}
} // namespace thread
