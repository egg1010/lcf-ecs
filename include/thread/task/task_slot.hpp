#pragma once
// 任务实例槽位数据与绑定参数块定义。

#include "../base/thread_types.hpp"

#include <new>
#include <tuple>

namespace thread
{
namespace detail
{
struct posted_call
{
    void* block = nullptr;
    void (*destroy)(void*) noexcept = nullptr;

    void run_and_release() noexcept
    {
        if (block != nullptr && destroy != nullptr)
        {
            destroy(block);
        }
        block = nullptr;
        destroy = nullptr;
    }
};

struct sequence_entry;

struct coro_task_state
{
    std::atomic<bool> cancelled{false};
};

struct call_context
{
    void (*dynamic_range)(std::uint64_t, std::uint64_t) noexcept = nullptr;
#if LCF_THREAD_COROUTINE
    std::coroutine_handle<> coro_handle{};
#endif
    bool bool_result = true;
    bool has_bool_result = false;
    bool is_coroutine = false;
};

struct arg_block_header
{
    std::atomic<std::uint32_t> refs{1};
    void (*destroy)(void*) noexcept = nullptr;
};

template <typename Tuple>
struct bound_arg_block
{
    arg_block_header header{};
    Tuple values{};

    static void destroy_self(void* p) noexcept
    {
        auto* self = static_cast<bound_arg_block*>(p);
        if (self != nullptr)
        {
            self->~bound_arg_block();
            ::operator delete(self);
        }
    }
};

[[nodiscard]] inline arg_block_header* arg_header(void* p) noexcept
{
    return static_cast<arg_block_header*>(p);
}

inline void arg_add_ref(void* p) noexcept
{
    if (p != nullptr)
    {
        arg_header(p)->refs.fetch_add(1, std::memory_order_relaxed);
    }
}

inline void arg_block_release(void* block) noexcept
{
    if (block == nullptr)
    {
        return;
    }
    arg_block_header* h = arg_header(block);
    std::uint32_t cur = h->refs.load(std::memory_order_acquire);
    while (cur != 0)
    {
        if (h->refs.compare_exchange_weak(cur, cur - 1, std::memory_order_acq_rel))
        {
            if (cur == 1 && h->destroy != nullptr)
            {
                h->destroy(block);
            }
            return;
        }
    }
}

struct task_slot
{
    std::uint32_t self_index = 0;
    std::uint32_t generation = 0;
    bool allocated = false;
    bool soft_removed = false;
    bool hard_pending = false;

    std::uint32_t func_index = 0;
    std::uint32_t func_generation = 0;
    bool is_range = false;

    void* args = nullptr;
    std::uint64_t range_begin = 0;
    std::uint64_t range_end = 0;
    std::uint32_t grain = 0;
    void (*dynamic_range)(std::uint64_t, std::uint64_t) noexcept = nullptr;
    std::uint64_t period_ns = 0;
    bool long_running = false;
    bool auto_recycle = false;
    std::uint64_t global_run_limit = 0;
    std::uint64_t global_executed = 0;

    std::uint32_t active_calls = 0;
    std::uint32_t active_entries = 0;
    std::uint64_t completed_rounds = 0;
    tag_capability required_caps = tag_capability::none;

    coro_task_state cancel_state{};
#if LCF_THREAD_COROUTINE
    coroutine_slot coro{};
    bool coro_started = false;
    bool coro_running = false;
    bool coro_finished = false;
#endif

    sequence_entry* first_entry = nullptr;
    sequence_entry* last_entry = nullptr;

    void reset_fields() noexcept
    {
        self_index = 0;
        generation = 0;
        allocated = false;
        soft_removed = false;
        hard_pending = false;
        func_index = 0;
        func_generation = 0;
        is_range = false;
        args = nullptr;
        range_begin = 0;
        range_end = 0;
        grain = 0;
        dynamic_range = nullptr;
        period_ns = 0;
        long_running = false;
        auto_recycle = false;
        global_run_limit = 0;
        global_executed = 0;
        active_calls = 0;
        active_entries = 0;
        completed_rounds = 0;
        required_caps = tag_capability::none;
        cancel_state.cancelled.store(false, std::memory_order_relaxed);
#if LCF_THREAD_COROUTINE
        coro.handle = {};
        coro.owner_thread = nullptr;
        coro.core_ptr.store(nullptr, std::memory_order_relaxed);
        coro.region.store(nullptr, std::memory_order_relaxed);
        coro.task.store(nullptr, std::memory_order_relaxed);
        coro.notified.store(false, std::memory_order_relaxed);
        coro.check.store(nullptr, std::memory_order_relaxed);
        coro.check_state.store(nullptr, std::memory_order_relaxed);
        coro.deadline_ns.store(0, std::memory_order_relaxed);
        coro.token.store(nullptr, std::memory_order_relaxed);
        coro.worker_owner.store(0xFFFFFFFFu, std::memory_order_relaxed);
        coro_started = false;
        coro_running = false;
        coro_finished = false;
#endif
        first_entry = nullptr;
        last_entry = nullptr;
    }
};

struct coro_frame_retire_item
{
#if LCF_THREAD_COROUTINE
    std::coroutine_handle<> handle{};

    static void destroy_self(void* p) noexcept
    {
        auto* self = static_cast<coro_frame_retire_item*>(p);
        if (self != nullptr)
        {
            if (self->handle)
            {
                self->handle.destroy();
            }
            ::operator delete(self);
        }
    }
#endif
};

} // namespace detail
} // namespace thread
