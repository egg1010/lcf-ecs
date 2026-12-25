---
id: qs_th_range
title: "Thread Example 2: Parallel Ranges & Posting"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 11
icon: X
header: thread/manager.hpp
---

This example covers range splitting with `add_range`, one-shot `parallel_for` computation, batch callback submission with `post`, and progress queries such as `pending_posts`.

## API Overview

| Interface | Purpose |
|---|---|
| `m.add_range<Tag>(name, range, cfg, fn)` | Split `[begin, end)` into parallel range tasks of size `grain` with `fn(uint64_t begin, uint64_t end)`. |
| `m.parallel_for<Tag>(begin, end, grain, fn)` | Split a range, run it in parallel, and wait for completion; returns `bool`. |
| `m.post<Tag>(&fn, args...)` | Post a one-shot function call to a tag's inbox queue. |
| `m.pending_posts<Tag>()` / `m.pending_count<Tag>()` | Query pending inbox posts and total pending work for a tag. |

## Complete Example

Header: `thread/manager.hpp`. The following complete program was compiled and run locally:

```cpp
#include "thread/manager.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

struct work_tag
{
    static constexpr thread::execution_mode mode = thread::execution_mode::random;
};

struct mail_tag
{
    static constexpr thread::execution_mode mode = thread::execution_mode::ordered;
};

std::array<int, 1000> g_squares{};
std::atomic<int> g_mail_total{0};

void square_range(std::uint64_t begin, std::uint64_t end)
{
    for (std::uint64_t i = begin; i < end; ++i)
    {
        const int v = static_cast<int>(i);
        g_squares[i] = v * v;
    }
}

void add_mail(int value)
{
    g_mail_total.fetch_add(value, std::memory_order_relaxed);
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

    for (int i = 0; i < 2; ++i)
    {
        const std::string name = "range-worker-" + std::to_string(i);
        auto w = thread::basic_thread::create<work_tag>(name);
        check(m.add_thread<work_tag>(name, std::move(w)).ok(), "start range worker thread");
    }

    // Range task: split [0, 1000) into chunks of 100 elements for parallel execution
    thread::range_config range{0, 1000, 100};
    check(m.add_range<work_tag>("squares", range, thread::task_config{}, &square_range).ok(),
          "add range task");
    m.run_until_idle<work_tag>();

    std::uint64_t sum = 0;
    for (int v : g_squares)
    {
        sum += static_cast<std::uint64_t>(v);
    }
    check(sum == 332833500ULL, "sum of squares 0..999 is correct");

    // parallel_for: split a range and wait until all chunks finish
    check(m.parallel_for<work_tag>(0, 1000, 50, [](std::uint64_t begin, std::uint64_t end)
    {
        for (std::uint64_t i = begin; i < end; ++i)
        {
            g_squares[i] = 0;
        }
    }), "parallel_for completes");
    check(g_squares[500] == 0 && g_squares[999] == 0, "parallel_for cleared the array");

    // post inbox: queued callbacks are executed in FIFO order for an ordered tag
    check(m.post<mail_tag>(&add_mail, 10), "post task 10");
    check(m.post<mail_tag>(&add_mail, 20), "post task 20");
    check(m.post<mail_tag>(&add_mail, 30), "post task 30");
    check(m.pending_posts<mail_tag>() == 3, "3 posts pending in inbox");

    m.run_until_idle<mail_tag>();
    check(g_mail_total.load() == 60, "all posted callbacks executed");
    check(m.pending_posts<mail_tag>() == 0, "post inbox drained");

    m.shutdown();
    std::printf("Range and inbox example passed\n");
    return 0;
}
```

## Usage Notes

- `thread::range_config{0, 1000, 100}` fields are begin, exclusive end, and chunk size.
- `post` returns `bool` indicating whether enqueueing succeeded; posted callbacks also run via `run_until_idle<Tag>()`.
- Multiple posts of the same function on an `ordered` tag execute in FIFO order.

## See Also

[Quick Start](quickstart), [Thread Example 1: Task Scheduling & Instances](qs_th_task), [Thread Example 3: Async Slots & Continuations](qs_th_async), [thread_manager](thread_manager).
