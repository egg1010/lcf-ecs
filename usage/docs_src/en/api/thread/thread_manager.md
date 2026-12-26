---
id: thread_manager
title: "thread — Multi-threaded Task Module"
band: api
group: thread
group_title: "Thread 多线程"
group_title_en: "Thread"
band_title: "库接口"
band_title_en: "Library API"
order: 0
icon: X
header: "thread/manager.hpp"
---
Header: `thread/manager.hpp`. Namespace: `thread`.

`thread::manager` owns tasks, the function catalog, sequence tables, worker threads and signals. Callers access data through handles carrying `index` and `generation` (`valid()` checks non-zero members, `operator==` compares handles). Once a task or table is deleted, old handles become invalid. Fallible calls return `operating_message` (`.ok()` / `.code()`) and never throw.

Key concepts:
- **Function catalog and task store**: register or create tasks for a compile-time function `&fn` and bound arguments (`register_function` / `create_task`).
- **Multiple sequence tables mapping one task table**: tasks are shared records bound into sequence tables with `bind_to_sequence`. The same task can be mapped into several tables, each tracking its own position and progress.
- **Sequence tables and ordered streams**: `ordered` tables execute mapped entries serially by position; `random` tables let subscribed workers run entries concurrently. `create_ordered_stream` creates an `ordered` table with its own dedicated worker thread.
- **Soft vs hard deletion**: soft deletion only hides data logically and supports `restore_soft_*` or `overwrite_*` (which returns a handle with a bumped `generation`). Hard deletion recycles storage, and old handles never work again.

## Interfaces

### Lifecycle and memory

| Interface | Description |
|-----------|-------------|
| `manager()` / `~manager()` | Constructs / destructs; destructor calls `shutdown()` automatically |
| `shutdown()` | Stops and joins all worker threads; later calls return `om_err_shutting_down`; safe to call repeatedly |
| `shutting_down()` | Whether the manager is shutting down |
| `memory_usage()` | Returns `memory_stats` |

### Function catalog and tasks

| Interface | Description |
|-----------|-------------|
| `register_function<&fn>()` | Registers `&fn` in the function catalog and returns `function_handle` |
| `overwrite_function<&new_fn>(soft_fn)` | Overwrites a soft-deleted function slot with a new function |
| `soft_delete_function(func)` / `restore_soft_function(func)` | Soft-deletes / restores a function slot |
| `hard_delete_function(func)` | Hard-deletes a function slot not referenced by tasks (returns `om_err_busy` otherwise) |
| `create_task<&fn>(args...)` / `create_task<&fn>(cfg, args...)` | Creates a `task_handle` with bound arguments (`cfg` first when passed) |
| `create_range_task<&fn>(begin, end, grain = 0, cfg = {})` | Creates a range task (`void fn(uint64_t, uint64_t) noexcept`), requires `begin < end` |
| `overwrite_task<&fn>(soft_task, args...)` | Overwrites a soft-deleted task slot and returns its new `task_handle` |
| `soft_delete_task(task)` / `restore_soft_task(task)` | Soft-deletes (hides from scheduling) / restores a task |
| `hard_delete_task(task)` | Hard-deletes a task slot (in-flight runs finish their current step first) |
| `cancel_task(task)` | Sets the cancellation flag and wakes waiters |
| `set_task_period(task, period_ns, long_running)` | Sets period in nanoseconds; `period_ns > 0` requires `long_running == true` |
| `set_task_execution_limit(task, execution_count)` | Sets global execution limit across all mappings (`0` = unlimited) |
| `set_task_after(task, predecessors)` | Sets `std::span<const task_handle>` predecessors that must finish first |
| `task_valid(task)` / `task_soft_deleted(task)` | Whether a task is active / soft-deleted |
| `task_function(task)` / `task_executed_rounds(task)` | Returns the bound `function_handle` / accumulated execution count |

### Sequence tables

| Interface | Description |
|-----------|-------------|
| `create_sequence_table(cfg = {})` | Creates a sequence table and returns `table_handle` |
| `find_sequence_table(name)` | Finds a table by name |
| `set_sequence_profile(h, cfg)` / `set_sequence_capabilities(h, caps)` | Updates table execution settings / capability mask |
| `soft_delete_sequence(h)` / `restore_soft_sequence(h)` | Soft-deletes / restores a table and its mappings |
| `overwrite_sequence(soft_h, cfg)` | Overwrites a soft-deleted table with new config and returns a new handle |
| `hard_delete_sequence(h)` | Hard-deletes a table and its mappings (task records stay alive) |
| `sequence_valid(h)` | Whether a table handle is active |

### Mapping maintenance

| Interface | Description |
|-----------|-------------|
| `bind_to_sequence(table, task, order = 0, rounds = 1)` | Maps a task into a table; returns `entry_create_result` (`entry`, `error_code`, `ok()`). `order` is 1-based; `0` appends to tail |
| `bind_persistent_to_sequence(table, task, order = 0)` | Maps a task persistently (`rounds = 0`) |
| `soft_delete_entry(e)` / `restore_soft_entry(soft_e)` | Soft-deletes / restores one mapping entry |
| `overwrite_entry(soft_e, new_task, order = 0, rounds = 1)` | Overwrites a soft-deleted mapping slot and returns its new `entry_handle` |
| `hard_delete_entry(e)` | Hard-deletes a mapping entry |
| `move_to_sequence(entry, to_table, order = 0)` / `move_task_to_sequence(from_table, to_table, task, order = 0)` | Moves a mapping to another sequence table |
| `set_entry_order(table, task, new_order)` | Reorders a task inside an `ordered` table (1..active count) |
| `remove_from_sequence(table, task)` | Unbinds a task from a table (idempotent; task itself survives) |

### Queries

| Interface | Description |
|-----------|-------------|
| `sequence_position(table, task)` / `task_at_position(table, position)` | 1-based position lookup in either direction (`0` / invalid handle when missing) |
| `sequences_of_task(task, out_tables, cap)` | Writes all tables mapping `task` into `out_tables` and returns the total count |
| `task_count(table)` / `pending_count(table)` / `completed_count(table)` | Active mapping count, remaining pending rounds, completed rounds |

### Workers and streams

| Interface | Description |
|-----------|-------------|
| `create_worker(name = {}, hooks = {}, caps = tag_capability::all)` | Creates a started `basic_thread` worker with no subscriptions yet |
| `create_ordered_stream(name, cfg = {}, hooks = {})` | Creates an `ordered` table plus a dedicated worker subscribed to it (`sequence_stream` with `.table` and `.thread`) |
| `create_ordered_stream_thread(table, name = {}, hooks = {})` | Creates and subscribes a worker to an existing table |
| `subscribe_worker(worker, table)` / `unsubscribe_worker(worker, table)` | Subscribes / unsubscribes a worker to/from a table |
| `request_stop_worker(worker)` / `join_worker(worker)` | Requests thread exit / joins a thread (`join` does not request stop by itself) |
| `worker_of_sequence(table)` / `active_worker_count()` | Returns a dedicated worker handle for a table / number of live workers |

`basic_thread` methods: `valid()`, `name()`, `identity()`, `request_stop()`, `join()`.

### Execution, posting and parallelism

| Interface | Description |
|-----------|-------------|
| `run_sequence_one(table)` | Claims and runs one runnable unit on the caller thread; returns whether anything ran |
| `run_sequence_until_idle(table, timeout = {})` | Drives the table from the caller thread until non-periodic work finishes (or runs periodic tasks for the given `timeout` window). Returns `om_err_timeout` if non-periodic work remains at deadline |
| `wait_sequence_idle(table, timeout = {})` | Waits without driving until worker threads make the table idle |
| `post<&fn>(table, args...)` | Posts a one-shot function call to a sequence table |
| `parallel_for(table, begin, end, grain, fn)` | Splits `[begin, end)` by `grain` and waits for all chunks to complete |

### Signals and observers

| Interface | Description |
|-----------|-------------|
| `set_observer(ctx, cb)` / `set_sequence_observer(h, ctx, cb)` | Registers a global / per-table observer callback `void(*)(void*, const task_event_record&) noexcept` |
| `clear_observer()` / `clear_sequence_observer(h)` | Clears observers |
| `set_signal_enabled(on)` / `signal_enabled()` | Enables/disables or queries signals |
| `process_signals()` | Delivers queued signal callbacks outside scheduler locks |

### Coroutines and async result slots

| Type / Interface | Description |
|------------------|-------------|
| `thread::task` | Coroutine return type; create coroutine tasks with `create_task<&coro_fn>(...)` |
| `yield{}`, `sleep_for(d)`, `sleep_until(tp)` | `co_await` suspend, delay, or timed suspension |
| `wait_flag(flag)` / `suspend_on(token)` / `thread::resume(token)` | Waits for a boolean flag / suspends on a token / resumes a token from another thread |
| `cancelled{}` / `admit{}` / `task_latch(n)` + `latch_wait` | Cancellation check, admission, and counting latch awaiter |
| `async_slot<T>` | Public methods `set`, `fail`, `cancel`, `state`, `ready`, `result`, `take`, `error`, `timeout`, `timeout_cancel`; also directly `co_await`-able |
| `timeout(slot, ns)` / `when_all(...)` / `when_any(...)` | Timeout, all-ready, and any-ready awaiters |

## Usage

All examples below were compiled with C++20 and executed locally.

### Example 1: basic tasks and an ordered stream

```cpp
#include "thread/manager.hpp"
#include <atomic>
#include <cstdio>

std::atomic<int> g_sum{0};

void add_value(int v) noexcept
{
    g_sum.fetch_add(v, std::memory_order_relaxed);
}

int main()
{
    thread::manager m;

    // 创建一张有序顺序表，并启动一个绑定这张表的工作线程
    thread::sequence_table_config cfg{};
    cfg.name = "ordered_work";
    cfg.mode = thread::execution_mode::ordered;
    thread::sequence_stream stream = m.create_ordered_stream("worker-0", cfg);
    if (!stream.valid())
    {
        return 1;
    }

    // 向函数目录登记函数并创建两个独立任务句柄（不指定函数参数时也可直接给初始值）
    thread::task_handle t1 = m.create_task<&add_value>(10);
    thread::task_handle t2 = m.create_task<&add_value>(20);
    (void)m.bind_to_sequence(stream.table, t1, 0, 1);
    (void)m.bind_to_sequence(stream.table, t2, 0, 1);

    // 驱动整张顺序表直到空闲（主线程也会参与认领执行）
    if (!m.run_sequence_until_idle(stream.table, std::chrono::seconds(2)).ok())
    {
        return 2;
    }

    std::printf("sum = %d, completed = %llu, pending = %llu\n",
                g_sum.load(),
                static_cast<unsigned long long>(m.completed_count(stream.table)),
                static_cast<unsigned long long>(m.pending_count(stream.table)));

    m.shutdown();
    return (g_sum.load() == 30) ? 0 : 3;
}
```

### Example 2: multiple sequence tables mapping shared tasks

```cpp
#include "thread/manager.hpp"
#include <cstdio>

int g_trace[16]{};
int g_len = 0;

void mark(int tag) noexcept
{
    if (g_len < 16)
    {
        g_trace[g_len++] = tag;
    }
}

int main()
{
    thread::manager m;

    // 两个顺序表（均不设工作线程，由主线程手动驱动，顺序完全可控）
    thread::table_handle seq_a = m.create_sequence_table();
    thread::table_handle seq_b = m.create_sequence_table();

    // 同一个任务 t_b 同时映射到两张顺序表的不同位置
    thread::task_handle t_a = m.create_task<&mark>(1);
    thread::task_handle t_b = m.create_task<&mark>(2);
    thread::task_handle t_c = m.create_task<&mark>(3);
    thread::task_handle t_d = m.create_task<&mark>(4);

    // 表 A 顺序：a -> b -> c；表 B 顺序：d -> b -> a（b 排在 a 前面）
    (void)m.bind_to_sequence(seq_a, t_a, 0, 1);
    (void)m.bind_to_sequence(seq_a, t_b, 0, 1);
    (void)m.bind_to_sequence(seq_a, t_c, 0, 1);

    (void)m.bind_to_sequence(seq_b, t_d, 0, 1);
    (void)m.bind_to_sequence(seq_b, t_b, 0, 1);
    (void)m.bind_to_sequence(seq_b, t_a, 0, 1);

    std::printf("seq_a size=%zu pos(b)=%u\n", m.task_count(seq_a), m.sequence_position(seq_a, t_b));
    std::printf("seq_b size=%zu pos(b)=%u\n", m.task_count(seq_b), m.sequence_position(seq_b, t_b));

    (void)m.run_sequence_until_idle(seq_a);
    const int after_a = g_len;
    (void)m.run_sequence_until_idle(seq_b);

    std::printf("trace:");
    for (int i = 0; i < g_len; ++i)
    {
        std::printf(" %d", g_trace[i]);
    }
    std::printf("\n");

    m.shutdown();
    const bool ok = (after_a == 3 && g_trace[0] == 1 && g_trace[1] == 2 && g_trace[2] == 3 &&
                     g_len == 6 && g_trace[3] == 4 && g_trace[4] == 2 && g_trace[5] == 1);
    return ok ? 0 : 1;
}
```

### Example 3: soft deletion, overwrite, and hard deletion

```cpp
#include "thread/manager.hpp"
#include <cstdio>

namespace
{
int g_value = 0;

void old_work(int value) noexcept
{
    g_value = value;
}

void new_work(int value) noexcept
{
    g_value = value * 10;
}
}

int main()
{
    thread::manager m;
    thread::table_handle seq = m.create_sequence_table();
    thread::task_handle h_old = m.create_task<&old_work>(3);
    thread::entry_create_result er = m.bind_to_sequence(seq, h_old, 0, 1);

    (void)m.soft_delete_task(h_old);
    std::printf("after soft_delete task_valid=%d\n", (int)m.task_valid(h_old));

    // 软删后映射不执行；用新函数与新参数覆盖同一个槽位
    (void)m.run_sequence_one(seq);
    thread::task_handle h_new = m.overwrite_task<&new_work>(h_old, 7);
    std::printf("overwrite same index=%d new_gen=%d\n",
                (int)(h_new.index == h_old.index), (int)(h_new.generation != h_old.generation));

    // 映射条目同样支持软删除与新值覆盖
    (void)m.soft_delete_entry(er.entry);
    thread::entry_handle e_new = m.overwrite_entry(er.entry, h_new, 0, 1);
    (void)m.run_sequence_until_idle(seq, std::chrono::seconds(2));

    // 顺序表软删除只逻辑隐藏，恢复后映射与顺序都在；硬删除则彻底回收
    thread::table_handle soft_t = m.create_sequence_table();
    (void)m.soft_delete_sequence(soft_t);
    const bool hidden_ok = !m.sequence_valid(soft_t);
    (void)m.restore_soft_sequence(soft_t);

    (void)m.hard_delete_task(h_new);
    std::printf("overwrite_entry valid=%d pos=%u\n", (int)e_new.valid(), m.sequence_position(seq, h_new));
    std::printf("sequence_valid after soft=%d after restore=%d\n", (int)hidden_ok, (int)m.sequence_valid(soft_t));
    std::printf("task_valid after hard=%d value=%d\n", (int)m.task_valid(h_new), g_value);
    return (e_new.valid() && g_value == 70 && hidden_ok && m.sequence_valid(soft_t)) ? 0 : 1;
}
```

### Example 4: coroutine waits and an async result slot

```cpp
#include "thread/manager.hpp"
#include <atomic>
#include <chrono>
#include <cstdio>

using namespace std::chrono_literals;

#if LCF_THREAD_COROUTINE
std::atomic<int> g_stage{0};
thread::async_slot<int> g_slot;
thread::resume_token g_token;

thread::task producer_coro() noexcept
{
    co_await thread::sleep_for(10ms);
    g_slot.set(42); // 公开写槽接口：直接写入并唤醒等待者
}

thread::task consumer_coro() noexcept
{
    g_stage.store(1, std::memory_order_release);
    auto res = co_await thread::timeout(g_slot, 200ms);
    if (res && res.value != nullptr)
    {
        g_stage.store(*res.value, std::memory_order_release);
    }
    co_await thread::yield{};
    g_stage.store(43, std::memory_order_release);
}
#endif

void check_result(bool ok)
{
    if (!ok)
    {
        std::printf("coroutine example failed\n");
        std::exit(1);
    }
}

int main()
{
#if LCF_THREAD_COROUTINE
    thread::manager m;
    thread::sequence_table_config cfg{};
    cfg.mode = thread::execution_mode::ordered;
    thread::table_handle seq = m.create_sequence_table(cfg);
    thread::basic_thread worker = m.create_ordered_stream_thread(seq, "coro_worker");
    check_result(worker.valid());

    thread::task_handle c1 = m.create_task<&consumer_coro>();
    thread::task_handle c2 = m.create_task<&producer_coro>();
    (void)m.bind_to_sequence(seq, c1, 0, 1);
    (void)m.bind_to_sequence(seq, c2, 0, 1);

    // 有序顺序流中 consumer_coro 先运行并挂起等待槽位，随后 producer_coro 延时 10ms 写入结果
    check_result(m.wait_sequence_idle(seq, 2s).ok());
    std::printf("g_stage = %d\n", g_stage.load());
    m.shutdown();
    return (g_stage.load() == 43) ? 0 : 1;
#else
    std::printf("coroutine disabled\n");
    return 0;
#endif
}
```

## Usage notes

| Situation | Result | Recommended usage |
|-----------|--------|-------------------|
| Using a hard-deleted or overwritten handle | Generation mismatch causes `not_found` | Keep the new handle returned by `overwrite_*` |
| Expecting a soft-deleted task to run | Hidden from scheduling while soft-deleted | Call `restore_soft_task` or `overwrite_task` |
| `period_ns > 0` without `long_running` | `create_task` fails; `set_task_period` returns `om_err_invalid_argument` | Pass `long_running = true` |
| Out-of-range `order` | Returns `om_err_out_of_range` | Use `order = 0` to append or check `task_count` first |
| `set_entry_order` on a `random` table | Returns `om_err_unsupported_operation` | Only use on `ordered` tables |
| Calling `join_worker` without stopping first | Blocks until thread exits | Call `request_stop_worker` first, or `shutdown()` |
| `LCF_THREAD_COROUTINE` macro | Auto-defined for C++20 coroutine support | Guard coroutine code with `#if LCF_THREAD_COROUTINE` |

## Related pages

[Quick Start](quickstart), [Thread example 1: scheduling and mapping](qs_th_task), [Thread example 2: range and post](qs_th_range), [Thread example 3: async slots and coroutines](qs_th_async).
