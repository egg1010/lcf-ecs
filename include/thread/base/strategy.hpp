#pragma once
// 提取策略与内建策略。

#include "../core/manager_core.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <type_traits>
#include <utility>

namespace thread
{
namespace detail
{
struct strategy_entry;

inline bool strategy_task_ready(const task_record* task, std::uint64_t now) noexcept
{
    if (task == nullptr || !task->in_table || task->removed || task->running)
    {
        return false;
    }
    if (task->config.execution_count != 0 && task->executed >= task->config.execution_count)
    {
        return false;
    }
    if (task->waiting_predecessors > 0 || task->ready_at_ns > now)
    {
        return false;
    }
    return true;
}

inline bool strategy_task_mergeable(const task_record* task) noexcept
{
    if (task->config.execution_count != 0 || !task->config.long_running)
    {
        return false;
    }
    if (task->config.after_count != 0 || task->config.period_ns != 0)
    {
        return false;
    }
    if (task->has_pending_retag || task->is_range || task->is_sliced)
    {
        return false;
    }
#if LCF_THREAD_COROUTINE
    if (task->coro_task)
    {
        return false;
    }
#endif
    return task->members.size() == 1;
}

struct ordered_plan_state
{
    std::uint32_t start = 0;
    std::uint32_t cursor = 0;
    std::uint32_t limit = 0;
    const task_record* node = nullptr;
};

struct random_plan_state
{
    std::size_t cursor = 0;
    std::size_t end = 0;
    std::size_t stride = 1;
    std::size_t steal_index = 0;
    const task_record* node = nullptr;
    const task_record* steal_node = nullptr;
    bool steal_started = false;
};

struct planned_plan_state
{
    std::uint64_t layout_serial = 0;
    std::uint32_t slot = 0;
    std::uint32_t cursor = 0;
    std::uint32_t begin = 0;
    std::uint32_t end = 0;
    std::uint32_t ready_snapshot = 0;
    std::uint32_t thread_snapshot = 0;
    std::uint32_t steal_probe = 0;
    std::uint32_t reserved = 0;
    unsigned char spare[88]{};
};

struct planned_level_entry
{
    task_record* task = nullptr;
    double cost = 1.0;
    double level = 0.0;
    unsigned char state = 0;
};

inline bool planned_task_ready(const task_record* task, std::uint64_t now) noexcept
{
    return strategy_task_ready(task, now) && !task->is_range && task->last_round != task->region->round;
}

inline double planned_sane_cost(double value) noexcept
{
    if (!std::isfinite(value))
    {
        return 1.0;
    }
    if (value < 1e-6)
    {
        value = 1e-6;
    }
    if (value > 1e18)
    {
        value = 1e18;
    }
    return value;
}

inline double planned_cost_ns(const task_record* task, double average) noexcept
{
    if (task->measured == 0 || task->measured == 0xFFFFFFFFu)
    {
        return average;
    }
    return planned_sane_cost(std::exp2(task->cost_ewma));
}

inline std::uint32_t planned_count_ready(const runtime_region* region, std::uint64_t now) noexcept
{
    std::uint32_t count = 0;
    for (const task_record* task = region == nullptr ? nullptr : region->head; task != nullptr; task = task->next)
    {
        if (planned_task_ready(task, now))
        {
            ++count;
        }
    }
    return count;
}

inline void planned_compute_levels(dyn_array<planned_level_entry>& items) noexcept
{
    const std::size_t n = items.size();
    dyn_array<std::size_t> by_pointer;
    if (!by_pointer.resize(n))
    {
        return;
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        by_pointer[i] = i;
    }
    std::sort(by_pointer.begin(), by_pointer.end(), [&](std::size_t a, std::size_t b) noexcept {
        return items[a].task < items[b].task;
    });
    auto find_index = [&](const task_record* task) noexcept -> std::ptrdiff_t {
        std::size_t lo = 0;
        std::size_t hi = n;
        while (lo < hi)
        {
            const std::size_t mid = lo + (hi - lo) / 2;
            if (items[by_pointer[mid]].task < task)
            {
                lo = mid + 1;
            }
            else
            {
                hi = mid;
            }
        }
        if (lo < n && items[by_pointer[lo]].task == task)
        {
            return static_cast<std::ptrdiff_t>(by_pointer[lo]);
        }
        return -1;
    };
    struct level_frame
    {
        std::size_t index;
        std::size_t next;
        double best;
    };
    dyn_array<level_frame> stack;
    for (std::size_t i = 0; i < n; ++i)
    {
        if (items[i].state != 0)
        {
            continue;
        }
        items[i].state = 1;
        if (!stack.push_back(level_frame{i, 0, 0.0}))
        {
            return;
        }
        while (stack.size() != 0)
        {
            level_frame& frame = stack[stack.size() - 1];
            const task_record* task = items[frame.index].task;
            if (frame.next < task->successors.size())
            {
                const task_record* successor = task->successors[frame.next++];
                const std::ptrdiff_t found = find_index(successor);
                if (found < 0)
                {
                    continue;
                }
                if (items[static_cast<std::size_t>(found)].state == 0)
                {
                    items[static_cast<std::size_t>(found)].state = 1;
                    if (!stack.push_back(level_frame{static_cast<std::size_t>(found), 0, 0.0}))
                    {
                        return;
                    }
                    continue;
                }
                if (items[static_cast<std::size_t>(found)].state == 2 &&
                    items[static_cast<std::size_t>(found)].level > frame.best)
                {
                    frame.best = items[static_cast<std::size_t>(found)].level;
                }
                continue;
            }
            items[frame.index].level = items[frame.index].cost + frame.best;
            items[frame.index].state = 2;
            stack.resize(stack.size() - 1);
        }
    }
}

inline void planned_rebuild(core& c, runtime_region* region) noexcept;
inline bool planned_should_rebuild(const core& c, const runtime_region* region) noexcept;
inline void planned_invalidate(runtime_region* region) noexcept;
} // namespace detail

struct ordered_strategy
{
    [[nodiscard]] std::uint32_t make_plan(const region_view& region, std::uint32_t thread_index,
                                          extraction_plan& plan) const noexcept
    {
        (void)thread_index;
        auto* state = reinterpret_cast<detail::ordered_plan_state*>(plan.storage);
        *state = detail::ordered_plan_state{};
        const std::uint64_t now = detail::now_ns();
        const std::size_t count = region.position_count();
        const detail::task_record* current = region.at_position(1);
        for (std::size_t i = 1; i <= count && current != nullptr; ++i)
        {
            const task_record* first = current;
            if (!detail::strategy_task_ready(first, now) || first->last_round == first->region->round)
            {
                current = region.next_task(current);
                continue;
            }
            std::uint32_t take = 1;
            if (detail::strategy_task_mergeable(first))
            {
                const std::size_t max = count < 64 ? count : 64;
                const detail::task_record* next = region.next_task(first);
                while (i + take <= max && next != nullptr)
                {
                    if (!detail::strategy_task_mergeable(next) || !detail::strategy_task_ready(next, now) ||
                        next->last_round == next->region->round)
                    {
                        break;
                    }
                    ++take;
                    next = region.next_task(next);
                }
            }
            state->limit = take;
            state->cursor = 0;
            state->start = static_cast<std::uint32_t>(i - 1);
            state->node = current;
            return take;
        }
        return 0;
    }

    [[nodiscard]] bool next(const region_view& region, extraction_plan& plan, extraction_unit& unit) const noexcept
    {
        auto* state = reinterpret_cast<detail::ordered_plan_state*>(plan.storage);
        if (state->cursor >= state->limit)
        {
            state->node = nullptr;
            unit.first = nullptr;
            unit.count = 0;
            return false;
        }
        const std::size_t count = region.position_count();
        std::uint32_t taken = 0;
        while (state->cursor < state->limit && state->start + state->cursor < count && state->node != nullptr)
        {
            const task_record* t = state->node;
            state->node = region.next_task(state->node);
            ++state->cursor;
            task_record* task = const_cast<task_record*>(t);
            if (region.try_claim(task))
            {
                if (taken == 0)
                {
                    unit.first = task;
                }
                ++taken;
                if (taken >= 64)
                {
                    break;
                }
            }
        }
        if (state->cursor >= state->limit)
        {
            state->node = nullptr;
        }
        unit.count = taken;
        return taken != 0;
    }
};

struct random_strategy
{
    [[nodiscard]] std::uint32_t make_plan(const region_view& region, std::uint32_t thread_index,
                                          extraction_plan& plan) const noexcept
    {
        auto* state = reinterpret_cast<detail::random_plan_state*>(plan.storage);
        *state = detail::random_plan_state{};
        const std::size_t total = region.pending();
        const std::uint32_t threads = region.thread_count() == 0 ? 1 : region.thread_count();
        std::uint32_t slices = threads * 2;
        if (slices == 0)
        {
            slices = 1;
        }
        region.ensure_shards(slices, total);
        state->cursor = static_cast<std::size_t>(thread_index % slices);
        state->end = total;
        state->stride = slices;
        const task_record* node = region.first_task();
        for (std::size_t i = 0; node != nullptr && i < state->cursor; ++i)
        {
            node = region.next_task(node);
        }
        state->node = node;
        return static_cast<std::uint32_t>(total == 0 || state->cursor >= total ? 0 : (total - state->cursor + slices - 1) / slices);
    }

    [[nodiscard]] bool next(const region_view& region, extraction_plan& plan, extraction_unit& unit) const noexcept
    {
        auto* state = reinterpret_cast<detail::random_plan_state*>(plan.storage);
        while (state->cursor < state->end)
        {
            const task_record* t = state->node;
            const task_record* next_node = state->node;
            for (std::size_t s = 0; s < state->stride && next_node != nullptr; ++s)
            {
                next_node = region.next_task(next_node);
            }
            state->cursor += state->stride;
            state->node = next_node;
            if (t == nullptr || t->is_range)
            {
                continue;
            }
            if (!detail::strategy_task_ready(t, detail::now_ns()) || t->last_round == t->region->round)
            {
                continue;
            }
            task_record* task = const_cast<task_record*>(t);
            if (region.try_claim(task))
            {
                unit.first = task;
                unit.count = 1;
                return true;
            }
        }
        state->node = nullptr;
        // 自己的分片扫完：从其它分片尾部偷一个就绪任务（伪随机起点简化为轮转扫描）。
        if (state->stride > 1 && state->end != 0)
        {
            const std::size_t own = state->cursor % state->stride;
            if (!state->steal_started)
            {
                state->steal_started = true;
                const task_record* tail_node = region.first_task();
                std::size_t count = 0;
                while (tail_node != nullptr && count < state->end)
                {
                    state->steal_node = tail_node;
                    tail_node = region.next_task(tail_node);
                    ++count;
                }
                state->steal_index = count;
            }
            while (state->steal_index > 0 && state->steal_node != nullptr)
            {
                const task_record* t = state->steal_node;
                const std::size_t index = state->steal_index - 1;
                state->steal_node = t->prev;
                --state->steal_index;
                if (index % state->stride == own)
                {
                    continue;
                }
                if (t->is_range)
                {
                    continue;
                }
                if (!detail::strategy_task_ready(t, detail::now_ns()) || t->last_round == t->region->round)
                {
                    continue;
                }
                task_record* task = const_cast<task_record*>(t);
                if (region.try_claim(task))
                {
                    unit.first = task;
                    unit.count = 1;
                    return true;
                }
            }
            state->steal_node = nullptr;
            state->steal_index = 0;
        }
        unit.first = nullptr;
        unit.count = 0;
        return false;
    }
};

namespace detail
{
inline void planned_invalidate(runtime_region* region) noexcept
{
    if (region == nullptr)
    {
        return;
    }
    heap_release_object(region->planned_snapshot);
    region->planned_snapshot = nullptr;
    ++region->planned_serial_ctr;
    region->planned_probe_count = 0;
}

inline bool planned_should_rebuild(const core&, const runtime_region* region) noexcept
{
    const planned_layout* snapshot = region == nullptr ? nullptr : region->planned_snapshot;
    if (snapshot == nullptr || snapshot->thread_count != region->threads)
    {
        return true;
    }
    const std::uint32_t ready = planned_count_ready(region, now_ns());
    const std::uint32_t baseline = snapshot->ready_count;
    if (baseline == 0)
    {
        return ready > 0;
    }
    if (ready >= baseline)
    {
        return (ready - baseline) * 4 >= baseline;
    }
    return (baseline - ready) * 4 >= baseline;
}

inline void planned_rebuild(core& c, runtime_region* region) noexcept
{
    if (region == nullptr)
    {
        return;
    }
    const std::uint64_t now = now_ns();
    dyn_array<planned_level_entry> items;
    for (const task_record* task = region->head; task != nullptr; task = task->next)
    {
        if (!planned_task_ready(task, now))
        {
            continue;
        }
        planned_level_entry entry;
        entry.task = const_cast<task_record*>(task);
        if (!items.push_back(entry))
        {
            return;
        }
    }
    const std::size_t n = items.size();
    double sum = 0.0;
    std::size_t known = 0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const task_record* task = items[i].task;
        if (task->measured != 0 && task->measured != 0xFFFFFFFFu)
        {
            sum += planned_sane_cost(std::exp2(task->cost_ewma));
            ++known;
        }
    }
    const double average = planned_sane_cost(known == 0 ? 1.0 : sum / static_cast<double>(known));
    for (std::size_t i = 0; i < n; ++i)
    {
        items[i].cost = planned_cost_ns(items[i].task, average);
        items[i].level = 0.0;
        items[i].state = 0;
    }
    planned_compute_levels(items);
    std::sort(items.begin(), items.end(), [](const planned_level_entry& a, const planned_level_entry& b) noexcept {
        if (a.level != b.level)
        {
            return a.level > b.level;
        }
        if (a.cost != b.cost)
        {
            return a.cost > b.cost;
        }
        return a.task->id < b.task->id;
    });

    dyn_array<std::uint32_t> slot_threads;
    for (std::size_t i = 0; i < c.threads.size(); ++i)
    {
        if (c.threads[i] == nullptr || c.threads[i]->thread.state_ptr() == nullptr)
        {
            continue;
        }
        const thread_state* state = c.threads[i]->thread.state_ptr();
        bool subscribed = false;
        for (std::size_t j = 0; j < state->subscriptions.size(); ++j)
        {
            if (state->subscriptions[j] == region->tag_id)
            {
                subscribed = true;
                break;
            }
        }
        if (subscribed)
        {
            (void)slot_threads.push_back(state->thread_index);
        }
    }
    std::sort(slot_threads.begin(), slot_threads.end());
    if (slot_threads.size() == 0)
    {
        (void)slot_threads.push_back(0);
    }
    const std::uint32_t threads = static_cast<std::uint32_t>(slot_threads.size());
    dyn_array<std::uint32_t> assignment;
    if (!assignment.resize(n))
    {
        return;
    }
    dyn_array<double> load;
    if (!load.resize(threads))
    {
        return;
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        std::uint32_t best = 0;
        double best_load = load[0];
        for (std::uint32_t j = 1; j < threads; ++j)
        {
            if (load[j] < best_load)
            {
                best = j;
                best_load = load[j];
            }
        }
        assignment[i] = best;
        load[best] += items[i].cost;
    }
    auto* layout = heap_allocate_object<planned_layout>();
    if (layout == nullptr)
    {
        return;
    }
    if (!layout->offset.resize(static_cast<std::size_t>(threads) + 1) || !layout->entries.resize(n) ||
        !layout->cost.resize(n) || !layout->load.resize(threads) || !layout->remaining_load.resize(threads) ||
        !layout->tail.resize(threads) || !layout->slot_thread.resize(threads))
    {
        heap_release_object(layout);
        return;
    }
    for (std::size_t i = 0; i < layout->offset.size(); ++i)
    {
        layout->offset[i] = 0;
    }
    for (std::size_t i = 0; i < load.size(); ++i)
    {
        load[i] = 0.0;
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        ++layout->offset[assignment[i] + 1];
    }
    for (std::uint32_t j = 1; j <= threads; ++j)
    {
        layout->offset[j] += layout->offset[j - 1];
    }
    dyn_array<std::uint32_t> fill;
    if (!fill.resize(threads))
    {
        heap_release_object(layout);
        return;
    }
    for (std::uint32_t j = 0; j < threads; ++j)
    {
        fill[j] = layout->offset[j];
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        const std::uint32_t slot = assignment[i];
        const std::uint32_t index = fill[slot]++;
        layout->entries[index] = items[i].task;
        layout->cost[index] = items[i].cost;
    }
    for (std::uint32_t j = 0; j < threads; ++j)
    {
        layout->load[j] = load[j];
        layout->remaining_load[j] = load[j];
        layout->tail[j] = layout->offset[j + 1];
        layout->slot_thread[j] = slot_threads[j];
    }
    layout->serial = ++region->planned_serial_ctr;
    layout->ready_count = static_cast<std::uint32_t>(n);
    layout->thread_count = threads;
    heap_release_object(region->planned_snapshot);
    region->planned_snapshot = layout;
    region->planned_probe_count = 0;
}
} // namespace detail

struct random_planned_strategy
{
    [[nodiscard]] std::uint32_t make_plan(const region_view& region, std::uint32_t thread_index,
                                          extraction_plan& plan) const noexcept
    {
        auto* state = reinterpret_cast<detail::planned_plan_state*>(plan.storage);
        *state = detail::planned_plan_state{};
        const detail::planned_layout* layout = region.planned_snapshot();
        if (layout == nullptr)
        {
            return 0;
        }
        const std::uint32_t slot = region.thread_slot(thread_index);
        if (slot == 0xFFFFFFFFu || static_cast<std::size_t>(slot) + 1 >= layout->offset.size())
        {
            return 0;
        }
        state->layout_serial = layout->serial;
        state->slot = slot;
        state->begin = layout->offset[slot];
        state->cursor = state->begin;
        state->end = layout->offset[slot + 1];
        state->ready_snapshot = layout->ready_count;
        state->thread_snapshot = layout->thread_count;
        state->steal_probe = slot;
        return state->end - state->begin;
    }

    [[nodiscard]] bool next(const region_view& region, extraction_plan& plan, extraction_unit& unit) const noexcept
    {
        auto* state = reinterpret_cast<detail::planned_plan_state*>(plan.storage);
        detail::planned_layout* layout = const_cast<detail::planned_layout*>(region.planned_snapshot());
        if (layout == nullptr || state->layout_serial != layout->serial)
        {
            return false;
        }
        while (state->cursor < state->end)
        {
            const std::uint32_t index = state->cursor++;
            task_record* task = layout->entries[index];
            if (task == nullptr || !detail::planned_task_ready(task, detail::now_ns()))
            {
                continue;
            }
            if (region.try_claim(task))
            {
                if (state->slot < layout->remaining_load.size())
                {
                    layout->remaining_load[state->slot] -= layout->cost[index];
                }
                unit.first = task;
                unit.count = 1;
                return true;
            }
        }
        for (std::uint32_t k = 0; k < layout->thread_count; ++k)
        {
            const std::uint32_t j = (state->steal_probe + k) % layout->thread_count;
            if (j == state->slot || layout->tail[j] <= layout->offset[j] || layout->remaining_load[j] <= 0.0)
            {
                continue;
            }
            const std::uint32_t index = --layout->tail[j];
            task_record* task = layout->entries[index];
            if (task == nullptr || !detail::planned_task_ready(task, detail::now_ns()))
            {
                continue;
            }
            if (region.try_claim(task))
            {
                layout->remaining_load[j] -= layout->cost[index];
                state->steal_probe = (j + 1) % layout->thread_count;
                unit.first = task;
                unit.count = 1;
                return true;
            }
        }
        unit.first = nullptr;
        unit.count = 0;
        return false;
    }
};

static_assert(extraction_strategy<ordered_strategy>);
static_assert(extraction_strategy<random_strategy>);
static_assert(extraction_strategy<random_planned_strategy>);
static_assert(sizeof(detail::ordered_plan_state) <= sizeof(extraction_plan));
static_assert(std::is_trivially_copyable_v<detail::ordered_plan_state>);
static_assert(sizeof(detail::random_plan_state) <= sizeof(extraction_plan));
static_assert(std::is_trivially_copyable_v<detail::random_plan_state>);
static_assert(sizeof(detail::planned_plan_state) == sizeof(extraction_plan));
static_assert(std::is_trivially_copyable_v<detail::planned_plan_state>);

namespace detail
{
struct strategy_entry
{
    strategy_id id = 0;
    std::uint32_t (*make_plan)(const region_view&, std::uint32_t, extraction_plan&) noexcept = nullptr;
    bool (*next)(const region_view&, extraction_plan&, extraction_unit&) noexcept = nullptr;
};

struct strategy_registry_t
{
    std::mutex mutex;
    dyn_array<strategy_id> ids;
    dyn_array<strategy_entry> entries;
};

inline strategy_registry_t& strategy_registry() noexcept
{
    static strategy_registry_t registry;
    return registry;
}

inline std::atomic<strategy_id>& strategy_counter() noexcept
{
    static std::atomic<strategy_id> counter{1};
    return counter;
}

template <typename Strategy>
inline strategy_id strategy_id_of_impl() noexcept
{
    static const strategy_id id = []() noexcept {
        const strategy_id value = strategy_counter().fetch_add(1, std::memory_order_relaxed);
        strategy_registry_t& registry = strategy_registry();
        std::lock_guard<std::mutex> lock(registry.mutex);
        (void)registry.ids.push_back(value);
        strategy_entry entry{};
        entry.id = value;
        entry.make_plan = [](const region_view& r, std::uint32_t i, extraction_plan& p) noexcept -> std::uint32_t {
            Strategy strategy{};
            return strategy.make_plan(r, i, p);
        };
        entry.next = [](const region_view& r, extraction_plan& p, extraction_unit& u) noexcept -> bool {
            Strategy strategy{};
            return strategy.next(r, p, u);
        };
        (void)registry.entries.push_back(entry);
        return value;
    }();
    return id;
}

inline bool strategy_registered(strategy_id id) noexcept
{
    strategy_registry_t& registry = strategy_registry();
    std::lock_guard<std::mutex> lock(registry.mutex);
    for (std::size_t i = 0; i < registry.ids.size(); ++i)
    {
        if (registry.ids[i] == id)
        {
            return true;
        }
    }
    return false;
}

inline bool strategy_lookup(strategy_id id, strategy_entry& out) noexcept
{
    strategy_registry_t& registry = strategy_registry();
    std::lock_guard<std::mutex> lock(registry.mutex);
    for (std::size_t i = 0; i < registry.entries.size(); ++i)
    {
        if (registry.entries[i].id == id)
        {
            out = registry.entries[i];
            return true;
        }
    }
    return false;
}
} // namespace detail

template <typename Strategy>
[[nodiscard]] strategy_id strategy_id_of() noexcept
{
    return detail::strategy_id_of_impl<Strategy>();
}
} // namespace thread
