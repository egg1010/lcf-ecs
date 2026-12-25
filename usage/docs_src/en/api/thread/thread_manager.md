---
id: thread_manager
title: "thread — Multi-threaded Task Module"
band: api
group: thread
group_title: "Thread 多线程"
group_title_en: "Thread"
band_title: "库接口"
band_title_en: "Library API"
order: 0
icon: X
header: "thread/manager.hpp thread/base/thread_types.hpp thread/base/coroutine.hpp thread/base/strategy.hpp thread/base/engine.hpp"
---
Header: `thread/manager.hpp` (pulls in the public types of `thread/base/thread_types.hpp`). Namespace: `thread`.

The thread module provides tag-driven multi-threaded tasks: threads subscribe to tags, and the tag decides the execution order and concurrency style of its tasks. Tasks, scheduling, async result slots and coroutine waits share one interface set.

## Quick start

```cpp
#include "thread/manager.hpp"

struct main_tag {};
struct worker_tag
{
    static constexpr thread::execution_mode mode = thread::execution_mode::random;
};

static int g_count = 0;
static void work() noexcept { ++g_count; }

int main()
{
    thread::manager m;
    thread::basic_thread worker = thread::create_thread<worker_tag>("worker-0");
    thread::add_thread<worker_tag>(m, "worker-0", std::move(worker));
    thread::add_task<worker_tag, &work>(m, thread::task_config{});
    thread::run<main_tag>(m);
    thread::shutdown(m);
}
```

Steps: define a tag -> `create_thread` -> `add_thread` -> `add_task` -> `run` / `run_until_idle` -> `shutdown`.

## Tag configuration

A tag is any empty type; optional members/specializations declare its behaviour.

| Declaration | Description |
|-------------|-------------|
| `Tag::mode` | `execution_mode::ordered` (default) or `execution_mode::random` |
| `Tag::parallel_units` | in-unit parallelism for ordered tags, default `false` |
| `Tag::slice_ns` | slice length for sliced tasks (ns), default `1000000` |
| `Tag::observer` | observer type with `void on_task_event(const thread::task_event_record&)` |
| `thread::tag_traits<Tag>::policy_type` | tag policy (`tag_policy<Strategy>` derived) |

```cpp
struct io_policy : thread::tag_policy<thread::ordered_strategy>
{
    static constexpr thread::tag_capability capabilities =
        thread::tag_capability::cancellable | thread::tag_capability::backpressure;
    static constexpr std::uint32_t max_pending = 4096;
};
struct io_tag {};
template <>
struct thread::tag_traits<io_tag> { using policy_type = io_policy; };
```

Queries: `tag_mode<Tag>()`, `tag_parallel_units<Tag>()`, `tag_slice_ns<Tag>()`, `tag_capabilities<Tag>()`, `tag_auto_merge<Tag>()`, `tag_max_pending<Tag>()`.

## Common types

`task_config`:

| Field | Default | Meaning |
|-------|---------|---------|
| `order` | 0 | 1-based explicit order; 0 appends to the end (ignored by random tags) |
| `instance` | 0 | instance number for the same function: the key is tag + function_id + instance |
| `execution_count` | 1 | number of executions; 0 = unlimited |
| `period_ns` | 0 | period task interval; 0 = no period |
| `long_running` | false | long-running execution |
| `after` / `after_count` | nullptr / 0 | predecessor function list of a completion edge |

Other types: `task_key{function, instance}`, `thread_identity{tag_id, name}`, `thread_hooks{on_start, on_stop, context}`,
`range_config{begin, end, grain}`, `memory_policy{auto_shrink, low_water, min_interval_frames}`, `memory_stats{task_slots_used, task_slots_capacity, region_bytes, side_bytes, block_count}`, `tag_stats{threads, pending, completed}`.
`task_event`: `added` / `removed` / `retagged` / `started` / `finished` / `cancelled` / `failed`; `task_event_record`: `event`, `id`, `thread_index`, `timestamp_ns`, `detail`.
`tag_capability`: `none`, `cancellable`, `backpressure`, `cross_thread_wake`, `timed_wait`, `latch`, `user_awaiter`, `elastic_threads`; query with `has_capability(mask, bit)`.

## Thread and tag interfaces

| Interface | Description |
|-----------|-------------|
| `create_thread<Tag>(std::string_view name, bool enable_coroutine = false) -> basic_thread` | create a thread handle |
| `create_thread<Tag>(std::string_view name, thread_hooks hooks) -> basic_thread` | create with thread hooks |
| `add_thread<Tag>(manager&, std::string_view name, basic_thread&&) -> operating_message` | start and register the thread |
| `subscribe_tags<Tags...>(basic_thread&) -> operating_message` | add subscriptions (before add_thread only) |
| `unsubscribe_tag<Tag>(basic_thread&) -> operating_message` | remove a subscription |
| `find_thread<Tag>(manager&, std::string_view name) -> basic_thread*` | find a thread |
| `thread_count<Tag>(manager&) -> std::uint32_t` | number of threads subscribed to the tag |
| `remove_thread<Tag>(manager&, std::string_view name) -> operating_message` | request the thread to exit |
| `shutdown(manager&) -> void` | idempotent shutdown |

`basic_thread`: `valid()`, `identity()`, `coroutine_enabled()`, `subscriptions()`, `index_in(tag_id)`, `request_stop()`, `join()`.
Runtime forms: `create_thread_runtime(tag_name, thread_name, enable_coroutine)`, `create_thread_runtime(tag_name, thread_name, hooks)`, `add_thread_runtime(manager&, tag_name, thread_name, thread)`, `subscribe_tags_runtime(thread, const std::string_view* names, size_t count)`, `unsubscribe_tag_runtime(thread, tag_name)`, `find_thread_runtime(manager&, tag_name, thread_name)`, `thread_count_runtime(manager&, tag_name)`, `remove_thread_runtime(manager&, tag_name, thread_name)`, `shutdown_runtime(manager&)`.

## Task operations

- `function_id_of<Func>() -> function_id`
- `add_task<Tag, Func>(manager&, const task_config&, Args&&...) -> operating_message`
- `add_task_runtime<Func>(manager&, std::string_view tag_name, const task_config&, Args&&...) -> operating_message`
- `add_bundle<Tag, Funcs...>(manager&, const task_config&, Args&&...) -> operating_message`
- `add_bundle_runtime(manager&, std::string_view tag_name, const function_id* functions, std::size_t count, const task_config&) -> operating_message`
- `add_sliced<Tag, F, Args...>(manager&, const task_config&, F&&, Args&&...) -> operating_message`
- `spawn<Tag, Func>(manager&, Args&&...) -> operating_message`; `spawn<Tag, Func>(manager&, const task_config&, Args&&...)`
- `spawn_runtime(manager&, std::string_view tag_name, function_id function, Args&&...) -> operating_message`
- `wait_children(manager&) -> operating_message`; `wait_children_runtime(manager&)`
- `adjust_order<Tag, Func>(manager&, std::uint32_t order, std::uint32_t instance = 0) -> operating_message`
- `adjust_order_runtime(manager&, std::string_view tag_name, function_id function, std::uint32_t order) -> operating_message`
- `reorder<Tag, Funcs...>(manager&) -> operating_message`; `reorder<Tag>(manager&, const task_key* keys, std::size_t count)`
- `reorder_runtime(manager&, std::string_view tag_name, const function_id* functions, std::size_t count)`
  - Error codes: key not in the tag -> `not_found`; duplicate key -> `invalid_argument`; count above the task count -> `out_of_range` (keys are validated before the count); non-ordered tag -> `unsupported_operation`.
- `for_each_task<Tag>(manager&, Callback&&) -> operating_message` (callback `(task_key, std::size_t position)`, position is 1-based)
- `for_each_task_runtime(manager&, std::string_view tag_name, Callback&&)`
- `task_count<Tag>(manager&) -> std::size_t`; `task_count_runtime(manager&, std::string_view tag_name)`
- `remove_task<Tag, Func>(manager&, std::uint32_t instance = 0) -> operating_message`
- `remove_task_all<Tag, Func>(manager&) -> std::uint32_t`
- `remove_task_runtime(manager&, std::string_view tag_name, function_id function)`; `remove_task_all_runtime(manager&, std::string_view tag_name, function_id function) -> std::uint32_t`
- `retag_self<ToTag>(std::uint32_t order = 0) -> operating_message`
- `retag_task<FromTag, ToTag, Func>(manager&, std::uint32_t order = 0, std::uint32_t instance = 0) -> operating_message`
- `retag_self_runtime(std::string_view tag_name, std::uint32_t order = 0)`; `retag_task_runtime(manager&, std::string_view from_tag_name, function_id function, std::string_view to_tag_name, std::uint32_t order = 0)`
- `add_after<Tag>(manager&, function_id target, std::span<const function_id> predecessors) -> operating_message`
- `add_after_runtime(manager&, std::string_view tag_name, function_id target, std::span<const function_id> predecessors)`
- `pending_predecessors<Tag>(manager&, function_id id) -> std::uint32_t`; `pending_predecessors_runtime(...)`
- `set_observer<Tag>(manager&, typename Tag::observer*)`; `set_observer_runtime(manager&, std::string_view tag_name, Observer*)`

## Running and scheduling

| Interface | Description |
|-----------|-------------|
| `run<Tag>(manager&) -> operating_message` | run the tag on the calling thread until no pending work remains |
| `run<Tag>(manager&, double deadline_ns) -> operating_message` | run with a deadline (NaN = unlimited) |
| `run_one<Tag>(manager&) -> bool` | execute a single unit |
| `run_after<Tag, Prev>(manager&) -> operating_message` | wait for Prev to drain, then run this tag |
| `run_until_idle<Tag>(manager&) -> void` | run until idle |
| `run_for<Tag>(manager&, double budget_ns) -> operating_message` | run within a budget |
| `frame_begin<Tag>(manager&)` / `frame_end<Tag>(manager&)` | frame boundaries |
| `set_frame_budget<Tag>(manager&, double)` / `frame_budget<Tag>(manager&) -> double` | frame budget |
| `wait_idle<Tag>(manager&) -> void` / `wait_idle_for<Tag>(manager&, double) -> bool` | wait for idle (optionally timed) |
| `pending_count<Tag>(manager&) -> std::uint64_t` | pending work count |
| `parallel_for<Tag, F>(manager&, std::uint64_t begin, std::uint64_t end, std::uint64_t grain, F&&, double timeout_ns = 0) -> bool` | range-parallel execution |
| `set_random_plan<Tag>(manager&, random_plan)` | random tag plan mode |
| `set_strategy_runtime(manager&, std::string_view tag_name, strategy_id)` | set tag strategy |
| `set_tag_capability_runtime(manager&, std::string_view tag_name, tag_capability, bool enabled)` | enable a capability |
| `set_max_pending<Tag>(manager&, std::uint32_t)` / `set_max_pending_runtime(...)` | backpressure limit |
| `cancel_task<Tag, Func>(manager&, std::uint32_t instance = 0) -> operating_message` | request cancellation |
| `is_cancelled() -> bool` | whether the current task is cancelled |
| `stats<Tag>(manager&) -> tag_stats` | tag statistics |
| `set_memory_policy(manager&, memory_policy)`, `memory_usage(manager&) -> memory_stats`, `shrink(manager&)`, `shrink_tag<Tag>(manager&)`, `shrink_runtime(manager&, tag_name)` | memory policy, usage, shrink |

Runtime forms: `run_runtime`, `run_one_runtime`, `run_after_runtime`, `run_for_runtime`, `frame_begin_runtime`, `frame_end_runtime`, `set_frame_budget_runtime`, `frame_budget_runtime`, `wait_idle_runtime`, `wait_idle_for_runtime`, `pending_count_runtime`, `set_random_plan_runtime`, `set_max_pending_runtime`, `cancel_task_runtime`, `stats_runtime`, `thread_count_runtime`, `set_tag_mode_runtime(manager&, std::string_view tag_name, execution_mode)`.

## Engine extensions

- Range tasks: `add_range<Tag, F>(manager&, std::string_view name, range_config, const task_config&, F&&) -> operating_message`; `add_range_runtime(manager&, std::string_view tag_name, std::string_view name, range_config, const task_config&, F&&)`; `range_remaining<Tag>(manager&, function_id) -> std::uint64_t`; `range_remaining_runtime(...)`. The function takes `void(std::uint64_t begin, std::uint64_t end)`.
- Post box: `post<Tag>(manager&, F&&, Args&&...) -> bool`; `post_runtime(manager&, std::string_view tag_name, F&&, Args&&...) -> bool`; `pending_posts<Tag>(manager&) -> std::size_t`; `pending_posts_runtime(...)`.
- Observer: `set_observer<Tag>(manager&, typename Tag::observer*)`; `set_observer_runtime(manager&, std::string_view tag_name, Observer*)`.
- Thread hooks: `thread_hooks{on_start, on_stop, context}`, used with `create_thread<Tag>(name, hooks)`.

```cpp
thread::add_range<worker_tag>(m, "update", {0, 10000, 1024}, cfg,
    [](std::uint64_t begin, std::uint64_t end) { /* [begin, end) */ });
thread::post<main_tag>(m, &hide_loading);
```

## Async result slots

Common `async_slot<T>` members: `state()` (`async_state::empty / running / ready / failed / cancelled`), `ready()`, `error()`, `result()`, `take()`, `set()`, `fail()`, `view_result()`, `cancel_requested()`, `cancel()`, `timeout(ns)`, `timeout_cancel(ns)`. `async_result<T>` has `operator bool`, `value` and `om`.

`cancel()`: an empty slot turns `cancelled` and returns `true`; a running slot only sets the request bit and returns `false` (observe it with `cancel_requested()` / `is_cancelled()` in the task body). After `take()` the slot is `empty` again, and `then` / `then_ok` then return `invalid_argument`.

```cpp
thread::async_slot<int> slot;
thread::async_run<worker_tag>(m, slot, [] { return 42; });
thread::run_until_idle<worker_tag>(m);
if (slot.ready())
{
    const int value = slot.take();
}
```

- `async_run<Tag, F, Args...>(manager&, async_slot<async_result_of<F, Args...>>&, F&&, Args&&...) -> operating_message`, plus the `(..., const task_config&, F&&, Args&&...)` overload; `async_run_runtime` likewise.
- `then<ToTag, F, Args...>(manager&, const async_slot_base&, std::string_view name, F&&, Args&&...) -> operating_message`; `then_ok` has the same form (runs only when the predecessor succeeded); `then_runtime` / `then_ok_runtime`.
- `wait(async_slot_base&) -> operating_message`; `wait_for(async_slot_base&, std::chrono::nanoseconds) -> operating_message`; `wait_runtime(async_slot_base&)`.
- `when_all(slots...)`, `when_any(slots...)`; `async_slot<T>::timeout(ns)`, `timeout_cancel(ns)`.

## Coroutine wait primitives

A function returning `thread::task` is a coroutine task (the thread must be created with `enable_coroutine = true`).

- `thread::yield`, `thread::sleep_for(std::chrono::nanoseconds)`, `thread::sleep_until(std::chrono::steady_clock::time_point)`
- `thread::wait_flag(const std::atomic<bool>&)`
- `thread::suspend_on(resume_token&)` + `resume(resume_token&) -> bool`, `resume_after(resume_token&, std::chrono::nanoseconds) -> operating_message`
- `thread::cancelled`, `thread::admit`
- `thread::task_latch(std::uint32_t count)` (`arrive()`, `done()`) and `thread::latch_wait(task_latch&)`

```cpp
thread::task job()
{
    co_await thread::yield{};
    co_await thread::sleep_for(std::chrono::milliseconds(1));
    if (thread::is_cancelled()) co_return;
    co_await thread::admit{};
}
```

## Error conventions

For interfaces returning `operating_message`, check `om.ok()`.

- Invalid argument: `om_err_invalid_argument`; already exists: `om_err_already_exists`; not found: `om_err_not_found`; out of range: `om_err_out_of_range`; type mismatch: `om_err_type_mismatch`; unsupported: `om_err_unsupported_operation`;
- After `shutdown`, interfaces other than `shutdown` return `om_err_shutting_down`; `shutdown` is idempotent;
- A busy run right returns `om_err_busy`; `run_one` returns `false` in that case; async interfaces also use `om_err_timeout` and `om_err_cancelled`.

## Related pages

- [Quick Start](quickstart): minimal runnable examples for all four libraries.
- [Configuration](config): compile-time macro switches.
