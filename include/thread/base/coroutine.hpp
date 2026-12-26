#pragma once
// thread 模块协程任务与等待体。

#include "thread_types.hpp"

namespace thread
{
class task;

namespace detail
{
inline bool toggle_ready(const void* state, coroutine_slot* slot) noexcept
{
    (void)state;
    return slot->notified.load(std::memory_order_acquire);
}

inline bool always_ready_check(const void*, coroutine_slot*) noexcept
{
    return true;
}

inline bool sleep_check(const void* state, coroutine_slot*) noexcept
{
    const auto* deadline = static_cast<const std::uint64_t*>(state);
    return deadline != nullptr && now_ns() >= *deadline;
}

inline bool token_check(const void* state, coroutine_slot* slot) noexcept
{
    (void)state;
    if (slot->notified.load(std::memory_order_acquire))
    {
        return true;
    }
    const std::uint64_t deadline = slot->deadline_ns.load(std::memory_order_acquire);
    if (deadline != 0 && now_ns() >= deadline)
    {
        return true;
    }
    return false;
}

inline bool cancelled_check(const void*, coroutine_slot* slot) noexcept
{
    void* const task_ptr = slot->task.load(std::memory_order_acquire);
    return task_ptr != nullptr && slot_cancelled(task_ptr);
}

inline bool admit_check(const void*, coroutine_slot* slot) noexcept
{
    runtime_region* const region_ptr = slot->region.load(std::memory_order_acquire);
    return region_ptr == nullptr ? true : admit_room_for(region_ptr);
}
} // namespace detail

// 让出一次执行权，下一轮再恢复
struct yield
{
    bool await_ready() noexcept { return false; }

    template <typename P>
    void await_suspend(std::coroutine_handle<P> handle) noexcept
    {
        detail::coro_arm(handle, &detail::always_ready_check, nullptr, 0);
    }

    void await_resume() noexcept {}
};

class sleep_for
{
public:
    explicit sleep_for(std::chrono::nanoseconds duration) noexcept
        : deadline_ns_(detail::now_ns() + static_cast<std::uint64_t>(duration.count() < 0 ? 0 : duration.count()))
    {
    }

    bool await_ready() noexcept { return detail::now_ns() >= deadline_ns_; }

    template <typename P>
    void await_suspend(std::coroutine_handle<P> handle) noexcept
    {
        detail::coro_arm(handle, &detail::sleep_check, &deadline_ns_, deadline_ns_);
    }

    void await_resume() noexcept {}

private:
    std::uint64_t deadline_ns_;
};

class sleep_until
{
public:
    explicit sleep_until(std::chrono::steady_clock::time_point time_point) noexcept
        : deadline_ns_(static_cast<std::uint64_t>(
              std::chrono::duration_cast<std::chrono::nanoseconds>(time_point.time_since_epoch()).count()))
    {
    }

    bool await_ready() noexcept { return detail::now_ns() >= deadline_ns_; }

    template <typename P>
    void await_suspend(std::coroutine_handle<P> handle) noexcept
    {
        detail::coro_arm(handle, &detail::sleep_check, &deadline_ns_, deadline_ns_);
    }

    void await_resume() noexcept {}

private:
    std::uint64_t deadline_ns_;
};

class wait_flag
{
public:
    explicit wait_flag(const std::atomic<bool>& flag) noexcept : flag_(&flag) {}

    bool await_ready() noexcept { return flag_->load(std::memory_order_acquire); }

    template <typename P>
    void await_suspend(std::coroutine_handle<P> handle) noexcept
    {
        detail::coro_arm(handle, &wait_flag::check, this, 0);
    }

    void await_resume() noexcept {}

private:
    static bool check(const void* state, detail::coroutine_slot*) noexcept
    {
        const auto* self = static_cast<const wait_flag*>(state);
        return self->flag_->load(std::memory_order_acquire);
    }

    const std::atomic<bool>* flag_;
};

class suspend_on
{
public:
    explicit suspend_on(resume_token& token) noexcept : token_(&token) {}

    bool await_ready() noexcept { return false; }

    template <typename P>
    bool await_suspend(std::coroutine_handle<P> handle) noexcept
    {
        if (!has_capability(detail::current_capabilities(), tag_capability::cross_thread_wake)) [[unlikely]]
        {
            (void)::report_error(om_err_unsupported_operation, ::om_error_site{"coroutine::suspend_on", "cross_thread_wake", 0, std::source_location::current()});
            return false;
        }
        detail::coroutine_slot* const slot = detail::slot_of(handle);
        if (slot == nullptr)
        {
            return false;
        }
        void* expected = nullptr;
        if (!token_->waiter_.compare_exchange_strong(expected, slot, std::memory_order_acq_rel))
        {
            return false;
        }
        slot->token.store(token_, std::memory_order_release);
        const std::uint64_t deadline = token_->deadline_ns_.load(std::memory_order_acquire);
        detail::coro_arm(handle, &detail::token_check, token_, deadline);
        return true;
    }

    void await_resume() noexcept
    {
        detail::coroutine_slot* const slot = detail::current_slot();
        if (slot != nullptr && slot->token.load(std::memory_order_acquire) == token_)
        {
            void* expected = slot;
            token_->waiter_.compare_exchange_strong(expected, nullptr, std::memory_order_acq_rel);
            slot->token.store(nullptr, std::memory_order_release);
        }
    }

private:
    resume_token* token_;
};

struct cancelled
{
    bool await_ready() noexcept
    {
        if (!has_capability(detail::current_capabilities(), tag_capability::cancellable)) [[unlikely]]
        {
            (void)::report_error(om_err_unsupported_operation, ::om_error_site{"coroutine::cancelled", "cancellable", 0, std::source_location::current()});
            return false;
        }
        return detail::current_cancelled();
    }

    template <typename P>
    void await_suspend(std::coroutine_handle<P> handle) noexcept
    {
        if (!has_capability(detail::current_capabilities(), tag_capability::cancellable)) [[unlikely]]
        {
            (void)::report_error(om_err_unsupported_operation, ::om_error_site{"coroutine::cancelled", "cancellable", 0, std::source_location::current()});
            detail::coro_arm(handle, &detail::always_ready_check, nullptr, 0);
            return;
        }
        detail::coro_arm(handle, &detail::cancelled_check, nullptr, 0);
    }

    void await_resume() noexcept {}
};

struct admit
{
    bool await_ready() noexcept
    {
        if (!has_capability(detail::current_capabilities(), tag_capability::backpressure)) [[unlikely]]
        {
            (void)::report_error(om_err_unsupported_operation, ::om_error_site{"coroutine::admit", "backpressure", 0, std::source_location::current()});
            return detail::admit_room_current();
        }
        return detail::admit_room_current();
    }

    template <typename P>
    void await_suspend(std::coroutine_handle<P> handle) noexcept
    {
        if (!has_capability(detail::current_capabilities(), tag_capability::backpressure)) [[unlikely]]
        {
            (void)::report_error(om_err_unsupported_operation, ::om_error_site{"coroutine::admit", "backpressure", 0, std::source_location::current()});
            detail::coro_arm(handle, &detail::always_ready_check, nullptr, 0);
            return;
        }
        detail::coro_arm(handle, &detail::admit_check, nullptr, 0);
    }

    void await_resume() noexcept {}
};

class task_latch
{
public:
    explicit task_latch(std::uint32_t count) noexcept : count_(count) {}

    void arrive() noexcept
    {
        std::uint32_t current = count_.load(std::memory_order_acquire);
        while (current != 0)
        {
            if (count_.compare_exchange_weak(current, current - 1, std::memory_order_acq_rel))
            {
                break;
            }
        }
    }

    [[nodiscard]] bool done() const noexcept { return count_.load(std::memory_order_acquire) == 0; }

private:
    std::atomic<std::uint32_t> count_;
};

class latch_wait
{
public:
    explicit latch_wait(task_latch& latch) noexcept : latch_(&latch) {}

    bool await_ready() noexcept { return latch_->done(); }

    template <typename P>
    void await_suspend(std::coroutine_handle<P> handle) noexcept
    {
        if (!has_capability(detail::current_capabilities(), tag_capability::latch)) [[unlikely]]
        {
            (void)::report_error(om_err_unsupported_operation, ::om_error_site{"coroutine::latch_wait", "latch", 0, std::source_location::current()});
            detail::coro_arm(handle, &detail::always_ready_check, nullptr, 0);
            return;
        }
        detail::coro_arm(handle, &latch_wait::check, this, 0);
    }

    void await_resume() noexcept {}

private:
    static bool check(const void* state, detail::coroutine_slot*) noexcept
    {
        const auto* self = static_cast<const latch_wait*>(state);
        return self->latch_->done();
    }

    task_latch* latch_;
};

class task
{
public:
    struct promise_type;
    using handle_type = std::coroutine_handle<promise_type>;

    struct promise_type
    {
        detail::coroutine_slot* slot = nullptr;

        task get_return_object() noexcept { return task(handle_type::from_promise(*this)); }
        std::suspend_always initial_suspend() noexcept { return {}; }
        std::suspend_always final_suspend() noexcept { return {}; }
        void return_void() noexcept {}
        void unhandled_exception() noexcept
        {
            // 上报协程体未处理异常后正常返回, 交由 final_suspend 管理生命周期 (禁止手动 destroy / rethrow)
            (void)::report_error(om_err_task_body_faulted, ::om_error_site{"task::promise_type", "unhandled_exception", 0, std::source_location::current()});
        }

        template <typename Awaiter>
        Awaiter&& await_transform(Awaiter&& awaiter) noexcept
        {
            return std::forward<Awaiter>(awaiter);
        }
    };

    task() noexcept = default;
    explicit task(handle_type handle) noexcept : handle_(handle) {}
    task(task&& other) noexcept : handle_(other.handle_) { other.handle_ = handle_type{}; }
    task& operator=(task&& other) noexcept
    {
        if (this != &other)
        {
            if (handle_)
            {
                handle_.destroy();
            }
            handle_ = other.handle_;
            other.handle_ = handle_type{};
        }
        return *this;
    }
    task(const task&) = delete;
    task& operator=(const task&) = delete;
    ~task()
    {
        if (handle_)
        {
            handle_.destroy();
        }
    }

    [[nodiscard]] bool valid() const noexcept { return static_cast<bool>(handle_); }
    [[nodiscard]] handle_type release() noexcept
    {
        handle_type handle = handle_;
        handle_ = handle_type{};
        return handle;
    }

private:
    handle_type handle_{};
};

} // namespace thread
