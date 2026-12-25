#pragma once
// thread 模块引擎扩展：区间、投递、观察者与异步结果槽。

#include "thread_types.hpp"

#include <thread>

namespace thread
{
#if LCF_THREAD_COROUTINE
template <typename T>
class timeout_awaiter;
#endif

enum class async_state : std::uint8_t
{
    empty = 0,
    running = 1,
    ready = 2,
    failed = 3,
    cancelled = 4
};

template <typename T>
struct async_result
{
    const T* value = nullptr;
    operating_message om;

    explicit operator bool() const noexcept { return om.ok(); }
    const T& operator*() const noexcept { return *value; }
};

template <>
struct async_result<void>
{
    operating_message om;

    explicit operator bool() const noexcept { return om.ok(); }
};

struct async_waker
{
    void (*wake)(void* ctx, class async_slot_base& slot) noexcept = nullptr;
    void* ctx = nullptr;
};

class async_slot_base;

template <typename T> class async_slot;

inline operating_message make_om(std::uint32_t code, msg_level level = msg_level::error) noexcept
{
    operating_message message;
    message.write_failure(code, level);
    return message;
}

namespace detail
{
struct async_ops
{
    static bool begin(async_slot_base& slot) noexcept;
    static void publish_ready(async_slot_base& slot) noexcept;
    static void publish_failed(async_slot_base& slot, operating_message om) noexcept;
    static void publish_cancelled(async_slot_base& slot, operating_message om) noexcept;
    static bool register_waiter(async_slot_base& slot, async_waker waker) noexcept;
    static void wake_waiter(async_slot_base& slot) noexcept;
    static bool second_waiter_pending(const async_slot_base& slot) noexcept;
    static void assign_producer(async_slot_base& slot, task_id id) noexcept;
    static void lock_waiter(const async_slot_base& slot) noexcept;
    static void unlock_waiter(const async_slot_base& slot) noexcept;
};
} // namespace detail

class async_slot_base
{
public:
    async_slot_base() noexcept = default;
    async_slot_base(const async_slot_base&) = delete;
    async_slot_base& operator=(const async_slot_base&) = delete;

    [[nodiscard]] async_state state() const noexcept
    {
        return static_cast<async_state>(state_.load(std::memory_order_acquire));
    }

    [[nodiscard]] bool ready() const noexcept
    {
        const async_state s = state();
        return s == async_state::ready || s == async_state::failed || s == async_state::cancelled;
    }

    [[nodiscard]] operating_message error() const noexcept { return om_; }

    [[nodiscard]] task_id producer() const noexcept { return producer_; }

    [[nodiscard]] bool cancel_requested() const noexcept
    {
        return cancel_.load(std::memory_order_acquire) != 0;
    }

    bool cancel() noexcept
    {
        const bool already = cancel_.exchange(1, std::memory_order_acq_rel) != 0;
        if (already)
        {
            return false;
        }
        const async_state s = state();
        if (s == async_state::ready || s == async_state::failed || s == async_state::cancelled)
        {
            return false;
        }
        if (s == async_state::empty)
        {
            detail::async_ops::publish_cancelled(*this, make_om(om_err_cancelled.code));
            return true;
        }
        return false;
    }

protected:
    friend struct detail::async_ops;
    template <typename>
    friend class async_slot;
    std::atomic<std::uint8_t> state_{static_cast<std::uint8_t>(async_state::empty)};
    operating_message om_{};
    std::atomic<std::uint8_t> cancel_{0};
    task_id producer_ = 0;
    // 等待者槽: async_waker 为 16 字节, std::atomic<async_waker> 在多数平台非 lock-free,
    // 链接需要 libatomic (GCC/Clang 的 CI 腿会 undefined reference)。
    // 改用自旋锁保护普通字段: 临界区只搬运 16 字节, 唤醒回调在锁外调用。
    mutable std::atomic<bool> waiter_lock_{false};
    async_waker waiter_{};
    operating_message await_error_{};
};

template <typename T>
class async_slot final
{
    static_assert(std::is_trivially_copyable_v<T> && std::is_trivially_destructible_v<T> &&
                      !std::is_reference_v<T>,
                  "async_slot value type must be trivially copyable and destructible");

public:
    async_slot() noexcept = default;

    async_slot_base& base() noexcept { return base_; }
    const async_slot_base& base() const noexcept { return base_; }
    operator async_slot_base&() noexcept { return base_; }
    operator const async_slot_base&() const noexcept { return base_; }
    [[nodiscard]] async_state state() const noexcept { return base_.state(); }
    [[nodiscard]] bool ready() const noexcept { return base_.ready(); }
    [[nodiscard]] operating_message error() const noexcept { return base_.error(); }
    [[nodiscard]] task_id producer() const noexcept { return base_.producer(); }
    [[nodiscard]] bool cancel_requested() const noexcept { return base_.cancel_requested(); }
    bool cancel() noexcept { return base_.cancel(); }

    [[nodiscard]] const T* result() const noexcept
    {
        return state() == async_state::ready ? &value_ : nullptr;
    }

    [[nodiscard]] T take() noexcept
    {
        T value = value_;
        base_.om_ = operating_message{};
        base_.cancel_.store(0, std::memory_order_relaxed);
        base_.producer_ = 0; // 回到 empty 的槽不再有生产者，then 必须报 invalid_argument
        base_.state_.store(static_cast<std::uint8_t>(async_state::empty), std::memory_order_release);
        return value;
    }

    void set(const T& value) noexcept
    {
        value_ = value;
        detail::async_ops::publish_ready(*this);
    }

    void set(T&& value) noexcept
    {
        value_ = std::move(value);
        detail::async_ops::publish_ready(*this);
    }

    void fail(operating_message om) noexcept { detail::async_ops::publish_failed(*this, om); }

    [[nodiscard]] async_result<T> view_result() const noexcept
    {
        async_result<T> result{};
        if (state() == async_state::ready)
        {
            result.value = &value_;
        }
        else
        {
            result.om = error();
        }
        return result;
    }

#if LCF_THREAD_COROUTINE
    bool await_ready() const noexcept { return ready(); }

    [[nodiscard]] auto timeout(std::chrono::nanoseconds ns) noexcept;
    [[nodiscard]] auto timeout_cancel(std::chrono::nanoseconds ns) noexcept;

    template <typename P>
    bool await_suspend(std::coroutine_handle<P> handle) noexcept
    {
        if (ready())
        {
            return false;
        }
        detail::coro_arm(handle, &detail::toggle_ready, nullptr, 0);
        auto* slot = detail::slot_of(handle);
        const async_waker waker{&async_slot::wake_coro, slot};
        if (!detail::async_ops::register_waiter(*this, waker))
        {
            base_.await_error_ = make_om(om_err_unsupported_operation.code);
            return false;
        }
        if (ready())
        {
            return false;
        }
        return true;
    }

    async_result<T> await_resume() noexcept
    {
        const async_state s = state();
        if (s == async_state::ready)
        {
            async_result<T> result{};
            result.value = &value_;
            return result;
        }
        async_result<T> result{};
        if (!base_.await_error_.ok())
        {
            result.om = base_.await_error_;
        }
        else
        {
            result.om = base_.om_;
        }
        return result;
    }
#endif

    static void wake_coro(void* ctx, async_slot_base&) noexcept
    {
        detail::coro_wake_raw(ctx);
    }

private:
    async_slot_base base_{};
    T value_{};
};

template <>
class async_slot<void> final
{
public:
    async_slot() noexcept = default;

    async_slot_base& base() noexcept { return base_; }
    const async_slot_base& base() const noexcept { return base_; }
    operator async_slot_base&() noexcept { return base_; }
    operator const async_slot_base&() const noexcept { return base_; }
    [[nodiscard]] async_state state() const noexcept { return base_.state(); }
    [[nodiscard]] bool ready() const noexcept { return base_.ready(); }
    [[nodiscard]] operating_message error() const noexcept { return base_.error(); }
    [[nodiscard]] task_id producer() const noexcept { return base_.producer(); }
    [[nodiscard]] bool cancel_requested() const noexcept { return base_.cancel_requested(); }
    bool cancel() noexcept { return base_.cancel(); }

    void set() noexcept { detail::async_ops::publish_ready(*this); }
    void fail(operating_message om) noexcept { detail::async_ops::publish_failed(*this, om); }

    [[nodiscard]] async_result<void> view_result() const noexcept
    {
        async_result<void> result{};
        if (state() != async_state::ready)
        {
            result.om = error();
        }
        return result;
    }

#if LCF_THREAD_COROUTINE
    bool await_ready() const noexcept { return ready(); }

    [[nodiscard]] auto timeout(std::chrono::nanoseconds ns) noexcept;
    [[nodiscard]] auto timeout_cancel(std::chrono::nanoseconds ns) noexcept;

    template <typename P>
    bool await_suspend(std::coroutine_handle<P> handle) noexcept
    {
        if (ready())
        {
            return false;
        }
        detail::coro_arm(handle, &detail::toggle_ready, nullptr, 0);
        auto* slot = detail::slot_of(handle);
        const async_waker waker{&async_slot::wake_coro, slot};
        if (!detail::async_ops::register_waiter(*this, waker))
        {
            base_.await_error_ = make_om(om_err_unsupported_operation.code);
            return false;
        }
        if (ready())
        {
            return false;
        }
        return true;
    }

    async_result<void> await_resume() noexcept
    {
        async_result<void> result{};
        if (state() != async_state::ready)
        {
            result.om = !base_.await_error_.ok() ? base_.await_error_ : base_.om_;
        }
        return result;
    }
#endif

    static void wake_coro(void* ctx, async_slot_base&) noexcept { detail::coro_wake_raw(ctx); }

private:
    async_slot_base base_{};
};

template <typename F, typename... Args>
using async_result_of = std::conditional_t<
    std::is_void_v<std::invoke_result_t<F, Args...>>,
    void,
    std::conditional_t<std::is_same_v<std::remove_cvref_t<std::invoke_result_t<F, Args...>>, operating_message>, void,
                       std::conditional_t<LCF_THREAD_COROUTINE &&
#if LCF_THREAD_COROUTINE
                                              std::is_same_v<std::remove_cvref_t<std::invoke_result_t<F, Args...>>, task>,
#else
                                              false,
#endif
                                          void, std::remove_cvref_t<std::invoke_result_t<F, Args...>>>>>;

} // namespace thread

namespace thread::detail
{
inline bool async_ops::begin(async_slot_base& slot) noexcept
{
    std::uint8_t expected = static_cast<std::uint8_t>(async_state::empty);
    return slot.state_.compare_exchange_strong(expected, static_cast<std::uint8_t>(async_state::running),
                                                std::memory_order_acq_rel);
}

inline void async_ops::publish_ready(async_slot_base& slot) noexcept
{
    slot.state_.store(static_cast<std::uint8_t>(async_state::ready), std::memory_order_release);
    wake_waiter(slot);
}

inline void async_ops::publish_failed(async_slot_base& slot, operating_message om) noexcept
{
    slot.om_ = om;
    slot.state_.store(static_cast<std::uint8_t>(async_state::failed), std::memory_order_release);
    wake_waiter(slot);
}

inline void async_ops::publish_cancelled(async_slot_base& slot, operating_message om) noexcept
{
    slot.om_ = om;
    slot.state_.store(static_cast<std::uint8_t>(async_state::cancelled), std::memory_order_release);
    wake_waiter(slot);
}

inline void async_ops::lock_waiter(const async_slot_base& slot) noexcept
{
    while (slot.waiter_lock_.exchange(true, std::memory_order_acquire))
    {
        std::this_thread::yield();
    }
}

inline void async_ops::unlock_waiter(const async_slot_base& slot) noexcept
{
    slot.waiter_lock_.store(false, std::memory_order_release);
}

inline void async_ops::wake_waiter(async_slot_base& slot) noexcept
{
    async_waker waker{};
    lock_waiter(slot);
    waker = slot.waiter_;
    slot.waiter_ = async_waker{};
    unlock_waiter(slot);
    if (waker.wake != nullptr)
    {
        waker.wake(waker.ctx, slot);
    }
}

inline bool async_ops::register_waiter(async_slot_base& slot, async_waker waker) noexcept
{
    lock_waiter(slot);
    if (slot.waiter_.wake != nullptr)
    {
        unlock_waiter(slot);
        return false;   // 已有等待者
    }
    slot.waiter_ = waker;
    unlock_waiter(slot);

    if (!slot.ready())
    {
        return true;
    }

    // 槽已完成: 生产者可能已取走等待者 (唤醒在途), 也可能还没取。
    lock_waiter(slot);
    if (slot.waiter_.wake == nullptr)
    {
        unlock_waiter(slot);
        return true;    // 已被生产者取走, 唤醒将到达
    }
    if (slot.waiter_.wake == waker.wake && slot.waiter_.ctx == waker.ctx)
    {
        slot.waiter_ = async_waker{};   // 自己拿回来了: 无人等待, 让 await_ready 立即返回
    }
    unlock_waiter(slot);
    return false;
}

inline bool async_ops::second_waiter_pending(const async_slot_base& slot) noexcept
{
    lock_waiter(slot);
    const bool pending = slot.waiter_.wake != nullptr;
    unlock_waiter(slot);
    return pending;
}

inline void async_ops::assign_producer(async_slot_base& slot, task_id id) noexcept
{
    slot.producer_ = id;
}
} // namespace thread::detail

#if LCF_THREAD_COROUTINE
namespace thread
{
template <typename T>
class timeout_awaiter
{
public:
    timeout_awaiter(async_slot<T>& slot, std::chrono::nanoseconds duration, bool cancel_on_timeout) noexcept
        : slot_(&slot), duration_(duration.count() < 0 ? 0 : duration.count()), cancel_on_timeout_(cancel_on_timeout)
    {
    }

    bool await_ready() noexcept
    {
        if (slot_->ready())
        {
            return true;
        }
        deadline_ns_ = detail::now_ns() + static_cast<std::uint64_t>(duration_);
        return false;
    }

    template <typename P>
    bool await_suspend(std::coroutine_handle<P> handle) noexcept
    {
        detail::coro_arm(handle, &timeout_awaiter::check, this, deadline_ns_);
        return true;
    }

    async_result<T> await_resume() noexcept
    {
        if (slot_->ready())
        {
            if constexpr (std::is_void_v<T>)
            {
                return slot_->view_result();
            }
            else
            {
                return slot_->view_result();
            }
        }
        if (cancel_on_timeout_)
        {
            slot_->cancel();
        }
        async_result<T> result{};
        result.om = make_om(om_err_timeout.code);
        return result;
    }

private:
    static bool check(const void* state, detail::coroutine_slot*) noexcept
    {
        const auto* self = static_cast<const timeout_awaiter*>(state);
        return self->slot_->ready() || detail::now_ns() >= self->deadline_ns_;
    }

    async_slot<T>* slot_;
    long long duration_;
    bool cancel_on_timeout_;
    std::uint64_t deadline_ns_ = 0;
};

template <typename T>
[[nodiscard]] timeout_awaiter<T> timeout(async_slot<T>& slot, std::chrono::nanoseconds ns) noexcept
{
    return timeout_awaiter<T>(slot, ns, false);
}

template <typename T>
[[nodiscard]] timeout_awaiter<T> timeout_cancel(async_slot<T>& slot, std::chrono::nanoseconds ns) noexcept
{
    return timeout_awaiter<T>(slot, ns, true);
}

template <typename T>
inline auto async_slot<T>::timeout(std::chrono::nanoseconds ns) noexcept
{
    return timeout_awaiter<T>(*this, ns, false);
}

template <typename T>
inline auto async_slot<T>::timeout_cancel(std::chrono::nanoseconds ns) noexcept
{
    return timeout_awaiter<T>(*this, ns, true);
}

inline auto async_slot<void>::timeout(std::chrono::nanoseconds ns) noexcept
{
    return timeout_awaiter<void>(*this, ns, false);
}

inline auto async_slot<void>::timeout_cancel(std::chrono::nanoseconds ns) noexcept
{
    return timeout_awaiter<void>(*this, ns, true);
}

class when_all_awaiter
{
public:
    static constexpr std::size_t max_slots = 32;

    void add(async_slot_base* slot) noexcept
    {
        if (count_ < max_slots)
        {
            slots_[count_++] = slot;
        }
    }

    bool await_ready() noexcept { return all_ready(); }

    template <typename P>
    bool await_suspend(std::coroutine_handle<P> handle) noexcept
    {
        detail::coro_arm(handle, &when_all_awaiter::check, this, 0);
        return !all_ready();
    }

    async_result<void> await_resume() noexcept
    {
        async_result<void> result{};
        for (std::size_t i = 0; i < count_; ++i)
        {
            if (slots_[i]->state() != async_state::ready)
            {
                result.om = slots_[i]->error();
                return result;
            }
        }
        return result;
    }

private:
    bool all_ready() const noexcept
    {
        for (std::size_t i = 0; i < count_; ++i)
        {
            if (!slots_[i]->ready())
            {
                return false;
            }
        }
        return true;
    }

    static bool check(const void* state, detail::coroutine_slot*) noexcept
    {
        return static_cast<const when_all_awaiter*>(state)->all_ready();
    }

    async_slot_base* slots_[max_slots]{};
    std::size_t count_ = 0;
};

class when_any_awaiter
{
public:
    static constexpr std::size_t max_slots = 32;

    void add(async_slot_base* slot) noexcept
    {
        if (count_ < max_slots)
        {
            slots_[count_++] = slot;
        }
    }

    bool await_ready() noexcept { return first_ready() != static_cast<std::size_t>(-1); }

    template <typename P>
    bool await_suspend(std::coroutine_handle<P> handle) noexcept
    {
        detail::coro_arm(handle, &when_any_awaiter::check, this, 0);
        return first_ready() == static_cast<std::size_t>(-1);
    }

    std::size_t await_resume() noexcept
    {
        const std::size_t index = first_ready();
        return index == static_cast<std::size_t>(-1) ? 0 : index;
    }

private:
    std::size_t first_ready() const noexcept
    {
        for (std::size_t i = 0; i < count_; ++i)
        {
            if (slots_[i]->ready())
            {
                return i;
            }
        }
        return static_cast<std::size_t>(-1);
    }

    static bool check(const void* state, detail::coroutine_slot*) noexcept
    {
        return static_cast<const when_any_awaiter*>(state)->first_ready() != static_cast<std::size_t>(-1);
    }

    async_slot_base* slots_[max_slots]{};
    std::size_t count_ = 0;
};

template <typename... Slots>
[[nodiscard]] when_all_awaiter when_all(Slots&... slots) noexcept
{
    when_all_awaiter awaiter;
    (awaiter.add(&slots.base()), ...);
    return awaiter;
}

template <typename... Slots>
[[nodiscard]] when_any_awaiter when_any(Slots&... slots) noexcept
{
    when_any_awaiter awaiter;
    (awaiter.add(&slots.base()), ...);
    return awaiter;
}
} // namespace thread
#endif
