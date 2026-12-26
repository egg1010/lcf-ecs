#pragma once
// manager 观察者门面定义：信号开关与全局/按表事件订阅。

#include "../manager.hpp"

namespace thread
{
inline operating_message manager::set_observer(void* ctx, void (*cb)(void*, const task_event_record&) noexcept) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || cb == nullptr)
    {
        return err_message(om_err_invalid_argument);
    }
    return c->signals_.add_observer(0, ctx, cb) ? ok_message() : err_message(om_err_out_of_memory);
}

inline operating_message manager::set_sequence_observer(table_handle h, void* ctx,
                                                         void (*cb)(void*, const task_event_record&) noexcept) noexcept
{
    detail::core* c = core_;
    if (c == nullptr || cb == nullptr)
    {
        return err_message(om_err_invalid_argument);
    }
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        if (c->tables_.resolve_active_table(h) == nullptr)
        {
            return err_message(om_err_not_found);
        }
    }
    return c->signals_.add_observer(h.index, ctx, cb) ? ok_message() : err_message(om_err_out_of_memory);
}

inline operating_message manager::clear_observer() noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return err_message(om_err_shutting_down);
    }
    return c->signals_.clear_observer(0) ? ok_message() : err_message(om_err_not_found);
}

inline operating_message manager::clear_sequence_observer(table_handle h) noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return err_message(om_err_shutting_down);
    }
    return c->signals_.clear_observer(h.index) ? ok_message() : err_message(om_err_not_found);
}

inline void manager::set_signal_enabled(bool enabled) noexcept
{
    if (core_ != nullptr)
    {
        core_->signals_.set_enabled(enabled);
    }
}

inline bool manager::signal_enabled() const noexcept
{
    return core_ != nullptr && core_->signals_.enabled();
}
inline void manager::process_signals() noexcept
{
    if (core_ != nullptr)
    {
        core_->signals_.dispatch_now();
    }
}
} // namespace thread
