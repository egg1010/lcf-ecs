---
id: qs_th_task
title: "多线程示例 1：任务调度与实例"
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

本例演示编译期标签的 `ordered` 串行与 `random` 并行两种执行模式、用 `adjust_order` 调整任务位置、`config.instance` 多实例注册以及工作线程绑定与查询。

## 接口速览

| 接口 | 作用 |
|---|---|
| `thread::basic_thread::create<Tag>(name)` | 创建绑定标签 `Tag` 的线程句柄 `basic_thread`。 |
| `m.add_thread<Tag>(name, std::move(w))` | 启动工作线程并将其加入标签 `Tag`，返回 `operating_message`。 |
| `m.add_task<Tag, &fn>(cfg, args...)` | 向标签登记任务 `fn` 并绑定运行参数，返回 `operating_message`。 |
| `thread::task_config::instance` | 同一函数以不同 `instance` 注册为多个独立任务实例。 |
| `m.adjust_order<Tag, &fn>(pos, instance)` | 调整有序标签中指定任务实例的位置（从 1 开始计数）。 |
| `m.run_until_idle<Tag>()` / `m.shutdown()` | 驱动标签执行直至没有待处理任务；`shutdown` 停止所有工作线程。 |

## 完整示例

头文件：`thread/manager.hpp`。以下程序为完整示例，已在本机编译并运行通过：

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
        std::printf("失败: %s\n", label);
        std::exit(1);
    }
}

int main()
{
    thread::manager m;

    // ordered 标签：任务按队列顺序串行执行，adjust_order 可调整位置
    check(m.add_task<ordered_tag, &step_begin>(thread::task_config{}).ok(), "添加任务 begin");
    check(m.add_task<ordered_tag, &step_middle>(thread::task_config{}).ok(), "添加任务 middle");
    check(m.add_task<ordered_tag, &step_finish>(thread::task_config{}).ok(), "添加任务 finish");
    check(m.task_count<ordered_tag>() == 3, "登记了 3 个任务");

    // 把 finish 调到位置 1（位置从 1 开始计数）
    check(m.adjust_order<ordered_tag, &step_finish>(1, 0).ok(), "调整 finish 顺序到首位");

    m.run_until_idle<ordered_tag>();
    check(g_trace[0] == 3 && g_trace[1] == 1 && g_trace[2] == 2, "顺序为 finish, begin, middle");
    check(m.pending_count<ordered_tag>() == 0, "运行后无待执行任务");

    // random 标签：把工作线程加入标签，多线程并行消费同一批任务
    for (int i = 0; i < 2; ++i)
    {
        const std::string name = "worker-" + std::to_string(i);
        auto worker = thread::basic_thread::create<parallel_tag>(name);
        check(m.add_thread<parallel_tag>(name, std::move(worker)).ok(), "添加工作线程");
    }
    check(m.thread_count<parallel_tag>() == 2, "parallel_tag 绑定 2 个工作线程");

    // 同一函数通过不同 config.instance 注册多个独立任务实例
    for (int value = 1; value <= 10; ++value)
    {
        thread::task_config cfg;
        cfg.instance = static_cast<std::uint32_t>(value);
        check(m.add_task<parallel_tag, &accumulate>(cfg, &g_parallel_sum, value).ok(),
              "添加实例任务");
    }
    check(m.task_count<parallel_tag>() == 10, "同一函数登记了 10 个实例");

    m.run_until_idle<parallel_tag>();
    check(g_parallel_sum.load() == 55, "1 到 10 并行累加结果为 55");

    thread::tag_stats info = m.stats<parallel_tag>();
    check(info.pending == 0, "parallel_tag 待处理数为 0");
    check(m.find_thread<parallel_tag>("worker-0") != nullptr, "按名称找到工作线程");

    m.shutdown();
    std::printf("多线程任务调度示例通过\n");
    return 0;
}
```

## 使用要点

- 同一函数名加同一 `instance`（默认 0）视为同一任务，多次 `add_task` 不会累加任务数量。
- 同一标签内工作线程名称需唯一，`find_thread<Tag>(name)` 可查询已绑定线程，`thread_count<Tag>()` 返回数量。
- 绑定参数写在 `add_task` 的 `cfg` 之后，函数签名与参数个数需匹配（也可在参数中传入指针接收外部状态）。

## 相关页面

[快速上手](quickstart)、[多线程示例 2：区间并行与任务投递](qs_th_range)、[多线程示例 3：异步结果槽与续体](qs_th_async)、[Thread 多线程模块](thread_manager)。
