---
id: timing_wheel
title: "timing_wheel — 分层时间轮"
band: modules
group: time
group_title: "时间与定时器"
group_title_en: "Time & Timers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 1
icon: W
header: "part/time/timing_wheel.hpp"
---
侵入式定时器：`timer_node` 内嵌在业务对象中，注册与取消不分配内存。单线程使用。

## 常量

| 常量 | 值 | 说明 |
|------|-----|------|
| `timing_wheel_levels` | `4` | 层级数 |
| `timing_wheel_slots` | `64` | 每级槽数 |
| `timing_wheel_tick_ns` | `1000000` | 最小刻度（1 ms） |

## timer_node

| 类型 | 说明 |
|------|------|
| `timer_node` | 内嵌到业务对象中的定时节点，由时间轮维护 |

节点字段由时间轮管理，调用方只需将节点作为成员嵌入，并在回调中通过 `node` 找回宿主对象。

## 接口

| 接口 | 说明 |
|------|------|
| `create(capacity, callback, owner, now_ns)` | 创建；`capacity` 为最大节点数，`now_ns` 为起始时间 |
| `destroy()` | 销毁 |
| `add(node, delay_ns)` | 注册节点，`delay_ns` 纳秒后触发；返回是否成功 |
| `cancel(node)` | 取消节点，返回是否成功 |
| `advance(now_ns)` | 推进到 `now_ns`，返回本次触发数量 |
| `size()` / `capacity()` | 当前 / 最大节点数 |

回调类型：`void (*)(void* owner, timer_node* node) noexcept`。

`advance` 支持大跨度推进：delta ≥ 2^24 tick（tick 为 1 ms，约 4.66 小时）时不丢任务，全部到期回调仍会触发；该路径下同批到期回调按桶序触发，不保证严格时间先后。

## 使用示例

```cpp
struct connection
{
    timer_node timeout{};
};

void on_timeout(void* owner, timer_node* node) noexcept
{
    // node 属于某个 connection，由业务侧找回宿主
}

timing_wheel wheel;
wheel.create(1024, &on_timeout, nullptr, monotonic_now_ns());

connection conn;
wheel.add(conn.timeout, 100_ms);
wheel.advance(monotonic_now_ns());
```

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 多个线程同时操作同一时间轮 | 结构非线程安全 | 每个线程独立时间轮，或由所属线程串行调用 |
| 节点销毁前不 `cancel` | 回调访问已释放对象 | 宿主析构前取消节点 |
