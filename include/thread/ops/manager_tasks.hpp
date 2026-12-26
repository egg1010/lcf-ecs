#pragma once
// thread 模块公开接口：任务增删、排序、改标签、派生与切片。

namespace thread
{
inline constexpr msg::code_tag om_err_busy = msg::code_tag{om_error_code("thread_busy")};

namespace detail
{
template <auto Func, typename... BoundArgs>
inline operating_message add_task_with_bound(core& c, runtime_region* region, const task_config& config,
                                             BoundArgs&&... bound_args) noexcept
{
    const function_id fid = function_id_of<Func>();
    dyn_array<task_member> members;
    if (!members.emplace_back())
    {
        return make_om(om_err_out_of_memory.code);
    }
    if (!make_direct_member<Func>(members[0], fid, std::forward<BoundArgs>(bound_args)...))
    {
        return make_om(om_err_invalid_argument.code);
    }
    const bool coro_task = is_coroutine_function_v<Func>();
    if (coro_task && region->threads > 0 && region->coro_threads == 0)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    return add_task_locked(c, region, config, fid, config.instance, std::move(members), coro_task, nullptr,
                           nullptr);
}

inline bool move_task_position(runtime_region* region, task_record* task, std::uint32_t order) noexcept
{
    if (region == nullptr || task == nullptr || region->mode != execution_mode::ordered || order == 0 ||
        order > region->task_entries)
    {
        return false;
    }
    unlink_task(region, task);
    link_at(region, task, order);
    region->cursor = -1;
    region->cursor_task = nullptr;
    return true;
}

inline operating_message reorder_region(runtime_region* region, const task_key* keys, std::size_t count) noexcept
{
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    if (region->mode != execution_mode::ordered)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    if (count > 0 && keys == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    dyn_array<task_record*> all;
    for (task_record* task = region_read_head(region); task != nullptr; task = task->next)
    {
        if (!all.push_back(task))
        {
            return make_om(om_err_out_of_memory.code);
        }
    }
    dyn_array<task_record*> chosen;
    const bool indexed = region->key_tasks == region->task_entries;
    for (std::size_t i = 0; i < count; ++i)
    {
        task_record* hit = nullptr;
        if (indexed)
        {
            hit = region_key_find(region, keys[i].function, keys[i].instance);
        }
        else
        {
            for (std::size_t j = 0; j < all.size(); ++j)
            {
                if (all[j]->has_key(keys[i].function, keys[i].instance))
                {
                    hit = all[j];
                    break;
                }
            }
        }
        if (hit == nullptr)
        {
            return make_om(om_err_not_found.code);
        }
        for (std::size_t j = 0; j < chosen.size(); ++j)
        {
            if (chosen[j] == hit)
            {
                return make_om(om_err_invalid_argument.code);
            }
        }
        if (!chosen.push_back(hit))
        {
            return make_om(om_err_out_of_memory.code);
        }
    }
    if (count > all.size())
    {
        return make_om(om_err_out_of_range.code);
    }
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        bool listed = false;
        for (std::size_t j = 0; j < chosen.size(); ++j)
        {
            if (chosen[j] == all[i])
            {
                listed = true;
                break;
            }
        }
        if (!listed && !chosen.push_back(all[i]))
        {
            return make_om(om_err_out_of_memory.code);
        }
    }
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        unlink_task(region, all[i]);
    }
    for (std::size_t i = 0; i < chosen.size(); ++i)
    {
        link_tail(region, chosen[i]);
    }
    region->cursor = -1;
    region->cursor_task = nullptr;
    return operating_message{};
}
} // namespace detail

template <typename Tag, auto Func, typename... BoundArgs>
inline operating_message manager::add_task(const task_config& config, BoundArgs&&... bound_args) noexcept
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
    detail::note_tag_meta<Tag>();
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, true);
    if (region == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    return detail::add_task_with_bound<Func>(*c, region, config, std::forward<BoundArgs>(bound_args)...);
}

template <auto Func, typename... BoundArgs>
inline operating_message manager::add_task_runtime(std::string_view tag_name, const task_config& config,
                                                   BoundArgs&&... bound_args) noexcept
{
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
    if (region == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    return detail::add_task_with_bound<Func>(*c, region, config, std::forward<BoundArgs>(bound_args)...);
}

template <typename Tag, auto Func>
inline operating_message manager::adjust_order(std::uint32_t order, std::uint32_t instance) noexcept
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
    if (region->mode != execution_mode::ordered)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    detail::task_record* task = detail::find_task(region, detail::function_id_of<Func>(), instance);
    if (task == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    if (order == 0 || order > region->task_entries)
    {
        return make_om(om_err_out_of_range.code);
    }
    (void)detail::move_task_position(region, task, order);
    detail::notify_all(*c);
    return operating_message{};
}

inline operating_message manager::adjust_order_runtime(std::string_view tag_name, function_id function,
                                                       std::uint32_t order) noexcept
{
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
    detail::runtime_region* region = detail::ensure_runtime_tag(*c, tag_name, execution_mode::ordered, false);
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    if (region->mode != execution_mode::ordered)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    detail::task_record* task = detail::find_task(region, function, 0);
    if (task == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    if (order == 0 || order > region->task_entries)
    {
        return make_om(om_err_out_of_range.code);
    }
    (void)detail::move_task_position(region, task, order);
    detail::notify_all(*c);
    return operating_message{};
}

template <typename Callback>
inline void for_each_task_invoke(Callback&& callback, const task_key& key, std::size_t position) noexcept
{
    if constexpr (std::is_invocable_v<Callback&, task_key, std::uint32_t>)
    {
        callback(key, static_cast<std::uint32_t>(position));
    }
    else
    {
        callback(key.function, static_cast<std::uint32_t>(position));
    }
}

template <typename Tag, typename Callback>
inline operating_message manager::for_each_task(Callback&& callback) noexcept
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
    if (region->mode != execution_mode::ordered)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    std::size_t position = 1;
    for (detail::task_record* task = region_read_head(region); task != nullptr; task = task->next)
    {
        for (std::size_t m = 0; m < task->members.size(); ++m)
        {
            task_key key{task->members[m].function, task->instance};
            for_each_task_invoke(callback, key, position);
        }
        ++position;
    }
    return operating_message{};
}

template <typename Callback>
inline operating_message manager::for_each_task_runtime(std::string_view tag_name, Callback&& callback) noexcept
{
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
    detail::runtime_region* region = detail::ensure_runtime_tag(*c, tag_name, execution_mode::ordered, false);
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    if (region->mode != execution_mode::ordered)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    std::size_t position = 1;
    for (detail::task_record* task = region_read_head(region); task != nullptr; task = task->next)
    {
        for (std::size_t m = 0; m < task->members.size(); ++m)
        {
            task_key key{task->members[m].function, task->instance};
            for_each_task_invoke(callback, key, position);
        }
        ++position;
    }
    return operating_message{};
}

template <typename Tag>
inline std::size_t manager::task_count() noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::region_for_tag<Tag>(*c, false);
    return region == nullptr ? 0 : static_cast<std::size_t>(region->task_entries);
}

inline std::size_t manager::task_count_runtime(std::string_view tag_name) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return 0;
    }
    const int tag_id = detail::runtime_tag_id_global(tag_name, false);
    if (tag_id == 0)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::find_region(*c, tag_id);
    return region == nullptr ? 0 : static_cast<std::size_t>(region->task_entries);
}

template <typename Tag, auto... Funcs>
inline operating_message manager::reorder() noexcept
{
    task_key keys[sizeof...(Funcs) == 0 ? 1 : sizeof...(Funcs)]{};
    std::size_t index = 0;
    ((keys[index++] = task_key{detail::function_id_of<Funcs>(), 0}), ...);
    return this->reorder<Tag>(keys, sizeof...(Funcs));
}

template <typename Tag>
inline operating_message manager::reorder(const task_key* tasks, std::size_t count) noexcept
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
    const operating_message om = detail::reorder_region(detail::region_for_tag<Tag>(*c, false), tasks, count);
    // 改序 + 游标复位让任务重新可领取, 必须唤醒。
    detail::notify_all(*c);
    return om;
}

inline operating_message manager::reorder_runtime(std::string_view tag_name, const function_id* functions,
                                                  std::size_t count) noexcept
{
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
    detail::runtime_region* region = detail::ensure_runtime_tag(*c, tag_name, execution_mode::ordered, false);
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    if (count > 0 && functions == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    detail::dyn_array<task_key> keys;
    for (std::size_t i = 0; i < count; ++i)
    {
        if (!keys.push_back(task_key{functions[i], 0}))
        {
            return make_om(om_err_out_of_memory.code);
        }
    }
    const operating_message om = detail::reorder_region(region, keys.data(), count);
    // 改序 + 游标复位让任务重新可领取, 必须唤醒。
    detail::notify_all(*c);
    return om;
}

template <typename Tag, auto Func>
inline operating_message manager::remove_task(std::uint32_t instance) noexcept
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
    detail::task_record* task = detail::find_task(region, detail::function_id_of<Func>(), instance);
    if (task == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    detail::remove_task_locked(*c, region, task);
    return operating_message{};
}

template <typename Tag, auto Func>
inline std::uint32_t manager::remove_task_all() noexcept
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
    std::uint32_t count = 0;
    for (detail::task_record* task = region_read_head(region); task != nullptr;)
    {
        detail::task_record* next = task->next;
        if (task->has_function(detail::function_id_of<Func>()))
        {
            detail::remove_task_locked(*c, region, task);
            ++count;
        }
        task = next;
    }
    return count;
}

inline operating_message manager::remove_task_runtime(std::string_view tag_name, function_id function) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || tag_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    detail::runtime_region* region = detail::ensure_runtime_tag(*c, tag_name, execution_mode::ordered, false);
    if (region == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    detail::task_record* task = detail::find_task(region, function, 0);
    if (task == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    detail::remove_task_locked(*c, region, task);
    return operating_message{};
}

inline std::uint32_t manager::remove_task_all_runtime(std::string_view tag_name, function_id function) noexcept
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
    if (region == nullptr)
    {
        return 0;
    }
    std::uint32_t count = 0;
    for (detail::task_record* task = region_read_head(region); task != nullptr;)
    {
        detail::task_record* next = task->next;
        if (task->has_function(function))
        {
            detail::remove_task_locked(*c, region, task);
            ++count;
        }
        task = next;
    }
    return count;
}
} // namespace thread

namespace thread
{
template <typename Tag, auto... Funcs, typename... BoundArgs>
inline operating_message manager::add_bundle(const task_config& config, BoundArgs&&... bound_args) noexcept
{
    if constexpr (sizeof...(Funcs) == 0)
    {
        return make_om(om_err_invalid_argument.code);
    }
    else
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
        detail::note_tag_meta<Tag>();
        detail::runtime_region* region = detail::region_for_tag<Tag>(*c, true);
        if (region == nullptr)
        {
            return make_om(om_err_out_of_memory.code);
        }
        const function_id ids[] = {detail::function_id_of<Funcs>()...};
        for (std::size_t i = 0; i < sizeof...(Funcs); ++i)
        {
            if (detail::region_has_key(*c, region, ids[i], config.instance, nullptr))
            {
                return make_om(om_err_already_exists.code);
            }
            for (std::size_t j = 0; j < i; ++j)
            {
                if (ids[i] == ids[j])
                {
                    return make_om(om_err_already_exists.code);
                }
            }
        }
        detail::dyn_array<detail::task_member> members;
        if (!members.resize(sizeof...(Funcs)))
        {
            return make_om(om_err_out_of_memory.code);
        }
        std::size_t index = 0;
        bool built = true;
        ((built = built && detail::make_direct_member<Funcs>(members[index], ids[index], bound_args...), ++index),
         ...);
        if (!built)
        {
            return make_om(om_err_invalid_argument.code);
        }
        return detail::add_task_locked(*c, region, config, ids[0], config.instance, std::move(members), false,
                                       nullptr, nullptr);
    }
}

template <typename ToTag>
inline operating_message retag_self(std::uint32_t order = 0) noexcept
{
    detail::core* c = detail::current_core;
    detail::task_record* task = detail::current_task;
    if (c == nullptr || task == nullptr)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    detail::note_tag_meta<ToTag>();
    detail::runtime_region* target = detail::region_for_tag<ToTag>(*c, true);
    if (target == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    return detail::retag_execute_locked(*c, task, target, order);
}

template <typename FromTag, typename ToTag, auto Func>
inline operating_message manager::retag_task(std::uint32_t order, std::uint32_t instance) noexcept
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
    detail::runtime_region* from = detail::region_for_tag<FromTag>(*c, false);
    if (from == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    detail::task_record* task = detail::find_task(from, detail::function_id_of<Func>(), instance);
    if (task == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    detail::note_tag_meta<ToTag>();
    detail::runtime_region* target = detail::region_for_tag<ToTag>(*c, true);
    if (target == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    return detail::retag_execute_locked(*c, task, target, order);
}

inline operating_message retag_self_runtime(std::string_view tag_name, std::uint32_t order = 0) noexcept
{
    detail::core* c = detail::current_core;
    detail::task_record* task = detail::current_task;
    if (c == nullptr || task == nullptr)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    if (tag_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    detail::runtime_region* target = detail::ensure_runtime_tag(*c, tag_name, execution_mode::ordered, true);
    if (target == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    return detail::retag_execute_locked(*c, task, target, order);
}

inline operating_message manager::retag_task_runtime(std::string_view from_tag_name, function_id function,
                                                     std::string_view to_tag_name, std::uint32_t order,
                                                     std::uint32_t instance) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || from_tag_name.empty() || to_tag_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    const int from_id = detail::runtime_tag_id_global(from_tag_name, false);
    detail::runtime_region* from = from_id == 0 ? nullptr : detail::find_region(*c, from_id);
    if (from == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    detail::task_record* task = detail::find_task(from, function, instance);
    if (task == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    detail::runtime_region* target = detail::ensure_runtime_tag(*c, to_tag_name, execution_mode::ordered, true);
    if (target == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    return detail::retag_execute_locked(*c, task, target, order);
}

template <typename FromTag, auto Func>
inline operating_message manager::retag_task_to_runtime(std::string_view to_tag_name, std::uint32_t order,
                                                        std::uint32_t instance) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || to_tag_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    detail::runtime_region* from = detail::region_for_tag<FromTag>(*c, false);
    if (from == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    detail::task_record* task = detail::find_task(from, detail::function_id_of<Func>(), instance);
    if (task == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    detail::runtime_region* target = detail::ensure_runtime_tag(*c, to_tag_name, execution_mode::ordered, true);
    if (target == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    return detail::retag_execute_locked(*c, task, target, order);
}

template <typename ToTag, auto Func>
inline operating_message manager::retag_task_from_runtime(std::string_view from_tag_name, std::uint32_t order,
                                                          std::uint32_t instance) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || from_tag_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    const int from_id = detail::runtime_tag_id_global(from_tag_name, false);
    detail::runtime_region* from = from_id == 0 ? nullptr : detail::find_region(*c, from_id);
    if (from == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    detail::task_record* task = detail::find_task(from, detail::function_id_of<Func>(), instance);
    if (task == nullptr)
    {
        return make_om(om_err_not_found.code);
    }
    detail::note_tag_meta<ToTag>();
    detail::runtime_region* target = detail::region_for_tag<ToTag>(*c, true);
    if (target == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    return detail::retag_execute_locked(*c, task, target, order);
}

namespace detail
{
template <typename F, typename... Args>
inline function_id sliced_function_id() noexcept
{
    static const function_id id = next_function_id();
    return id;
}

template <typename F, typename... Args>
struct sliced_invoker
{
    F fn;
    std::tuple<std::decay_t<Args>...> args;

    void operator()() noexcept
    {
        current_slice_result = std::apply(
            [this](auto&&... values) -> bool {
                return this->fn(*current_slice, std::forward<decltype(values)>(values)...);
            },
            args);
    }
};
} // namespace detail

template <typename Tag, typename F, typename... Args>
inline operating_message manager::add_sliced(const task_config& config, F&& fn, Args&&... args) noexcept
{
    using func_type = std::decay_t<F>;
    if constexpr (!std::is_invocable_r_v<bool, func_type&, slice, Args...>)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    else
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
        detail::note_tag_meta<Tag>();
        detail::runtime_region* region = detail::region_for_tag<Tag>(*c, true);
        if (region == nullptr)
        {
            return make_om(om_err_out_of_memory.code);
        }
        const function_id fid = detail::sliced_function_id<func_type, Args...>();
        detail::dyn_array<detail::task_member> members;
        if (!members.emplace_back())
        {
            return make_om(om_err_out_of_memory.code);
        }
        members[0].function = fid;
        detail::sliced_invoker<func_type, Args...> inv{std::forward<F>(fn),
                                                       std::tuple<std::decay_t<Args>...>(std::forward<Args>(args)...)};
        if (!members[0].body.bind(std::move(inv)))
        {
            return make_om(om_err_out_of_memory.code);
        }
        detail::task_record* out = nullptr;
        operating_message om = detail::add_task_locked(*c, region, config, fid, config.instance, std::move(members),
                                                       false, nullptr, &out);
        if (om.ok() && out != nullptr)
        {
            out->is_sliced = true;
            out->slice_ns = tag_slice_ns<Tag>();
        }
        return om;
    }
}

namespace detail
{
template <typename Tag, auto Func, typename... BoundArgs>
inline operating_message spawn_impl(manager& self, const task_config& config, BoundArgs&&... bound_args) noexcept
{
    detail::core* c = self.core_ptr();
    if (c == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    if (detail::is_shutting_down(*c))
    {
        return make_om(om_err_shutting_down.code);
    }
    if (detail::current_task == nullptr || detail::current_core != c)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    note_tag_meta<Tag>();
    runtime_region* region = region_for_tag<Tag>(*c, true);
    if (region == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    task_config cfg = config;
    cfg.order = 0;
    const function_id fid = function_id_of<Func>();
    std::uint32_t inst = 0;
    while (region_has_key(*c, region, fid, inst, nullptr))
    {
        ++inst;
    }
    cfg.instance = inst;
    dyn_array<detail::task_member> members;
    if (!members.emplace_back())
    {
        return make_om(om_err_out_of_memory.code);
    }
    if (!make_direct_member<Func>(members[0], fid, std::forward<BoundArgs>(bound_args)...))
    {
        return make_om(om_err_invalid_argument.code);
    }
    task_record* out = nullptr;
    operating_message om = add_task_locked(*c, region, cfg, fid, inst, std::move(members), false, nullptr, &out);
    if (om.ok() && out != nullptr)
    {
        out->parent = detail::current_task;
        ++detail::current_task->children_remaining;
    }
    return om;
}
} // namespace detail

template <typename Tag, auto Func, typename... BoundArgs>
inline operating_message manager::spawn(BoundArgs&&... bound_args) noexcept
{
    task_config config{};
    return detail::spawn_impl<Tag, Func>(*this, config, std::forward<BoundArgs>(bound_args)...);
}

template <typename Tag, auto Func, typename... BoundArgs>
inline operating_message manager::spawn(const task_config& config, BoundArgs&&... bound_args) noexcept
{
    return detail::spawn_impl<Tag, Func>(*this, config, std::forward<BoundArgs>(bound_args)...);
}

template <typename Tag, typename... BoundArgs>
inline operating_message manager::spawn_runtime(std::string_view tag_name, function_id function,
                                                BoundArgs&&... bound_args) noexcept
{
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
    if (detail::current_task == nullptr || detail::current_core != c)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    detail::runtime_region* region = detail::ensure_runtime_tag(*c, tag_name, execution_mode::ordered, true);
    if (region == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    detail::function_entry entry = detail::find_function(function);
    if (!entry.valid)
    {
        return make_om(om_err_not_found.code);
    }
    task_config cfg{};
    std::uint32_t inst = 0;
    while (detail::region_has_key(*c, region, function, inst, nullptr))
    {
        ++inst;
    }
    cfg.instance = inst;
    detail::dyn_array<detail::task_member> members;
    if (!members.emplace_back())
    {
        return make_om(om_err_out_of_memory.code);
    }
    if (!detail::make_registry_member(members[0], function, entry, std::forward<BoundArgs>(bound_args)...))
    {
        return make_om(om_err_invalid_argument.code);
    }
    detail::task_record* out = nullptr;
    operating_message om = detail::add_task_locked(*c, region, cfg, function, inst, std::move(members), false,
                                                   nullptr, &out);
    if (om.ok() && out != nullptr)
    {
        out->parent = detail::current_task;
        ++detail::current_task->children_remaining;
    }
    return om;
}

inline operating_message manager::wait_children() noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr || detail::current_task == nullptr || detail::current_core != c)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    while (true)
    {
        std::size_t subscription_count = 0;
        {
            std::lock_guard<std::recursive_mutex> lock(c->mutex);
            if (detail::current_task->children_remaining == 0)
            {
                return operating_message{};
            }
            if (detail::is_shutting_down(*c))
            {
                return make_om(om_err_shutting_down.code);
            }
            if (detail::current_thread != nullptr)
            {
                subscription_count = detail::current_thread->subscriptions.size();
            }
            else if (detail::current_task->region != nullptr)
            {
                subscription_count = 1;
            }
        }
        bool did = false;
        if (subscription_count > 0)
        {
            for (std::size_t i = 0; i < subscription_count; ++i)
            {
                detail::runtime_region* region = nullptr;
                std::uint32_t saved_ordered_running = 0;
                bool saved_external_owner = false;
                {
                    std::lock_guard<std::recursive_mutex> lock(c->mutex);
                    if (detail::current_thread != nullptr)
                    {
                        if (i >= detail::current_thread->subscriptions.size())
                        {
                            break;
                        }
                        region = detail::find_region(*c, detail::current_thread->subscriptions[i]);
                    }
                    else
                    {
                        region = detail::current_task->region;
                    }
                    if (region == nullptr)
                    {
                        continue;
                    }
                    saved_ordered_running = region->ordered_running;
                    if (saved_ordered_running > 0)
                    {
                        region->ordered_running = 0;
                    }
                    saved_external_owner = region->external_owner;
                    if (saved_external_owner)
                    {
                        region->external_owner = false;
                    }
                }
                const bool ran = detail::run_loop_impl(*c, region, 0.0, true, false);
                if (saved_ordered_running > 0 || saved_external_owner)
                {
                    std::lock_guard<std::recursive_mutex> lock(c->mutex);
                    if (saved_ordered_running > 0)
                    {
                        region->ordered_running = saved_ordered_running;
                    }
                    if (saved_external_owner)
                    {
                        region->external_owner = true;
                    }
                }
                if (ran)
                {
                    did = true;
                }
            }
        }
        if (!did)
        {
            std::unique_lock<std::recursive_mutex> lock(c->mutex);
            c->cv.wait_for(lock, std::chrono::microseconds(200), [&] {
                return detail::current_task->children_remaining == 0 || c->shutting_down.load(std::memory_order_acquire);
            });
        }
    }
}

inline operating_message manager::wait_children_runtime() noexcept
{
    return this->wait_children();
}
} // namespace thread
