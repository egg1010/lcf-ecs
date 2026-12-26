---
id: qs_th_range
title: "多线程示例 2：区间并行与任务投递"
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
本例演示 `create_range_task` 区间切分任务、`parallel_for` 一步并行计算，以及 `post` 投递一次性函数调用。

## 接口速览

| 接口 | 作用 |
|---|---|
| `m.create_range_task<&fn>(begin, end, grain)` | 创建区间任务，函数签名 `void fn(uint64_t begin, uint64_t end) noexcept`。 |
| `m.parallel_for(table, begin, end, grain, fn)` | 在指定顺序表切分 `[begin, end)` 并行执行并等待完成，返回 `bool`。 |
| `m.post<&fn>(table, args...)` | 向顺序表投递一次性函数调用（执行 1 次后自动回收任务槽）。 |
| `m.pending_count(table)` | 查询顺序表剩余待执行轮次数。 |

## 完整示例

以下程序只使用 `thread/manager.hpp` 公开接口，已在本机编译并运行通过：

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

## 使用要点

- 区间任务同样可以映射到多张顺序表，每张表各自完整覆盖一次 `[begin, end)`。
- `parallel_for` 的函数指针类型为 `void(*)(std::uint64_t, std::uint64_t) noexcept`，可直接传普通函数名。
- `post` 在 `ordered` 顺序表上按投递先后顺序执行；无工作线程时调用 `run_sequence_until_idle` 驱动。

## 相关页面

[快速上手](quickstart)、[多线程示例 1：任务调度与顺序映射](qs_th_task)、[多线程示例 3：异步结果槽与协程](qs_th_async)、[Thread 多线程模块](thread_manager)。
