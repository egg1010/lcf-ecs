---
id: qs_th_task
title: "Thread Example 1: Task Scheduling & Instances"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 10
icon: X
header: thread/manager.hpp
---

This example demonstrates compile-time tags in `ordered` and `random` modes, reordering with `adjust_order`, multi-instance registration via `config.instance`, and binding and querying worker threads.

## API Overview

| Interface | Purpose |
|---|---|
| `thread::basic_thread::create<Tag>(name)` | Create a `basic_thread` handle bound to tag `Tag`. |
| `m.add_thread<Tag>(name, std::move(w))` | Start the worker thread and attach it to tag `Tag`; returns `operating_message`. |
| `m.add_task<Tag, &fn>(cfg, args...)` | Register task `fn` on the tag with bound arguments; returns `operating_message`. |
| `thread::task_config::instance` | Register the same function as multiple independent instances with distinct `instance` values. |
| `m.adjust_order<Tag, &fn>(pos, instance)` | Move an instance of a task in an ordered tag to position `pos` (1-based). |
| `m.run_until_idle<Tag>()` / `m.shutdown()` | Drive a tag until its work is drained; `shutdown` stops all worker threads. |

## Complete Example

Header: `thread/manager.hpp`. The following complete program was compiled and run locally:

```cpp
#include "thread/manager.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>

struct ordered_tag
{
    static constexpr thread::execution_mode mode = thread::execution_mode::ordered;
};

struct parallel_tag
{
    static constexpr thread::execution_mode mode = thread::execution_mode::random;
};

std::atomic<int> g_parallel_sum{0};
std::atomic<int> g_next_slot{0};
int g_trace[3] = {0, 0, 0};

void step_begin()
{
    const int slot = g_next_slot.fetch_add(1, std::memory_order_relaxed);
    g_trace[slot] = 1;
}

void step_middle()
{
    const int slot = g_next_slot.fetch_add(1, std::memory_order_relaxed);
    g_trace[slot] = 2;
}

void step_finish()
{
    const int slot = g_next_slot.fetch_add(1, std::memory_order_relaxed);
    g_trace[slot] = 3;
}

void accumulate(std::atomic<int>* total, int value)
{
    total->fetch_add(value, std::memory_order_relaxed);
}

void check(bool ok, const char* label)
{
    if (!ok)
    {
        std::printf("failed: %s\n", label);
        std::exit(1);
    }
}

int main()
{
    thread::manager m;

    // ordered tag: tasks run sequentially in queue order; adjust_order moves a task
    check(m.add_task<ordered_tag, &step_begin>(thread::task_config{}).ok(), "add begin task");
    check(m.add_task<ordered_tag, &step_middle>(thread::task_config{}).ok(), "add middle task");
    check(m.add_task<ordered_tag, &step_finish>(thread::task_config{}).ok(), "add finish task");
    check(m.task_count<ordered_tag>() == 3, "3 tasks registered");

    // Move finish to position 1 (1-based position index)
    check(m.adjust_order<ordered_tag, &step_finish>(1, 0).ok(), "move finish to front");

    m.run_until_idle<ordered_tag>();
    check(g_trace[0] == 3 && g_trace[1] == 1 && g_trace[2] == 2, "order is finish, begin, middle");
    check(m.pending_count<ordered_tag>() == 0, "no pending tasks after run");

    // random tag: attach worker threads to let multiple threads consume the tag in parallel
    for (int i = 0; i < 2; ++i)
    {
        const std::string name = "worker-" + std::to_string(i);
        auto worker = thread::basic_thread::create<parallel_tag>(name);
        check(m.add_thread<parallel_tag>(name, std::move(worker)).ok(), "add worker thread");
    }
    check(m.thread_count<parallel_tag>() == 2, "parallel_tag has 2 worker threads");

    // Same function registered as 10 independent task instances via config.instance
    for (int value = 1; value <= 10; ++value)
    {
        thread::task_config cfg;
        cfg.instance = static_cast<std::uint32_t>(value);
        check(m.add_task<parallel_tag, &accumulate>(cfg, &g_parallel_sum, value).ok(),
              "add instance task");
    }
    check(m.task_count<parallel_tag>() == 10, "10 instances of the same function");

    m.run_until_idle<parallel_tag>();
    check(g_parallel_sum.load() == 55, "sum of 1..10 is 55");

    thread::tag_stats info = m.stats<parallel_tag>();
    check(info.pending == 0, "parallel_tag has 0 pending tasks");
    check(m.find_thread<parallel_tag>("worker-0") != nullptr, "find worker-0 by name");

    m.shutdown();
    std::printf("Thread task scheduling example passed\n");
    return 0;
}
```

## Usage Notes

- The pair of function + `instance` (default 0) identifies a task; calling `add_task` again with the same pair does not add a new task.
- Worker names must be unique within a tag; use `find_thread<Tag>(name)` and `thread_count<Tag>()` to query them.
- Bound arguments follow `cfg` in `add_task` and must match the function signature (pointers can be passed to share external state).

## See Also

[Quick Start](quickstart), [Thread Example 2: Parallel Ranges & Posting](qs_th_range), [Thread Example 3: Async Slots & Continuations](qs_th_async), [thread_manager](thread_manager).
