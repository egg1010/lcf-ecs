---
id: thread_manager
title: "thread — 多线程任务模块"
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
头文件：`thread/manager.hpp`。命名空间：`thread`。

`thread::manager` 统一持有任务、函数目录、顺序表、工作线程与信号系统。对外只使用句柄访问数据：句柄包含 `index` 与 `generation` 两个成员（`valid()` 判断句柄是否非零，`operator==` 判断相等），任务或表被删除后旧句柄随之失效。所有可失败的操作返回 `operating_message`（用 `.ok()` 或 `.code()` 检查），不抛异常。

核心组织方式：
- **函数目录与任务表**：先用 `register_function<&fn>()` 或 `create_task<&fn>(...)` 绑定编译期函数 `&fn` 与运行参数，返回句柄。
- **多张顺序表映射一个任务表**：任务不归属于某一张表，通过 `bind_to_sequence(table, task, ...)` 映射进顺序表后按表策略执行；同一个任务可映射进多张顺序表，各表维护各自的位置与进度。
- **顺序表与顺序执行流**：`ordered` 顺序表按位置依次串行执行映射项；`random` 顺序表可让多个订阅它的工作线程并行消费；`create_ordered_stream` 一步创建一张 `ordered` 顺序表并绑定一个专属工作线程。
- **软删除与硬删除**：软删除只做逻辑隐藏，可用 `restore_soft_*` 恢复，或用 `overwrite_*` 在原槽位写入新值（返回 `generation` 已更新的新句柄）；硬删除直接回收槽位。被硬删覆盖过的旧句柄不能再次使用。

## 接口

### manager：生命周期与资源

| 接口 | 说明 |
|------|------|
| `manager()` / `~manager()` | 构造 / 析构；析构自动调用 `shutdown()` |
| `shutdown()` | 停止并回收所有工作线程，使后续操作返回 `om_err_shutting_down`；重复调用安全 |
| `shutting_down()` | 是否已处于关闭状态 |
| `memory_usage()` | 返回 `memory_stats`（任务槽使用量与容量等统计） |

### manager：函数目录与任务表

| 接口 | 说明 |
|------|------|
| `register_function<&fn>()` | 在函数目录登记函数 `&fn`，返回 `function_handle`（同一函数重复登记复用同一槽位） |
| `overwrite_function<&new_fn>(soft_fn)` | 用新函数覆盖软删除的函数槽，返回新句柄 |
| `soft_delete_function(func)` | 软删除函数槽（不影响槽位上已有任务句柄的历史生命周期），可用 `restore_soft_function` 恢复 |
| `restore_soft_function(func)` | 恢复软删除的函数槽 |
| `hard_delete_function(func)` | 硬删除未被任务引用的函数槽；仍被任务引用时返回 `om_err_busy` |
| `create_task<&fn>(args...)` / `create_task<&fn>(cfg, args...)` | 创建任务并绑定运行参数（函数参数写在 `cfg` 之后），返回 `task_handle` |
| `create_range_task<&fn>(begin, end, grain = 0, cfg = {})` | 创建区间任务，函数签名为 `void fn(std::uint64_t begin, std::uint64_t end) noexcept`，要求 `begin < end` |
| `overwrite_task<&fn>(soft_task, args...)` | 用新函数与参数覆盖软删除的任务槽，返回 `generation` 更新的新 `task_handle` |
| `soft_delete_task(task)` / `restore_soft_task(task)` | 软删除任务（逻辑隐藏、暂停调度）/ 恢复软删除任务 |
| `hard_delete_task(task)` | 硬删除任务槽并回收存储；正在执行中的任务在退出当前轮后回收 |
| `cancel_task(task)` | 设置取消标记并唤醒等待者（协程任务可用 `thread::cancelled{}` 观察） |
| `set_task_period(task, period_ns, long_running)` | 设置周期执行间隔纳秒；`period_ns > 0` 时要求 `long_running == true`，否则返回 `om_err_invalid_argument` |
| `set_task_execution_limit(task, execution_count)` | 设置任务跨映射累计执行总上限（`0` 表示不限） |
| `set_task_after(task, predecessors)` | 设置前驱任务列表 `std::span<const task_handle>`，所有前驱完成后任务才允许执行 |
| `task_valid(task)` | 任务存在且未处于软删除状态 |
| `task_soft_deleted(task)` | 任务存在且已处于软删除状态 |
| `task_function(task)` | 返回任务当前绑定的 `function_handle` |
| `task_executed_rounds(task)` | 返回任务全局已累计执行的轮次 |

### manager：顺序表

| 接口 | 说明 |
|------|------|
| `create_sequence_table(cfg = {})` | 按 `sequence_table_config` 创建顺序表，返回 `table_handle` |
| `find_sequence_table(name)` | 按名称查找顺序表，找不到返回无效句柄 |
| `set_sequence_profile(h, cfg)` | 更新顺序表执行参数（模式、容量上限、并行度、调度策略等） |
| `set_sequence_capabilities(h, caps)` | 设置顺序表能力位掩码 `tag_capability` |
| `soft_delete_sequence(h)` | 软删除顺序表（逻辑隐藏，不再接受驱动） |
| `restore_soft_sequence(h)` | 恢复软删除的顺序表及其原有映射 |
| `overwrite_sequence(soft_h, cfg)` | 用新配置覆盖软删除的顺序表，返回新 `table_handle` |
| `hard_delete_sequence(h)` | 硬删除顺序表并清理其上映射（不删除任务表中的任务本体） |
| `sequence_valid(h)` | 顺序表句柄有效且未软删除 |

### manager：顺序映射维护

| 接口 | 说明 |
|------|------|
| `bind_to_sequence(table, task, order = 0, rounds = 1)` | 把任务映射进顺序表，返回 `entry_create_result`（含 `.entry` 与 `.error_code`，`.ok()` 判断成功）；`order` 从 1 起，传 0 排到表尾 |
| `bind_persistent_to_sequence(table, task, order = 0)` | 以常驻方式（`rounds = 0`）映射进顺序表 |
| `soft_delete_entry(e)` / `restore_soft_entry(soft_e)` | 软删除单个映射项（保留槽位供覆盖）/ 恢复软删除映射项 |
| `overwrite_entry(soft_e, new_task, order = 0, rounds = 1)` | 在软删除映射项槽位写入新任务与轮次，返回新 `entry_handle` |
| `hard_delete_entry(e)` | 硬删除映射项槽位（不影响任务本体） |
| `move_to_sequence(entry, to_table, order = 0)` | 按映射句柄把映射项移动到另一张顺序表的指定位置 |
| `move_task_to_sequence(from_table, to_table, task, order = 0)` | 按任务把映射从一张顺序表移动到另一张顺序表 |
| `set_entry_order(table, task, new_order)` | 调整任务在 `ordered` 顺序表中的位置（1 到当前任务数之间） |
| `remove_from_sequence(table, task)` | 解除任务与顺序表的映射（幂等，任务本体保留） |

### manager：双向映射与进度查询

| 接口 | 说明 |
|------|------|
| `sequence_position(table, task)` | 任务在该顺序表活跃链中的 1-based 位置，未映射返回 0 |
| `task_at_position(table, position)` | 取顺序表中指定 1-based 位置上的 `task_handle` |
| `sequences_of_task(task, out_tables, cap)` | 查询映射了某任务的所有顺序表，把句柄写入调用方缓冲区 `out_tables`，返回顺序表总数（查询数量时可先传空指针和 0） |
| `task_count(table)` | 顺序表中当前活跃映射项数量 |
| `pending_count(table)` | 顺序表中剩余待执行轮次数（含常驻未完成项） |
| `completed_count(table)` | 顺序表累计完成的轮次 |

### manager：工作线程与顺序执行流

| 接口 | 说明 |
|------|------|
| `create_worker(name = {}, hooks = {}, caps = tag_capability::all)` | 创建并启动一个工作线程，返回 `basic_thread`；未订阅任何表前空闲等待 |
| `create_ordered_stream(name, cfg = {}, hooks = {})` | 一步创建一张 `ordered` 顺序表和订阅它的专属工作线程，返回 `sequence_stream`（含 `.table` 与 `.thread`） |
| `create_ordered_stream_thread(table, name = {}, hooks = {})` | 为已存在的顺序表创建并绑定一个工作线程，返回 `basic_thread` |
| `subscribe_worker(worker, table)` / `unsubscribe_worker(worker, table)` | 把工作线程订阅到一张顺序表 / 取消订阅 |
| `request_stop_worker(worker)` | 请求工作线程退出（设置停止标记并唤醒） |
| `join_worker(worker)` | 等待工作线程退出（不主动发出停止请求；需先 `request_stop_worker` 或 `shutdown`） |
| `worker_of_sequence(table)` | 返回绑定到该顺序表的专属工作线程句柄 |
| `active_worker_count()` | 当前存活的工作线程数量 |

`basic_thread` 成员：`valid()`（是否指向有效线程记录）、`name()`（线程名）、`identity()`（返回含 `.stream` 标识的结构）、`request_stop()`（请求停止）、`join()`（等待退出；不能在自身线程上调用）。

### manager：执行驱动、投递与并行

| 接口 | 说明 |
|------|------|
| `run_sequence_one(table)` | 从调用线程认领并执行表中一个可运行单元，执行了返回 `true` |
| `run_sequence_until_idle(table, timeout = {})` | 由当前线程驱动顺序表执行：普通任务全部完成后返回 `.ok()`；含周期任务且 `timeout > 0` 时在时间窗内按周期驱动；到期仍有非周期任务未执行完返回 `om_err_timeout` |
| `wait_sequence_idle(table, timeout = {})` | 不主动执行，仅等待工作线程把顺序表跑到空闲；超时返回 `om_err_timeout` |
| `post<&fn>(table, args...)` | 向顺序表投递一次性任务调用（执行 1 次后自动清理），返回 `operating_message` |
| `parallel_for(table, begin, end, grain, fn)` | 在顺序表上切分区间执行 `void(*)(uint64_t, uint64_t) noexcept` 并等待全部完成，返回是否成功 |

### manager：信号系统与观察者

| 接口 | 说明 |
|------|------|
| `set_observer(ctx, cb)` / `set_sequence_observer(h, ctx, cb)` | 注册全局回调 / 指定顺序表回调，回调原型 `void(*)(void*, const task_event_record&) noexcept` |
| `clear_observer()` / `clear_sequence_observer(h)` | 清理全局回调 / 指定顺序表的观察者 |
| `set_signal_enabled(on)` / `signal_enabled()` | 设置信号系统总开关 / 查询是否开启 |
| `process_signals()` | 在不持有调度锁的情况下派发已入队的信号回调 |

### 公开配置类型

| 类型 | 主要成员 |
|------|---------|
| `task_config` | `rounds`（默认 1，`0` 常驻）、`period_ns`（默认 0）、`long_running`（默认 false）、`execution_count`（跨映射总执行上限，0 不限）、`after` / `after_count`（前驱任务数组） |
| `sequence_table_config` | `name`、`mode`（`execution_mode::ordered` / `random` / `sliced`）、`strategy`（`random_plan`）、`frame_budget_ns`、`max_pending`（映射容量上限，0 不限）、`parallel_limit`（同表最大在途执行数，0 不限）、`parallel_units`、`capabilities` |
| `range_config` | `begin`、`end`、`grain` |
| `thread_hooks` | `on_start(void*) noexcept`、`on_stop(void*) noexcept`、`context` |
| `task_event_record` | `event`（`task_event` 枚举：added/removed/started/finished/bound/unbound 等）、`id`、`task_index`、`thread_index`、`timestamp_ns`、`detail` |
| `entry_create_result` | `entry`（`entry_handle`）、`error_code`（错误码整数）、`ok()` |

### 协程与异步结果槽

| 接口 / 类型 | 说明 |
|------|------|
| `thread::task` | 协程返回类型（协程函数签名为 `thread::task fn(...) noexcept`），创建协程任务仍用 `create_task<&fn>(...)` |
| `thread::yield{}` / `sleep_for(duration)` / `sleep_until(tp)` | 让出执行权 / 延时挂起 / 延时到指定时间点挂起（协程内 `co_await`） |
| `thread::wait_flag(flag)` | 挂起直到原子布尔 `flag` 变为 `true` |
| `suspend_on(token)` / `thread::resume(token)` | 挂起在 `resume_token` 上 / 从外部线程唤醒它（唤醒成功返回 `true`） |
| `cancelled{}` / `admit{}` / `task_latch(n)` + `latch_wait(latch)` | 取消状态观察 / 名额准入 / 计数闩锁与等待器 |
| `async_slot<T>` | 公开成员 `set(value)`、`fail(operating_message)`、`cancel()`、`state()`、`ready()`、`result()`、`take()`、`error()`、`timeout(ns)`、`timeout_cancel(ns)`；本身也可 `co_await` |
| `timeout(slot, ns)` / `when_all(s...)` / `when_any(s...)` | 超时等待、全部就绪、任一就绪等待器 |

## 使用

以下示例均已在本机以 C++20 编译并运行通过。示例只演示公开接口的组合调用。

### 示例 1：基础任务与顺序流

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

### 示例 2：多张顺序表映射一个任务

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

### 示例 3：软删除、覆盖与硬删除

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

### 示例 4：协程等待与异步结果槽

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

## 使用限制

| 场景 | 行为 | 正确做法 |
|------|------|---------|
| 复用已硬删或已被覆盖的句柄 | `generation` 已改变，旧句柄操作返回 `not_found` 或无效值 | 覆盖后保存并使用返回的新句柄 |
| 软删任务后期待它被执行 | 软删期间任务逻辑隐藏、不参与调度 | 用 `restore_soft_task` 恢复或 `overwrite_task` 覆盖 |
| `period_ns > 0` 但未开启 `long_running` | 创建任务返回无效句柄；运行时修改返回 `om_err_invalid_argument` | `cfg.long_running = true` 或调用 `set_task_period(h, ns, true)` |
| `order` 越界（大于当前活跃数 + 1） | 绑定或调序返回 `om_err_out_of_range` | 用 `0` 追加到表尾，或先查询 `task_count` |
| 对 `random` 顺序表调用 `set_entry_order` | 返回 `om_err_unsupported_operation` | 只在 `ordered` 顺序表上调整顺序 |
| 未停止工作线程就调用 `join_worker` | 工作线程仍在运行，`join` 会一直等到线程退出 | 先 `request_stop_worker(w)` 再 `join_worker(w)`，或直接 `m.shutdown()` |
| 协程函数在无工作线程的表上挂起长延时 | 需要有人驱动表才能推进恢复 | 给表绑定工作线程（`subscribe_worker` / `create_ordered_stream`），或循环调用 `run_sequence_one` |
| 宏开关 `LCF_THREAD_COROUTINE` | 由编译器与标准库协程支持情况自动定义（C++20 下默认为 1） | 使用协程特性前用 `#if LCF_THREAD_COROUTINE` 保护 |

## 相关页面

[快速上手](quickstart)、[多线程示例 1：任务调度与顺序映射](qs_th_task)、[多线程示例 2：区间并行与投递](qs_th_range)、[多线程示例 3：异步结果槽与协程等待](qs_th_async)。
