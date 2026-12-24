---
id: time
title: "timer — 计时与定时触发"
band: modules
group: time
group_title: "时间与定时器"
group_title_en: "Time & Timers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 0
icon: T
header: "part/time/timer.hpp part/time/timer_scheduler.hpp"
---
计时器本体与调度器（含时间字面量），全局命名空间。`noexcept`。

时间测量与定时触发：墙钟时间（纳秒/微秒/毫秒/秒）与 CPU 周期测量，配对计时，定时调度器。x86/x64 提供 `rdtsc`/`rdtscp`，其他平台返回 0。

## rdtsc / rdtscp — CPU 周期读取原语

| 接口 | 说明 |
|------|------|
| `rdtsc()` | 读取 TSC 周期计数（x86/x64；其他平台返回 0） |
| `rdtscp()` | 序列化读取 TSC 周期计数（x86/x64；其他平台返回 0） |

```cpp
uint64_t tsc = rdtsc();
uint64_t tsc_serialized = rdtscp();
```

## timer — 统一计时器

| 接口 | 说明 |
|------|------|
| `timer()` | 构造并记录起点 |
| `reset()` | 重置起点 |
| `elapsed_nanoseconds()` | 墙钟已逝纳秒数 |
| `elapsed_microseconds()` | 墙钟已逝微秒数 |
| `elapsed_milliseconds()` | 墙钟已逝毫秒数 |
| `elapsed_seconds()` | 墙钟已逝秒数 |
| `elapsed_cycles()` | CPU 周期数（非 x86 返回 0） |
| `take_snapshot()` | 一次性返回 `snapshot{nanoseconds, cycles}` |

```cpp
timer t;
// ... 执行操作 ...
double ns = t.elapsed_nanoseconds();
uint64_t cycles = t.elapsed_cycles();

// 一次性快照
timer::snapshot snap = t.take_snapshot();
// snap.nanoseconds, snap.cycles
```

## timer 静态原语 — 当前时间与配对计时

| 接口 | 说明 |
|------|------|
| `timer::now_cycles()` | 当前 CPU 周期计数（绝对值，非 x86 返回 0） |
| `timer::now_nanoseconds()` | 当前墙钟纳秒（绝对值，自 epoch 起） |
| `timer::measure_nanoseconds(fn)` | 配对计时，返回 fn 执行的墙钟纳秒 |
| `timer::measure_cycles(fn)` | 配对计时，返回 fn 执行的 CPU 周期数（非 x86 返回 0） |

```cpp
uint64_t c = timer::now_cycles();
double ns = timer::now_nanoseconds();

double elapsed_ns = timer::measure_nanoseconds([]() { /* 被测代码 */ });
uint64_t elapsed_cyc = timer::measure_cycles([]() { /* 被测代码 */ });
```

## 时间字面量 — 配合 scheduler 使用

| 字面量 | 说明 |
|------|------|
| `100_ns` | 100 纳秒 |
| `100_us` | 100 微秒（= 100,000 纳秒） |
| `100_ms` | 100 毫秒（= 100,000,000 纳秒） |
| `1_sec` | 1 秒（= 1,000,000,000 纳秒） |

```cpp
double a = 100_ms;   // 100000000.0
double b = 16_ms;    // 16000000.0
double c = 1_sec;    // 1000000000.0
```

## timer::scheduler — 定时触发器

| 接口 | 说明 |
|------|------|
| `timer::scheduler::invalid_id` | 无效定时器 ID 常量 |
| `schedule_after(delay_ns, task)` | 一次性：delay_ns 纳秒后触发，返回 `timer_id`（可用字面量） |
| `schedule_every(period_ns, task)` | 周期性：每 period_ns 纳秒触发，返回 `timer_id`（可用字面量） |
| `cancel(id)` | 取消定时器（惰性标记，ID 不失效） |
| `tick()` | 推进时间，触发所有到期回调 |
| `compact()` | 清理已取消的槽位（调用后 ID 可能失效） |
| `pending_count()` | 挂起定时器数量 |
| `clear()` | 清空所有定时器 |

`task` 参数类型为 `t_fun<void()>`，可传入函数指针、lambda 或成员函数指针（CTAD 自动推导）。`schedule_after` / `schedule_every` 传入空任务（`t_fun.empty()`）时返回 `invalid_id`，不入队。

```cpp
timer::scheduler sched;

// 一次性：100ms 后触发
auto id1 = sched.schedule_after(100_ms, []() {
    // 延迟回调
});

// 周期性：每 16ms 触发（约 60 FPS）
auto id2 = sched.schedule_every(16_ms, []() {
    // 帧调度
});

// 主循环推进
while (running)
{
    sched.tick();
}

// 取消单个
sched.cancel(id1);

// 清理已取消槽位
sched.compact();

// 清空全部
sched.clear();
```
