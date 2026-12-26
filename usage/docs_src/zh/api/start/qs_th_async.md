---
id: qs_th_async
title: "多线程示例 3：异步结果槽与协程等待"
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
本例演示 `thread::async_slot<T>` 结果写入与读取、复位复用、失败上报，以及在协程中通过 `co_await slot` 与 `timeout` 跨顺序流等待结果。

## 接口速览

| 接口 | 作用 |
|---|---|
| `slot.set(value)` / `slot.fail(om)` / `slot.cancel()` | 写入结果 / 写入失败信息 / 标记取消，并唤醒等待者。 |
| `slot.state()` / `slot.ready()` / `slot.result()` / `slot.take()` | 查询状态（`async_state`）、就绪判断、结果指针读取与取值复位为 `empty`。 |
| `co_await slot` / `slot.timeout(ns)` | 协程内直接挂起等待槽位就绪 / 带超时等待（超时返回 `om_err_timeout`）。 |
| `timeout(slot, ns)` / `when_all(...)` / `when_any(...)` | 超时、全部就绪、任一就绪的组合等待器。 |
| `task_latch(n)` + `latch.arrive()` / `latch.done()` | 计数闩锁，协程完成后调用 `arrive()` 递减计数。 |

## 完整示例

以下程序只使用 `thread/manager.hpp` 公开接口，已在本机编译并运行通过：

```cpp
#include "thread/manager.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>

using namespace std::chrono_literals;

thread::async_slot<int> g_slot_a;
thread::async_slot<int> g_slot_b;
thread::task_latch g_latch(1);
std::atomic<int> g_result{0};

#if LCF_THREAD_COROUTINE
thread::task async_consumer() noexcept
{
    // co_await 槽位本身：直接等待结果写入
    thread::async_result<int> ra = co_await g_slot_a;
    thread::async_result<int> rb = co_await g_slot_b.timeout(200ms);
    if (ra && rb && ra.value != nullptr && rb.value != nullptr)
    {
        g_result.store(*ra.value + *rb.value, std::memory_order_release);
    }
    g_latch.arrive();
}
#endif

void fill_slots_task(thread::async_slot<int>* a, thread::async_slot<int>* b) noexcept
{
    a->set(20);
    b->set(22);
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
    // 1. 槽位基础操作：set / ready / result / take 复位 / fail / cancel
    thread::async_slot<int> local;
    check(local.state() == thread::async_state::empty, "initial empty");
    local.set(7);
    check(local.ready() && local.result() != nullptr && *local.result() == 7, "set then ready");
    check(local.take() == 7 && local.state() == thread::async_state::empty, "take resets slot");
    local.fail(thread::make_om(om_err_timeout.code));
    check(local.state() == thread::async_state::failed, "fail sets failed state");

#if LCF_THREAD_COROUTINE
    thread::manager m;
    thread::sequence_table_config wcfg{};
    wcfg.mode = thread::execution_mode::ordered;
    thread::sequence_table_config pcfg{};
    pcfg.mode = thread::execution_mode::random;
    thread::table_handle wait_seq = m.create_sequence_table(wcfg);
    thread::table_handle prod_seq = m.create_sequence_table(pcfg);
    thread::basic_thread w1 = m.create_worker("coro-w");
    (void)m.subscribe_worker(w1, wait_seq);
    thread::basic_thread w2 = m.create_worker("prod-w");
    (void)m.subscribe_worker(w2, prod_seq);

    // 2. 协程在 wait_seq 上挂起等待槽位；另一个顺序流上的普通任务写入结果唤醒它
    thread::task_handle consumer_h = m.create_task<&async_consumer>();
    (void)m.bind_to_sequence(wait_seq, consumer_h, 0, 1);
    thread::task_handle fill_h = m.create_task<&fill_slots_task>(&g_slot_a, &g_slot_b);
    (void)m.bind_to_sequence(prod_seq, fill_h, 0, 1);

    // latch 记录消费者协程到达，主线程用 wait_sequence_idle 等待两张表执行完成后核对结果
    check(m.wait_sequence_idle(wait_seq, 2s).ok(), "wait_seq idle");
    check(m.wait_sequence_idle(prod_seq, 2s).ok(), "prod_seq idle");
    check(g_latch.done(), "latch arrived");
    check(g_result.load() == 42, "async sum is 42");
    std::printf("async slot result = %d\n", g_result.load());
    m.shutdown();
#else
    std::printf("async slot local test passed\n");
#endif
    return 0;
}
```

## 使用要点

- `co_await slot` 与 `timeout` 依赖 C++20 协程支持（`LCF_THREAD_COROUTINE` 为 1 时可用）。
- 协程挂起期间不会占用执行线程，同一顺序流上的其它任务可以继续运行（示例中挂起在 `wait_seq` 而写槽任务在 `prod_seq` 上执行）。
- 读取 `slot.result()` 或 `async_result.value` 前先用 `ready()` / `operator bool` 确认成功。

## 相关页面

[快速上手](quickstart)、[多线程示例 1：任务调度与顺序映射](qs_th_task)、[多线程示例 2：区间并行与投递](qs_th_range)、[Thread 多线程模块](thread_manager)。
