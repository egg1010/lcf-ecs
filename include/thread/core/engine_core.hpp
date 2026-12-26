#pragma once
// 引擎核心状态：组合全部领域核心类，对外只通过 scheduler_core 与 manager 访问。

#include <atomic>
#include <cstdint>
#include <mutex>
#include <thread>

#include "../../part/dense.hpp"
#include "../base/coroutine_hooks.hpp"
#include "../runtime/wake_coordinator.hpp"
#include "../runtime/signal_dispatcher.hpp"
#include "../runtime/lock_coordinator.hpp"
#include "../runtime/profile_registry.hpp"
#include "../runtime/dependency_graph.hpp"
#include "../runtime/timer_service.hpp"
#include "../runtime/lifecycle_reclaimer.hpp"
#include "../catalog/function_catalog.hpp"
#include "../task/task_store.hpp"
#include "../sequence/sequence_tables.hpp"
#include "../stream/stream_registry.hpp"

namespace thread
{
namespace detail
{
struct core;

struct execution_tls
{
    core* c = nullptr;
    void* stream_record = nullptr; // detail::stream_record*（在 worker 内非空）
    sequence_table* table = nullptr;
    sequence_entry* entry = nullptr;
    task_slot* task = nullptr;
    std::uint32_t thread_index = 0;
};

inline thread_local execution_tls tls_exec{};

struct core
{
    lock_coordinator locks_;
    function_catalog funcs_;
    task_store tasks_;
    sequence_tables tables_;
    dependency_graph deps_;
    timer_service timers_;
    profile_registry profiles_;
    lifecycle_reclaimer reclaimer_;
    wake_coordinator wake_;
    signal_dispatcher signals_;
    stream_registry streams_;

    std::atomic<bool> shutting_down_{false};
    std::mutex lifecycle_mutex_; // 保护 worker / async 线程创建与 join，工作线程从不触碰
    dense<std::thread> async_threads_;
    dense<std::atomic<bool>*> async_done_flags_;

    core() noexcept : tasks_(funcs_), tables_(tasks_)
    {
        (void)register_wake_target(this, &core::on_coro_wake_static);
    }

    core(const core&) = delete;
    core& operator=(const core&) = delete;

    ~core();

    static void on_coro_wake_static(void* ctx) noexcept
    {
        if (ctx != nullptr)
        {
            static_cast<core*>(ctx)->wake_.wake_all_tables();
        }
    }

    [[nodiscard]] std::recursive_mutex& root_mutex() const noexcept { return locks_.root(); }

    void wake_table_id(std::uint32_t table_index) noexcept
    {
        if (table_index != 0)
        {
            wake_.wake_table(table_index);
        }
    }

    void wake_all_tables() noexcept
    {
        wake_.wake_all_tables();
    }

    void emit_event(task_event ev, std::uint32_t table_index, std::uint32_t task_index,
                    std::uint32_t function_index, std::uint32_t thread_index) noexcept
    {
        signals_.emit(ev, table_index, task_index, function_index, thread_index);
    }

    // 表当前有效 profile（支持绑定命名 profile）
    const execution_profile& effective_profile(const sequence_table& t) const noexcept
    {
        return t.profile;
    }

    // 把投递队列中所有尚未弹出的项析构释放（在根锁内调用）
    static void clear_table_posts(sequence_table& t) noexcept
    {
        while (t.post_head < t.posts.size())
        {
            posted_call& pc = t.posts[t.post_head++];
            pc.run_and_release();
        }
        t.posts.clear();
        t.post_head = 0;
        t.post_count.store(0, std::memory_order_release);
    }

    // 清理队列头死前缀，保证 push 前 storage 紧凑
    static void compact_table_posts(sequence_table& t) noexcept
    {
        if (t.post_head == 0)
        {
            return;
        }
        const std::size_t total = t.posts.size();
        const std::size_t remain = t.post_head < total ? (total - t.post_head) : 0;
        for (std::size_t i = 0; i < remain; ++i)
        {
            t.posts[i] = t.posts[t.post_head + i];
        }
        for (std::size_t i = remain; i < total; ++i)
        {
            t.posts[i] = posted_call{};
        }
        while (t.posts.size() > remain) { t.posts.pop_back(); }
        t.post_head = 0;
    }

    // 在根锁内把队列非空检查转换为待执行计数（供外部等待 idle 使用）
    [[nodiscard]] std::uint64_t table_idle_backlog(const sequence_table& t) const noexcept
    {
        return t.unfinished_entries + t.post_count.load(std::memory_order_acquire) +
               static_cast<std::uint64_t>(t.suspended_count) +
               static_cast<std::uint64_t>(t.in_flight_total);
    }
};

// 简易 RAII 恢复 TLS，禁止异常环境下依然保证现场恢复
struct tls_restore_guard
{
    execution_tls saved{};
    bool restore_coro = false;
    coro_tls saved_coro{};

    explicit tls_restore_guard(execution_tls next, bool touch_coro, coro_tls next_coro) noexcept
        : saved(tls_exec), restore_coro(touch_coro), saved_coro(tls_coro_ctx)
    {
        tls_exec = next;
        if (touch_coro)
        {
            tls_coro_ctx = next_coro;
        }
    }

    ~tls_restore_guard()
    {
        tls_exec = saved;
        if (restore_coro)
        {
            tls_coro_ctx = saved_coro;
        }
    }
};
} // namespace detail
} // namespace thread
