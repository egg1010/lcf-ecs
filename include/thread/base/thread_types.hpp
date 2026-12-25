#pragma once
// thread 模块公共类型：执行模式、标签策略、任务配置、协程等待体与服务器原语。

#include <atomic>
#include <cassert>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <new>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

#include "../../part/operating_message.hpp"
#include "../../part/time/timer.hpp"
#include "../../part/time/timing_wheel.hpp"
#if defined(__has_include)
#if __has_include(<coroutine>)
#include <coroutine>
#endif
#endif
#if defined(__cpp_impl_coroutine) && defined(__cpp_lib_coroutine)
#define LCF_THREAD_COROUTINE 1
#else
#define LCF_THREAD_COROUTINE 0
#endif

namespace thread
{
using function_id = std::uint32_t;
using task_id = std::uint32_t;
using strategy_id = std::uint32_t;
inline constexpr std::size_t safety_limits = 100000;

enum class execution_mode : std::uint8_t
{
    ordered = 0,
    random = 1
};

enum class random_plan : std::uint8_t
{
    dynamic = 0,
    planned = 1
};

enum class tag_capability : std::uint32_t
{
    none = 0,
    cancellable = 1u << 0,
    backpressure = 1u << 1,
    cross_thread_wake = 1u << 2,
    timed_wait = 1u << 3,
    latch = 1u << 4,
    user_awaiter = 1u << 5,
    elastic_threads = 1u << 6
};

[[nodiscard]] constexpr tag_capability operator|(tag_capability a, tag_capability b) noexcept
{
    return static_cast<tag_capability>(static_cast<std::uint32_t>(a) | static_cast<std::uint32_t>(b));
}

[[nodiscard]] constexpr tag_capability operator&(tag_capability a, tag_capability b) noexcept
{
    return static_cast<tag_capability>(static_cast<std::uint32_t>(a) & static_cast<std::uint32_t>(b));
}

[[nodiscard]] constexpr bool has_capability(tag_capability mask, tag_capability bit) noexcept
{
    return (static_cast<std::uint32_t>(mask) & static_cast<std::uint32_t>(bit)) != 0u;
}

struct task_config
{
    std::uint32_t order = 0;
    std::uint32_t instance = 0;
    std::uint64_t execution_count = 1;
    std::uint64_t period_ns = 0;
    bool long_running = false;
    const function_id* after = nullptr;
    std::uint32_t after_count = 0;
};

struct task_key
{
    function_id function = 0;
    std::uint32_t instance = 0;
};

struct thread_identity
{
    int tag_id = 0;
    std::string_view name;
};

struct slice
{
    std::uint64_t deadline_ns = 0;
    bool should_stop = false;
};

struct thread_hooks
{
    void (*on_start)(void* context) noexcept = nullptr;
    void (*on_stop)(void* context) noexcept = nullptr;
    void* context = nullptr;
};

enum class task_event : std::uint8_t
{
    added = 0,
    removed = 1,
    retagged = 2,
    started = 3,
    finished = 4,
    cancelled = 5,
    failed = 6
};

struct task_event_record
{
    task_event event = task_event::added;
    function_id id = 0;
    std::uint32_t thread_index = 0;
    double timestamp_ns = 0;
    std::uint32_t detail = 0;
};

template <typename Observer>
concept task_observer = requires(Observer observer, const task_event_record& record)
{
    observer.on_task_event(record);
};

struct range_config
{
    std::uint64_t begin = 0;
    std::uint64_t end = 0;
    std::uint32_t grain = 0;
};

struct memory_policy
{
    bool auto_shrink = false;
    double low_water = 0.25;
    std::uint32_t min_interval_frames = 256;
};

struct memory_stats
{
    std::size_t task_slots_used = 0;
    std::size_t task_slots_capacity = 0;
    std::size_t region_bytes = 0;
    std::size_t side_bytes = 0;
    std::size_t block_count = 0;
};

struct tag_stats
{
    std::uint32_t threads = 0;
    std::uint32_t pending = 0;
    std::uint64_t completed = 0;
};

template <typename Strategy = void>
struct tag_policy
{
    using strategy_type = Strategy;
    static constexpr tag_capability capabilities = tag_capability::none;
    static constexpr bool auto_merge = true;
    static constexpr std::uint32_t max_pending = 0;
};

template <typename Tag>
struct tag_traits
{
    using policy_type = tag_policy<>;
};

struct default_tag
{
};

template <typename Tag>
[[nodiscard]] constexpr execution_mode tag_mode() noexcept
{
    if constexpr (requires { Tag::mode; })
    {
        return Tag::mode;
    }
    else
    {
        return execution_mode::ordered;
    }
}

template <typename Tag>
[[nodiscard]] constexpr bool tag_parallel_units() noexcept
{
    if constexpr (requires { Tag::parallel_units; })
    {
        return Tag::parallel_units;
    }
    else
    {
        return false;
    }
}

template <typename Tag>
[[nodiscard]] constexpr std::uint64_t tag_slice_ns() noexcept
{
    if constexpr (requires { Tag::slice_ns; })
    {
        return static_cast<std::uint64_t>(Tag::slice_ns);
    }
    else
    {
        return 1000000ull;
    }
}

template <typename Tag>
[[nodiscard]] constexpr tag_capability tag_capabilities() noexcept
{
    return tag_traits<Tag>::policy_type::capabilities;
}

template <typename Tag>
[[nodiscard]] constexpr bool tag_auto_merge() noexcept
{
    return tag_traits<Tag>::policy_type::auto_merge;
}

template <typename Tag>
[[nodiscard]] constexpr std::uint32_t tag_max_pending() noexcept
{
    return tag_traits<Tag>::policy_type::max_pending;
}

class manager;
class task_group;

class region_view;
struct extraction_plan;
struct extraction_unit;

template <typename Strategy>
concept extraction_strategy = requires(Strategy s, const region_view& region, std::uint32_t thread_index,
                                        extraction_plan& plan, extraction_unit& unit)
{
    { s.make_plan(region, thread_index, plan) } -> std::same_as<std::uint32_t>;
    { s.next(region, plan, unit) } -> std::same_as<bool>;
};

#if LCF_THREAD_COROUTINE
template <typename Awaiter>
concept task_awaiter = requires(Awaiter a, std::coroutine_handle<> handle)
{
    { a.await_ready() } -> std::convertible_to<bool>;
    a.await_suspend(handle);
    a.await_resume();
};
#endif

namespace detail
{
struct core;
struct runtime_region;

struct coroutine_slot
{
#if LCF_THREAD_COROUTINE
    std::coroutine_handle<> handle{};
#endif
    void* owner_thread = nullptr;
    // 执行体在锁外写这些字段, 其他线程会在锁内或唤醒路径读, 必须原子访问。
    std::atomic<core*> core_ptr{nullptr};
    std::atomic<runtime_region*> region{nullptr};
    std::atomic<void*> task{nullptr};
    std::atomic<bool> notified{false};
    std::atomic<bool (*)(const void* state, coroutine_slot* slot) noexcept> check{nullptr};
    std::atomic<const void*> check_state{nullptr};
    std::atomic<std::uint64_t> deadline_ns{0};
    ::timer_node timer_link{};
    // 挂着该定时节点的线程时间轮; 只有那条线程可以增删这个节点。
    std::atomic<void*> timer_owner{nullptr};
    std::atomic<void*> token{nullptr};
    std::atomic<std::uint32_t> worker_owner{0xFFFFFFFFu};
};

using coro_check_fn = bool (*)(const void* state, coroutine_slot* slot) noexcept;

inline std::uint64_t now_ns() noexcept
{
    return static_cast<std::uint64_t>(timer::now_nanoseconds());
}

void coro_wake_raw(void* slot) noexcept;
bool admit_room_current() noexcept;
bool current_cancelled() noexcept;
tag_capability current_capabilities() noexcept;
coroutine_slot* current_slot() noexcept;
bool slot_cancelled(const void* task) noexcept;
bool admit_room_for(void* region) noexcept;

template <typename P>
inline coroutine_slot* slot_of(std::coroutine_handle<P> h) noexcept
{
    return h.promise().slot;
}

template <typename P>
inline void coro_arm(std::coroutine_handle<P> h, coro_check_fn check, const void* state,
                     std::uint64_t deadline_ns) noexcept
{
    coroutine_slot* const slot = slot_of(h);
    if (slot == nullptr)
    {
        return;
    }
    slot->notified.store(false, std::memory_order_release);
    slot->check.store(check, std::memory_order_release);
    slot->check_state.store(state, std::memory_order_release);
    slot->deadline_ns.store(deadline_ns, std::memory_order_release);
}
} // namespace detail

class resume_token
{
public:
    resume_token() noexcept = default;
    resume_token(const resume_token&) = delete;
    resume_token& operator=(const resume_token&) = delete;

private:
    friend class suspend_on;
    friend bool resume(resume_token& token) noexcept;
    friend operating_message resume_after(resume_token& token, std::chrono::nanoseconds delay) noexcept;
    std::atomic<void*> waiter_{nullptr};
    std::atomic<std::uint64_t> deadline_ns_{0};
};

} // namespace thread

#if LCF_THREAD_COROUTINE
#include "coroutine.hpp"

#endif // LCF_THREAD_COROUTINE

// ---------------------------------------------------------------------------
// 异步结果槽（第 15 节）：地址即身份，不可拷贝。
// ---------------------------------------------------------------------------
#include "engine.hpp"
