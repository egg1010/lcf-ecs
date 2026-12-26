#pragma once
// 协程基础钩子实现：桥接 coroutine.hpp / engine.hpp 所需的 detail 上下文查询与唤醒原语。

#include "thread_types.hpp"
#include "../../part/dense.hpp"
#include "error_codes.hpp"
#include "../task/task_slot.hpp"

#include <chrono>
#include <mutex>

namespace thread
{
namespace detail
{
struct coro_tls
{
    coroutine_slot* slot = nullptr;
    void* cancel_anchor = nullptr;
    tag_capability caps = tag_capability::none;
};

inline thread_local coro_tls tls_coro_ctx{};

struct wake_target_item
{
    void* ctx = nullptr;
    void (*wake_fn)(void*) noexcept = nullptr;
};

inline std::mutex& wake_targets_mutex() noexcept
{
    static std::mutex m;
    return m;
}

inline dense<wake_target_item>& wake_targets_list() noexcept
{
    static dense<wake_target_item> list;
    return list;
}

inline bool register_wake_target(void* ctx, void (*fn)(void*) noexcept) noexcept
{
    std::lock_guard<std::mutex> lk(wake_targets_mutex());
    dense<wake_target_item>& list = wake_targets_list();
    for (std::size_t i = 0; i < list.size(); ++i)
    {
        if (list[i].ctx == ctx)
        {
            list[i].wake_fn = fn;
            return true;
        }
    }
    list.emplace_back(wake_target_item{ctx, fn});
    return true;
}

inline void unregister_wake_target(void* ctx) noexcept
{
    std::lock_guard<std::mutex> lk(wake_targets_mutex());
    dense<wake_target_item>& list = wake_targets_list();
    for (std::size_t i = 0; i < list.size(); ++i)
    {
        if (list[i].ctx == ctx)
        {
            list[i] = list[list.size() - 1];
            list.pop_back();
            return;
        }
    }
}

inline void coro_wake_raw(void* slot_ptr) noexcept
{
    coroutine_slot* const s = static_cast<coroutine_slot*>(slot_ptr);
    if (s != nullptr)
    {
        s->notified.store(true, std::memory_order_release);
    }
    dense<wake_target_item> snapshot;
    {
        std::lock_guard<std::mutex> lk(wake_targets_mutex());
        snapshot.increase_capacity(wake_targets_list().size() == 0 ? 1 : wake_targets_list().size());
        for (std::size_t i = 0; i < wake_targets_list().size(); ++i)
        {
            snapshot.emplace_back(wake_targets_list()[i]);
        }
    }
    for (std::size_t i = 0; i < snapshot.size(); ++i)
    {
        if (snapshot[i].wake_fn != nullptr)
        {
            snapshot[i].wake_fn(snapshot[i].ctx);
        }
    }
}

inline bool slot_cancelled(const void* task) noexcept
{
    const coro_task_state* anchor = static_cast<const coro_task_state*>(task);
    return anchor != nullptr && anchor->cancelled.load(std::memory_order_acquire);
}

inline bool current_cancelled() noexcept
{
    return tls_coro_ctx.cancel_anchor != nullptr && slot_cancelled(tls_coro_ctx.cancel_anchor);
}

inline tag_capability current_capabilities() noexcept
{
    return tls_coro_ctx.caps;
}

inline coroutine_slot* current_slot() noexcept
{
    return tls_coro_ctx.slot;
}

inline bool admit_room_for(void* region_ptr) noexcept
{
    runtime_region* r = static_cast<runtime_region*>(region_ptr);
    if (r == nullptr || r->limit == 0)
    {
        return true;
    }
    return r->in_flight.load(std::memory_order_acquire) < r->limit;
}

inline bool admit_room_current() noexcept
{
    if (tls_coro_ctx.slot != nullptr)
    {
        runtime_region* r = tls_coro_ctx.slot->region.load(std::memory_order_acquire);
        return admit_room_for(r);
    }
    return true;
}
} // namespace detail

inline bool resume(resume_token& token) noexcept
{
    void* w = token.waiter_.exchange(nullptr, std::memory_order_acq_rel);
    token.deadline_ns_.store(0, std::memory_order_release);
    if (w == nullptr)
    {
        return false;
    }
    auto* slot = static_cast<detail::coroutine_slot*>(w);
    slot->notified.store(true, std::memory_order_release);
    detail::coro_wake_raw(slot);
    return true;
}

inline operating_message resume_after(resume_token& token, std::chrono::nanoseconds delay) noexcept
{
    const std::uint64_t d = delay.count() < 0 ? 0ull : static_cast<std::uint64_t>(delay.count());
    const std::uint64_t abs_deadline = detail::now_ns() + d;
    token.deadline_ns_.store(abs_deadline, std::memory_order_release);
    void* w = token.waiter_.load(std::memory_order_acquire);
    if (w != nullptr)
    {
        static_cast<detail::coroutine_slot*>(w)->deadline_ns.store(abs_deadline, std::memory_order_release);
        detail::coro_wake_raw(w);
    }
    if (d == 0)
    {
        (void)resume(token);
    }
    return ok_message();
}
} // namespace thread
