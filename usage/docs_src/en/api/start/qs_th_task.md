---
id: qs_th_task
title: "Thread Example 1: Task Scheduling and Sequence Mapping"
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
Demonstrates ordering adjustments and manual driving on an `ordered` sequence table, worker subscriptions on a `random` table, and running independent task handles concurrently.

## Interface overview

| Interface | Description |
|---|---|
| `m.create_sequence_table(cfg)` | Creates a sequence table; `cfg.mode` selects `ordered` (serial) or `random` (concurrent). |
| `m.create_task<&fn>(args...)` | Creates a task with bound arguments and returns a `task_handle`. |
| `m.bind_to_sequence(table, task, order, rounds)` | Maps a task into a table (`order` is 1-based, `0` appends to tail; `rounds` is execution rounds). |
| `m.set_entry_order(table, task, pos)` | Moves a task to position `pos` inside an `ordered` table. |
| `m.sequence_position(table, task)` / `m.task_count(table)` | Returns 1-based position / active mapping count. |
| `m.create_worker(name)` + `m.subscribe_worker(w, table)` | Creates a worker thread and subscribes it to a table. |
| `m.run_sequence_until_idle(table)` / `m.wait_sequence_idle(table, timeout)` | Drives the table on the caller thread / waits for workers to finish. |

## Complete example

This program uses only public interfaces of `thread/manager.hpp` and has been compiled and run locally:

```cpp
#include "thread/manager.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>

int g_trace[8]{};
std::atomic<int> g_trace_len{0};
std::atomic<int> g_parallel_sum{0};

void step_begin() noexcept
{
    int idx = g_trace_len.fetch_add(1, std::memory_order_relaxed);
    g_trace[idx] = 1;
}

void step_middle() noexcept
{
    int idx = g_trace_len.fetch_add(1, std::memory_order_relaxed);
    g_trace[idx] = 2;
}

void step_finish() noexcept
{
    int idx = g_trace_len.fetch_add(1, std::memory_order_relaxed);
    g_trace[idx] = 3;
}

void accumulate(std::atomic<int>* total, int value) noexcept
{
    total->fetch_add(value, std::memory_order_relaxed);
}

void check(bool ok, const char* label)
{
    if (!ok)
    {
        std::printf("fail: %s\n", label);
        std::exit(1);
    }
}

int main()
{
    thread::manager m;

    // 1. 有序顺序表：不启动工作线程，由主线程手动驱动
    thread::table_handle seq = m.create_sequence_table();
    thread::task_handle t_begin = m.create_task<&step_begin>();
    thread::task_handle t_middle = m.create_task<&step_middle>();
    thread::task_handle t_finish = m.create_task<&step_finish>();
    (void)m.bind_to_sequence(seq, t_begin, 0, 1);
    (void)m.bind_to_sequence(seq, t_middle, 0, 1);
    (void)m.bind_to_sequence(seq, t_finish, 0, 1);
    check(m.task_count(seq) == 3, "sequence has 3 tasks");

    // 把 finish 调到位置 1（位置从 1 开始计数）
    check(m.set_entry_order(seq, t_finish, 1).ok(), "set_entry_order");
    check(m.sequence_position(seq, t_finish) == 1, "position of finish is 1");

    check(m.run_sequence_until_idle(seq).ok(), "run_sequence_until_idle");
    check(g_trace[0] == 3 && g_trace[1] == 1 && g_trace[2] == 2, "order finish, begin, middle");

    // 2. 并行顺序表：订阅 2 个工作线程，同一函数创建多个独立任务句柄并发执行
    thread::sequence_table_config pcfg{};
    pcfg.mode = thread::execution_mode::random;
    thread::table_handle pseq = m.create_sequence_table(pcfg);
    for (int i = 0; i < 2; ++i)
    {
        thread::basic_thread w = m.create_worker(i == 0 ? "pw0" : "pw1");
        check(m.subscribe_worker(w, pseq).ok(), "subscribe_worker");
    }
    for (int v = 1; v <= 10; ++v)
    {
        thread::task_handle th = m.create_task<&accumulate>(&g_parallel_sum, v);
        (void)m.bind_to_sequence(pseq, th, 0, 1);
    }
    check(m.task_count(pseq) == 10, "10 task handles created");

    check(m.wait_sequence_idle(pseq, std::chrono::seconds(2)).ok(), "wait_sequence_idle");
    check(g_parallel_sum.load() == 55, "parallel sum is 55");
    check(m.pending_count(pseq) == 0, "no pending units");

    m.shutdown();
    std::printf("task scheduling example passed\n");
    return 0;
}
```

## Key points

- One `task_handle` can be mapped into multiple sequence tables and tracked independently in each.
- `rounds` (4th argument of `bind_to_sequence`) controls per-mapping rounds, while `task_config.execution_count` limits global runs.
- `wait_sequence_idle` only waits without driving; make sure workers are subscribed first.

## Related pages

[Quick Start](quickstart), [Thread example 2: range and post](qs_th_range), [Thread example 3: async slots and coroutines](qs_th_async), [Thread module](thread_manager).
