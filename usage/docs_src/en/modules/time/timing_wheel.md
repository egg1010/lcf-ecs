---
id: timing_wheel
title: "timing_wheel — Timing wheel"
band: modules
group: time
group_title: "时间与定时器"
group_title_en: "Time & Timers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 1
icon:
header: "part/time/timing_wheel.hpp"
---
Intrusive timers: a `timer_node` is embedded in the business object, and registering or cancelling does not allocate memory. Single-threaded use.

## Constants

| Constant | Value | Description |
|------|-----|------|
| `timing_wheel_levels` | `4` | Number of levels |
| `timing_wheel_slots` | `64` | Number of slots per level |
| `timing_wheel_tick_ns` | `1000000` | Minimum tick (1 ms) |

## timer_node

| Type | Description |
|------|------|
| `timer_node` | Timing node embedded in a business object, maintained by the timing wheel |

The node fields are managed by the timing wheel; the caller only needs to embed the node as a member and recover the host object from `node` inside the callback.

## Interface

| Interface | Description |
|------|------|
| `create(capacity, callback, owner, now_ns)` | Create; `capacity` is the maximum number of nodes, `now_ns` is the start time |
| `destroy()` | Destroy |
| `add(node, delay_ns)` | Register a node, fires after `delay_ns` nanoseconds; returns whether it succeeded |
| `cancel(node)` | Cancel a node, returns whether it succeeded |
| `advance(now_ns)` | Advance to `now_ns`, returns the number of firings in this call |
| `size()` / `capacity()` | Current / maximum node count |

Callback type: `void (*)(void* owner, timer_node* node) noexcept`.

`advance` supports large jumps: with a delta of at least 2^24 ticks (one tick is 1 ms, about 4.66 hours) no tasks are lost — all expired callbacks still fire; on this path, callbacks expiring in the same batch fire in bucket order, and strict chronological order is not guaranteed.

## Usage example

```cpp
struct connection
{
    timer_node timeout{};
};

void on_timeout(void* owner, timer_node* node) noexcept
{
    // node belongs to some connection; the host is recovered on the business side
}

timing_wheel wheel;
wheel.create(1024, &on_timeout, nullptr, monotonic_now_ns());

connection conn;
wheel.add(conn.timeout, 100_ms);
wheel.advance(monotonic_now_ns());
```

## Restrictions

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Multiple threads operating on the same timing wheel | The structure is not thread-safe | Give each thread its own timing wheel, or call it serially from the owning thread |
| Not calling `cancel` before destroying the node | The callback accesses a freed object | Cancel the node before the host is destructed |
