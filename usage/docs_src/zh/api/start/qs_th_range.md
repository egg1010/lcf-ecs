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

本例演示 `add_range` 区间切分任务、`parallel_for` 一步并行计算、`post` 投递箱批量提交回调，以及 `pending_posts` / `pending_count` 等进度查询接口。

## 接口速览

| 接口 | 作用 |
|---|---|
| `m.add_range<Tag>(name, range, cfg, fn)` | 把 `[begin, end)` 按 `grain` 粒度切分为并行区间任务，函数签名为 `(uint64_t begin, uint64_t end)`。 |
| `m.parallel_for<Tag>(begin, end, grain, fn)` | 切分区间并行执行并等待完成，返回 `bool`。 |
| `m.post<Tag>(&fn, args...)` | 向标签投递箱投递一次性的函数调用（投递顺序入队）。 |
| `m.pending_posts<Tag>()` / `m.pending_count<Tag>()` | 查询投递箱待处理数量与标签总待处理数量。 |

## 完整示例

头文件：`thread/manager.hpp`。以下程序为完整示例，已在本机编译并运行通过：

```cpp
#include "thread/manager.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

struct work_tag
{
    static constexpr thread::execution_mode mode = thread::execution_mode::random;
};

struct mail_tag
{
    static constexpr thread::execution_mode mode = thread::execution_mode::ordered;
};

std::array<int, 1000> g_squares{};
std::atomic<int> g_mail_total{0};

void square_range(std::uint64_t begin, std::uint64_t end)
{
    for (std::uint64_t i = begin; i < end; ++i)
    {
        const int v = static_cast<int>(i);
        g_squares[i] = v * v;
    }
}

void add_mail(int value)
{
    g_mail_total.fetch_add(value, std::memory_order_relaxed);
}

void check(bool ok, const char* label)
{
    if (!ok)
    {
        std::printf("失败: %s\n", label);
        std::exit(1);
    }
}

int main()
{
    thread::manager m;

    for (int i = 0; i < 2; ++i)
    {
        const std::string name = "range-worker-" + std::to_string(i);
        auto w = thread::basic_thread::create<work_tag>(name);
        check(m.add_thread<work_tag>(name, std::move(w)).ok(), "启动区间工作线程");
    }

    // 区间任务：把 [0, 1000) 按粒度 100 切分为多个子任务并行计算
    thread::range_config range{0, 1000, 100};
    check(m.add_range<work_tag>("squares", range, thread::task_config{}, &square_range).ok(),
          "添加区间任务");
    m.run_until_idle<work_tag>();

    std::uint64_t sum = 0;
    for (int v : g_squares)
    {
        sum += static_cast<std::uint64_t>(v);
    }
    check(sum == 332833500ULL, "0 到 999 的平方和正确");

    // parallel_for：一步完成区间切分并等待全部完成
    check(m.parallel_for<work_tag>(0, 1000, 50, [](std::uint64_t begin, std::uint64_t end)
    {
        for (std::uint64_t i = begin; i < end; ++i)
        {
            g_squares[i] = 0;
        }
    }), "parallel_for 执行成功");
    check(g_squares[500] == 0 && g_squares[999] == 0, "parallel_for 清零结果生效");

    // post 投递箱：即时任务按投递顺序进入标签队列
    check(m.post<mail_tag>(&add_mail, 10), "投递任务 10");
    check(m.post<mail_tag>(&add_mail, 20), "投递任务 20");
    check(m.post<mail_tag>(&add_mail, 30), "投递任务 30");
    check(m.pending_posts<mail_tag>() == 3, "投递箱中有 3 个待处理任务");

    m.run_until_idle<mail_tag>();
    check(g_mail_total.load() == 60, "投递任务全部执行完成");
    check(m.pending_posts<mail_tag>() == 0, "投递箱已清空");

    m.shutdown();
    std::printf("区间并行与投递示例通过\n");
    return 0;
}
```

## 使用要点

- `thread::range_config{0, 1000, 100}` 三个字段依次为起点、终点（开区间右端）与切分粒度。
- `post` 返回 `bool` 表示是否成功入队，投递的任务同样用 `run_until_idle<Tag>()` 驱动执行。
- 对 `ordered` 标签多次 `post` 同一函数，回调按投递先后顺序执行。

## 相关页面

[快速上手](quickstart)、[多线程示例 1：任务调度与实例](qs_th_task)、[多线程示例 3：异步结果槽与续体](qs_th_async)、[Thread 多线程模块](thread_manager)。
