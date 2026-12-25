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
header: "thread/manager.hpp thread/base/thread_types.hpp thread/base/coroutine.hpp thread/base/strategy.hpp thread/base/engine.hpp"
---
头文件：`thread/manager.hpp`（同时引入 `thread/base/thread_types.hpp` 的公共类型）。命名空间 `thread`。

thread 模块提供标签驱动的多线程任务：线程订阅标签，标签决定任务的执行顺序与并发方式；任务、调度、异步结果与协程等待统一在同一套接口下。

## 快速上手

```cpp
#include "thread/manager.hpp"

struct main_tag {};
struct worker_tag
{
    static constexpr thread::execution_mode mode = thread::execution_mode::random;
};

static int g_count = 0;
static void work() noexcept { ++g_count; }

int main()
{
    thread::manager m;
    thread::basic_thread worker = thread::create_thread<worker_tag>("worker-0");
    thread::add_thread<worker_tag>(m, "worker-0", std::move(worker));
    thread::add_task<worker_tag, &work>(m, thread::task_config{});
    thread::run<main_tag>(m);
    thread::shutdown(m);
}
```

主要步骤：定义标签 → `create_thread` → `add_thread` → `add_task` → `run` / `run_until_idle` → `shutdown`。

## 标签配置

标签是任意空类型；用可选的成员/特化声明它的行为。

| 声明 | 说明 |
|------|------|
| `Tag::mode` | `execution_mode::ordered`（默认）或 `execution_mode::random` |
| `Tag::parallel_units` | 有序标签的单元内并行，默认 `false` |
| `Tag::slice_ns` | 切片任务的片长（ns），默认 `1000000` |
| `Tag::observer` | 事件观察者类型：具有 `void on_task_event(const thread::task_event_record&)` |
| `thread::tag_traits<Tag>::policy_type` | 标签策略（`tag_policy<Strategy>` 派生） |

```cpp
struct io_policy : thread::tag_policy<thread::ordered_strategy>
{
    static constexpr thread::tag_capability capabilities =
        thread::tag_capability::cancellable | thread::tag_capability::backpressure;
    static constexpr std::uint32_t max_pending = 4096;
};
struct io_tag {};
template <>
struct thread::tag_traits<io_tag> { using policy_type = io_policy; };
```

相关查询：`tag_mode<Tag>()`、`tag_parallel_units<Tag>()`、`tag_slice_ns<Tag>()`、`tag_capabilities<Tag>()`、`tag_auto_merge<Tag>()`、`tag_max_pending<Tag>()`。

## 基础类型

`task_config`：

| 字段 | 默认 | 含义 |
|------|------|------|
| `order` | 0 | 1 起的显式顺序；0 为追加末尾（随机标签忽略） |
| `instance` | 0 | 同函数不同绑定的实例号：键为 tag + function_id + instance |
| `execution_count` | 1 | 执行次数；0 为不限次 |
| `period_ns` | 0 | 周期任务的间隔；0 为不周期 |
| `long_running` | false | 长效执行 |
| `after` / `after_count` | nullptr / 0 | 完成边的前驱函数列表 |

其他类型：`task_key{function, instance}`、`thread_identity{tag_id, name}`、`thread_hooks{on_start, on_stop, context}`、
`range_config{begin, end, grain}`、`memory_policy{auto_shrink, low_water, min_interval_frames}`、`memory_stats{task_slots_used, task_slots_capacity, region_bytes, side_bytes, block_count}`、`tag_stats{threads, pending, completed}`。
`task_event`：`added` / `removed` / `retagged` / `started` / `finished` / `cancelled` / `failed`；`task_event_record`：`event`、`id`、`thread_index`、`timestamp_ns`、`detail`。
`tag_capability`：`none`、`cancellable`、`backpressure`、`cross_thread_wake`、`timed_wait`、`latch`、`user_awaiter`、`elastic_threads`；`has_capability(mask, bit)` 可查询。

## 线程与标签接口

| 接口 | 说明 |
|------|------|
| `create_thread<Tag>(std::string_view name, bool enable_coroutine = false) -> basic_thread` | 创建线程句柄 |
| `create_thread<Tag>(std::string_view name, thread_hooks hooks) -> basic_thread` | 带线程钩子的创建 |
| `add_thread<Tag>(manager&, std::string_view name, basic_thread&&) -> operating_message` | 启动并登记线程 |
| `subscribe_tags<Tags...>(basic_thread&) -> operating_message` | 追加订阅（仅在 add_thread 前） |
| `unsubscribe_tag<Tag>(basic_thread&) -> operating_message` | 退订 |
| `find_thread<Tag>(manager&, std::string_view name) -> basic_thread*` | 查找 |
| `thread_count<Tag>(manager&) -> std::uint32_t` | 订阅该标签的线程数 |
| `remove_thread<Tag>(manager&, std::string_view name) -> operating_message` | 请求线程退出 |
| `shutdown(manager&) -> void` | 幂等停机 |

`basic_thread`：`valid()`、`identity()`、`coroutine_enabled()`、`subscriptions()`、`index_in(tag_id)`、`request_stop()`、`join()`。
运行期版本：`create_thread_runtime(tag_name, thread_name, enable_coroutine)`、`create_thread_runtime(tag_name, thread_name, hooks)`、`add_thread_runtime(manager&, tag_name, thread_name, thread)`、`subscribe_tags_runtime(thread, const std::string_view* names, size_t count)`、`unsubscribe_tag_runtime(thread, tag_name)`、`find_thread_runtime(manager&, tag_name, thread_name)`、`thread_count_runtime(manager&, tag_name)`、`remove_thread_runtime(manager&, tag_name, thread_name)`、`shutdown_runtime(manager&)`。

## 任务操作

- `function_id_of<Func>() -> function_id`
- `add_task<Tag, Func>(manager&, const task_config&, Args&&...) -> operating_message`
- `add_task_runtime<Func>(manager&, std::string_view tag_name, const task_config&, Args&&...) -> operating_message`
- `add_bundle<Tag, Funcs...>(manager&, const task_config&, Args&&...) -> operating_message`
- `add_bundle_runtime(manager&, std::string_view tag_name, const function_id* functions, std::size_t count, const task_config&) -> operating_message`
- `add_sliced<Tag, F, Args...>(manager&, const task_config&, F&&, Args&&...) -> operating_message`
- `spawn<Tag, Func>(manager&, Args&&...) -> operating_message`；`spawn<Tag, Func>(manager&, const task_config&, Args&&...)`
- `spawn_runtime(manager&, std::string_view tag_name, function_id function, Args&&...) -> operating_message`
- `wait_children(manager&) -> operating_message`；`wait_children_runtime(manager&)`
- `adjust_order<Tag, Func>(manager&, std::uint32_t order, std::uint32_t instance = 0) -> operating_message`
- `adjust_order_runtime(manager&, std::string_view tag_name, function_id function, std::uint32_t order) -> operating_message`
- `reorder<Tag, Funcs...>(manager&) -> operating_message`；`reorder<Tag>(manager&, const task_key* keys, std::size_t count)`
- `reorder_runtime(manager&, std::string_view tag_name, const function_id* functions, std::size_t count)`
  - 错误码：键不在该标签 → `not_found`；键重复 → `invalid_argument`；数量超过任务数 → `out_of_range`（先校验键，再校验数量）；非有序标签 → `unsupported_operation`。
- `for_each_task<Tag>(manager&, Callback&&) -> operating_message`（回调 `(task_key, std::size_t position)`，position 从 1 起）
- `for_each_task_runtime(manager&, std::string_view tag_name, Callback&&)`
- `task_count<Tag>(manager&) -> std::size_t`；`task_count_runtime(manager&, std::string_view tag_name)`
- `remove_task<Tag, Func>(manager&, std::uint32_t instance = 0) -> operating_message`
- `remove_task_all<Tag, Func>(manager&) -> std::uint32_t`
- `remove_task_runtime(manager&, std::string_view tag_name, function_id function)`；`remove_task_all_runtime(manager&, std::string_view tag_name, function_id function) -> std::uint32_t`
- `retag_self<ToTag>(std::uint32_t order = 0) -> operating_message`
- `retag_task<FromTag, ToTag, Func>(manager&, std::uint32_t order = 0, std::uint32_t instance = 0) -> operating_message`
- `retag_self_runtime(std::string_view tag_name, std::uint32_t order = 0)`；`retag_task_runtime(manager&, std::string_view from_tag_name, function_id function, std::string_view to_tag_name, std::uint32_t order = 0)`
- `add_after<Tag>(manager&, function_id target, std::span<const function_id> predecessors) -> operating_message`
- `add_after_runtime(manager&, std::string_view tag_name, function_id target, std::span<const function_id> predecessors)`
- `pending_predecessors<Tag>(manager&, function_id id) -> std::uint32_t`；`pending_predecessors_runtime(...)`
- `set_observer<Tag>(manager&, typename Tag::observer*)`；`set_observer_runtime(manager&, std::string_view tag_name, Observer*)`

## 运行与调度

| 接口 | 说明 |
|------|------|
| `run<Tag>(manager&) -> operating_message` | 在调用线程运行该标签到无待执行工作 |
| `run<Tag>(manager&, double deadline_ns) -> operating_message` | 带截止时间的运行（NaN = 无预算） |
| `run_one<Tag>(manager&) -> bool` | 只执行一个单元 |
| `run_after<Tag, Prev>(manager&) -> operating_message` | 等 Prev 标签清空后运行本标签 |
| `run_until_idle<Tag>(manager&) -> void` | 运行到空闲 |
| `run_for<Tag>(manager&, double budget_ns) -> operating_message` | 本次预算内运行 |
| `frame_begin<Tag>(manager&)` / `frame_end<Tag>(manager&)` | 帧边界 |
| `set_frame_budget<Tag>(manager&, double)` / `frame_budget<Tag>(manager&) -> double` | 帧预算 |
| `wait_idle<Tag>(manager&) -> void` / `wait_idle_for<Tag>(manager&, double) -> bool` | 等待空闲（可限时） |
| `pending_count<Tag>(manager&) -> std::uint64_t` | 未完成工作数 |
| `parallel_for<Tag, F>(manager&, std::uint64_t begin, std::uint64_t end, std::uint64_t grain, F&&, double timeout_ns = 0) -> bool` | 区间并行执行 |
| `set_random_plan<Tag>(manager&, random_plan)` | 随机标签计划方式 |
| `set_strategy_runtime(manager&, std::string_view tag_name, strategy_id)` | 设置标签策略 |
| `set_tag_capability_runtime(manager&, std::string_view tag_name, tag_capability, bool enabled)` | 开关能力 |
| `set_max_pending<Tag>(manager&, std::uint32_t)` / `set_max_pending_runtime(...)` | 背压上限 |
| `cancel_task<Tag, Func>(manager&, std::uint32_t instance = 0) -> operating_message` | 请求取消 |
| `is_cancelled() -> bool` | 当前任务是否被取消 |
| `stats<Tag>(manager&) -> tag_stats` | 标签统计 |
| `set_memory_policy(manager&, memory_policy)`、`memory_usage(manager&) -> memory_stats`、`shrink(manager&)`、`shrink_tag<Tag>(manager&)`、`shrink_runtime(manager&, tag_name)` | 内存：策略、用量、收缩 |

对应的 `_runtime` 版本：`run_runtime`、`run_one_runtime`、`run_after_runtime`、`run_for_runtime`、`frame_begin_runtime`、`frame_end_runtime`、`set_frame_budget_runtime`、`frame_budget_runtime`、`wait_idle_runtime`、`wait_idle_for_runtime`、`pending_count_runtime`、`set_random_plan_runtime`、`set_max_pending_runtime`、`cancel_task_runtime`、`stats_runtime`、`thread_count_runtime`、`set_tag_mode_runtime(manager&, std::string_view tag_name, execution_mode)`。

## 引擎扩展

- 区间任务：`add_range<Tag, F>(manager&, std::string_view name, range_config, const task_config&, F&&) -> operating_message`；`add_range_runtime(manager&, std::string_view tag_name, std::string_view name, range_config, const task_config&, F&&)`；`range_remaining<Tag>(manager&, function_id) -> std::uint64_t`；`range_remaining_runtime(...)`。函数签名 `void(std::uint64_t begin, std::uint64_t end)`。
- 投递箱：`post<Tag>(manager&, F&&, Args&&...) -> bool`；`post_runtime(manager&, std::string_view tag_name, F&&, Args&&...) -> bool`；`pending_posts<Tag>(manager&) -> std::size_t`；`pending_posts_runtime(...)`。
- 观察者：`set_observer<Tag>(manager&, typename Tag::observer*)`；`set_observer_runtime(manager&, std::string_view tag_name, Observer*)`。
- 线程钩子：`thread_hooks{on_start, on_stop, context}`，配合 `create_thread<Tag>(name, hooks)` 使用。

```cpp
thread::add_range<worker_tag>(m, "update", {0, 10000, 1024}, cfg,
    [](std::uint64_t begin, std::uint64_t end) { /* [begin, end) */ });
thread::post<main_tag>(m, &hide_loading);
```

## 异步结果槽

`async_slot<T>` 的常用成员：`state()`（`async_state::empty / running / ready / failed / cancelled`）、`ready()`、`error()`、`result()`、`take()`、`set()`、`fail()`、`view_result()`、`cancel_requested()`、`cancel()`、`timeout(ns)`、`timeout_cancel(ns)`。`async_result<T>` 有 `operator bool`，`value` 与 `om`。

`cancel()`：空槽直接转 `cancelled` 并返回 `true`；运行中的槽只置请求位并返回 `false`（任务体用 `cancel_requested()` / `is_cancelled()` 观察）。槽被 `take()` 取走后回到 `empty`，此时 `then` / `then_ok` 返回 `invalid_argument`。

```cpp
thread::async_slot<int> slot;
thread::async_run<worker_tag>(m, slot, [] { return 42; });
thread::run_until_idle<worker_tag>(m);
if (slot.ready())
{
    const int value = slot.take();
}
```

- `async_run<Tag, F, Args...>(manager&, async_slot<async_result_of<F, Args...>>&, F&&, Args&&...) -> operating_message`，另有 `(..., const task_config&, F&&, Args&&...)` 重载；`async_run_runtime` 同余。
- `then<ToTag, F, Args...>(manager&, const async_slot_base&, std::string_view name, F&&, Args&&...) -> operating_message`；`then_ok` 同形（只在前驱成功时运行）；`then_runtime` / `then_ok_runtime`。
- `wait(async_slot_base&) -> operating_message`；`wait_for(async_slot_base&, std::chrono::nanoseconds) -> operating_message`；`wait_runtime(async_slot_base&)`。
- `when_all(slots...)`、`when_any(slots...)`；`async_slot<T>::timeout(ns)`、`timeout_cancel(ns)`。

## 协程等待原语

返回 `thread::task` 的函数是协程任务（线程须以 `enable_coroutine = true` 创建）。

- `thread::yield`、`thread::sleep_for(std::chrono::nanoseconds)`、`thread::sleep_until(std::chrono::steady_clock::time_point)`
- `thread::wait_flag(const std::atomic<bool>&)`
- `thread::suspend_on(resume_token&)` + `resume(resume_token&) -> bool`、`resume_after(resume_token&, std::chrono::nanoseconds) -> operating_message`
- `thread::cancelled`、`thread::admit`
- `thread::task_latch(std::uint32_t count)`（`arrive()`、`done()`）与 `thread::latch_wait(task_latch&)`

```cpp
thread::task job()
{
    co_await thread::yield{};
    co_await thread::sleep_for(std::chrono::milliseconds(1));
    if (thread::is_cancelled()) co_return;
    co_await thread::admit{};
}
```

## 错误约定

返回 `operating_message` 的接口用 `om.ok()` 判断成功。

- 参数无效：`om_err_invalid_argument`；已存在：`om_err_already_exists`；找不到：`om_err_not_found`；越界：`om_err_out_of_range`；类型不符：`om_err_type_mismatch`；不支持：`om_err_unsupported_operation`；
- `shutdown` 之后除 `shutdown` 外的接口返回 `om_err_shutting_down`；`shutdown` 幂等；
- 运行权被占用返回 `om_err_busy`；`run_one` 此时返回 `false`；`async` 相关另有 `om_err_timeout`、`om_err_cancelled`。

## 相关页面

- [快速上手](quickstart)：四个库的最小可运行示例。
- [宏配置](config)：编译期宏开关。
