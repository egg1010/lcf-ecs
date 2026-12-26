---
id: qs_th_task
title: "多线程示例 1：任务调度与顺序映射"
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
本例演示 `ordered` 顺序表的顺序调整与手动驱动、`random` 顺序表的工作线程订阅，以及同一函数创建多个独立任务句柄并行执行。

## 接口速览

| 接口 | 作用 |
|---|---|
| `m.create_sequence_table(cfg)` | 创建顺序表；`cfg.mode` 为 `ordered`（顺序串行）或 `random`（多线程并发消费）。 |
| `m.create_task<&fn>(args...)` | 创建任务并绑定运行参数，返回 `task_handle`（多次调用生成独立句柄）。 |
| `m.bind_to_sequence(table, task, order, rounds)` | 把任务映射进顺序表；`order` 从 1 起（`0` 排末尾），`rounds` 为该映射执行轮次。 |
| `m.set_entry_order(table, task, pos)` | 调整任务在 `ordered` 顺序表中的位置（1 到当前任务数）。 |
| `m.sequence_position(table, task)` / `m.task_count(table)` | 查询任务在表中的 1-based 位置 / 当前活跃映射数量。 |
| `m.create_worker(name)` + `m.subscribe_worker(w, table)` | 创建工作线程并订阅到顺序表。 |
| `m.run_sequence_until_idle(table)` / `m.wait_sequence_idle(table, timeout)` | 主线程手动驱动直到空闲 / 等待工作线程执行到空闲。 |

## 完整示例

以下程序只使用 `thread/manager.hpp` 公开接口，已在本机编译并运行通过：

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

## 使用要点

- 同一任务 `task_handle` 可以映射进多张顺序表，在各表中独立计时与执行；需要各自独立任务状态时分别调用 `create_task`。
- 映射的 `rounds`（`bind_to_sequence` 第四参）与 `task_config.execution_count`（全局总执行上限）可分别控制单表轮次与全局寿命。
- `wait_sequence_idle` 只等待不主动执行，调用前确保该表已订阅工作线程。

## 相关页面

[快速上手](quickstart)、[多线程示例 2：区间并行与投递](qs_th_range)、[多线程示例 3：异步结果槽与协程](qs_th_async)、[Thread 多线程模块](thread_manager)。
