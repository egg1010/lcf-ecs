---
id: qs_th_async
title: "多线程示例 3：异步结果槽与续体"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 12
icon: X
header: thread/manager.hpp
---

本例演示使用 `thread::async_slot<T>` 提交异步函数、用 `thread::wait_for` 阻塞等待结果、`take()` 取回结果并复位槽位，以及用 `then` 注册任务完成后的续体回调。

## 接口速览

| 接口 | 作用 |
|---|---|
| `m.async_run<Tag>(slot, fn)` | 异步执行可调用对象 `fn` 并把结果写入 `thread::async_slot`。 |
| `slot.state()` / `slot.ready()` / `slot.result()` | 查询槽位状态（`async_state`）、是否就绪以及结果指针（未就绪为 `nullptr`）。 |
| `thread::wait_for(slot, timeout)` | 阻塞等待槽位就绪直到超时时间，返回 `operating_message`。 |
| `slot.take()` | 返回结果值 `T` 并把槽位复位为 `async_state::empty` 以便复用。 |
| `m.then<Tag>(slot, name, &cb)` | 登记当槽位所在生产任务完成后自动排队的回调任务。 |

## 完整示例

头文件：`thread/manager.hpp`。以下程序为完整示例，已在本机编译并运行通过：

```cpp
#include "thread/manager.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>

struct async_tag
{
    static constexpr thread::execution_mode mode = thread::execution_mode::random;
};

void on_continuation()
{
    std::printf("then 续体已被触发\n");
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

    // 启动真正的工作线程后，主线程才能用 thread::wait_for 阻塞等待结果
    thread::basic_thread worker = thread::basic_thread::create<async_tag>("async-worker");
    check(m.add_thread<async_tag>("async-worker", std::move(worker)).ok(), "添加 async 工作线程");

    // 异步执行并等待结果槽就绪
    thread::async_slot<int> slot;
    check(m.async_run<async_tag>(slot, []()
    {
        return 6 * 7;
    }).ok(), "提交 async_run 任务");

    check(slot.state() != thread::async_state::empty, "槽位已脱离 empty 状态");

    operating_message waited = thread::wait_for(slot, std::chrono::seconds(2));
    check(waited.ok(), "wait_for 在超时前等到结果");
    check(slot.ready() && slot.result() != nullptr, "结果已就绪");
    std::printf("异步计算结果: %d\n", *slot.result());

    // take 取走结果后槽位自动复位为 empty，可再次复用
    int value = slot.take();
    check(value == 42, "take 取回正确数值");
    check(slot.state() == thread::async_state::empty, "take 后槽位恢复 empty");

    // then 续体：任务完成后自动排队一个回调任务
    thread::async_slot<int> chained;
    check(m.async_run<async_tag>(chained, []()
    {
        return 7;
    }).ok(), "提交带续体的生产任务");
    check(m.then<async_tag>(chained, "notify_done", &on_continuation).ok(), "注册 then 续体");

    m.run_until_idle<async_tag>();
    m.shutdown();

    check(chained.take() == 7, "生产任务结果保持正确");
    std::printf("异步结果槽与续体示例通过\n");
    return 0;
}
```

## 使用要点

- 主线程使用 `wait_for` 前，确保对应标签已添加工作线程（`add_thread`），由工作线程执行任务。
- 读取结果前先检查 `waited.ok()` 或 `slot.ready()`，避免对未就绪槽位解引用。
- `then` 回调函数原型按续体任务签名编写，示例使用无参函数并在标签驱动执行时触发。

## 相关页面

[快速上手](quickstart)、[多线程示例 1：任务调度与实例](qs_th_task)、[多线程示例 2：区间并行与任务投递](qs_th_range)、[Thread 多线程模块](thread_manager)。
