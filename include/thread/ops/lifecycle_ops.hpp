#pragma once
// manager 生命周期门面定义：构造、析构、关机、资源统计。

#include "../manager.hpp"

#include <new>

namespace thread
{
namespace detail
{
inline core::~core()
{
    unregister_wake_target(this);
    for (std::size_t i = 0; i < async_threads_.size(); ++i)
    {
        if (async_threads_[i].joinable())
        {
            async_threads_[i].detach();
        }
    }
}
} // namespace detail

inline manager::manager() noexcept
    : core_(new (std::nothrow) detail::core())
{
}

inline manager::~manager()
{
    shutdown();
    delete core_;
    core_ = nullptr;
}

inline void manager::shutdown() noexcept
{
    detail::core* c = core_;
    if (c == nullptr)
    {
        return;
    }

    std::lock_guard<std::mutex> life_lock(c->lifecycle_mutex_);
    if (c->shutting_down_.exchange(true, std::memory_order_acq_rel))
    {
        return;
    }

    // 通知全部工作流停止并唤醒，任何睡眠中的工作流立即退出
    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        const std::size_t cap = c->streams_.capacity_count();
        for (std::size_t i = 1; i <= cap; ++i)
        {
            detail::stream_record* sr = c->streams_.raw_record(static_cast<std::uint32_t>(i));
            if (sr != nullptr && sr->allocated)
            {
                sr->stop_requested.store(true, std::memory_order_release);
            }
        }
    }
    c->wake_.wake_all_tables();

    // 在生命周期互斥锁下 join 所有工作线程（工作线程自身只取根锁，不会反向取 lifecycle_mutex_）
    const std::size_t cap = c->streams_.capacity_count();
    for (std::size_t i = 1; i <= cap; ++i)
    {
        detail::stream_record* sr = nullptr;
        {
            std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
            sr = c->streams_.raw_record(static_cast<std::uint32_t>(i));
        }
        if (sr != nullptr)
        {
            if (sr->worker.joinable())
            {
                sr->worker.join();
            }
            sr->worker_joined = true;
        }
    }
    for (std::size_t i = 0; i < c->async_threads_.size(); ++i)
    {
        if (c->async_threads_[i].joinable())
        {
            c->async_threads_[i].join();
        }
    }
    c->async_threads_.clear();

    {
        std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
        // 回收仍在槽池中的任务参数块与函数引用
        const std::size_t tcap = c->tasks_.slot_capacity_count();
        for (std::size_t i = 1; i <= tcap; ++i)
        {
            detail::task_slot* ts = c->tasks_.slot_by_index(static_cast<std::uint32_t>(i));
            if (ts != nullptr)
            {
#if LCF_THREAD_COROUTINE
                if (ts->coro.handle)
                {
                    ts->coro.handle.destroy();
                    ts->coro.handle = {};
                }
#endif
                if (ts->args != nullptr)
                {
                    detail::arg_block_release(ts->args);
                    ts->args = nullptr;
                }
                ts->soft_removed = true;
                ts->hard_pending = true;
                ts->active_calls = 0;
            }
        }
        // 直接清理各容器槽位：任务槽与顺序表/映射槽由各自析构释放底层内存
    }
    c->signals_.clear_all();
}

inline bool manager::shutting_down() const noexcept
{
    return core_ == nullptr || core_->shutting_down_.load(std::memory_order_acquire);
}

inline memory_stats manager::memory_usage() const noexcept
{
    memory_stats out{};
    detail::core* c = core_;
    if (c == nullptr)
    {
        return out;
    }
    std::lock_guard<std::recursive_mutex> lock(c->root_mutex());
    out.task_slots_capacity = c->tasks_.slot_capacity_count();
    out.task_slots_used = c->tasks_.slot_used_count();
    out.function_slots_used = c->funcs_.live_count();
    out.table_count = c->tables_.active_table_count();
    out.entry_slots_used = c->tables_.entry_live_count();
    return out;
}
} // namespace thread
