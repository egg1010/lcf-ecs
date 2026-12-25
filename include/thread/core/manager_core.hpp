#pragma once
// thread 模块内部实现：管理器核心状态、任务记录、区域与线程状态。

#include "../base/thread_types.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <new>
#include <string>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>

#include "../../part/type/inline_callable.hpp"
#include "../../part/type/t_fun.hpp"
#include "../../part/type/type_id.hpp"
#include "../../part/time/timer.hpp"
#include "../../part/memory/layered_allocator.hpp"
#include "task_slot_pool.hpp"

namespace thread
{
class manager;
}

namespace thread::detail
{
struct core;
struct runtime_region;
struct thread_state;
class task_record;
struct planned_layout;

inline void notify_core_raw(void* core_ptr) noexcept;

using detail::now_ns;

inline ::memory::layered_allocator& thread_heap_allocator() noexcept
{
    static ::memory::layered_allocator allocator;
    return allocator;
}

template <typename T, typename... Args>
inline T* heap_allocate_object(Args&&... args) noexcept
{
    return thread_heap_allocator().create<T>(std::forward<Args>(args)...);
}

template <typename T>
inline void heap_release_object(T* pointer) noexcept
{
    if (pointer != nullptr)
    {
        pointer->~T();
        thread_heap_allocator().hard_delete(pointer);
    }
}

template <typename T>
inline T* heap_allocate_array(std::size_t count) noexcept
{
    return thread_heap_allocator().create_array<T>(count);
}

template <typename T>
inline void heap_release_array(T* pointer, std::size_t count) noexcept
{
    if (pointer == nullptr)
    {
        return;
    }
    for (std::size_t i = 0; i < count; ++i)
    {
        pointer[i].~T();
    }
    thread_heap_allocator().hard_delete(pointer);
}

template <typename T>
class dyn_array
{
    static_assert(std::is_default_constructible_v<T>, "dyn_array element must be default constructible");

public:
    dyn_array() noexcept = default;
    ~dyn_array() { heap_release_array(data_, cap_); }
    dyn_array(const dyn_array&) = delete;
    dyn_array& operator=(const dyn_array&) = delete;

    dyn_array(dyn_array&& other) noexcept
        : data_(other.data_), size_(other.size_), cap_(other.cap_)
    {
        other.data_ = nullptr;
        other.size_ = 0;
        other.cap_ = 0;
    }

    dyn_array& operator=(dyn_array&& other) noexcept
    {
        if (this != &other)
        {
            heap_release_array(data_, cap_);
            data_ = other.data_;
            size_ = other.size_;
            cap_ = other.cap_;
            other.data_ = nullptr;
            other.size_ = 0;
            other.cap_ = 0;
        }
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept { return size_; }
    [[nodiscard]] std::size_t capacity() const noexcept { return cap_; }
    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }
    [[nodiscard]] T* data() noexcept { return data_; }
    [[nodiscard]] const T* data() const noexcept { return data_; }
    [[nodiscard]] T& operator[](std::size_t index) noexcept { return data_[index]; }
    [[nodiscard]] const T& operator[](std::size_t index) const noexcept { return data_[index]; }
    [[nodiscard]] T* begin() noexcept { return data_; }
    [[nodiscard]] T* end() noexcept { return data_ + size_; }
    [[nodiscard]] const T* begin() const noexcept { return data_; }
    [[nodiscard]] const T* end() const noexcept { return data_ + size_; }

    bool reserve(std::size_t capacity) noexcept
    {
        if (capacity <= cap_)
        {
            return true;
        }
        T* const next = heap_allocate_array<T>(capacity);
        if (next == nullptr)
        {
            return false;
        }
        for (std::size_t i = 0; i < size_; ++i)
        {
            next[i] = std::move(data_[i]);
        }
        heap_release_array(data_, cap_);
        data_ = next;
        cap_ = capacity;
        return true;
    }

    bool push_back(const T& value) noexcept
    {
        if (size_ == cap_ && !reserve(cap_ == 0 ? 8 : cap_ * 2))
        {
            return false;
        }
        data_[size_] = value;
        ++size_;
        return true;
    }

    bool push_back(T&& value) noexcept
    {
        if (size_ == cap_ && !reserve(cap_ == 0 ? 8 : cap_ * 2))
        {
            return false;
        }
        data_[size_] = std::move(value);
        ++size_;
        return true;
    }

    template <typename... Args>
    bool emplace_back(Args&&... args) noexcept
    {
        if (size_ == cap_ && !reserve(cap_ == 0 ? 8 : cap_ * 2))
        {
            return false;
        }
        data_[size_] = T(std::forward<Args>(args)...);
        ++size_;
        return true;
    }

    bool insert_at(std::size_t index, T&& value) noexcept
    {
        if (index > size_)
        {
            return false;
        }
        if (size_ == cap_ && !reserve(cap_ == 0 ? 8 : cap_ * 2))
        {
            return false;
        }
        for (std::size_t i = size_; i > index; --i)
        {
            data_[i] = std::move(data_[i - 1]);
        }
        data_[index] = std::move(value);
        ++size_;
        return true;
    }

    bool erase_at(std::size_t index) noexcept
    {
        if (index >= size_)
        {
            return false;
        }
        for (std::size_t i = index; i + 1 < size_; ++i)
        {
            data_[i] = std::move(data_[i + 1]);
        }
        --size_;
        return true;
    }

    void clear() noexcept { size_ = 0; }

    void shrink_to_fit() noexcept
    {
        if (size_ == cap_)
        {
            return;
        }
        T* next = nullptr;
        if (size_ != 0)
        {
            next = heap_allocate_array<T>(size_);
            if (next == nullptr)
            {
                return;
            }
            for (std::size_t i = 0; i < size_; ++i)
            {
                next[i] = std::move(data_[i]);
            }
        }
        heap_release_array(data_, cap_);
        data_ = next;
        cap_ = size_;
    }

    bool resize(std::size_t count) noexcept
    {
        if (count > cap_)
        {
            if (!reserve(count))
            {
                return false;
            }
        }
        size_ = count;
        return true;
    }

private:
    T* data_ = nullptr;
    std::size_t size_ = 0;
    std::size_t cap_ = 0;
};

struct post_entry
{
    inline_callable<> body;
};

struct shard_line
{
    std::uint32_t begin = 0;
    std::uint32_t end = 0;
    std::uint32_t cursor = 0;
    std::uint32_t tail = 0;
};

inline constexpr std::uint64_t kEpochInactive = ~std::uint64_t{0};

struct alignas(64) epoch_slot
{
    std::atomic<std::uint64_t> active_version{0};
    std::atomic<std::uint32_t> driver_active{0};
};

struct block_retire
{
    void* block = nullptr;
    std::uint64_t retire_version = 0;
    block_retire* next = nullptr;
};

struct table_block
{
    task_record* head = nullptr;
    task_record* tail = nullptr;
    std::uint32_t task_entries = 0;
    std::uint32_t ordered_running = 0;
    std::int64_t cursor = -1;
    std::uint64_t round = 1;
    std::uint64_t completed = 0;
    std::uint64_t next_order = 1;
    dyn_array<shard_line> shards;
    std::uint32_t shard_count = 0;
    bool has_coro_tasks = false;
    table_block* pool_next = nullptr;
};

// 区域键集合槽位：线性探测开放寻址，任务键 → 任务记录（设计 871：查重 O(1)、不扫表）。
struct key_slot
{
    function_id function = 0;
    std::uint32_t instance = 0;
    task_record* task = nullptr;
};

struct runtime_region
{
    int tag_id = 0;
    execution_mode mode = execution_mode::ordered;
    std::uint32_t caps = 0;
    bool auto_merge = true;
    bool parallel_units = false;
    std::uint32_t max_pending = 0;
    random_plan plan = random_plan::dynamic;
    strategy_id strategy = 0;
    double frame_budget_ns = 0.0;
    bool external_owner = false;
    std::uint32_t ordered_running = 0;
    std::int64_t cursor = -1;
    std::uint64_t round = 1;
    task_record* head = nullptr;
    task_record* tail = nullptr;
    std::uint32_t task_entries = 0;
    std::uint32_t threads = 0;
    std::uint32_t coro_threads = 0;
    bool has_coro_tasks = false;
    std::uint64_t completed = 0;
    std::uint64_t next_order = 1;
    dyn_array<shard_line> shards;
    std::uint32_t shard_count = 0;
    std::uint64_t retire_version = 0;
    std::atomic<std::uint64_t> version{0};
    epoch_slot* epochs = nullptr;
    std::uint32_t epoch_capacity = 0;
    epoch_slot driver_slot{};
    block_retire* retired = nullptr;
    std::atomic<table_block*> active{nullptr};
    std::atomic<std::uint32_t> planning{0};
    std::atomic<std::uint32_t> publish_lock{0};
    std::atomic<std::uint32_t> reclaiming{0};
    dyn_array<table_block*> block_alloc;
    table_block* block_pool = nullptr;
    planned_layout* planned_snapshot = nullptr;
    std::uint64_t planned_serial_ctr = 0;
    std::uint32_t planned_probe_count = 0;
    void* observer_ctx = nullptr;
    void (*observer_fn)(void*, const task_event_record&) noexcept = nullptr;
    dyn_array<post_entry> posts;
    std::uint32_t post_capacity = 256;
    dyn_array<key_slot> key_slots;
    std::uint32_t key_tasks = 0;
    std::uint32_t key_live = 0;
    task_record* cursor_task = nullptr;

    [[nodiscard]] task_record* at_index(std::int64_t index) noexcept;
    [[nodiscard]] std::int64_t index_of(const task_record* task) const noexcept;
};

using tag_region = runtime_region;

struct task_member
{
    function_id function = 0;
    inline_callable<> body;
    bool valid() const noexcept { return function != 0 && static_cast<bool>(body); }
};

class task_record
{
public:
    task_id id = 0;
    function_id function = 0;
    std::uint32_t instance = 0;
    int tag_id = 0;
    task_config config{};
    dyn_array<task_member> members;
    runtime_region* region = nullptr;

    bool in_table = false;
    bool removed = false;
    std::atomic<bool> cancelled{false};
    bool running = false;
    std::uint32_t running_count = 0;
    std::uint64_t executed = 0;
    std::uint32_t waiting_predecessors = 0;
    dyn_array<task_record*> successors;
    task_record* prev = nullptr;
    task_record* next = nullptr;
    std::uint64_t ready_at_ns = 0;
    std::uint64_t last_run_stamp = 0;
    std::uint64_t last_round = 0;

#if LCF_THREAD_COROUTINE
    coroutine_slot coro;
#endif
    bool coro_task = false;
    // 执行体在锁外写, 其他线程在锁内读。
    std::atomic<bool> coro_active{false};
    std::atomic<bool> coro_started{false};
    bool coro_suspension_counted = false;

    bool is_range = false;
    range_config range{};
    std::uint64_t chunk_count = 0;
    std::uint64_t chunk_size = 0;
    std::uint64_t next_chunk = 0;
    std::uint64_t chunk_done = 0;

    bool is_sliced = false;
    bool slice_continue = false;
    std::uint64_t slice_ns = 1000000ull;

    double cost_ewma = 0.0;
    std::uint32_t measured = 0;

    int pending_tag_id = 0;
    std::uint32_t pending_order = 0;
    bool has_pending_retag = false;

    async_slot_base* async_target = nullptr;

    task_record* parent = nullptr;
    std::uint32_t children_remaining = 0;
    bool edges_released = false;
    bool parent_released = false;
    bool key_indexed = false;
    runtime_region* key_region = nullptr;
    bool reclaim_queued = false;

    [[nodiscard]] bool has_function(function_id fid) const noexcept
    {
        for (std::size_t i = 0; i < members.size(); ++i)
        {
            if (members[i].function == fid)
            {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] bool has_key(function_id fid, std::uint32_t inst) const noexcept
    {
        return instance == inst && has_function(fid);
    }

    [[nodiscard]] bool ready(std::uint64_t now) const noexcept
    {
        return in_table && !removed && waiting_predecessors == 0 && (ready_at_ns == 0 || now >= ready_at_ns);
    }

    [[nodiscard]] bool count_available() const noexcept
    {
        return config.execution_count == 0 || executed < config.execution_count;
    }
};

[[nodiscard]] inline bool task_reclaimable(const task_record* task) noexcept
{
    return task != nullptr && task->removed && task->children_remaining == 0 && task->running_count == 0;
}

[[nodiscard]] inline std::uint64_t region_key_hash(function_id function, std::uint32_t instance) noexcept
{
    std::uint64_t h = (static_cast<std::uint64_t>(function) << 32) | static_cast<std::uint64_t>(instance);
    h ^= h >> 33;
    h *= 0xff51afd7ed558ccdull;
    h ^= h >> 33;
    h *= 0xc4ceb9fe1a85ec53ull;
    h ^= h >> 33;
    return h;
}

// 插入一个键；命中同键则覆盖并返回 false（调用方据此决定是否计入存活数）。
[[nodiscard]] inline bool region_key_insert_slot(dyn_array<key_slot>& slots, function_id function,
                                                 std::uint32_t instance, task_record* task) noexcept
{
    const std::size_t mask = slots.size() - 1;
    std::size_t at = static_cast<std::size_t>(region_key_hash(function, instance)) & mask;
    while (slots[at].task != nullptr)
    {
        if (slots[at].function == function && slots[at].instance == instance)
        {
            slots[at].task = task;
            return false;
        }
        at = (at + 1) & mask;
    }
    slots[at].function = function;
    slots[at].instance = instance;
    slots[at].task = task;
    return true;
}

// 线性探测删除：把后续可前移的条目回填，避免墓碑堆积。
inline void region_key_erase_at(dyn_array<key_slot>& slots, std::size_t at) noexcept
{
    const std::size_t mask = slots.size() - 1;
    slots[at] = key_slot{};
    std::size_t next = (at + 1) & mask;
    while (slots[next].task != nullptr)
    {
        const std::size_t home =
            static_cast<std::size_t>(region_key_hash(slots[next].function, slots[next].instance)) & mask;
        const bool blocked = (at <= next) ? (home > at && home <= next) : (home > at || home <= next);
        if (!blocked)
        {
            slots[at] = slots[next];
            slots[next] = key_slot{};
            at = next;
        }
        next = (next + 1) & mask;
    }
}

[[nodiscard]] inline task_record* region_key_find(const runtime_region* region, function_id function,
                                                 std::uint32_t instance) noexcept
{
    if (region == nullptr || region->key_slots.size() == 0)
    {
        return nullptr;
    }
    const dyn_array<key_slot>& slots = region->key_slots;
    const std::size_t mask = slots.size() - 1;
    std::size_t at = static_cast<std::size_t>(region_key_hash(function, instance)) & mask;
    while (slots[at].task != nullptr)
    {
        if (slots[at].function == function && slots[at].instance == instance)
        {
            return slots[at].task;
        }
        at = (at + 1) & mask;
    }
    return nullptr;
}

[[nodiscard]] inline bool region_key_grow(runtime_region* region, std::size_t want) noexcept
{
    std::size_t capacity = region->key_slots.size() == 0 ? 16 : region->key_slots.size();
    while (capacity < want)
    {
        capacity *= 2;
    }
    dyn_array<key_slot> grown;
    if (!grown.resize(capacity))
    {
        return false;
    }
    for (std::size_t i = 0; i < capacity; ++i)
    {
        grown[i] = key_slot{};
    }
    for (std::size_t i = 0; i < region->key_slots.size(); ++i)
    {
        const key_slot& slot = region->key_slots[i];
        if (slot.task != nullptr)
        {
            (void)region_key_insert_slot(grown, slot.function, slot.instance, slot.task);
        }
    }
    region->key_slots = std::move(grown);
    return true;
}

inline void region_key_unindex(runtime_region* region, task_record* task) noexcept;

// 任务入表时登记它的全部键；分配失败则保持扫描兜底（key_tasks 不增，守卫不成立）。
inline void region_key_index(runtime_region* region, task_record* task) noexcept
{
    if (region == nullptr || task == nullptr || task->key_indexed)
    {
        return;
    }
    if (task->key_region != nullptr && task->key_region != region)
    {
        region_key_unindex(task->key_region, task);
    }
    const std::size_t need = (static_cast<std::size_t>(region->key_live) + task->members.size()) * 2;
    if (region->key_slots.size() < need && !region_key_grow(region, need))
    {
        return;
    }
    for (std::size_t i = 0; i < task->members.size(); ++i)
    {
        const function_id fid = task->members[i].function;
        bool duplicate = false;
        for (std::size_t j = 0; j < i; ++j)
        {
            if (task->members[j].function == fid)
            {
                duplicate = true;
                break;
            }
        }
        if (duplicate)
        {
            continue;
        }
        if (region_key_insert_slot(region->key_slots, fid, task->instance, task))
        {
            ++region->key_live;
        }
    }
    task->key_indexed = true;
    task->key_region = region;
    ++region->key_tasks;
}

inline void region_key_unindex(runtime_region* region, task_record* task) noexcept
{
    if (task == nullptr || !task->key_indexed)
    {
        return;
    }
    runtime_region* owner = task->key_region != nullptr ? task->key_region : region;
    task->key_indexed = false;
    task->key_region = nullptr;
    if (owner == nullptr || owner->key_slots.size() == 0)
    {
        return;
    }
    for (std::size_t i = 0; i < task->members.size(); ++i)
    {
        const function_id fid = task->members[i].function;
        const std::size_t mask = owner->key_slots.size() - 1;
        std::size_t at = static_cast<std::size_t>(region_key_hash(fid, task->instance)) & mask;
        while (owner->key_slots[at].task != nullptr)
        {
            if (owner->key_slots[at].task == task && owner->key_slots[at].function == fid &&
                owner->key_slots[at].instance == task->instance)
            {
                region_key_erase_at(owner->key_slots, at);
                if (owner->key_live > 0)
                {
                    --owner->key_live;
                }
                break;
            }
            at = (at + 1) & mask;
        }
    }
    if (owner->key_tasks > 0)
    {
        --owner->key_tasks;
    }
}

[[nodiscard]] inline task_record* region_read_head(runtime_region* region) noexcept
{
    if (region == nullptr)
    {
        return nullptr;
    }
    const table_block* block = region->active.load(std::memory_order_acquire);
    return block != nullptr ? block->head : region->head;
}

struct planned_layout
{
    std::uint64_t serial = 0;
    std::uint32_t ready_count = 0;
    std::uint32_t thread_count = 0;
    dyn_array<std::uint32_t> offset;
    dyn_array<task_record*> entries;
    dyn_array<double> cost;
    dyn_array<double> load;
    dyn_array<double> remaining_load;
    dyn_array<std::uint32_t> tail;
    dyn_array<std::uint32_t> slot_thread;
};

inline task_record* runtime_region::at_index(std::int64_t index) noexcept
{
    if (index < 0)
    {
        return nullptr;
    }
    task_record* current = head;
    std::int64_t i = 0;
    while (current != nullptr && i < index)
    {
        current = current->next;
        ++i;
    }
    return current;
}

inline std::int64_t runtime_region::index_of(const task_record* task) const noexcept
{
    const task_record* current = head;
    std::int64_t i = 0;
    while (current != nullptr)
    {
        if (current == task)
        {
            return i;
        }
        current = current->next;
        ++i;
    }
    return -1;
}

} // namespace thread::detail

namespace thread
{
using task_record = detail::task_record;
}

namespace thread::detail
{

struct thread_state
{
    int tag_id = 0;
    std::string name;
    dyn_array<int> subscriptions;
    bool coroutine_enabled = false;
    std::atomic<bool> stop_requested{false};
    bool started = false;
    bool exited = false;
    bool removed = false;
    std::thread worker;
    core* core_ptr = nullptr;
    thread_hooks hooks{};
    std::uint32_t thread_index = 0;
    std::uint64_t epoch = 0;
};

class basic_thread
{
public:
    basic_thread() noexcept = default;
    basic_thread(basic_thread&& other) noexcept : state_(other.state_) { other.state_ = nullptr; }
    basic_thread& operator=(basic_thread&& other) noexcept
    {
        if (this != &other)
        {
            state_ = other.state_;
            other.state_ = nullptr;
        }
        return *this;
    }
    basic_thread(const basic_thread&) = delete;
    basic_thread& operator=(const basic_thread&) = delete;
    ~basic_thread() = default;

    [[nodiscard]] bool valid() const noexcept { return state_ != nullptr; }

    [[nodiscard]] thread_identity identity() const noexcept
    {
        if (state_ == nullptr)
        {
            return thread_identity{};
        }
        return thread_identity{state_->tag_id, std::string_view(state_->name)};
    }

    [[nodiscard]] bool coroutine_enabled() const noexcept
    {
        return state_ != nullptr && state_->coroutine_enabled;
    }

    [[nodiscard]] std::span<const int> subscriptions() const noexcept
    {
        if (state_ == nullptr)
        {
            return std::span<const int>{};
        }
        return std::span<const int>(state_->subscriptions.data(), state_->subscriptions.size());
    }

    [[nodiscard]] int index_in(int tag_id) const noexcept
    {
        if (state_ == nullptr)
        {
            return -1;
        }
        for (std::size_t i = 0; i < state_->subscriptions.size(); ++i)
        {
            if (state_->subscriptions[i] == tag_id)
            {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    [[nodiscard]] operating_message request_stop() noexcept
    {
        if (state_ == nullptr)
        {
            return make_om(om_err_invalid_argument.code);
        }
        state_->stop_requested = true;
        if (state_->core_ptr != nullptr)
        {
            notify_core_raw(state_->core_ptr);
        }
        return operating_message{};
    }

    void join() noexcept
    {
        if (state_ != nullptr && state_->worker.joinable())
        {
            state_->worker.join();
        }
    }

    [[nodiscard]] detail::thread_state* state_ptr() const noexcept { return state_; }

private:
    friend basic_thread make_basic_thread(thread_state* state) noexcept;
    friend struct thread_access;
    explicit basic_thread(thread_state* state) noexcept : state_(state) {}

    void release() noexcept
    {
        state_ = nullptr;
    }

    detail::thread_state* state_ = nullptr;
};

inline basic_thread make_basic_thread(thread_state* state) noexcept
{
    return basic_thread(state);
}

struct runtime_tag_entry
{
    std::string name;
    int tag_id = 0;
};

inline int runtime_tag_id_global(std::string_view name, bool create) noexcept
{
    static std::mutex mutex;
    static dyn_array<runtime_tag_entry> entries;
    static int next_id = -1;
    std::lock_guard<std::mutex> lock(mutex);
    for (std::size_t i = 0; i < entries.size(); ++i)
    {
        if (entries[i].name == name)
        {
            return entries[i].tag_id;
        }
    }
    if (!create)
    {
        return 0;
    }
    runtime_tag_entry entry;
    entry.name.assign(name.data(), name.size());
    entry.tag_id = next_id--;
    if (!entries.push_back(entry))
    {
        return 0;
    }
    return entry.tag_id;
}

struct thread_entry
{
    basic_thread thread;
};

struct function_entry
{
    function_id id = 0;
    bool valid = false;
    void (*invoke_tuple)(void*) noexcept = nullptr;
    std::size_t arity = 0;
};

template <typename F>
struct fn_traits
{
    static constexpr bool valid = false;
};

template <typename R, typename... A>
struct fn_traits<R (*)(A...)>
{
    static constexpr bool valid = true;
    using result_type = R;
    using args_tuple = std::tuple<std::decay_t<A>...>;
    static constexpr std::size_t arity = sizeof...(A);
};

template <typename R, typename... A>
struct fn_traits<R (*)(A...) noexcept>
{
    static constexpr bool valid = true;
    using result_type = R;
    using args_tuple = std::tuple<std::decay_t<A>...>;
    static constexpr std::size_t arity = sizeof...(A);
};

template <auto Func>
inline void invoke_tuple_thunk(void* tuple_ptr) noexcept
{
    if constexpr (fn_traits<decltype(Func)>::valid)
    {
        using traits = fn_traits<decltype(Func)>;
        auto* const tuple = static_cast<typename traits::args_tuple*>(tuple_ptr);
        auto call = [&]() noexcept {
            return std::apply(Func, *tuple);
        };
        if constexpr (std::is_void_v<typename traits::result_type>)
        {
            call();
        }
        else
        {
            (void)call();
        }
    }
    else
    {
        (void)tuple_ptr;
    }
}

struct function_registry_t
{
    std::mutex mutex;
    dyn_array<function_entry> entries;
};

inline function_registry_t& function_registry() noexcept
{
    static function_registry_t registry;
    return registry;
}

inline std::atomic<function_id>& function_counter() noexcept
{
    static std::atomic<function_id> counter{1};
    return counter;
}

inline function_id next_function_id() noexcept
{
    return function_counter().fetch_add(1, std::memory_order_relaxed);
}

struct function_pointer_id_entry
{
    std::uintptr_t pointer = 0;
    function_id id = 0;
    // true: 已被某个 function_id_of 实例化认领; false: 由 add_range 登记, 可被首个实例化复用
    bool claimed = false;
};

inline std::mutex& function_pointer_id_mutex() noexcept
{
    static std::mutex mutex;
    return mutex;
}

inline dyn_array<function_pointer_id_entry>& function_pointer_ids() noexcept
{
    static dyn_array<function_pointer_id_entry> entries;
    return entries;
}

inline bool find_function_pointer_entry(std::uintptr_t pointer, function_id& out_id, bool& out_claimed) noexcept
{
    std::lock_guard<std::mutex> lock(function_pointer_id_mutex());
    dyn_array<function_pointer_id_entry>& entries = function_pointer_ids();
    for (std::size_t i = 0; i < entries.size(); ++i)
    {
        if (entries[i].pointer == pointer)
        {
            out_id = entries[i].id;
            out_claimed = entries[i].claimed;
            return true;
        }
    }
    return false;
}

inline function_id find_function_pointer_id(std::uintptr_t pointer) noexcept
{
    function_id id = 0;
    bool claimed = false;
    return find_function_pointer_entry(pointer, id, claimed) ? id : 0;
}

inline void remember_function_pointer_id(std::uintptr_t pointer, function_id id, bool claimed = false) noexcept
{
    std::lock_guard<std::mutex> lock(function_pointer_id_mutex());
    dyn_array<function_pointer_id_entry>& entries = function_pointer_ids();
    for (std::size_t i = 0; i < entries.size(); ++i)
    {
        if (entries[i].pointer == pointer)
        {
            return;
        }
    }
    (void)entries.push_back(function_pointer_id_entry{pointer, id, claimed});
}

inline void claim_function_pointer_id(std::uintptr_t pointer) noexcept
{
    std::lock_guard<std::mutex> lock(function_pointer_id_mutex());
    dyn_array<function_pointer_id_entry>& entries = function_pointer_ids();
    for (std::size_t i = 0; i < entries.size(); ++i)
    {
        if (entries[i].pointer == pointer)
        {
            entries[i].claimed = true;
            return;
        }
    }
}

template <auto Func>
inline function_id function_id_of() noexcept
{
    // 每个模板实例化独占一个 id: MSVC 的 ICF 会把函数体完全相同的两个函数折叠成同一
    // 地址, 按指针值复用 id 会让两个不同任务函数拿到同一个 function_id, 第二次
    // add_task 直接撞 already_exists。指针表只用于 add_range 的运行时桥接。
    static const function_id id = []() noexcept {
        function_id value = 0;
        bool reuse = false;
        if constexpr (std::is_pointer_v<decltype(Func)>)
        {
            const auto pointer = reinterpret_cast<std::uintptr_t>(Func);
            function_id existing = 0;
            bool claimed = true;
            if (find_function_pointer_entry(pointer, existing, claimed) && existing != 0 && !claimed)
            {
                // add_range 已先行登记且尚无实例化认领: 复用同一 id,
                // 保证 range_remaining(function_id_of<&fn>()) 与区间任务一致
                claim_function_pointer_id(pointer);
                value = existing;
                reuse = true;
            }
        }
        if (!reuse)
        {
            value = next_function_id();
            if constexpr (std::is_pointer_v<decltype(Func)>)
            {
                remember_function_pointer_id(reinterpret_cast<std::uintptr_t>(Func), value, true);
            }
        }
        function_registry_t& registry = function_registry();
        std::lock_guard<std::mutex> lock(registry.mutex);
        function_entry entry;
        entry.id = value;
        entry.valid = fn_traits<decltype(Func)>::valid;
        entry.invoke_tuple = &invoke_tuple_thunk<Func>;
        entry.arity = fn_traits<decltype(Func)>::arity;
        (void)registry.entries.push_back(entry);
        return value;
    }();
    return id;
}

inline function_entry find_function(function_id id) noexcept
{
    function_registry_t& registry = function_registry();
    std::lock_guard<std::mutex> lock(registry.mutex);
    for (std::size_t i = 0; i < registry.entries.size(); ++i)
    {
        if (registry.entries[i].id == id)
        {
            return registry.entries[i];
        }
    }
    return function_entry{};
}

struct runtime_region;
struct extraction_context;

struct core
{
    std::recursive_mutex mutex;
    std::condition_variable_any cv;
    bool closing = false;
    std::atomic<bool> shutting_down{false};
    bool frame_parked = true;
    std::uint64_t epoch = 0;
    std::atomic<std::uint64_t> version{0};
    std::uint64_t run_stamp = 0;
    std::atomic<std::uint64_t> idle_epoch{0};

    dyn_array<runtime_region*> regions;
    dyn_array<thread_entry*> threads;
    task_slot_pool<task_record> tasks;
    task_id next_task_id = 1;
    std::uint32_t next_thread_index = 0;
    dyn_array<runtime_tag_entry> runtime_tags;
    int next_runtime_tag_id = -1;

    memory_policy policy{};
    std::uint32_t frame_counter = 0;
    std::uint32_t active_suspended = 0;
    std::uint32_t shrink_low_streak = 0;
    std::uint32_t reclaim_pending = 0;
    dyn_array<task_record*> reclaim_queue;
    dyn_array<task_record*> retag_pending;
    std::uint32_t successor_links = 0;
};

inline void capture_region_table(runtime_region* region, table_block* block) noexcept;

inline void scrub_task_references(core& c, task_record* target) noexcept
{
    for (std::size_t i = 0; i < c.tasks.size(); ++i)
    {
        task_record* task = c.tasks[i];
        if (task == nullptr || task == target)
        {
            continue;
        }
        for (std::size_t j = 0; j < task->successors.size();)
        {
            if (task->successors[j] == target)
            {
                task->successors.erase_at(j);
                if (c.successor_links > 0)
                {
                    --c.successor_links;
                }
            }
            else
            {
                ++j;
            }
        }
    }
}

inline void notify_all(core& c) noexcept
{
    std::lock_guard<std::recursive_mutex> lock(c.mutex);
    ++c.epoch;
    c.version.fetch_add(1, std::memory_order_release);
    for (std::size_t i = 0; i < c.regions.size(); ++i)
    {
        if (c.regions[i] != nullptr)
        {
            c.regions[i]->version.fetch_add(1, std::memory_order_release);
            table_block* block = c.regions[i]->active.load(std::memory_order_relaxed);
            if (block != nullptr)
            {
                capture_region_table(c.regions[i], block);
            }
        }
    }
    c.idle_epoch.fetch_add(1, std::memory_order_release);
    c.cv.notify_all();
}

inline table_block* clone_active(runtime_region* region) noexcept
{
    if (region == nullptr)
    {
        return nullptr;
    }
    const table_block* source = region->active.load(std::memory_order_acquire);
    if (source == nullptr)
    {
        return nullptr;
    }
    table_block* copy = heap_allocate_object<table_block>();
    if (copy == nullptr)
    {
        return nullptr;
    }
    copy->head = source->head;
    copy->tail = source->tail;
    copy->task_entries = source->task_entries;
    copy->ordered_running = source->ordered_running;
    copy->cursor = source->cursor;
    copy->round = source->round;
    copy->completed = source->completed;
    copy->next_order = source->next_order;
    copy->shard_count = source->shard_count;
    copy->has_coro_tasks = source->has_coro_tasks;
    for (std::size_t i = 0; i < source->shards.size(); ++i)
    {
        shard_line line = source->shards[i];
        if (!copy->shards.push_back(std::move(line)))
        {
            heap_release_object(copy);
            return nullptr;
        }
    }
    return copy;
}

inline void capture_region_table(runtime_region* region, table_block* block) noexcept
{
    if (region == nullptr || block == nullptr)
    {
        return;
    }
    block->head = region->head;
    block->tail = region->tail;
    block->task_entries = region->task_entries;
    block->ordered_running = region->ordered_running;
    block->cursor = region->cursor;
    block->round = region->round;
    block->completed = region->completed;
    block->next_order = region->next_order;
    block->shard_count = region->shard_count;
    block->has_coro_tasks = region->has_coro_tasks;
    block->shards.clear();
    for (std::size_t i = 0; i < region->shards.size(); ++i)
    {
        shard_line line = region->shards[i];
        (void)block->shards.push_back(std::move(line));
    }
}

inline void publish_region(core& c, runtime_region* region, table_block* draft) noexcept
{
    (void)c;
    if (region == nullptr || draft == nullptr)
    {
        return;
    }
    while (region->publish_lock.exchange(1, std::memory_order_acquire) != 0)
    {
        std::this_thread::yield();
    }
    table_block* old = region->active.load(std::memory_order_relaxed);
    const std::uint64_t new_version = region->version.load(std::memory_order_relaxed) + 1;
    if (old != nullptr)
    {
        block_retire* node = heap_allocate_object<block_retire>(old, new_version, region->retired);
        if (node != nullptr)
        {
            region->retired = node;
        }
    }
    region->active.store(draft, std::memory_order_release);
    region->version.store(new_version, std::memory_order_release);
    region->retire_version = new_version;
    region->planning.store(0, std::memory_order_release);
    region->publish_lock.store(0, std::memory_order_release);
}

inline bool begin_write(runtime_region* region) noexcept
{
    if (region == nullptr)
    {
        return false;
    }
    return region->planning.exchange(1, std::memory_order_acq_rel) == 0;
}

inline void abort_write(runtime_region* region) noexcept
{
    if (region != nullptr)
    {
        region->planning.store(0, std::memory_order_release);
    }
}

inline void release_block(runtime_region* region, table_block* block) noexcept
{
    if (region == nullptr || block == nullptr)
    {
        return;
    }
    block->pool_next = region->block_pool;
    region->block_pool = block;
}

inline void notify_core_raw(void* core_ptr) noexcept
{
    if (core_ptr == nullptr)
    {
        return;
    }
    notify_all(*static_cast<core*>(core_ptr));
}

#if LCF_THREAD_COROUTINE
struct thread_timer_context
{
    ::timing_wheel wheel{};
    core* owner = nullptr;
};

inline thread_local thread_timer_context tl_timer_context{};

inline thread_timer_context& timer_context() noexcept
{
    return tl_timer_context;
}

inline void thread_timer_fired(void*, ::timer_node* node) noexcept
{
    if (node == nullptr)
    {
        return;
    }
    coroutine_slot* slot = reinterpret_cast<coroutine_slot*>(reinterpret_cast<char*>(node) - offsetof(coroutine_slot, timer_link));
    slot->notified.store(true, std::memory_order_release);
    slot->timer_owner.store(nullptr, std::memory_order_release);
}

inline void timer_context_enter(core& c) noexcept
{
    thread_timer_context& tc = timer_context();
    if (tc.wheel.capacity() == 0)
    {
        (void)tc.wheel.create(static_cast<std::uint32_t>(safety_limits), &thread_timer_fired, &tc, now_ns());
    }
    tc.owner = &c;
}

inline bool thread_has_timers() noexcept
{
    return timer_context().wheel.size() != 0;
}
#endif

inline runtime_region* find_region(core& c, int tag_id) noexcept
{
    for (std::size_t i = 0; i < c.regions.size(); ++i)
    {
        if (c.regions[i]->tag_id == tag_id)
        {
            return c.regions[i];
        }
    }
    return nullptr;
}

inline int find_runtime_tag(core& c, std::string_view name) noexcept
{
    (void)c;
    return runtime_tag_id_global(name, false);
}

inline runtime_region* ensure_region(core& c, int tag_id, execution_mode mode = execution_mode::ordered,
                                     std::uint32_t caps = 0, bool auto_merge = true,
                                     std::uint32_t max_pending = 0) noexcept
{
    runtime_region* region = find_region(c, tag_id);
    if (region != nullptr)
    {
        return region;
    }
    region = heap_allocate_object<runtime_region>();
    if (region == nullptr)
    {
        return nullptr;
    }
    region->tag_id = tag_id;
    region->mode = mode;
    region->caps = caps;
    region->auto_merge = auto_merge;
    region->max_pending = max_pending;
    region->epochs = heap_allocate_array<epoch_slot>(64);
    if (region->epochs == nullptr)
    {
        heap_release_object(region);
        return nullptr;
    }
    region->epoch_capacity = 64;
    {
        table_block* initial_block = heap_allocate_object<table_block>();
        if (initial_block == nullptr)
        {
            heap_release_array(region->epochs, 64);
            heap_release_object(region);
            return nullptr;
        }
        initial_block->head = region->head;
        initial_block->tail = region->tail;
        initial_block->task_entries = region->task_entries;
        initial_block->ordered_running = region->ordered_running;
        initial_block->cursor = region->cursor;
        initial_block->round = region->round;
        initial_block->completed = region->completed;
        initial_block->next_order = region->next_order;
        initial_block->shard_count = region->shard_count;
        initial_block->has_coro_tasks = region->has_coro_tasks;
        if (!region->block_alloc.push_back(initial_block))
        {
            heap_release_object(initial_block);
            heap_release_array(region->epochs, 64);
            heap_release_object(region);
            return nullptr;
        }
        region->active.store(initial_block, std::memory_order_release);
    }
    if (region->posts.capacity() == 0)
    {
        region->post_capacity = 256;
    }
    if (!c.regions.push_back(region))
    {
        heap_release_object(region);
        return nullptr;
    }
    return region;
}

inline runtime_region* ensure_runtime_tag(core& c, std::string_view name, execution_mode mode,
                                          bool create) noexcept
{
    if (name.empty())
    {
        return nullptr;
    }
    int tag_id = runtime_tag_id_global(name, create);
    runtime_region* region = nullptr;
    if (tag_id == 0)
    {
        return nullptr;
    }
    region = find_region(c, tag_id);
    if (region == nullptr)
    {
        region = ensure_region(c, tag_id, mode);
    }
    return region;
}

inline void link_tail(runtime_region* region, task_record* task) noexcept
{
    region_key_index(region, task);
    task->prev = region->tail;
    task->next = nullptr;
    if (region->tail != nullptr)
    {
        region->tail->next = task;
    }
    else
    {
        region->head = task;
    }
    region->tail = task;
    task->in_table = true;
    ++region->task_entries;
}

inline void link_head(runtime_region* region, task_record* task) noexcept
{
    region_key_index(region, task);
    task->prev = nullptr;
    task->next = region->head;
    if (region->head != nullptr)
    {
        region->head->prev = task;
    }
    else
    {
        region->tail = task;
    }
    region->head = task;
    task->in_table = true;
    ++region->task_entries;
}

inline void link_at(runtime_region* region, task_record* task, std::uint32_t position) noexcept
{
    region_key_index(region, task);
    if (position == 0)
    {
        link_tail(region, task);
        return;
    }
    task_record* current = region->head;
    std::uint32_t index = 1;
    while (current != nullptr && index < position)
    {
        current = current->next;
        ++index;
    }
    if (current == nullptr)
    {
        link_tail(region, task);
        return;
    }
    task->next = current;
    task->prev = current->prev;
    if (current->prev != nullptr)
    {
        current->prev->next = task;
    }
    else
    {
        region->head = task;
    }
    current->prev = task;
    task->in_table = true;
    ++region->task_entries;
}

inline void unlink_task(runtime_region* region, task_record* task) noexcept
{
    if (!task->in_table || region == nullptr)
    {
        return;
    }
    region_key_unindex(region, task);
    if (task->prev != nullptr)
    {
        task->prev->next = task->next;
    }
    else
    {
        region->head = task->next;
    }
    if (task->next != nullptr)
    {
        task->next->prev = task->prev;
    }
    else
    {
        region->tail = task->prev;
    }
    task->prev = nullptr;
    task->next = nullptr;
    task->in_table = false;
    if (region->task_entries > 0)
    {
        --region->task_entries;
    }
    region->cursor = -1;
    region->cursor_task = nullptr;
}

struct core_access;

} // namespace thread::detail

namespace thread
{
using basic_thread = detail::basic_thread;

class manager
{
public:
    manager() noexcept;
    ~manager();
    manager(const manager&) = delete;
    manager& operator=(const manager&) = delete;
    manager(manager&&) = delete;
    manager& operator=(manager&&) = delete;

    [[nodiscard]] detail::core* core_ptr() const noexcept { return core_; }

private:
    friend detail::core* detail_core_of(manager&) noexcept;
    detail::core* core_ = nullptr;
};
} // namespace thread

namespace thread::detail
{
inline detail::core& core_of(manager& self) noexcept;
}

namespace thread::detail
{
inline thread_local task_record* current_task = nullptr;
inline thread_local thread_state* current_thread = nullptr;
inline thread_local core* current_core = nullptr;
inline thread_local slice* current_slice = nullptr;
inline thread_local bool current_slice_result = true;
inline thread_local std::uint64_t current_range_begin = 0;
inline thread_local std::uint64_t current_range_end = 0;
inline thread_local task_record* current_coro_target = nullptr;
} // namespace thread::detail

namespace thread
{

struct extraction_plan
{
    alignas(8) unsigned char storage[128]{};
};

struct extraction_unit
{
    task_record* first = nullptr;
    std::uint32_t count = 0;
};

class region_view
{
public:
    region_view(detail::core* core_ptr, detail::runtime_region* region_ptr) noexcept
        : core_(core_ptr), region_(region_ptr)
    {
    }

    [[nodiscard]] std::size_t pending() const noexcept { return region_ == nullptr ? 0 : region_->task_entries; }
    [[nodiscard]] std::uint32_t thread_count() const noexcept { return region_ == nullptr ? 0 : region_->threads; }
    [[nodiscard]] std::size_t position_count() const noexcept { return pending(); }
    [[nodiscard]] std::uint32_t shard_count() const noexcept { return region_ == nullptr ? 0 : region_->shard_count; }

    [[nodiscard]] const detail::planned_layout* planned_snapshot() const noexcept
    {
        return region_ == nullptr ? nullptr : region_->planned_snapshot;
    }

    [[nodiscard]] const task_record* first_task() const noexcept { return region_ == nullptr ? nullptr : region_->head; }
    [[nodiscard]] const task_record* next_task(const task_record* task) const noexcept
    {
        return task == nullptr ? nullptr : task->next;
    }

    template <typename Fn>
    void for_each_task(Fn&& fn) const noexcept
    {
        const task_record* current = region_ == nullptr ? nullptr : region_->head;
        while (current != nullptr)
        {
            fn(current);
            current = current->next;
        }
    }

    [[nodiscard]] std::uint32_t thread_slot(std::uint32_t thread_index) const noexcept
    {
        const detail::planned_layout* snapshot = planned_snapshot();
        if (snapshot == nullptr)
        {
            return 0xFFFFFFFFu;
        }
        for (std::size_t i = 0; i < snapshot->slot_thread.size(); ++i)
        {
            if (snapshot->slot_thread[i] == thread_index)
            {
                return static_cast<std::uint32_t>(i);
            }
        }
        return 0xFFFFFFFFu;
    }

    void ensure_shards(std::uint32_t count, std::size_t total) const noexcept
    {
        if (region_ != nullptr && region_->shard_count == 0 && count != 0)
        {
            region_->shard_count = count;
            (void)region_->shards.resize(count);
            for (std::uint32_t i = 0; i < count; ++i)
            {
                auto& shard = region_->shards[i];
                shard.begin = static_cast<std::uint32_t>(total * i / count);
                shard.end = static_cast<std::uint32_t>(total * (i + 1) / count);
                shard.cursor = shard.begin;
                shard.tail = shard.end;
            }
        }
    }

    [[nodiscard]] const task_record* at_position(std::size_t position) const noexcept
    {
        if (region_ == nullptr || region_->mode != execution_mode::ordered || position == 0)
        {
            return at_index(position);
        }
        const task_record* current = region_->head;
        std::size_t index = 1;
        while (current != nullptr && index < position)
        {
            current = current->next;
            ++index;
        }
        return current;
    }

    [[nodiscard]] const task_record* at_index(std::size_t index) const noexcept
    {
        if (region_ == nullptr)
        {
            return nullptr;
        }
        const task_record* current = region_->head;
        std::size_t i = 0;
        while (current != nullptr && i < index)
        {
            current = current->next;
            ++i;
        }
        return current;
    }

    bool try_claim(task_record* task) const noexcept
    {
        if (region_ == nullptr || task == nullptr || !task->in_table || task->removed || task->running)
        {
            return false;
        }
        task->running = true;
        task->running_count += 1;
        task->last_round = region_->round;
        return true;
    }

private:
    [[maybe_unused]] detail::core* core_ = nullptr;
    detail::runtime_region* region_ = nullptr;
};
}

namespace thread::detail
{
} // namespace thread::detail
