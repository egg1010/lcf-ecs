---
id: signal_queue
title: "signal_queue — Signal and change-log queue"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 6
icon:
header: "part/signal_queue.hpp"
---
No namespace. All interfaces are `noexcept`. Two-level queue: a fixed-capacity ring buffer plus an overflow buffer (a fallback when the main ring is full), so enqueueing never drops events. Used for unified enqueueing and end-of-frame draining of entity signals, component signals, and change logs.

## Template parameters

| Parameter | Description |
|------|------|
| `Event` | Event type, must be copy-constructible |
| `Capacity` | Ring buffer capacity (rounded up to a power of two) |

## Interfaces

| Interface | Description |
|------|------|
| `push(const Event&)` | Enqueue; no effect while disabled; when the main ring is full or the overflow has not been drained, appends to the overflow buffer, preserving FIFO order |
| `flush(handler)` | Drains pending events, callback signature `void(const Event&)` (also accepts `void(Event&)`) |
| `has_pending() const` | Whether pending events exist (including the unconsumed part of the overflow buffer) |
| `pending_count() const` | Number of pending events (main ring + overflow remainder) |
| `set_enabled(bool)` / `enabled() const` | Sets/queries the enqueue switch |

## Drain semantics

- The total budget for a single `flush` is `Capacity × 4`, shared by the main ring and the overflow; the excess is retained until the next `flush`
- The main ring is consumed before the overflow, so the whole queue preserves FIFO order
- Events appended inside `handler` are consumed within the budget and are not lost
- `flush` reentrancy (calling `flush` again inside `handler`) is blocked by a guard; nested calls do nothing

## Usage

```cpp
struct my_event { uint32_t type; uint32_t index; };

signal_queue<my_event, 1024> q;
q.push(my_event{0, 7});
q.flush([](const my_event& ev) { /* ... */ });

// drain in a loop after a burst backlog
while (q.has_pending())
{
    q.flush([](const my_event& ev) { /* ... */ });
}

// disable enqueue / re-enable
q.set_enabled(false);
q.set_enabled(true);
```

## Restrictions

| Wrong usage | Problem | Correct usage |
|---------|------|---------|
| Relying on a single `flush` to empty an oversized queue | Events beyond the budget are retained | Call `flush` in a loop until `has_pending()` is false |
| Copying a `signal_queue` | Copying is forbidden | Use move semantics |
