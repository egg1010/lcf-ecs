#pragma once
// thread 模块公开接口：异步结果槽、then 与等待。

namespace detail
{
template <typename F, typename... Args>
struct async_producer
{
    async_slot<async_result_of<F, Args...>>* slot = nullptr;
    std::decay_t<F> fn;
    std::tuple<std::decay_t<Args>...> args;

    async_producer(async_slot<async_result_of<F, Args...>>* s, F&& f, Args&&... a)
        : slot(s), fn(std::forward<F>(f)), args(std::forward<Args>(a)...)
    {
    }

    void operator()() noexcept
    {
        if (slot->cancel_requested())
        {
            async_ops::publish_cancelled(*slot, make_om(om_err_cancelled.code));
            return;
        }
        using result_type = std::invoke_result_t<std::decay_t<F>&, std::decay_t<Args>...>;
        if constexpr (std::is_void_v<result_type>)
        {
            std::apply(fn, std::move(args));
            slot->set();
        }
        else if constexpr (std::is_same_v<std::remove_cvref_t<result_type>, operating_message>)
        {
            operating_message om = std::apply(fn, std::move(args));
            if (om.ok())
            {
                slot->set();
            }
            else
            {
                slot->fail(om);
            }
        }
#if LCF_THREAD_COROUTINE
        else if constexpr (std::is_same_v<std::remove_cvref_t<result_type>, task>)
        {
            task t = std::apply(fn, std::move(args));
            if (current_coro_target != nullptr && t.valid())
            {
                auto handle = t.release();
                current_coro_target->coro.handle = handle;
                handle.promise().slot = &current_coro_target->coro;
            }
        }
#endif
        else
        {
            slot->set(std::apply(fn, std::move(args)));
        }
    }
};

inline operating_message async_fail_slot(async_slot_base& slot, msg::code_tag code) noexcept
{
    operating_message om = make_om(code);
    async_ops::publish_failed(slot, om);
    return om;
}

template <typename F, typename... Args>
inline operating_message async_run_submit(core& c, runtime_region* region, const task_config& config,
                                          async_slot<async_result_of<F, Args...>>& slot, F&& fn,
                                          Args&&... args) noexcept
{
    if (region == nullptr)
    {
        return async_fail_slot(slot, om_err_invalid_argument);
    }
    dyn_array<task_member> members;
    if (!members.emplace_back())
    {
        return async_fail_slot(slot, om_err_out_of_memory);
    }
    const function_id fid = next_function_id();
    members[0].function = fid;
    using producer_type = async_producer<F, Args...>;
    if (!members[0].body.bind(producer_type(&slot, std::forward<F>(fn), std::forward<Args>(args)...)))
    {
        return async_fail_slot(slot, om_err_out_of_memory);
    }
#if LCF_THREAD_COROUTINE
    const bool coro_task =
        std::is_same_v<std::remove_cvref_t<std::invoke_result_t<std::decay_t<F>&, std::decay_t<Args>...>>, task>;
#else
    const bool coro_task = false;
#endif
    if (coro_task && region->threads > 0 && region->coro_threads == 0)
    {
        return async_fail_slot(slot, om_err_unsupported_operation);
    }
    task_record* out = nullptr;
    operating_message om = add_task_locked(c, region, config, fid, config.instance, std::move(members), coro_task,
                                            &slot.base(), &out);
    if (!om.ok())
    {
        async_ops::publish_failed(slot, om);
        return om;
    }
    return operating_message{};
}
} // namespace detail

template <typename Tag, typename F, typename... Args>
inline operating_message manager::async_run(async_slot<async_result_of<F, Args...>>& slot, F&& fn,
                                            Args&&... args) noexcept
{
    return this->async_run<Tag>(slot, task_config{}, std::forward<F>(fn), std::forward<Args>(args)...);
}

template <typename Tag, typename F, typename... Args>
inline operating_message manager::async_run(async_slot<async_result_of<F, Args...>>& slot,
                                            const task_config& config, F&& fn, Args&&... args) noexcept
{
    detail::core* c = (*this).core_ptr();
    if (!detail::async_ops::begin(slot))
    {
        return make_om(om_err_already_exists.code);
    }
    if (c == nullptr)
    {
        return detail::async_fail_slot(slot, om_err_invalid_argument);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return detail::async_fail_slot(slot, om_err_shutting_down);
    }
    detail::note_tag_meta<Tag>();
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, true);
    return detail::async_run_submit<F, Args...>(*c, region, config, slot, std::forward<F>(fn),
                                                std::forward<Args>(args)...);
}

template <typename F, typename... Args>
inline operating_message manager::async_run_runtime(std::string_view tag_name,
                                                    async_slot<async_result_of<F, Args...>>& slot, F&& fn,
                                                    Args&&... args) noexcept
{
    return this->async_run_runtime(tag_name, slot, task_config{}, std::forward<F>(fn),
                                   std::forward<Args>(args)...);
}

template <typename F, typename... Args>
inline operating_message manager::async_run_runtime(std::string_view tag_name,
                                                    async_slot<async_result_of<F, Args...>>& slot,
                                                    const task_config& config, F&& fn, Args&&... args) noexcept
{
    detail::core* c = (*this).core_ptr();
    if (!detail::async_ops::begin(slot))
    {
        return make_om(om_err_already_exists.code);
    }
    if (c == nullptr || tag_name.empty())
    {
        return detail::async_fail_slot(slot, om_err_invalid_argument);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return detail::async_fail_slot(slot, om_err_shutting_down);
    }
    detail::runtime_region* region = detail::ensure_runtime_tag(*c, tag_name, execution_mode::ordered, true);
    return detail::async_run_submit<F, Args...>(*c, region, config, slot, std::forward<F>(fn),
                                                std::forward<Args>(args)...);
}

namespace detail
{
template <typename F, typename... Args>
struct then_invoker
{
    const async_slot_base* slot = nullptr;
    bool ok_only = false;
    std::decay_t<F> fn;
    std::tuple<std::decay_t<Args>...> args;

    void operator()() noexcept
    {
        if (ok_only && slot->state() != async_state::ready)
        {
            return;
        }
        std::apply(fn, std::move(args));
    }
};

template <typename F, typename... Args>
inline operating_message then_submit(core& c, runtime_region* region, const async_slot_base& slot, bool ok_only,
                                     std::string_view name, F&& fn, Args&&... args) noexcept
{
    (void)name;
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    task_record* predecessor = nullptr;
    if (!slot.ready())
    {
        if (slot.producer() == 0)
        {
            return make_om(om_err_invalid_argument.code);
        }
        predecessor = find_task_by_id(c, slot.producer());
        if (predecessor == nullptr)
        {
            return make_om(om_err_not_found.code);
        }
    }
    dyn_array<task_member> members;
    if (!members.emplace_back())
    {
        return make_om(om_err_out_of_memory.code);
    }
    const function_id fid = next_function_id();
    members[0].function = fid;
    if (!members[0].body.bind(then_invoker<F, Args...>{&slot, ok_only, std::forward<F>(fn),
                                                        std::tuple<std::decay_t<Args>...>(std::forward<Args>(args)...)}))
    {
        return make_om(om_err_out_of_memory.code);
    }
    task_record* out = nullptr;
    operating_message om = add_task_locked(c, region, task_config{}, fid, 0, std::move(members), false, nullptr, &out);
    if (!om.ok())
    {
        return om;
    }
    if (!slot.ready() && predecessor != nullptr)
    {
        if (!predecessor->successors.push_back(out))
        {
            detach_task(c, out);
            return make_om(om_err_out_of_memory.code);
        }
        ++c.successor_links;
        ++out->waiting_predecessors;
    }
    return operating_message{};
}
} // namespace detail

template <typename ToTag, typename F, typename... Args>
inline operating_message manager::then(const async_slot_base& slot, std::string_view name, F&& fn,
                                       Args&&... args) noexcept
{
    detail::core* c = (*this).core_ptr();
    if (c == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    detail::note_tag_meta<ToTag>();
    detail::runtime_region* region = detail::region_for_tag<ToTag>(*c, true);
    return detail::then_submit(*c, region, slot, false, name, std::forward<F>(fn), std::forward<Args>(args)...);
}

template <typename ToTag, typename F, typename... Args>
inline operating_message manager::then_ok(const async_slot_base& slot, std::string_view name, F&& fn,
                                          Args&&... args) noexcept
{
    detail::core* c = (*this).core_ptr();
    if (c == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    detail::note_tag_meta<ToTag>();
    detail::runtime_region* region = detail::region_for_tag<ToTag>(*c, true);
    return detail::then_submit(*c, region, slot, true, name, std::forward<F>(fn), std::forward<Args>(args)...);
}

template <typename F, typename... Args>
inline operating_message manager::then_runtime(std::string_view tag_name, const async_slot_base& slot,
                                               std::string_view name, F&& fn, Args&&... args) noexcept
{
    detail::core* c = (*this).core_ptr();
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
    return detail::then_submit(*c, region, slot, false, name, std::forward<F>(fn), std::forward<Args>(args)...);
}

template <typename F, typename... Args>
inline operating_message manager::then_ok_runtime(std::string_view tag_name, const async_slot_base& slot,
                                                  std::string_view name, F&& fn, Args&&... args) noexcept
{
    detail::core* c = (*this).core_ptr();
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
    return detail::then_submit(*c, region, slot, true, name, std::forward<F>(fn), std::forward<Args>(args)...);
}

inline operating_message wait(async_slot_base& slot) noexcept
{
    if (detail::current_thread != nullptr)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    while (!slot.ready())
    {
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    return slot.error();
}

inline operating_message wait_for(async_slot_base& slot, std::chrono::nanoseconds ns) noexcept
{
    if (detail::current_thread != nullptr)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    const std::int64_t count = ns.count();
    const std::uint64_t deadline = detail::now_ns() + static_cast<std::uint64_t>(count < 0 ? 0 : count);
    while (!slot.ready())
    {
        if (detail::now_ns() >= deadline)
        {
            return make_om(om_err_timeout.code);
        }
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    return slot.error();
}

inline operating_message wait_runtime(async_slot_base& slot) noexcept
{
    return wait(slot);
}

template <auto Func>
inline function_id function_id_of() noexcept
{
    return detail::function_id_of<Func>();
}
} // namespace thread
