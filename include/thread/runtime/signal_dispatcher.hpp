#pragma once
// 信号分发器：统一接收各核心类事件，提供总开关；用户回调一律在调度根锁外派发。

#include <atomic>
#include <cstdint>
#include <mutex>

#include "../../part/dense.hpp"
#include "../base/thread_types.hpp"

namespace thread
{
namespace detail
{
struct observer_binding
{
    std::uint32_t table_index = 0; // 0 = manager 全局观察所有表
    void* ctx = nullptr;
    void (*invoke)(void*, const task_event_record&) noexcept = nullptr;
};

struct queued_signal
{
    task_event_record record{};
    std::uint32_t table_index = 0;
};

class signal_dispatcher
{
public:
    signal_dispatcher() noexcept
    {
        queue_.increase_capacity(128);
    }
    signal_dispatcher(const signal_dispatcher&) = delete;
    signal_dispatcher& operator=(const signal_dispatcher&) = delete;

    void set_enabled(bool enabled) noexcept { enabled_.store(enabled, std::memory_order_release); }
    [[nodiscard]] bool enabled() const noexcept { return enabled_.load(std::memory_order_acquire); }

    bool add_observer(std::uint32_t table_index, void* ctx, void (*invoke)(void*, const task_event_record&) noexcept) noexcept
    {
        if (invoke == nullptr)
        {
            return false;
        }
        std::lock_guard<std::mutex> guard(lock_);
        if (observers_.size() == observers_.capacity())
        {
            observers_.increase_capacity(observers_.capacity() == 0 ? 16 : observers_.capacity() * 2);
        }
        observer_binding b{};
        b.table_index = table_index;
        b.ctx = ctx;
        b.invoke = invoke;
        observers_.emplace_back(b);
        return true;
    }

    bool clear_observer(std::uint32_t table_index) noexcept
    {
        std::lock_guard<std::mutex> guard(lock_);
        bool found = false;
        for (std::size_t i = observers_.size(); i > 0; --i)
        {
            if (observers_[i - 1].table_index == table_index)
            {
                observers_[i - 1] = observers_[observers_.size() - 1];
                observers_.pop_back();
                found = true;
            }
        }
        return found;
    }

    void emit(task_event event, std::uint32_t table_index, std::uint32_t task_index,
              std::uint32_t function_index, std::uint32_t thread_index, std::uint32_t detail_extra = 0) noexcept
    {
        if (!enabled())
        {
            return;
        }
        queued_signal qs{};
        qs.table_index = table_index;
        qs.record.event = event;
        qs.record.id = static_cast<function_id>(function_index);
        qs.record.thread_index = thread_index;
        qs.record.timestamp_ns = static_cast<double>(detail::now_ns());
        qs.record.detail = detail_extra;
        qs.record.task_index = task_index;

        std::lock_guard<std::mutex> guard(lock_);
        if (observers_.empty())
        {
            return;
        }
        queue_.emplace_back(qs);
    }

    // 必须在不持有调度根锁时调用
    void dispatch_now() noexcept
    {
        dense<queued_signal> batch;
        dense<observer_binding> bindings;
        {
            std::lock_guard<std::mutex> guard(lock_);
            if (queue_.empty())
            {
                return;
            }
            batch.increase_capacity(queue_.size());
            for (std::size_t i = 0; i < queue_.size(); ++i)
            {
                batch.emplace_back(queue_[i]);
            }
            queue_.clear();
            bindings.increase_capacity(observers_.size() == 0 ? 1 : observers_.size());
            for (std::size_t i = 0; i < observers_.size(); ++i)
            {
                bindings.emplace_back(observers_[i]);
            }
        }
        for (std::size_t i = 0; i < batch.size(); ++i)
        {
            for (std::size_t j = 0; j < bindings.size(); ++j)
            {
                const observer_binding& b = bindings[j];
                if (b.table_index == 0 || b.table_index == batch[i].table_index)
                {
                    if (b.invoke != nullptr)
                    {
                        b.invoke(b.ctx, batch[i].record);
                    }
                }
            }
        }
    }

    void clear_all() noexcept
    {
        std::lock_guard<std::mutex> guard(lock_);
        queue_.clear();
        observers_.clear();
    }

private:
    std::atomic<bool> enabled_{true};
    std::mutex lock_;
    dense<queued_signal> queue_;
    dense<observer_binding> observers_;
};
} // namespace detail
} // namespace thread
