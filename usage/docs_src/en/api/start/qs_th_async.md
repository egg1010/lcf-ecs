---
id: qs_th_async
title: "Thread Example 3: Async Slots & Continuations"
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

This example demonstrates running async functions into `thread::async_slot<T>`, blocking on results with `thread::wait_for`, consuming and reusing slots with `take()`, and chaining completion callbacks with `then`.

## API Overview

| Interface | Purpose |
|---|---|
| `m.async_run<Tag>(slot, fn)` | Run callable `fn` asynchronously and store its result in a `thread::async_slot`. |
| `slot.state()` / `slot.ready()` / `slot.result()` | Inspect `async_state`, readiness, and result pointer (`nullptr` when not ready). |
| `thread::wait_for(slot, timeout)` | Block until the slot is ready or timeout expires; returns `operating_message`. |
| `slot.take()` | Return the result value `T` and reset the slot to `async_state::empty` for reuse. |
| `m.then<Tag>(slot, name, &cb)` | Register a callback task queued automatically when the producer finishes. |

## Complete Example

Header: `thread/manager.hpp`. The following complete program was compiled and run locally:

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
    std::printf("then continuation triggered\n");
}

void check(bool ok, const char* label)
{
    if (!ok)
    {
        std::printf("failed: %s\n", label);
        std::exit(1);
    }
}

int main()
{
    thread::manager m;

    // Add a real worker thread so the main thread can block in thread::wait_for
    thread::basic_thread worker = thread::basic_thread::create<async_tag>("async-worker");
    check(m.add_thread<async_tag>("async-worker", std::move(worker)).ok(), "add async worker thread");

    // Launch async work and wait for the result slot to become ready
    thread::async_slot<int> slot;
    check(m.async_run<async_tag>(slot, []()
    {
        return 6 * 7;
    }).ok(), "submit async_run");

    check(slot.state() != thread::async_state::empty, "slot left the empty state");

    operating_message waited = thread::wait_for(slot, std::chrono::seconds(2));
    check(waited.ok(), "wait_for returns before timeout");
    check(slot.ready() && slot.result() != nullptr, "result is ready");
    std::printf("async result: %d\n", *slot.result());

    // take returns the value and resets the slot to empty for reuse
    int value = slot.take();
    check(value == 42, "take returns 42");
    check(slot.state() == thread::async_state::empty, "slot back to empty after take");

    // then continuation: queue a callback once the producer finishes
    thread::async_slot<int> chained;
    check(m.async_run<async_tag>(chained, []()
    {
        return 7;
    }).ok(), "submit producer for continuation");
    check(m.then<async_tag>(chained, "notify_done", &on_continuation).ok(), "register then continuation");

    m.run_until_idle<async_tag>();
    m.shutdown();

    check(chained.take() == 7, "producer result stays intact");
    std::printf("Async slot and continuation example passed\n");
    return 0;
}
```

## Usage Notes

- Before blocking the main thread in `wait_for`, attach worker threads to the tag via `add_thread` so workers execute the task.
- Check `waited.ok()` or `slot.ready()` before dereferencing a result to avoid reading an unready slot.
- Write `then` callbacks to match continuation task signatures; the example uses a parameterless function triggered during tag execution.

## See Also

[Quick Start](quickstart), [Thread Example 1: Task Scheduling & Instances](qs_th_task), [Thread Example 2: Parallel Ranges & Posting](qs_th_range), [thread_manager](thread_manager).
