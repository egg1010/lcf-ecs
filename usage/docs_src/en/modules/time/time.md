---
id: time
title: "time — Timers and scheduling"
band: modules
group: time
group_title: "时间与定时器"
group_title_en: "Time & Timers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 0
icon:
header: "part/time/timer.hpp part/time/timer_scheduler.hpp"
---
The timer itself and the scheduler (including time literals), global namespace. `noexcept`.

Time measurement and timed triggering: wall-clock time (nanoseconds/microseconds/milliseconds/seconds) and CPU cycle measurement, paired timing, and a timed scheduler. x86/x64 provide `rdtsc`/`rdtscp`; other platforms return 0.

## rdtsc / rdtscp — CPU cycle read primitives

| Interface | Description |
|------|------|
| `rdtsc()` | Read the TSC cycle count (x86/x64; other platforms return 0) |
| `rdtscp()` | Serialized read of the TSC cycle count (x86/x64; other platforms return 0) |

```cpp
uint64_t tsc = rdtsc();
uint64_t tsc_serialized = rdtscp();
```

## timer — Unified timer

| Interface | Description |
|------|------|
| `timer()` | Construct and record the starting point |
| `reset()` | Reset the starting point |
| `elapsed_nanoseconds()` | Elapsed wall-clock nanoseconds |
| `elapsed_microseconds()` | Elapsed wall-clock microseconds |
| `elapsed_milliseconds()` | Elapsed wall-clock milliseconds |
| `elapsed_seconds()` | Elapsed wall-clock seconds |
| `elapsed_cycles()` | CPU cycle count (0 on non-x86) |
| `take_snapshot()` | Return `snapshot{nanoseconds, cycles}` in one call |

```cpp
timer t;
// ... perform work ...
double ns = t.elapsed_nanoseconds();
uint64_t cycles = t.elapsed_cycles();

// One-shot snapshot
timer::snapshot snap = t.take_snapshot();
// snap.nanoseconds, snap.cycles
```

## timer static primitives — current time and paired timing

| Interface | Description |
|------|------|
| `timer::now_cycles()` | Current CPU cycle count (absolute value, 0 on non-x86) |
| `timer::now_nanoseconds()` | Current wall-clock nanoseconds (absolute value, since epoch) |
| `timer::measure_nanoseconds(fn)` | Paired timing, returns the wall-clock nanoseconds of fn execution |
| `timer::measure_cycles(fn)` | Paired timing, returns the CPU cycle count of fn execution (0 on non-x86) |

```cpp
uint64_t c = timer::now_cycles();
double ns = timer::now_nanoseconds();

double elapsed_ns = timer::measure_nanoseconds([]() { /* code under test */ });
uint64_t elapsed_cyc = timer::measure_cycles([]() { /* code under test */ });
```

## Time literals — for use with scheduler

| Literal | Description |
|------|------|
| `100_ns` | 100 nanoseconds |
| `100_us` | 100 microseconds (= 100,000 nanoseconds) |
| `100_ms` | 100 milliseconds (= 100,000,000 nanoseconds) |
| `1_sec` | 1 second (= 1,000,000,000 nanoseconds) |

```cpp
double a = 100_ms;   // 100000000.0
double b = 16_ms;    // 16000000.0
double c = 1_sec;    // 1000000000.0
```

## timer::scheduler — Timed triggers

| Interface | Description |
|------|------|
| `timer::scheduler::invalid_id` | Invalid timer ID constant |
| `schedule_after(delay_ns, task)` | One-shot: fires after delay_ns nanoseconds, returns `timer_id` (literals accepted) |
| `schedule_every(period_ns, task)` | Periodic: fires every period_ns nanoseconds, returns `timer_id` (literals accepted) |
| `cancel(id)` | Cancel a timer (lazy marking, the ID stays valid) |
| `tick()` | Advance time, firing all due callbacks |
| `compact()` | Clean up cancelled slots (IDs may become invalid afterwards) |
| `pending_count()` | Number of pending timers |
| `clear()` | Clear all timers |

The `task` parameter is of type `t_fun<void()>`; a function pointer, lambda, or member function pointer may be passed (deduced automatically by CTAD). Passing an empty task (`t_fun.empty()`) to `schedule_after` / `schedule_every` returns `invalid_id`, and nothing is enqueued.

```cpp
timer::scheduler sched;

// One-shot: fires after 100ms
auto id1 = sched.schedule_after(100_ms, []() {
    // deferred callback
});

// Periodic: fires every 16ms (about 60 FPS)
auto id2 = sched.schedule_every(16_ms, []() {
    // frame scheduling
});

// Advance in the main loop
while (running)
{
    sched.tick();
}

// Cancel a single timer
sched.cancel(id1);

// Clean up cancelled slots
sched.compact();

// Clear everything
sched.clear();
```
