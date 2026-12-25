#pragma once
// thread 模块公开接口：区间、投递、完成边、观察者与服务器原语。

namespace thread
{
namespace detail
{
template <typename F, typename... Args>
struct post_invoker
{
    std::decay_t<F> fn;
    std::tuple<std::decay_t<Args>...> args;

    void operator()() noexcept
    {
        std::apply(fn, std::move(args));
    }
};

template <typename F, typename... Args>
inline bool post_impl(core& c, runtime_region* region, F&& fn, Args&&... args) noexcept
{
    if (region == nullptr || region->post_count.load(std::memory_order_relaxed) >= region->post_capacity)
    {
        return false;
    }
    post_entry entry;
    if (!entry.body.bind(post_invoker<F, Args...>{std::forward<F>(fn),
                                                    std::tuple<std::decay_t<Args>...>(std::forward<Args>(args)...)}))
    {
        return false;
    }
    if (!region->posts.push_back(std::move(entry)))
    {
        return false;
    }
    region->post_count.fetch_add(1, std::memory_order_relaxed);
    notify_region_work(c, region);
    return true;
}

template <typename F>
inline function_id range_function_id() noexcept
{
    static const function_id id = next_function_id();
    return id;
}

template <typename F>
inline function_id range_function_id_value(F&& fn) noexcept
{
    using decayed = std::remove_cvref_t<F>;
    if constexpr (std::is_pointer_v<decayed>)
    {
        const auto pointer = reinterpret_cast<std::uintptr_t>(static_cast<decayed>(fn));
        const function_id existing = find_function_pointer_id(pointer);
        if (existing != 0)
        {
            return existing;
        }
        const function_id id = range_function_id<decayed>();
        remember_function_pointer_id(pointer, id);
        return id;
    }
    else
    {
        return range_function_id<decayed>();
    }
}

template <typename F>
struct range_invoker
{
    std::decay_t<F> fn;

    void operator()() noexcept
    {
        fn(current_range_begin, current_range_end);
    }
};

template <typename F>
inline operating_message add_range_impl(core& c, runtime_region* region, range_config range,
                                        const task_config& config, F&& fn) noexcept
{
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    if (range.begin >= range.end)
    {
        return make_om(om_err_invalid_argument.code);
    }
    const std::uint64_t total = range.end - range.begin;
    std::uint64_t grain = range.grain;
    if (grain == 0)
    {
        const std::uint64_t workers = region->threads == 0 ? 1u : region->threads;
        grain = total / (4ull * workers);
        if (grain == 0)
        {
            grain = 1;
        }
    }
    std::uint64_t chunks = (total + grain - 1) / grain;
    if (chunks > (1ull << 20))
    {
        return make_om(om_err_capacity_exceeded.code);
    }
    if (region->mode == execution_mode::ordered)
    {
        chunks = 1;
        grain = total;
    }
    const function_id fid = range_function_id_value(std::forward<F>(fn));
    dyn_array<task_member> members;
    if (!members.emplace_back())
    {
        return make_om(om_err_out_of_memory.code);
    }
    members[0].function = fid;
    if (!members[0].body.bind(range_invoker<F>{std::forward<F>(fn)}))
    {
        return make_om(om_err_out_of_memory.code);
    }
    task_record* task = nullptr;
    operating_message om =
        add_task_locked(c, region, config, fid, config.instance, std::move(members), false, nullptr, &task);
    if (!om.ok())
    {
        return om;
    }
    task->is_range = true;
    task->range = range;
    task->chunk_count = chunks;
    task->chunk_size = grain;
    task->next_chunk = 0;
    task->chunk_done = 0;
    ++region->range_count;
    region->has_range_tasks = true;
    detail::refresh_pending_contrib(region, task);
    detail::sync_active_table(region);
    return operating_message{};
}

inline bool successor_reaches(task_record* from, task_record* target) noexcept
{
    if (from == nullptr)
    {
        return false;
    }
    if (from == target)
    {
        return true;
    }
    for (std::size_t i = 0; i < from->successors.size(); ++i)
    {
        if (successor_reaches(from->successors[i], target))
        {
            return true;
        }
    }
    return false;
}

template <typename Observer>
inline void observer_dispatch(void* ctx, const task_event_record& record) noexcept
{
    static_cast<Observer*>(ctx)->on_task_event(record);
}
} // namespace detail

inline operating_message manager::add_bundle_runtime(std::string_view tag_name, const function_id* functions,
                                            std::size_t count, const task_config& config) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty() || functions == nullptr || count == 0)
    {
        return make_om(om_err_invalid_argument.code);
    }
    for (std::size_t i = 0; i < count; ++i)
    {
        const detail::function_entry entry = detail::find_function(functions[i]);
        if (!entry.valid || entry.arity != 0)
        {
            return make_om(om_err_invalid_argument.code);
        }
        for (std::size_t j = 0; j < i; ++j)
        {
            if (functions[i] == functions[j])
            {
                return make_om(om_err_invalid_argument.code);
            }
        }
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    detail::runtime_region* region = detail::ensure_runtime_tag(*c, tag_name, execution_mode::ordered, true);
    if (region == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    for (std::size_t i = 0; i < count; ++i)
    {
        if (detail::region_has_key(*c, region, functions[i], config.instance, nullptr))
        {
            return make_om(om_err_already_exists.code);
        }
    }
    detail::dyn_array<detail::task_member> members;
    if (!members.resize(count))
    {
        return make_om(om_err_out_of_memory.code);
    }
    for (std::size_t i = 0; i < count; ++i)
    {
        const detail::function_entry entry = detail::find_function(functions[i]);
        if (!detail::make_registry_member(members[i], functions[i], entry))
        {
            return make_om(om_err_invalid_argument.code);
        }
    }
    return detail::add_task_locked(*c, region, config, functions[0], config.instance, std::move(members), false,
                                   nullptr, nullptr);
}

template <typename Tag, typename F>
inline operating_message manager::add_range(std::string_view name, range_config range,
                                   const task_config& config, F&& fn) noexcept
{
    (void)name;
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    detail::note_tag_meta<Tag>();
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, true);
    return detail::add_range_impl(*c, region, range, config, std::forward<F>(fn));
}

template <typename F>
inline operating_message manager::add_range_runtime(std::string_view tag_name, std::string_view name,
                                           range_config range, const task_config& config, F&& fn) noexcept
{
    (void)name;
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    detail::runtime_region* region = detail::ensure_runtime_tag(*c, tag_name, execution_mode::ordered, true);
    return detail::add_range_impl(*c, region, range, config, std::forward<F>(fn));
}

template <typename Tag>
inline std::uint64_t manager::range_remaining(function_id id) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, false);
    if (region == nullptr)
    {
        return 0;
    }
    for (detail::task_record* task = region_read_head(region); task != nullptr; task = task->next)
    {
        if (task->is_range && task->function == id)
        {
            return task->chunk_count > task->next_chunk ? task->chunk_count - task->next_chunk : 0;
        }
    }
    return 0;
}

inline std::uint64_t manager::range_remaining_runtime(function_id id) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    for (detail::runtime_region* region : c->regions)
    {
        for (detail::task_record* task = region_read_head(region); task != nullptr; task = task->next)
        {
            if (task->is_range && task->function == id)
            {
                return task->chunk_count > task->next_chunk ? task->chunk_count - task->next_chunk : 0;
            }
        }
    }
    return 0;
}

template <typename Tag, typename F, typename... Args>
inline bool manager::post(F&& fn, Args&&... args) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return false;
    }
    // 队列满锁外快速失败：已满时不再抢 core::mutex，避免失败重试挤占消费者出队锁。
    if (detail::runtime_region* existing = detail::find_region_fast(*c, detail::tag_id_of<Tag>());
        existing != nullptr && existing->post_count.load(std::memory_order_relaxed) >= existing->post_capacity)
    {
        return false;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::note_tag_meta<Tag>();
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, true);
    return detail::post_impl(*c, region, std::forward<F>(fn), std::forward<Args>(args)...);
}

template <typename F, typename... Args>
inline bool manager::post_runtime(std::string_view tag_name, F&& fn, Args&&... args) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return false;
    }
    if (detail::runtime_region* existing = detail::find_region_fast(*c, detail::runtime_tag_id_global(tag_name, false));
        existing != nullptr && existing->post_count.load(std::memory_order_relaxed) >= existing->post_capacity)
    {
        return false;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::ensure_runtime_tag(*c, tag_name, execution_mode::ordered, true);
    if (region == nullptr)
    {
        return false;
    }
    return detail::post_impl(*c, region, std::forward<F>(fn), std::forward<Args>(args)...);
}

template <typename Tag>
inline std::size_t manager::pending_posts() noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, false);
    return region == nullptr ? 0 : (region->posts.size() - region->post_head);
}

inline std::size_t manager::pending_posts_runtime(std::string_view tag_name) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    const int id = detail::runtime_tag_id_global(tag_name, false);
    detail::runtime_region* region = id == 0 ? nullptr : detail::find_region(*c, id);
    return region == nullptr ? 0 : (region->posts.size() - region->post_head);
}

template <typename Tag>
inline operating_message manager::add_after(function_id target,
                                   std::span<const function_id> predecessors) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, false);
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    detail::task_record* task = detail::find_task_any(region, target);
    if (task == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    for (std::size_t i = 0; i < predecessors.size(); ++i)
    {
        if (detail::find_any_function(*c, predecessors[i]) == nullptr)
        {
            return make_om(om_err_not_found.code);
        }
        for (std::size_t j = 0; j < i; ++j)
        {
            if (predecessors[i] == predecessors[j] || predecessors[i] == target)
            {
                return make_om(om_err_invalid_argument.code);
            }
        }
    }
    for (std::size_t i = 0; i < predecessors.size(); ++i)
    {
        detail::task_record* predecessor = detail::find_any_function(*c, predecessors[i]);
        if (predecessor != nullptr && detail::successor_reaches(predecessor, task))
        {
            return make_om(om_err_invalid_argument.code);
        }
    }
    for (std::size_t i = 0; i < predecessors.size(); ++i)
    {
        detail::task_record* predecessor = detail::find_any_function(*c, predecessors[i]);
        if (predecessor != nullptr)
        {
            if (!predecessor->successors.push_back(task))
            {
                return make_om(om_err_out_of_memory.code);
            }
            ++c->successor_links;
            if (predecessor->edges_released)
            {
                // 前驱边已释放过, 不会再有 notify_successors, 新边立即抵消, 否则目标任务永久 blocked。
                detail::notify_all(*c);
            }
            else
            {
                ++task->waiting_predecessors;
            }
        }
    }
    return operating_message{};
}

inline operating_message manager::add_after_runtime(function_id target,
                                           std::span<const function_id> predecessors) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    detail::task_record* task = detail::find_any_function(*c, target);
    if (task == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    for (std::size_t i = 0; i < predecessors.size(); ++i)
    {
        if (detail::find_any_function(*c, predecessors[i]) == nullptr)
        {
            return make_om(om_err_not_found.code);
        }
        for (std::size_t j = 0; j < i; ++j)
        {
            if (predecessors[i] == predecessors[j] || predecessors[i] == target)
            {
                return make_om(om_err_invalid_argument.code);
            }
        }
    }
    for (std::size_t i = 0; i < predecessors.size(); ++i)
    {
        detail::task_record* predecessor = detail::find_any_function(*c, predecessors[i]);
        if (predecessor != nullptr && detail::successor_reaches(predecessor, task))
        {
            return make_om(om_err_invalid_argument.code);
        }
    }
    for (std::size_t i = 0; i < predecessors.size(); ++i)
    {
        detail::task_record* predecessor = detail::find_any_function(*c, predecessors[i]);
        if (predecessor != nullptr)
        {
            if (!predecessor->successors.push_back(task))
            {
                return make_om(om_err_out_of_memory.code);
            }
            ++c->successor_links;
            if (predecessor->edges_released)
            {
                // 前驱边已释放过, 不会再有 notify_successors, 新边立即抵消, 否则目标任务永久 blocked。
                detail::notify_all(*c);
            }
            else
            {
                ++task->waiting_predecessors;
            }
        }
    }
    return operating_message{};
}

template <typename Tag>
inline std::uint32_t manager::pending_predecessors(function_id id) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, false);
    if (region == nullptr)
    {
        return 0;
    }
    detail::task_record* task = detail::find_task_any(region, id);
    return task == nullptr ? 0 : task->waiting_predecessors;
}

inline std::uint32_t manager::pending_predecessors_runtime(function_id id) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::task_record* task = detail::find_any_function(*c, id);
    return task == nullptr ? 0 : task->waiting_predecessors;
}

namespace detail
{
inline bool wait_idle_impl(core& c, runtime_region* region, bool has_deadline, double deadline_ns) noexcept
{
    if (region == nullptr)
    {
        return true;
    }
    for (;;)
    {
        {
            std::lock_guard<std::recursive_mutex> lock(c.mutex);
            if (is_shutting_down(c) || region_pending(region) == 0)
            {
                return true;
            }
        }
        if (has_deadline && static_cast<double>(now_ns()) >= deadline_ns)
        {
            return false;
        }
        run_loop_impl(c, region, 0.0, false, true);
        {
            std::unique_lock<std::recursive_mutex> lock(c.mutex);
            if (is_shutting_down(c) || region_pending(region) == 0)
            {
                return true;
            }
            if (has_deadline)
            {
                const double now = static_cast<double>(now_ns());
                if (now >= deadline_ns)
                {
                    return false;
                }
                c.cv.wait_for(lock, std::chrono::microseconds(200));
            }
            else
            {
                c.cv.wait_for(lock, std::chrono::microseconds(200));
            }
        }
    }
}
} // namespace detail

template <typename Tag>
inline void manager::wait_idle() noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return;
    }
    detail::runtime_region* region = nullptr;
    {
        std::lock_guard<std::recursive_mutex> lock(c->mutex);
        region = detail::region_for_tag<Tag>(*c, false);
    }
    detail::wait_idle_impl(*c, region, false, 0.0);
}

template <typename Tag>
inline bool manager::wait_idle_for(double timeout_ns) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return true;
    }
    detail::runtime_region* region = nullptr;
    {
        std::lock_guard<std::recursive_mutex> lock(c->mutex);
        region = detail::region_for_tag<Tag>(*c, false);
    }
    const double deadline_ns = static_cast<double>(detail::now_ns()) + timeout_ns;
    return detail::wait_idle_impl(*c, region, true, deadline_ns);
}

inline void manager::wait_idle_runtime(std::string_view tag_name) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return;
    }
    detail::runtime_region* region = nullptr;
    {
        std::lock_guard<std::recursive_mutex> lock(c->mutex);
        const int id = detail::runtime_tag_id_global(tag_name, false);
        region = id == 0 ? nullptr : detail::find_region(*c, id);
    }
    detail::wait_idle_impl(*c, region, false, 0.0);
}

inline bool manager::wait_idle_for_runtime(std::string_view tag_name, double timeout_ns) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return true;
    }
    detail::runtime_region* region = nullptr;
    {
        std::lock_guard<std::recursive_mutex> lock(c->mutex);
        const int id = detail::runtime_tag_id_global(tag_name, false);
        region = id == 0 ? nullptr : detail::find_region(*c, id);
    }
    const double deadline_ns = static_cast<double>(detail::now_ns()) + timeout_ns;
    return detail::wait_idle_impl(*c, region, true, deadline_ns);
}

template <typename Tag>
inline std::uint64_t manager::pending_count() noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return 0;
    }
    detail::runtime_region* region = detail::find_region_fast(*c, detail::tag_id_of<Tag>());
    return region == nullptr ? 0 : detail::region_pending(region);
}

inline std::uint64_t manager::pending_count_runtime(std::string_view tag_name) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return 0;
    }
    const int id = detail::runtime_tag_id_global(tag_name, false);
    detail::runtime_region* region = id == 0 ? nullptr : detail::find_region_fast(*c, id);
    return region == nullptr ? 0 : detail::region_pending(region);
}

template <typename Tag>
inline void manager::set_observer(typename Tag::observer* observer) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, true);
    if (region == nullptr)
    {
        return;
    }
    region->observer_ctx = observer;
    region->observer_fn = observer == nullptr ? nullptr : &detail::observer_dispatch<typename Tag::observer>;
}

template <task_observer Observer>
inline void manager::set_observer_runtime(std::string_view tag_name, Observer* observer) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::ensure_runtime_tag(*c, tag_name, execution_mode::ordered, true);
    if (region == nullptr)
    {
        return;
    }
    region->observer_ctx = observer;
    region->observer_fn = observer == nullptr ? nullptr : &detail::observer_dispatch<Observer>;
}

template <typename Tag>
inline operating_message manager::run(double deadline_ns) noexcept
{
    if (std::isnan(deadline_ns))
    {
        return this->run<Tag>();
    }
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
    detail::run_loop_impl(*c, region, deadline_ns, false, true);
    return operating_message{};
}

template <typename Tag>
inline operating_message manager::run_for(double budget_ns) noexcept
{
    if (budget_ns <= 0)
    {
        return operating_message{};
    }
    return this->run<Tag>(static_cast<double>(detail::now_ns()) + budget_ns);
}

inline operating_message manager::run_for_runtime(std::string_view tag_name, double budget_ns) noexcept
{
    if (budget_ns <= 0)
    {
        return operating_message{};
    }
    const double deadline_ns = static_cast<double>(detail::now_ns()) + budget_ns;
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
    detail::run_loop_impl(*c, region, deadline_ns, false, true);
    return operating_message{};
}

template <typename Tag>
inline void manager::set_frame_budget(double budget_ns) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, true);
    if (region != nullptr)
    {
        region->frame_budget_ns = budget_ns;
    }
}

template <typename Tag>
inline double manager::frame_budget() noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, false);
    return region == nullptr ? 0.0 : region->frame_budget_ns;
}

inline void manager::set_frame_budget_runtime(std::string_view tag_name, double budget_ns) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::ensure_runtime_tag(*c, tag_name, execution_mode::ordered, true);
    if (region != nullptr)
    {
        region->frame_budget_ns = budget_ns;
    }
}

inline double manager::frame_budget_runtime(std::string_view tag_name) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    const int id = detail::runtime_tag_id_global(tag_name, false);
    detail::runtime_region* region = id == 0 ? nullptr : detail::find_region(*c, id);
    return region == nullptr ? 0.0 : region->frame_budget_ns;
}

template <typename Tag>
inline void manager::run_until_idle() noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return;
    }
    detail::runtime_region* region = nullptr;
    {
        std::lock_guard<std::recursive_mutex> lock(c->mutex);
        region = detail::region_for_tag<Tag>(*c, false);
    }
    if (region != nullptr)
    {
        detail::run_loop_impl(*c, region, 0.0, false, true);
    }
}

template <typename Tag, typename F>
inline bool manager::parallel_for(std::uint64_t begin, std::uint64_t end, std::uint64_t grain, F&& fn,
                         double timeout_ns) noexcept
{
    range_config range;
    range.begin = begin;
    range.end = end;
    range.grain = static_cast<std::uint32_t>(grain);
    const operating_message om = this->add_range<Tag>(std::string_view{}, range, task_config{}, std::forward<F>(fn));
    if (!om.ok())
    {
        return false;
    }
    if (timeout_ns > 0)
    {
        return this->wait_idle_for<Tag>(timeout_ns);
    }
    this->wait_idle<Tag>();
    return true;
}

inline bool resume(resume_token& token) noexcept
{
    void* waiter = token.waiter_.exchange(nullptr, std::memory_order_acq_rel);
    if (waiter == nullptr)
    {
        return false;
    }
    detail::coro_wake_raw(waiter);
    return true;
}

inline operating_message resume_after(resume_token& token, std::chrono::nanoseconds delay) noexcept
{
    void* const waiter = token.waiter_.load(std::memory_order_acquire);
    detail::coroutine_slot* const slot =
        waiter != nullptr ? static_cast<detail::coroutine_slot*>(waiter) : nullptr;
    detail::core* const slot_core = slot != nullptr ? slot->core_ptr.load(std::memory_order_acquire) : nullptr;
    std::unique_lock<std::recursive_mutex> core_lock;
    if (slot_core != nullptr)
    {
        core_lock = std::unique_lock<std::recursive_mutex>(slot_core->mutex);
    }
    detail::runtime_region* const slot_region =
        slot != nullptr ? slot->region.load(std::memory_order_acquire) : nullptr;
    if (slot_region != nullptr &&
        !has_capability(static_cast<tag_capability>(slot_region->caps), tag_capability::timed_wait))
    {
        return make_om(om_err_unsupported_operation.code);
    }
    const std::int64_t count = delay.count();
    const std::uint64_t deadline =
        count <= 0 ? std::uint64_t{0} : detail::now_ns() + static_cast<std::uint64_t>(count);
    token.deadline_ns_.store(deadline, std::memory_order_release);
    if (slot != nullptr)
    {
        slot->deadline_ns.store(deadline == 0 ? detail::now_ns() : deadline, std::memory_order_release);
    }
    if (slot_core != nullptr)
    {
        detail::notify_all(*slot_core);
    }
    core_lock.unlock();
    if (count <= 0)
    {
        (void)resume(token);
    }
    return operating_message{};
}
