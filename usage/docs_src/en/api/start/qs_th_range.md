---
id: qs_th_range
title: "Thread Example 2: Range Parallelism and Posting"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 11
icon: X
header: thread/manager.hpp
---
Demonstrates range tasks with `create_range_task`, one-step `parallel_for`, and one-shot `post` calls.

## Interface overview

| Interface | Description |
|---|---|
| `m.create_range_task<&fn>(begin, end, grain)` | Creates a range task with signature `void fn(uint64_t begin, uint64_t end) noexcept`. |
| `m.parallel_for(table, begin, end, grain, fn)` | Splits `[begin, end)` on a sequence table and waits for completion. |
| `m.post<&fn>(table, args...)` | Posts a one-shot call to a sequence table. |
| `m.pending_count(table)` | Returns remaining pending rounds. |

## Complete example

This program uses only public interfaces of `thread/manager.hpp` and has been compiled and run locally:

```cpp
#include "thread/manager.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

std::array<int, 1000> g_squares{};
std::atomic<int> g_mail_total{0};

void square_range(std::uint64_t begin, std::uint64_t end) noexcept
{
    for (std::uint64_t i = begin; i < end; ++i)
    {
        const int v = static_cast<int>(i);
        g_squares[i] = v * v;
    }
}

void clear_squares(std::uint64_t begin, std::uint64_t end) noexcept
{
    for (std::uint64_t i = begin; i < end; ++i)
    {
        g_squares[i] = 0;
    }
}

void add_mail(int value) noexcept
{
    g_mail_total.fetch_add(value, std::memory_order_relaxed);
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

    // 1. 区间任务：绑定到并行顺序表，按 grain=100 切分 [0, 1000)
    thread::sequence_table_config rcfg{};
    rcfg.mode = thread::execution_mode::random;
    thread::table_handle rseq = m.create_sequence_table(rcfg);
    thread::basic_thread rw = m.create_worker("range-worker");
    (void)m.subscribe_worker(rw, rseq);

    thread::task_handle range_task = m.create_range_task<&square_range>(0, 1000, 100);
    check(range_task.valid(), "create_range_task");
    (void)m.bind_to_sequence(rseq, range_task, 0, 1);
    check(m.wait_sequence_idle(rseq, std::chrono::seconds(2)).ok(), "range task idle");

    std::uint64_t sum = 0;
    for (int v : g_squares)
    {
        sum += static_cast<std::uint64_t>(v);
    }
    check(sum == 332833500ULL, "sum of squares 0..999");

    // 2. parallel_for：切分区间并行执行并等待全部完成
    check(m.parallel_for(rseq, 0, 1000, 50, &clear_squares), "parallel_for");
    check(g_squares[500] == 0 && g_squares[999] == 0, "parallel_for cleared range");

    // 3. post：向有序顺序表投递一次性函数调用（按投递顺序执行）
    thread::sequence_table_config mcfg{};
    mcfg.mode = thread::execution_mode::ordered;
    thread::table_handle mseq = m.create_sequence_table(mcfg);
    check(m.post<&add_mail>(mseq, 10).ok(), "post 10");
    check(m.post<&add_mail>(mseq, 20).ok(), "post 20");
    check(m.post<&add_mail>(mseq, 30).ok(), "post 30");
    check(m.pending_count(mseq) > 0, "pending_count > 0");

    check(m.run_sequence_until_idle(mseq, std::chrono::seconds(2)).ok(), "drive mail sequence");
    check(g_mail_total.load() == 60, "mail sum is 60");
    check(m.pending_count(mseq) == 0, "mail sequence idle");

    m.shutdown();
    std::printf("range and post example passed\n");
    return 0;
}
```

## Key points

- Range tasks can also be mapped into multiple sequence tables, each covering `[begin, end)` independently.
- `parallel_for` expects `void(*)(std::uint64_t, std::uint64_t) noexcept`.
- On an `ordered` table `post` executes in posting order.

## Related pages

[Quick Start](quickstart), [Thread example 1: scheduling and mapping](qs_th_task), [Thread example 3: async slots and coroutines](qs_th_async), [Thread module](thread_manager).
