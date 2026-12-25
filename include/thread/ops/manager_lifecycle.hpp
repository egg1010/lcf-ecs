#pragma once
// thread 模块公开接口：manager 生命周期、线程创建与标签管理。

namespace thread
{
namespace detail
{
inline operating_message thread_error(msg::code_tag code) noexcept
{
    return make_om(code.code);
}

inline bool is_shutting_down(const core& c) noexcept
{
    return c.shutting_down.load(std::memory_order_acquire);
}

inline operating_message check_open(core& c) noexcept
{
    return is_shutting_down(c) ? make_om(om_err_shutting_down.code) : operating_message{};
}

inline operating_message shutdown_core(core& c) noexcept;
inline void destroy_core(core& c) noexcept;
} // namespace detail

inline detail::core& detail::core_of(manager& self) noexcept
{
    return *self.core_ptr();
}

inline manager::manager() noexcept
{
    core_ = detail::heap_allocate_object<detail::core>();
    if (core_ != nullptr)
    {
        core_->heap_lane_id = static_cast<int>(detail::next_heap_lane_index());
    }
}

inline manager::~manager()
{
    if (core_ != nullptr)
    {
        detail::shutdown_core(*core_);
        detail::destroy_core(*core_);
        detail::heap_release_object(core_);
        core_ = nullptr;
    }
}

namespace detail
{
inline operating_message shutdown_core(core& c) noexcept
{
    if (!c.shutting_down.exchange(true, std::memory_order_acq_rel))
    {
        std::lock_guard<std::recursive_mutex> lock(c.mutex);
        c.closing = true;
        for (std::size_t i = 0; i < c.threads.size(); ++i)
        {
            thread_state* state = c.threads[i]->thread.state_ptr();
            if (state != nullptr)
            {
                state->stop_requested.store(true, std::memory_order_release);
            }
        }
        notify_all(c);
    }
    for (std::size_t i = 0; i < c.threads.size(); ++i)
    {
        thread_state* state = c.threads[i]->thread.state_ptr();
        if (state != nullptr && state->worker.joinable() &&
            state->worker.get_id() != std::this_thread::get_id())
        {
            state->worker.join();
        }
    }
    reclaim_removed_tasks(c);
    return operating_message{};
}

inline void destroy_core(core& c) noexcept
{
    c.tasks.destroy_all();
    for (std::size_t i = 0; i < c.regions.size(); ++i)
    {
        heap_release_object(c.regions[i]->planned_snapshot);
        for (std::size_t b = 0; b < c.regions[i]->block_alloc.size(); ++b)
        {
            heap_release_object(c.regions[i]->block_alloc[b]);
        }
        block_retire* retire = c.regions[i]->retired;
        while (retire != nullptr)
        {
            block_retire* next = retire->next;
            heap_release_object(retire);
            retire = next;
        }
        heap_release_array(c.regions[i]->epochs, 64);
        heap_release_object(c.regions[i]);
    }
    c.regions.clear();
    for (std::size_t i = 0; i < c.threads.size(); ++i)
    {
        thread_state* state = c.threads[i]->thread.state_ptr();
        heap_release_object(c.threads[i]);
        heap_release_object(state);
    }
    c.threads.clear();
}
} // namespace detail

inline void manager::shutdown() noexcept
{
    if (this->core_ptr() != nullptr)
    {
        detail::shutdown_core(*this->core_ptr());
    }
}

inline void manager::shutdown_runtime() noexcept
{
    this->shutdown();
}

namespace detail
{
inline operating_message post_shutdown_error(core& c) noexcept
{
    return is_shutting_down(c) ? make_om(om_err_shutting_down.code) : operating_message{};
}
} // namespace detail
} // namespace thread

namespace thread
{
namespace detail
{
struct tag_meta_record
{
    int tag_id = 0;
    execution_mode mode = execution_mode::ordered;
    std::uint32_t caps = 0;
    bool auto_merge = true;
    std::uint32_t max_pending = 0;
};

inline std::mutex& tag_meta_mutex() noexcept
{
    static std::mutex mutex;
    return mutex;
}

inline dyn_array<tag_meta_record>& tag_meta_records() noexcept
{
    static dyn_array<tag_meta_record> records;
    return records;
}

template <typename Tag>
inline void note_tag_meta() noexcept
{
    static const bool once = []() noexcept {
        tag_meta_record record;
        record.tag_id = tag_id_of<Tag>();
        record.mode = tag_mode<Tag>();
        record.caps = static_cast<std::uint32_t>(tag_capabilities<Tag>());
        record.auto_merge = tag_auto_merge<Tag>();
        record.max_pending = tag_max_pending<Tag>();
        std::lock_guard<std::mutex> lock(tag_meta_mutex());
        (void)tag_meta_records().push_back(record);
        return true;
    }();
    (void)once;
}

inline tag_meta_record* find_tag_meta(int tag_id) noexcept
{
    std::lock_guard<std::mutex> lock(tag_meta_mutex());
    for (std::size_t i = 0; i < tag_meta_records().size(); ++i)
    {
        if (tag_meta_records()[i].tag_id == tag_id)
        {
            return &tag_meta_records()[i];
        }
    }
    return nullptr;
}

inline runtime_region* ensure_region_for_subscription(core& c, int tag_id) noexcept
{
    runtime_region* region = find_region(c, tag_id);
    if (region != nullptr)
    {
        return region;
    }
    tag_meta_record* meta = find_tag_meta(tag_id);
    if (meta != nullptr)
    {
        return ensure_region(c, tag_id, meta->mode, meta->caps, meta->auto_merge, meta->max_pending);
    }
    return ensure_region(c, tag_id);
}

inline basic_thread create_thread_state(int tag_id, std::string_view thread_name, bool enable_coroutine,
                                        thread_hooks hooks) noexcept
{
    if (thread_name.empty())
    {
        return basic_thread{};
    }
    thread_state* state = heap_allocate_object<thread_state>();
    if (state == nullptr)
    {
        return basic_thread{};
    }
    state->tag_id = tag_id;
    state->name.assign(thread_name.data(), thread_name.size());
    state->coroutine_enabled = enable_coroutine;
    state->hooks = hooks;
    if (!state->subscriptions.push_back(tag_id))
    {
        heap_release_object(state);
        return basic_thread{};
    }
    return make_basic_thread(state);
}

inline operating_message add_thread_impl(core& c, int tag_id, std::string_view thread_name,
                                          basic_thread&& thread) noexcept
{
    thread_state* state = thread.state_ptr();
    if (state == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    if (state->tag_id != tag_id || state->name != thread_name)
    {
        return make_om(om_err_type_mismatch.code);
    }
    if (state->core_ptr != nullptr || state->started)
    {
        return make_om(om_err_already_exists.code);
    }
    for (std::size_t i = 0; i < c.threads.size(); ++i)
    {
        thread_state* existing = c.threads[i]->thread.state_ptr();
        if (existing != nullptr && existing->tag_id == tag_id && existing->name == state->name &&
            !existing->exited)
        {
            return make_om(om_err_already_exists.code);
        }
    }
    thread_entry* entry = heap_allocate_object<thread_entry>();
    if (entry == nullptr)
    {
        return make_om(om_err_out_of_memory.code);
    }
    entry->thread = std::move(thread);
    if (!c.threads.push_back(entry))
    {
        heap_release_object(entry);
        return make_om(om_err_out_of_memory.code);
    }
    for (std::size_t i = 0; i < state->subscriptions.size(); ++i)
    {
        runtime_region* region = ensure_region_for_subscription(c, state->subscriptions[i]);
        if (region == nullptr)
        {
            (void)c.threads.erase_at(c.threads.size() - 1);
            heap_release_object(entry);
            return make_om(om_err_out_of_memory.code);
        }
        ++region->threads;
        if (state->coroutine_enabled)
        {
            ++region->coro_threads;
        }
    }
    state->core_ptr = &c;
    state->thread_index = c.next_thread_index++;
    for (std::size_t i = 0; i < state->subscriptions.size(); ++i)
    {
        runtime_region* region = find_region(c, state->subscriptions[i]);
        if (region != nullptr && state->thread_index < region->epoch_capacity)
        {
            region->epochs[state->thread_index].active_version.store(
                region->version.load(std::memory_order_acquire), std::memory_order_release);
        }
    }
    state->started = true;
    try
    {
        state->worker = std::thread([core_ptr = &c, state]() noexcept { worker_loop(*core_ptr, state); });
    }
    catch (...)
    {
        return make_om(om_err_spawn_failed.code);
    }
    return operating_message{};
}

template <typename Tag>
inline basic_thread basic_thread::create(std::string_view thread_name, bool enable_coroutine) noexcept
{
    detail::note_tag_meta<Tag>();
    return detail::create_thread_state(detail::tag_id_of<Tag>(), thread_name, enable_coroutine, thread_hooks{});
}

template <typename Tag>
inline basic_thread basic_thread::create(std::string_view thread_name, thread_hooks hooks) noexcept
{
    detail::note_tag_meta<Tag>();
    return detail::create_thread_state(detail::tag_id_of<Tag>(), thread_name, false, hooks);
}

inline basic_thread basic_thread::create_runtime(std::string_view tag_name, std::string_view thread_name,
                                                 bool enable_coroutine) noexcept
{
    if (tag_name.empty() || thread_name.empty())
    {
        return basic_thread{};
    }
    const int tag_id = detail::runtime_tag_id_global(tag_name, true);
    if (tag_id == 0)
    {
        return basic_thread{};
    }
    return detail::create_thread_state(tag_id, thread_name, enable_coroutine, thread_hooks{});
}

inline basic_thread basic_thread::create_runtime(std::string_view tag_name, std::string_view thread_name,
                                                 thread_hooks hooks) noexcept
{
    if (tag_name.empty() || thread_name.empty())
    {
        return basic_thread{};
    }
    const int tag_id = detail::runtime_tag_id_global(tag_name, true);
    if (tag_id == 0)
    {
        return basic_thread{};
    }
    return detail::create_thread_state(tag_id, thread_name, false, hooks);
}
} // namespace detail

template <typename Tag>
inline operating_message manager::add_thread(std::string_view thread_name, basic_thread&& thread) noexcept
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
    return detail::add_thread_impl(*c, detail::tag_id_of<Tag>(), thread_name, std::move(thread));
}

inline operating_message manager::add_thread_runtime(std::string_view tag_name, std::string_view thread_name,
                                                     basic_thread&& thread) noexcept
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
    const int tag_id = detail::runtime_tag_id_global(tag_name, true);
    if (tag_id == 0)
    {
        return make_om(om_err_invalid_argument.code);
    }
    return detail::add_thread_impl(*c, tag_id, thread_name, std::move(thread));
}

namespace detail
{
template <typename... Tags>
inline operating_message basic_thread::subscribe_tags() noexcept
{
    detail::thread_state* state = this->state_ptr();
    if (state == nullptr || state->core_ptr != nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    operating_message result{};
    auto add_one = [&](int tag_id) noexcept -> operating_message {
        if (detail::contains_subscription(state, tag_id))
        {
            return make_om(om_err_already_exists.code);
        }
        if (!state->subscriptions.push_back(tag_id))
        {
            return make_om(om_err_out_of_memory.code);
        }
        return operating_message{};
    };
    (([&]() noexcept {
        if (result.ok())
        {
            detail::note_tag_meta<Tags>();
            result = add_one(detail::tag_id_of<Tags>());
        }
    }()), ...);
    return result;
}

inline operating_message basic_thread::subscribe_tags_runtime(const std::string_view* tag_names,
                                                              std::size_t count) noexcept
{
    if (this->state_ptr() == nullptr || count == 0 || tag_names == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    detail::thread_state* state = this->state_ptr();
    if (state->core_ptr != nullptr)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    for (std::size_t i = 0; i < count; ++i)
    {
        if (tag_names[i].empty())
        {
            return make_om(om_err_invalid_argument.code);
        }
        const int tag_id = detail::runtime_tag_id_global(tag_names[i], true);
        if (tag_id == 0)
        {
            return make_om(om_err_invalid_argument.code);
        }
        if (detail::contains_subscription(state, tag_id))
        {
            return make_om(om_err_already_exists.code);
        }
        if (!state->subscriptions.push_back(tag_id))
        {
            return make_om(om_err_out_of_memory.code);
        }
    }
    return operating_message{};
}

template <typename Tag>
inline operating_message basic_thread::unsubscribe_tag() noexcept
{
    detail::thread_state* state = this->state_ptr();
    if (state == nullptr)
    {
        return make_om(om_err_invalid_argument.code);
    }
    // 已挂入 manager 的线程订阅冻结: 与 subscribe_tags 一致, 避免运行期并发改写
    if (state->core_ptr != nullptr)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    const int id = detail::tag_id_of<Tag>();
    if (state->tag_id == id)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    for (std::size_t i = 0; i < state->subscriptions.size(); ++i)
    {
        if (state->subscriptions[i] == id)
        {
            (void)state->subscriptions.erase_at(i);
            return operating_message{};
        }
    }
    return make_om(om_err_not_found.code);
}

inline operating_message basic_thread::unsubscribe_tag_runtime(std::string_view tag_name) noexcept
{
    detail::thread_state* state = this->state_ptr();
    if (state == nullptr || tag_name.empty())
    {
        return make_om(om_err_invalid_argument.code);
    }
    // 已挂入 manager 的线程订阅冻结: 与 subscribe_tags_runtime 一致, 避免运行期并发改写
    if (state->core_ptr != nullptr)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    const int id = detail::runtime_tag_id_global(tag_name, false);
    if (id == 0)
    {
        return make_om(om_err_not_found.code);
    }
    if (state->tag_id == id)
    {
        return make_om(om_err_unsupported_operation.code);
    }
    for (std::size_t i = 0; i < state->subscriptions.size(); ++i)
    {
        if (state->subscriptions[i] == id)
        {
            (void)state->subscriptions.erase_at(i);
            return operating_message{};
        }
    }
    return make_om(om_err_not_found.code);
}

inline basic_thread* find_thread_impl(core& c, int tag_id, std::string_view thread_name) noexcept
{
    if (thread_name.empty())
    {
        return nullptr;
    }
    for (std::size_t i = 0; i < c.threads.size(); ++i)
    {
        thread_state* state = c.threads[i]->thread.state_ptr();
        if (state != nullptr && !state->exited && state->name == thread_name &&
            contains_subscription(state, tag_id))
        {
            return &c.threads[i]->thread;
        }
    }
    return nullptr;
}
} // namespace detail

template <typename Tag>
inline basic_thread* manager::find_thread(std::string_view thread_name) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return nullptr;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    return detail::find_thread_impl(*c, detail::tag_id_of<Tag>(), thread_name);
}

inline basic_thread* manager::find_thread_runtime(std::string_view tag_name,
                                                  std::string_view thread_name) noexcept
{
    detail::core* c = this->core_ptr();
    if (c == nullptr)
    {
        return nullptr;
    }
    const int tag_id = detail::runtime_tag_id_global(tag_name, false);
    if (tag_id == 0)
    {
        return nullptr;
    }
    std::lock_guard<std::recursive_mutex> lock(c->mutex);
    return detail::find_thread_impl(*c, tag_id, thread_name);
}
} // namespace thread
