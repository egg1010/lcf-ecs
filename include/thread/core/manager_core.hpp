#pragma once
#include <condition_variable>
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

// 分配器非线程安全：acquire/release 一律在进程级锁内，构造/析构留在锁外避免重入死锁。
inline std::mutex& thread_heap_mutex() noexcept
{
    static std::mutex mutex;
    return mutex;
}

// 16 条独立分配通道：不同 core / 不同线程默认分流到不同 lane，消除全局单锁竞争；
// 每次分配的头部记录所属 lane，释放时按归属 lane 加锁归还，跨线程释放安全。
struct heap_lane
{
    ::memory::layered_allocator alloc;
    std::mutex mtx;
};

inline heap_lane* heap_lanes() noexcept
{
    static heap_lane lanes[16];
    return lanes;
}

inline thread_local heap_lane* tls_heap_lane = nullptr;

inline std::uint32_t next_heap_lane_index() noexcept
{
    static std::atomic<std::uint32_t> counter{0};
    return counter.fetch_add(1, std::memory_order_relaxed) & 15u;
}

inline heap_lane* current_heap_lane() noexcept
{
    if (tls_heap_lane != nullptr)
    {
        return tls_heap_lane;
    }
    const std::size_t h = std::hash<std::thread::id>{}(std::this_thread::get_id());
    return &heap_lanes()[h & 15u];
}

struct heap_header
{
    ::memory::layered_allocator* alloc;
    std::mutex* mtx;
};

constexpr std::size_t heap_header_bytes(std::size_t align) noexcept
{
    std::size_t bytes = 16;
    while (bytes < align)
    {
        bytes *= 2;
    }
    return bytes;
}

inline void* heap_alloc_lane_raw(std::size_t bytes, std::size_t align) noexcept
{
    heap_lane* lane = current_heap_lane();
    const std::size_t hdr = heap_header_bytes(align < 16 ? 16 : align);
    void* memory = nullptr;
    {
        std::lock_guard<std::mutex> lock(lane->mtx);
        if (align > ::memory::base_alignment)
        {
            memory = lane->alloc.acquire_aligned(bytes + hdr, align);
        }
        else
        {
            memory = lane->alloc.acquire(bytes + hdr);
        }
    }
    if (memory == nullptr)
    {
        return nullptr;
    }
    heap_header* header = new (memory) heap_header{&lane->alloc, &lane->mtx};
    (void)header;
    return static_cast<char*>(memory) + hdr;
}

inline void heap_free_lane_raw(void* pointer, std::size_t align) noexcept
{
    if (pointer == nullptr)
    {
        return;
    }
    const std::size_t hdr = heap_header_bytes(align < 16 ? 16 : align);
    void* base = static_cast<char*>(pointer) - hdr;
    heap_header* header = static_cast<heap_header*>(base);
    ::memory::layered_allocator* alloc = header->alloc;
    std::mutex* mtx = header->mtx;
    std::lock_guard<std::mutex> lock(*mtx);
    alloc->hard_delete(base);
}

template <typename T, typename... Args>
inline T* heap_allocate_object(Args&&... args) noexcept
{
    constexpr std::size_t align = alignof(T) < 16 ? 16 : alignof(T);
    void* memory = nullptr;
    heap_lane* lane = current_heap_lane();
    {
        std::lock_guard<std::mutex> lock(lane->mtx);
        if constexpr (alignof(T) > ::memory::base_alignment)
        {
            memory = lane->alloc.acquire_aligned(sizeof(T) + heap_header_bytes(align), alignof(T));
        }
        else
        {
            memory = lane->alloc.template acquire_sized<sizeof(T) + heap_header_bytes(align)>();
        }
    }
    if (memory == nullptr)
    {
        return nullptr;
    }
    new (memory) heap_header{&lane->alloc, &lane->mtx};
    return new (static_cast<char*>(memory) + heap_header_bytes(align)) T(std::forward<Args>(args)...);
}

template <typename T>
inline void heap_release_object(T* pointer) noexcept
{
    if (pointer != nullptr)
    {
        pointer->~T();
        heap_free_lane_raw(pointer, alignof(T));
    }
}

template <typename T>
inline T* heap_allocate_array(std::size_t count) noexcept
{
    if (count == 0 || count > SIZE_MAX / sizeof(T))
    {
        return nullptr;
    }
    void* memory = heap_alloc_lane_raw(count * sizeof(T), alignof(T));
    if (memory == nullptr)
    {
        return nullptr;
    }
    T* array = static_cast<T*>(memory);
    for (std::size_t i = 0; i < count; ++i)
    {
        new (array + i) T();
    }
    return array;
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
    heap_free_lane_raw(pointer, alignof(T));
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
    bool has_range_tasks = false;
    std::uint32_t range_count = 0;
    bool has_periodic_tasks = false;
    std::atomic<std::int64_t> pending_units{0};
    std::atomic<std::uint32_t> post_count{0};
    std::atomic<std::uint32_t> executing_posts{0};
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
    std::uint32_t post_head = 0;
    dyn_array<key_slot> key_slots;
    std::uint32_t key_tasks = 0;
    std::uint32_t key_live = 0;
    task_record* cursor_task = nullptr;
    std::condition_variable_any cv;
    std::mutex sleep_mutex;
    std::atomic<std::uint32_t> sleepers{0};
    std::atomic<std::uint64_t> wake_seq{0};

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
    std::uint64_t pending_contrib = 0;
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
    return region->head;
}

// 与 region_pending 单任务口径一致：非周期任务的计数在锁内变化时增量同步到 pending_units，
// 外部查询无需持锁扫描链表。
inline std::uint64_t task_pending_now(task_record* task, std::uint64_t now) noexcept
{
    if (task == nullptr || !task->in_table || task->removed)
    {
        return 0;
    }
    if (task->is_range)
    {
        if (!task->count_available())
        {
            return 0;
        }
        return task->chunk_count > task->chunk_done ? (task->chunk_count - task->chunk_done) : 0;
    }
#if LCF_THREAD_COROUTINE
    if (task->coro_active.load(std::memory_order_acquire))
    {
        return 0;
    }
#endif
    if (task->running_count > 0)
    {
        return task->running_count;
    }
    if (task->count_available() && task->ready(now))
    {
        return 1;
    }
    return 0;
}

inline void refresh_pending_contrib(runtime_region* region, task_record* task) noexcept
{
    if (region == nullptr || task == nullptr)
    {
        return;
    }
    const std::uint64_t now_v = task_pending_now(task, now_ns());
    const std::int64_t old_v = static_cast<std::int64_t>(task->pending_contrib);
    const std::int64_t new_v = static_cast<std::int64_t>(now_v);
    task->pending_contrib = now_v;
    if (old_v != new_v)
    {
        region->pending_units.fetch_add(new_v - old_v, std::memory_order_relaxed);
    }
}

// 原地同步快照头字段：表块对象地址终身不变，链表节点只改 head 指针即可被快照读侧看到，
// 无需每次克隆整表或退役旧块。
inline void sync_active_table(runtime_region* region) noexcept
{
    if (region == nullptr)
    {
        return;
    }
    table_block* block = region->active.load(std::memory_order_acquire);
    if (block == nullptr)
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
}

inline void notify_region_work(core& c, runtime_region* region) noexcept;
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

    // 订阅接口（ops/manager_lifecycle.hpp）
    template <typename... Tags>
    operating_message subscribe_tags() noexcept;

    operating_message subscribe_tags_runtime(const std::string_view* tag_names, std::size_t count) noexcept;

    template <typename Tag>
    operating_message unsubscribe_tag() noexcept;

    operating_message unsubscribe_tag_runtime(std::string_view tag_name) noexcept;

    // 线程工厂（ops/manager_lifecycle.hpp）
    template <typename Tag>
    static basic_thread create(std::string_view thread_name, bool enable_coroutine = false) noexcept;

    template <typename Tag>
    static basic_thread create(std::string_view thread_name, thread_hooks hooks) noexcept;

    static basic_thread create_runtime(std::string_view tag_name, std::string_view thread_name,
                                       bool enable_coroutine = false) noexcept;

    static basic_thread create_runtime(std::string_view tag_name, std::string_view thread_name,
                                       thread_hooks hooks) noexcept;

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
    int heap_lane_id = 0;
    std::atomic<runtime_region*> tag_map[129]{};
    std::atomic<runtime_region*> notify_regions[256]{};
    std::atomic<std::uint32_t> notify_region_count{0};
    std::atomic<bool> has_multi_sub_workers{false};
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
    // 锁 c.mutex（递归锁，已持有也可安全重入）保证与任何 CV 的 wait_for(lock, ...) 不丢唤醒；
    // 只递增全局控制序号并唤醒睡眠者，不再克隆表块或遍历改 region->version。
    std::lock_guard<std::recursive_mutex> lock(c.mutex);
    c.idle_epoch.fetch_add(1, std::memory_order_seq_cst);
    c.cv.notify_all();
    const std::size_t size = c.regions.size();
    for (std::size_t i = 0; i < size; ++i)
    {
        runtime_region* region = c.regions[i];
        if (region != nullptr)
        {
            region->wake_seq.fetch_add(1, std::memory_order_release);
            if (region->sleepers.load(std::memory_order_seq_cst) != 0)
            {
                region->cv.notify_all();
            }
        }
    }
}

// 唤醒指定标签的等待者（内部持递归锁 c.mutex，与 region->cv 睡眠使用的 lock 同一把锁配对，绝不丢唤醒）：
// 只递增本标签 wake_seq、无本标签睡眠者时不进 CV、不碰其它标签，也不克隆表块；若存在多订阅 worker 同步通知 c.cv。
inline void notify_region_work(core& c, runtime_region* region) noexcept
{
    if (region == nullptr)
    {
        return;
    }
    std::lock_guard<std::recursive_mutex> lock(c.mutex);
    sync_active_table(region);
    region->wake_seq.fetch_add(1, std::memory_order_release);
    if (region->sleepers.load(std::memory_order_seq_cst) != 0)
    {
        region->cv.notify_all();
    }
    if (c.has_multi_sub_workers.load(std::memory_order_acquire))
    {
        c.idle_epoch.fetch_add(1, std::memory_order_release);
        c.cv.notify_all();
    }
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
    if (tag_id > 0 && tag_id <= 128)
    {
        return c.tag_map[tag_id].load(std::memory_order_acquire);
    }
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
    if (region->tag_id > 0 && region->tag_id <= 128)
    {
        c.tag_map[region->tag_id].store(region, std::memory_order_release);
    }
    const std::uint32_t notify_idx = c.notify_region_count.load(std::memory_order_relaxed);
    if (notify_idx < 256)
    {
        c.notify_regions[notify_idx].store(region, std::memory_order_release);
        c.notify_region_count.store(notify_idx + 1, std::memory_order_release);
    }
    return region;
}

[[nodiscard]] inline runtime_region* find_region_fast(core& c, int tag_id) noexcept
{
    if (tag_id > 0 && tag_id <= 128)
    {
        runtime_region* region = c.tag_map[tag_id].load(std::memory_order_acquire);
        if (region != nullptr)
        {
            return region;
        }
        return nullptr;
    }
    std::lock_guard<std::recursive_mutex> lock(c.mutex);
    return find_region(c, tag_id);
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
    region->version.fetch_add(1, std::memory_order_release);
    if (task->is_range)
    {
        ++region->range_count;
        region->has_range_tasks = true;
    }
    refresh_pending_contrib(region, task);
    sync_active_table(region);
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
    region->version.fetch_add(1, std::memory_order_release);
    if (task->is_range)
    {
        ++region->range_count;
        region->has_range_tasks = true;
    }
    refresh_pending_contrib(region, task);
    sync_active_table(region);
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
    region->version.fetch_add(1, std::memory_order_release);
    if (task->is_range)
    {
        ++region->range_count;
        region->has_range_tasks = true;
    }
    refresh_pending_contrib(region, task);
    sync_active_table(region);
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
    region->version.fetch_add(1, std::memory_order_release);
    if (task->is_range && region->range_count > 0)
    {
        --region->range_count;
    }
    region->has_range_tasks = region->range_count != 0;
    refresh_pending_contrib(region, task);
    sync_active_table(region);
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

    // 引擎接口（ops/manager_engine.hpp）
    operating_message add_bundle_runtime(std::string_view tag_name, const function_id* functions, std::size_t count,
                                         const task_config& config) noexcept;

    template <typename Tag, typename F>
    operating_message add_range(std::string_view name, range_config range, const task_config& config, F&& fn) noexcept;

    template <typename F>
    operating_message add_range_runtime(std::string_view tag_name, std::string_view name, range_config range,
                                        const task_config& config, F&& fn) noexcept;

    template <typename Tag>
    std::uint64_t range_remaining(function_id id) noexcept;

    std::uint64_t range_remaining_runtime(function_id id) noexcept;

    template <typename Tag, typename F, typename... Args>
    bool post(F&& fn, Args&&... args) noexcept;

    template <typename F, typename... Args>
    bool post_runtime(std::string_view tag_name, F&& fn, Args&&... args) noexcept;

    template <typename Tag>
    std::size_t pending_posts() noexcept;

    std::size_t pending_posts_runtime(std::string_view tag_name) noexcept;

    template <typename Tag>
    operating_message add_after(function_id target, std::span<const function_id> predecessors) noexcept;

    operating_message add_after_runtime(function_id target, std::span<const function_id> predecessors) noexcept;

    template <typename Tag>
    std::uint32_t pending_predecessors(function_id id) noexcept;

    std::uint32_t pending_predecessors_runtime(function_id id) noexcept;

    template <typename Tag>
    void wait_idle() noexcept;

    template <typename Tag>
    bool wait_idle_for(double timeout_ns) noexcept;

    void wait_idle_runtime(std::string_view tag_name) noexcept;

    bool wait_idle_for_runtime(std::string_view tag_name, double timeout_ns) noexcept;

    template <typename Tag>
    std::uint64_t pending_count() noexcept;

    std::uint64_t pending_count_runtime(std::string_view tag_name) noexcept;

    template <typename Tag>
    void set_observer(typename Tag::observer* observer) noexcept;

    template <task_observer Observer>
    void set_observer_runtime(std::string_view tag_name, Observer* observer) noexcept;

    template <typename Tag>
    operating_message run(double deadline_ns) noexcept;

    template <typename Tag>
    operating_message run_for(double budget_ns) noexcept;

    operating_message run_for_runtime(std::string_view tag_name, double budget_ns) noexcept;

    template <typename Tag>
    void set_frame_budget(double budget_ns) noexcept;

    template <typename Tag>
    double frame_budget() noexcept;

    void set_frame_budget_runtime(std::string_view tag_name, double budget_ns) noexcept;

    double frame_budget_runtime(std::string_view tag_name) noexcept;

    template <typename Tag>
    void run_until_idle() noexcept;

    template <typename Tag, typename F>
    bool parallel_for(std::uint64_t begin, std::uint64_t end, std::uint64_t grain, F&& fn,
                      double timeout_ns = 0) noexcept;

    // 异步接口（ops/manager_async.hpp）
    template <typename Tag, typename F, typename... Args>
    operating_message async_run(async_slot<async_result_of<F, Args...>>& slot, F&& fn, Args&&... args) noexcept;

    template <typename Tag, typename F, typename... Args>
    operating_message async_run(async_slot<async_result_of<F, Args...>>& slot, const task_config& config, F&& fn,
                                Args&&... args) noexcept;

    template <typename F, typename... Args>
    operating_message async_run_runtime(std::string_view tag_name, async_slot<async_result_of<F, Args...>>& slot,
                                        F&& fn, Args&&... args) noexcept;

    template <typename F, typename... Args>
    operating_message async_run_runtime(std::string_view tag_name, async_slot<async_result_of<F, Args...>>& slot,
                                        const task_config& config, F&& fn, Args&&... args) noexcept;

    template <typename ToTag, typename F, typename... Args>
    operating_message then(const async_slot_base& slot, std::string_view name, F&& fn, Args&&... args) noexcept;

    template <typename ToTag, typename F, typename... Args>
    operating_message then_ok(const async_slot_base& slot, std::string_view name, F&& fn, Args&&... args) noexcept;

    template <typename F, typename... Args>
    operating_message then_runtime(std::string_view tag_name, const async_slot_base& slot, std::string_view name,
                                   F&& fn, Args&&... args) noexcept;

    template <typename F, typename... Args>
    operating_message then_ok_runtime(std::string_view tag_name, const async_slot_base& slot, std::string_view name,
                                      F&& fn, Args&&... args) noexcept;

    // 运行接口（ops/manager_run.hpp）
    operating_message set_tag_mode_runtime(std::string_view tag_name, execution_mode mode) noexcept;

    template <typename Tag>
    operating_message run() noexcept;

    template <typename Tag>
    bool run_one() noexcept;

    operating_message run_runtime(std::string_view tag_name) noexcept;

    bool run_one_runtime(std::string_view tag_name) noexcept;

    template <typename Tag, typename Prev>
    operating_message run_after() noexcept;

    operating_message run_after_runtime(std::string_view tag_name, std::string_view prev_tag_name) noexcept;

    void frame_end() noexcept;

    void frame_begin() noexcept;

    void frame_end_runtime() noexcept;

    void frame_begin_runtime() noexcept;

    template <typename Tag>
    operating_message set_random_plan(random_plan plan) noexcept;

    operating_message set_random_plan_runtime(std::string_view tag_name, random_plan plan) noexcept;

    operating_message set_strategy_runtime(std::string_view tag_name, strategy_id strategy) noexcept;

    operating_message set_tag_capability_runtime(std::string_view tag_name, tag_capability capability,
                                                 bool enabled) noexcept;

    template <typename Tag>
    operating_message set_max_pending(std::uint32_t max_pending) noexcept;

    operating_message set_max_pending_runtime(std::string_view tag_name, std::uint32_t max_pending) noexcept;

    template <typename Tag, auto Func>
    operating_message cancel_task(std::uint32_t instance = 0) noexcept;

    operating_message cancel_task_runtime(std::string_view tag_name, function_id function) noexcept;

    template <typename Tag>
    tag_stats stats() noexcept;

    tag_stats stats_runtime(std::string_view tag_name) noexcept;

    template <typename Tag>
    std::uint32_t thread_count() noexcept;

    std::uint32_t thread_count_runtime(std::string_view tag_name) noexcept;

    template <typename Tag>
    operating_message remove_thread(std::string_view thread_name) noexcept;

    operating_message remove_thread_runtime(std::string_view tag_name, std::string_view thread_name) noexcept;

    operating_message shrink() noexcept;

    template <typename Tag>
    operating_message shrink_tag() noexcept;

    operating_message shrink_runtime(std::string_view tag_name) noexcept;

    void set_memory_policy(memory_policy policy) noexcept;

    memory_stats memory_usage() noexcept;

    // 任务接口（ops/manager_tasks.hpp）
    template <typename Tag, auto Func, typename... BoundArgs>
    operating_message add_task(const task_config& config, BoundArgs&&... bound_args) noexcept;

    template <auto Func, typename... BoundArgs>
    operating_message add_task_runtime(std::string_view tag_name, const task_config& config,
                                       BoundArgs&&... bound_args) noexcept;

    template <typename Tag, auto Func>
    operating_message adjust_order(std::uint32_t order, std::uint32_t instance = 0) noexcept;

    operating_message adjust_order_runtime(std::string_view tag_name, function_id function,
                                           std::uint32_t order) noexcept;

    template <typename Tag, typename Callback>
    operating_message for_each_task(Callback&& callback) noexcept;

    template <typename Callback>
    operating_message for_each_task_runtime(std::string_view tag_name, Callback&& callback) noexcept;

    template <typename Tag>
    std::size_t task_count() noexcept;

    std::size_t task_count_runtime(std::string_view tag_name) noexcept;

    template <typename Tag, auto... Funcs>
    operating_message reorder() noexcept;

    template <typename Tag>
    operating_message reorder(const task_key* tasks, std::size_t count) noexcept;

    operating_message reorder_runtime(std::string_view tag_name, const function_id* functions,
                                      std::size_t count) noexcept;

    template <typename Tag, auto Func>
    operating_message remove_task(std::uint32_t instance = 0) noexcept;

    template <typename Tag, auto Func>
    std::uint32_t remove_task_all() noexcept;

    operating_message remove_task_runtime(std::string_view tag_name, function_id function) noexcept;

    std::uint32_t remove_task_all_runtime(std::string_view tag_name, function_id function) noexcept;

    template <typename Tag, auto... Funcs, typename... BoundArgs>
    operating_message add_bundle(const task_config& config, BoundArgs&&... bound_args) noexcept;

    template <typename FromTag, typename ToTag, auto Func>
    operating_message retag_task(std::uint32_t order = 0, std::uint32_t instance = 0) noexcept;

    operating_message retag_task_runtime(std::string_view from_tag_name, function_id function,
                                         std::string_view to_tag_name, std::uint32_t order = 0,
                                         std::uint32_t instance = 0) noexcept;

    template <typename FromTag, auto Func>
    operating_message retag_task_to_runtime(std::string_view to_tag_name, std::uint32_t order = 0,
                                            std::uint32_t instance = 0) noexcept;

    template <typename ToTag, auto Func>
    operating_message retag_task_from_runtime(std::string_view from_tag_name, std::uint32_t order = 0,
                                              std::uint32_t instance = 0) noexcept;

    template <typename Tag, typename F, typename... Args>
    operating_message add_sliced(const task_config& config, F&& fn, Args&&... args) noexcept;

    template <typename Tag, auto Func, typename... BoundArgs>
    operating_message spawn(BoundArgs&&... bound_args) noexcept;

    template <typename Tag, auto Func, typename... BoundArgs>
    operating_message spawn(const task_config& config, BoundArgs&&... bound_args) noexcept;

    template <typename Tag, typename... BoundArgs>
    operating_message spawn_runtime(std::string_view tag_name, function_id function,
                                    BoundArgs&&... bound_args) noexcept;

    operating_message wait_children() noexcept;

    operating_message wait_children_runtime() noexcept;

    // 生命周期接口（ops/manager_lifecycle.hpp）
    void shutdown() noexcept;

    void shutdown_runtime() noexcept;

    template <typename Tag>
    operating_message add_thread(std::string_view thread_name, basic_thread&& thread) noexcept;

    operating_message add_thread_runtime(std::string_view tag_name, std::string_view thread_name,
                                         basic_thread&& thread) noexcept;

    template <typename Tag>
    basic_thread* find_thread(std::string_view thread_name) noexcept;

    basic_thread* find_thread_runtime(std::string_view tag_name, std::string_view thread_name) noexcept;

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
        detail::refresh_pending_contrib(region_, task);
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
