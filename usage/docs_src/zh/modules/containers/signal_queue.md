---
id: signal_queue
title: "signal_queue — 信号与变更日志队列"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 6
icon: Q
header: "part/signal_queue.hpp"
---
无命名空间。所有接口 `noexcept`。两级队列：固定容量环形缓冲 + 溢出缓冲（主环满时兜底），入队不丢事件。用于实体信号、组件信号与变更日志的统一入队与帧末排空。

## 模板参数

| 参数 | 说明 |
|------|------|
| `Event` | 事件类型，需可拷贝构造 |
| `Capacity` | 环形缓冲容量（向上取整为 2 的幂） |

## 接口

| 接口 | 说明 |
|------|------|
| `push(const Event&)` | 入队；禁用状态下不生效；主环满或溢出未排空时追加到溢出缓冲，保证先进先出 |
| `flush(handler)` | 排空待处理事件，回调签名 `void(const Event&)`（亦可接受 `void(Event&)`） |
| `has_pending() const` | 是否有待处理事件（含溢出缓冲未消费部分） |
| `pending_count() const` | 待处理事件数（主环 + 溢出剩余） |
| `set_enabled(bool)` / `enabled() const` | 设置/查询入队开关 |

## 排空语义

- 单次 `flush` 的总预算为 `Capacity × 4`，由主环与溢出共享；超出部分保留到下次 `flush`
- 先消费主环再消费溢出，全队列保持先进先出
- `handler` 内追加的事件在预算内继续消费，不会丢失
- `flush` 重入（`handler` 内再次 `flush`）被守卫拦截，嵌套调用不做处理

## 使用

```cpp
struct my_event { uint32_t type; uint32_t index; };

signal_queue<my_event, 1024> q;
q.push(my_event{0, 7});
q.flush([](const my_event& ev) { /* ... */ });

// 突发积压后循环排空
while (q.has_pending())
{
    q.flush([](const my_event& ev) { /* ... */ });
}

// 禁用入队 / 重新启用
q.set_enabled(false);
q.set_enabled(true);
```

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 依赖单次 `flush` 清空超长队列 | 超出预算的事件保留 | 循环调用 `flush` 直到 `has_pending()` 为 false |
| 拷贝 `signal_queue` | 禁止拷贝 | 使用移动语义 |
