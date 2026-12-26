#pragma once
// manager 执行流门面定义与 basic_thread 非拥有句柄方法实现。

#include "../manager.hpp"

#include <cstring>
#include <thread>

namespace thread
{
inline basic_thread make_basic_thread_handle(detail::core* owner, std::uint32_t index, std::uint32_t generation) noexcept
{
    basic_thread bt;
    bt.owner_ = owner;
    bt.index_ = index;
    bt.generation_ = generation;
    return bt;
}

namespace detail
{
inline stream_record* resolve_handle_stream(core& c, const basic_thread& worker) noexcept
{
    return worker.index_in_registry() != 0 ? c.streams_.resolve(stream_handle{worker.index_in_registry(), worker.generation_in_registry()}) : nullptr;
}

inline basic_thread spawn_worker_handle(core& c, std::string_view name, const thread_hooks& hooks,
                                        tag_capability caps, std::uint32_t primary_table) noexcept
{
    std::lock_guard<std::mutex> life_lock(c.lifecycle_mutex_);
    if (c.shutting_down_.load(std::memory_order_acquire))
    {
        return basic_thread{};
    }
    std::uint32_t idx = 0;
    stream_handle sh{};
    stream_record* sr = nullptr;
    {
        std::lock_guard<std::recursive_mutex> lock(c.root_mutex());
        sr = c.streams_.alloc_stream(idx);
        if (sr == nullptr)
        {
            return basic_thread{};
        }
        const std::size_t len = name.size() < sizeof(sr->name) - 1 ? name.size() : sizeof(sr->name) - 1;
        if (len != 0)
        {
            std::memcpy(sr->name, name.data(), len);
        }
        sr->name[len] = '\0';
        sr->hooks = hooks;
        sr->capabilities = caps;
        sr->primary_table = primary_table;
        sr->stop_requested.store(false, std::memory_order_release);
        sr->exited.store(false, std::memory_order_release);
        sh = stream_handle{sr->self_index, sr->generation};
    }

    sr->worker = std::thread([&c, sh]() {
        run_stream_worker(c, sh, sh.index);
    });
    return make_basic_thread_handle(&c, sh.index, sh.generation);
}
} // namespace detail

inline thread_identity basic_thread::identity() const noexcept
{
    thread_identity out{};
    out.stream = index_;
    if (owner_ != nullptr)
    {
        std::lock_guard<std::recursive_mutex> lock(owner_->root_mutex());
        detail::stream_record* sr = detail::resolve_handle_stream(*owner_, *this);
        if (sr != nullptr)
        {
            out.name = sr->name;
        }
    }
    return out;
}

inline std::string_view basic_thread::name() const noexcept
{
    return identity().name;
}

inline operating_message basic_thread::request_stop() noexcept
{
    if (!valid())
    {
        return err_message(om_err_not_found);
    }
    {
        std::lock_guard<std::recursive_mutex> lock(owner_->root_mutex());
        detail::stream_record* sr = detail::resolve_handle_stream(*owner_, *this);
        if (sr == nullptr)
        {
            return err_message(om_err_not_found);
        }
        sr->stop_requested.store(true, std::memory_order_release);
    }
    owner_->wake_all_tables();
    return ok_message();
}

inline operating_message basic_thread::join() noexcept
{
    if (!valid())
    {
        return err_message(om_err_not_found);
    }
    std::lock_guard<std::mutex> life_lock(owner_->lifecycle_mutex_);
    detail::stream_record* sr = detail::resolve_handle_stream(*owner_, *this);
    if (sr == nullptr)
    {
        return err_message(om_err_not_found);
    }
    if (sr->worker.joinable())
    {
        if (sr->worker.get_id() == std::this_thread::get_id())
        {
            return err_message(om_err_unsupported_operation);
        }
        sr->worker.join();
        sr->worker_joined = true;
    }
    return ok_message();
}

inline basic_thread manager::create_worker(std::string_view name, const thread_hooks& hooks,
                                           tag_capability caps) noexcept
{
    if (core_ == nullptr)
    {
        return basic_thread{};
    }
    return detail::spawn_worker_handle(*core_, name, hooks, caps, 0);
}

inline sequence_stream manager::create_ordered_stream(std::string_view name, const sequence_table_config& cfg,
                                                      const thread_hooks& hooks) noexcept
{
    sequence_stream out{};
    if (core_ == nullptr || core_->shutting_down_.load(std::memory_order_acquire))
    {
        return out;
    }
    sequence_table_config tcfg = cfg;
    tcfg.name = name.empty() ? cfg.name : name;
    tcfg.mode = execution_mode::ordered;
    table_handle th = create_sequence_table(tcfg);
    if (!th.valid())
    {
        return out;
    }
    basic_thread bt = create_ordered_stream_thread(th, name, hooks);
    if (!bt.valid())
    {
        (void)hard_delete_sequence(th);
        return out;
    }
    out.table = th;
    out.thread = bt;
    return out;
}

inline basic_thread manager::create_ordered_stream_thread(table_handle table, std::string_view name,
                                                          const thread_hooks& hooks) noexcept
{
    if (core_ == nullptr)
    {
        return basic_thread{};
    }
    {
        std::lock_guard<std::recursive_mutex> lock(core_->root_mutex());
        detail::sequence_table* t = core_->tables_.resolve_active_table(table);
        if (t == nullptr)
        {
            return basic_thread{};
        }
    }
    basic_thread bt = detail::spawn_worker_handle(*core_, name, hooks, tag_capability::all, table.index);
    if (!bt.valid())
    {
        return bt;
    }
    {
        std::lock_guard<std::recursive_mutex> lock(core_->root_mutex());
        detail::stream_record* sr = detail::resolve_handle_stream(*core_, bt);
        detail::sequence_table* t = core_->tables_.resolve_active_table(table);
        if (sr == nullptr || t == nullptr)
        {
            (void)bt.request_stop();
            return basic_thread{};
        }
        (void)core_->streams_.add_sub(*sr, table.index);
        t->profile.mode = execution_mode::ordered;
    }
    core_->wake_table_id(table.index);
    return bt;
}

inline operating_message manager::subscribe_worker(basic_thread worker, table_handle table) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || c->shutting_down_.load(std::memory_order_acquire))
    {
        return err_message(om_err_shutting_down);
    }
    if (worker.owner_ != c)
    {
        return err_message(om_err_not_found);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    detail::stream_record* sr = detail::resolve_handle_stream(*c, worker);
    detail::sequence_table* t = c->tables_.resolve_active_table(table);
    if (sr == nullptr || t == nullptr)
    {
        return err_message(om_err_not_found);
    }
    if (!c->streams_.add_sub(*sr, table.index))
    {
        return err_message(om_err_out_of_memory);
    }
    c->wake_table_id(table.index);
    return ok_message();
}

inline operating_message manager::unsubscribe_worker(basic_thread worker, table_handle table) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || worker.owner_ != c)
    {
        return err_message(om_err_not_found);
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    detail::stream_record* sr = detail::resolve_handle_stream(*c, worker);
    if (sr == nullptr)
    {
        return err_message(om_err_not_found);
    }
    c->streams_.remove_sub(*sr, table.index);
    c->wake_table_id(table.index);
    return ok_message();
}

inline operating_message manager::request_stop_worker(basic_thread worker) noexcept
{
    if (core_ == nullptr || worker.owner_ != core_)
    {
        return err_message(om_err_invalid_argument);
    }
    return worker.request_stop();
}

inline operating_message manager::join_worker(basic_thread worker) noexcept
{
    if (core_ == nullptr || !worker.valid() || worker.owner_ != core_)
    {
        return err_message(om_err_not_found);
    }
    return worker.join();
}

inline basic_thread manager::worker_of_sequence(table_handle table) const noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return basic_thread{};
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    const std::size_t cap = c->streams_.capacity_count();
    for (std::size_t i = 1; i <= cap; ++i)
    {
        detail::stream_record* sr = c->streams_.raw_record(static_cast<std::uint32_t>(i));
        if (sr != nullptr && sr->allocated && !sr->soft_removed && sr->primary_table == table.index &&
            c->streams_.subscribes(*sr, table.index))
        {
            return make_basic_thread_handle(c, sr->self_index, sr->generation);
        }
    }
    return basic_thread{};
}

inline std::size_t manager::active_worker_count() const noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return 0;
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    std::size_t n = 0;
    const std::size_t cap = c->streams_.capacity_count();
    for (std::size_t i = 1; i <= cap; ++i)
    {
        const detail::stream_record* sr = c->streams_.raw_record(static_cast<std::uint32_t>(i));
        if (sr != nullptr && sr->allocated && !sr->soft_removed &&
            !sr->stop_requested.load(std::memory_order_acquire) &&
            !sr->exited.load(std::memory_order_acquire))
        {
            ++n;
        }
    }
    return n;
}
} // namespace thread
