#pragma once
// thread 模块公共类型：执行模式、能力位、句柄与配置结构。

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
#ifndef LCF_THREAD_COROUTINE
#if defined(__cpp_impl_coroutine) && defined(__cpp_lib_coroutine)
#define LCF_THREAD_COROUTINE 1
#else
#define LCF_THREAD_COROUTINE 0
#endif
#endif

namespace thread
{
class task;

using function_id = std::uint32_t;
using task_id = std::uint32_t;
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
    elastic_threads = 1u << 6,
    all = 0xFFFFFFFFu
};

using capability = tag_capability;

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

struct function_handle
{
    std::uint32_t index = 0;
    std::uint32_t generation = 0;
    [[nodiscard]] bool valid() const noexcept { return index != 0 && generation != 0; }
    bool operator==(const function_handle&) const noexcept = default;
};

struct task_handle
{
    std::uint32_t index = 0;
    std::uint32_t generation = 0;
    [[nodiscard]] bool valid() const noexcept { return index != 0 && generation != 0; }
    bool operator==(const task_handle&) const noexcept = default;
};

struct table_handle
{
    std::uint32_t index = 0;
    std::uint32_t generation = 0;
    [[nodiscard]] bool valid() const noexcept { return index != 0 && generation != 0; }
    bool operator==(const table_handle&) const noexcept = default;
};

struct entry_handle
{
    std::uint32_t index = 0;
    std::uint32_t generation = 0;
    [[nodiscard]] bool valid() const noexcept { return index != 0 && generation != 0; }
    bool operator==(const entry_handle&) const noexcept = default;
};

struct stream_handle
{
    std::uint32_t index = 0;
    std::uint32_t generation = 0;
    [[nodiscard]] bool valid() const noexcept { return index != 0 && generation != 0; }
    bool operator==(const stream_handle&) const noexcept = default;
};

struct execution_profile
{
    execution_mode mode = execution_mode::ordered;
    random_plan strategy = random_plan::dynamic;
    std::uint64_t frame_budget_ns = 0;  // 0 表示不设帧预算上限
    std::uint32_t max_pending = 0;      // 0 表示不限待处理数量（背压上限）
    std::uint32_t parallel_limit = 0;   // 0 表示不限并行在途数（>0 限制同表同时在执行的任务节点数）
    std::uint32_t parallel_units = 1;   // 顺序表单轮合并执行的连续映射项数（>=1）
    bool auto_merge = false;            // 顺序表是否允许自动合并相邻无依赖映射项连续执行
};

struct task_config
{
    std::uint64_t rounds = 1;             // 映射进顺序表时的执行轮次（0 = 常驻循环）
    std::uint64_t period_ns = 0;          // 周期执行间隔纳秒（>0 时启用周期调度）
    bool long_running = false;            // 常驻型任务标记（允许与 period_ns 配合）
    std::uint64_t execution_count = 0;    // 任务全局执行总上限（0 表示不额外限制）
    const task_handle* after = nullptr;   // 前驱任务句柄数组（需先完成前驱才可执行）
    std::uint32_t after_count = 0;        // 前驱任务数组长度
};

struct sequence_table_config
{
    std::string_view name = {};
    execution_mode mode = execution_mode::ordered;
    random_plan strategy = random_plan::dynamic;
    std::uint64_t frame_budget_ns = 0;
    std::uint32_t max_pending = 0;
    std::uint32_t parallel_limit = 0;
    std::uint32_t parallel_units = 1;
    tag_capability capabilities = tag_capability::none;
};

struct table_ref
{
    table_handle table;
    std::uint32_t position = 0; // 在该表活跃链中的 1-based 位置
};

struct range_config
{
    std::uint64_t begin = 0;
    std::uint64_t end = 0;
    std::uint32_t grain = 0;
};

struct memory_stats
{
    std::size_t task_slots_used = 0;
    std::size_t task_slots_capacity = 0;
    std::size_t region_bytes = 0;
    std::size_t side_bytes = 0;
    std::size_t block_count = 0;
    std::size_t function_slots_used = 0;
    std::size_t table_count = 0;
    std::size_t entry_slots_used = 0;
};

struct sequence_stats
{
    std::uint32_t workers = 0;
    std::uint32_t pending = 0;
    std::uint64_t completed = 0;
};

struct thread_identity
{
    std::uint32_t stream = 0;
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
    failed = 6,
    bound = 7,
    unbound = 8,
    moved = 9
};

struct task_event_record
{
    task_event event = task_event::added;
    function_id id = 0;
    std::uint32_t thread_index = 0;
    double timestamp_ns = 0;
    std::uint32_t detail = 0;
    std::uint32_t task_index = 0;
};

template <typename Observer>
concept task_observer = requires(Observer observer, const task_event_record& record)
{
    observer.on_task_event(record);
};

class manager;
class resume_token;

namespace detail
{
struct core;
struct coro_task_state
{
    std::atomic<bool> cancelled{false};
};
struct runtime_region;

struct runtime_region
{
    std::atomic<std::uint64_t> in_flight{0};
    std::uint32_t limit = 0;
};

struct coroutine_slot
{
#if LCF_THREAD_COROUTINE
    std::coroutine_handle<> handle{};
#endif
    void* owner_thread = nullptr;
    std::atomic<core*> core_ptr{nullptr};
    std::atomic<runtime_region*> region{nullptr};
    std::atomic<void*> task{nullptr};
    std::atomic<bool> notified{false};
    std::atomic<bool (*)(const void* state, coroutine_slot* slot) noexcept> check{nullptr};
    std::atomic<const void*> check_state{nullptr};
    std::atomic<std::uint64_t> deadline_ns{0};
    ::timer_node timer_link{};
    std::atomic<void*> timer_owner{nullptr};
    std::atomic<void*> token{nullptr};
    std::atomic<std::uint32_t> worker_owner{0xFFFFFFFFu};
};

inline bool slot_cancelled(const void* task) noexcept
{
    return task != nullptr && static_cast<const coro_task_state*>(task)->cancelled.load(std::memory_order_acquire);
}

inline bool admit_room_for(void* region) noexcept
{
    const auto* r = static_cast<const runtime_region*>(region);
    return r == nullptr || r->limit == 0 || r->in_flight.load(std::memory_order_acquire) < r->limit;
}

using coro_check_fn = bool (*)(const void* state, coroutine_slot* slot) noexcept;

inline std::uint64_t now_ns() noexcept
{
    return static_cast<std::uint64_t>(timer::now_nanoseconds());
}

inline void coro_wake_raw(void* slot) noexcept;
inline bool admit_room_current() noexcept;
inline bool current_cancelled() noexcept;
inline tag_capability current_capabilities() noexcept;
inline coroutine_slot* current_slot() noexcept;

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

bool resume(resume_token& token) noexcept;
operating_message resume_after(resume_token& token, std::chrono::nanoseconds delay) noexcept;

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

#if LCF_THREAD_COROUTINE
template <typename Awaiter>
concept task_awaiter = requires(Awaiter a, std::coroutine_handle<> handle)
{
    { a.await_ready() } -> std::convertible_to<bool>;
    a.await_suspend(handle);
    a.await_resume();
};
#endif
} // namespace thread

#if LCF_THREAD_COROUTINE
#include "coroutine_hooks.hpp"
#include "coroutine.hpp"
#endif

#include "engine.hpp"
