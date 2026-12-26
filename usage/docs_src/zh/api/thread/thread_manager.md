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
    thread::basic_thread worker = thread::basic_thread::create<worker_tag>("worker-0");
    m.add_thread<worker_tag>("worker-0", std::move(worker));
    m.add_task<worker_tag, &work>(thread::task_config{});
    m.run<main_tag>();
    m.shutdown();
}
```

主要步骤：定义标签 → `basic_thread::create` → `add_thread` → `add_task` → `run` / `run_until_idle` → `shutdown`。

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
| `period_ns` | 0 | 周期任务的间隔（须同时设 `long_running = true`，否则 `add_task` 返回 `invalid_argument`）；0 为不周期 |
| `long_running` | false | 允许周期任务与常驻执行：配合 `execution_count = 0` 常驻保留不自动移除（仅设 `long_running` 而 `execution_count` 为默认 1 时仍执行一次后移除） |
| `after` / `after_count` | nullptr / 0 | 完成边的前驱函数列表 |

其他类型：`task_key{function, instance}`、`thread_identity{tag_id, name}`、`thread_hooks{on_start, on_stop, context}`、
`range_config{begin, end, grain}`、`memory_policy{auto_shrink, low_water, min_interval_frames}`、`memory_stats{task_slots_used, task_slots_capacity, region_bytes, side_bytes, block_count}`、`tag_stats{threads, pending, completed}`。
`task_event`：`added` / `removed` / `retagged` / `started` / `finished` / `cancelled` / `failed`；`task_event_record`：`event`、`id`、`thread_index`、`timestamp_ns`、`detail`。
`tag_capability`：`none`、`cancellable`、`backpressure`、`cross_thread_wake`、`timed_wait`、`latch`、`user_awaiter`、`elastic_threads`；`has_capability(mask, bit)` 可查询。

## 线程与标签接口

| 接口 | 说明 |
|------|------|
| `basic_thread::create<Tag>(std::string_view name, bool enable_coroutine = false) -> basic_thread` | 创建线程句柄 |
| `basic_thread::create<Tag>(std::string_view name, thread_hooks hooks) -> basic_thread` | 带线程钩子的创建 |
| `add_thread<Tag>(std::string_view name, basic_thread&&) -> operating_message` | 启动并登记线程 |
| `basic_thread::subscribe_tags<Tags...>() -> operating_message` | 追加订阅（仅在 add_thread 前） |
| `basic_thread::unsubscribe_tag<Tag>() -> operating_message` | 退订（仅在 add_thread 前） |
| `find_thread<Tag>(std::string_view name) -> basic_thread*` | 查找 |
| `thread_count<Tag>() -> std::uint32_t` | 订阅该标签的线程数 |
| `remove_thread<Tag>(std::string_view name) -> operating_message` | 请求线程退出 |
| `shutdown() -> void` | 幂等停机 |

`basic_thread`：`valid()`、`identity()`、`coroutine_enabled()`、`subscriptions()`、`index_in(tag_id)`、`request_stop()`、`join()`。
运行期版本：`basic_thread::create_runtime(tag_name, thread_name, enable_coroutine)`、`basic_thread::create_runtime(tag_name, thread_name, hooks)`、`add_thread_runtime(tag_name, thread_name, thread)`、`basic_thread::subscribe_tags_runtime(const std::string_view* names, size_t count)`、`basic_thread::unsubscribe_tag_runtime(tag_name)`、`find_thread_runtime(tag_name, thread_name)`、`thread_count_runtime(tag_name)`、`remove_thread_runtime(tag_name, thread_name)`、`shutdown_runtime()`。

## 任务操作

- `function_id_of<Func>() -> function_id`
- `add_task<Tag, Func>(const task_config&, Args&&...) -> operating_message`
- `add_task_runtime<Func>(std::string_view tag_name, const task_config&, Args&&...) -> operating_message`
- `add_bundle<Tag, Funcs...>(const task_config&, Args&&...) -> operating_message`
- `add_bundle_runtime(std::string_view tag_name, const function_id* functions, std::size_t count, const task_config&) -> operating_message`
- `add_sliced<Tag, F, Args...>(const task_config&, F&&, Args&&...) -> operating_message`
- `spawn<Tag, Func>(Args&&...) -> operating_message`；`spawn<Tag, Func>(const task_config&, Args&&...)`
- `spawn_runtime(std::string_view tag_name, function_id function, Args&&...) -> operating_message`
- `wait_children() -> operating_message`；`wait_children_runtime()`
- `adjust_order<Tag, Func>(std::uint32_t order, std::uint32_t instance = 0) -> operating_message`
- `adjust_order_runtime(std::string_view tag_name, function_id function, std::uint32_t order) -> operating_message`
- `reorder<Tag, Funcs...>() -> operating_message`；`reorder<Tag>(const task_key* keys, std::size_t count)`
- `reorder_runtime(std::string_view tag_name, const function_id* functions, std::size_t count)`
  - 错误码：键不在该标签 → `not_found`；键重复 → `invalid_argument`；数量超过任务数 → `out_of_range`（先校验键，再校验数量）；非有序标签 → `unsupported_operation`。
- `for_each_task<Tag>(Callback&&) -> operating_message`（回调 `(task_key, std::size_t position)`，position 从 1 起）
- `for_each_task_runtime(std::string_view tag_name, Callback&&)`
- `task_count<Tag>() -> std::size_t`；`task_count_runtime(std::string_view tag_name)`
- `remove_task<Tag, Func>(std::uint32_t instance = 0) -> operating_message`
- `remove_task_all<Tag, Func>() -> std::uint32_t`
- `remove_task_runtime(std::string_view tag_name, function_id function)`；`remove_task_all_runtime(std::string_view tag_name, function_id function) -> std::uint32_t`
- 改标签接口一览（`Func` 为函数指针模板参数，`function_id_of<&Func>()` 可得对应的 `function_id`）：
  - 编译期标签外部迁移：`m.retag_task<FromTag, ToTag, Func>(std::uint32_t order = 0, std::uint32_t instance = 0) -> operating_message`
  - 编译期标签任务内自迁：`thread::retag_self<ToTag>(std::uint32_t order = 0) -> operating_message`（自由函数，只能在任务体内调用）
  - 运行时字符串标签外部迁移：`m.retag_task_runtime(std::string_view from_tag_name, function_id function, std::string_view to_tag_name, std::uint32_t order = 0, std::uint32_t instance = 0) -> operating_message`
  - 运行时字符串标签任务内自迁：`thread::retag_self_runtime(std::string_view tag_name, std::uint32_t order = 0) -> operating_message`（自由函数，只能在任务体内调用）
  - 编译期标签迁往运行时字符串标签：`m.retag_task_to_runtime<FromTag, Func>(std::string_view to_tag_name, std::uint32_t order = 0, std::uint32_t instance = 0) -> operating_message`
  - 运行时字符串标签迁往编译期标签：`m.retag_task_from_runtime<ToTag, Func>(std::string_view from_tag_name, std::uint32_t order = 0, std::uint32_t instance = 0) -> operating_message`
- 参数与生命周期规则：
  - `instance` 定位同一函数下的具体任务实例（默认 `0`）；`retag_task_to_runtime` 的目标标签名不存在时自动创建（`ordered` 模式），已存在则保持原模式。
  - `order` 从 `1` 起指定目标位置，`0` 表示排到末尾；跨标签迁入 `random` 标签时 `order` 不参与排序，同一 `random` 标签内指定非 `0` 的 `order` 改序返回 `unsupported_operation`。
  - 迁移只改变任务所属标签，不迁移工作线程；迁移后由目标标签已订阅的 worker 执行，或调用 `run<Tag>` / `run_until_idle<Tag>`（运行时字符串标签用 `run_runtime("name")` / `run_one_runtime("name")`）驱动。
  - `execution_count` 为任务可执行的总次数预算，跨标签迁移不清零已执行次数；默认 `execution_count = 1` 时任务执行一次即结束生命周期（即使调用了自迁也不会在新标签再次执行），希望在新标签继续执行时请设置足够的 `execution_count` 或设为 `0`（常驻）。
  - 任务正在运行或区间任务正在执行当前块时，外部改标签返回 `ok` 并在当前轮/块边界落账；已完成生命周期被移除的任务不再触发迁移与 `retagged` 事件。
- 错误码（`operating_message`）：空标签名或无效句柄 → `invalid_argument`；源标签或指定 `instance` 不存在 → `not_found`；目标标签已存在同 `function_id` 且同 `instance` 的任务 → `already_exists`（优先于位置越界检查）；目标为 `ordered` 且 `order` 超出可插入位置 → `out_of_range`；任务体外调用 `retag_self` 系列、同 `random` 标签非零 `order` 改序等不支持场景 → `unsupported_operation`；`shutdown` 后 → `shutting_down`。
- `add_after<Tag>(function_id target, std::span<const function_id> predecessors) -> operating_message`
- `add_after_runtime(std::string_view tag_name, function_id target, std::span<const function_id> predecessors)`
- `pending_predecessors<Tag>(function_id id) -> std::uint32_t`；`pending_predecessors_runtime(...)`
- `set_observer<Tag>(typename Tag::observer*)`；`set_observer_runtime(std::string_view tag_name, Observer*)`

## 运行与调度

| 接口 | 说明 |
|------|------|
| `run<Tag>() -> operating_message` | 在调用线程运行该标签到无待执行工作 |
| `run<Tag>(double deadline_ns) -> operating_message` | 带截止时间的运行（NaN = 无预算） |
| `run_one<Tag>() -> bool` | 只执行一个单元 |
| `run_after<Tag, Prev>() -> operating_message` | 等 Prev 标签清空后运行本标签 |
| `run_until_idle<Tag>() -> void` | 运行到空闲 |
| `run_for<Tag>(double budget_ns) -> operating_message` | 本次预算内运行 |
| `frame_begin<Tag>()` / `frame_end<Tag>()` | 帧边界 |
| `set_frame_budget<Tag>(double)` / `frame_budget<Tag>() -> double` | 帧预算 |
| `wait_idle<Tag>() -> void` / `wait_idle_for<Tag>(double) -> bool` | 等待空闲（可限时） |
| `pending_count<Tag>() -> std::uint64_t` | 未完成工作数 |
| `parallel_for<Tag, F>(std::uint64_t begin, std::uint64_t end, std::uint64_t grain, F&&, double timeout_ns = 0) -> bool` | 区间并行执行 |
| `set_random_plan<Tag>(random_plan)` | 随机标签计划方式 |
| `set_strategy_runtime(std::string_view tag_name, strategy_id)` | 设置标签策略 |
| `set_tag_capability_runtime(std::string_view tag_name, tag_capability, bool enabled)` | 开关能力 |
| `set_max_pending<Tag>(std::uint32_t)` / `set_max_pending_runtime(...)` | 背压上限 |
| `cancel_task<Tag, Func>(std::uint32_t instance = 0) -> operating_message` | 请求取消 |
| `is_cancelled() -> bool` | 当前任务是否被取消 |
| `stats<Tag>() -> tag_stats` | 标签统计 |
| `set_memory_policy(memory_policy)`、`memory_usage() -> memory_stats`、`shrink()`、`shrink_tag<Tag>()`、`shrink_runtime(tag_name)` | 内存：策略、用量、收缩 |

对应的 `_runtime` 版本：`run_runtime`、`run_one_runtime`、`run_after_runtime`、`run_for_runtime`、`frame_begin_runtime`、`frame_end_runtime`、`set_frame_budget_runtime`、`frame_budget_runtime`、`wait_idle_runtime`、`wait_idle_for_runtime`、`pending_count_runtime`、`set_random_plan_runtime`、`set_max_pending_runtime`、`cancel_task_runtime`、`stats_runtime`、`thread_count_runtime`、`set_tag_mode_runtime(std::string_view tag_name, execution_mode)`。

## 引擎扩展

- 区间任务：`add_range<Tag, F>(std::string_view name, range_config, const task_config&, F&&) -> operating_message`；`add_range_runtime(std::string_view tag_name, std::string_view name, range_config, const task_config&, F&&)`；`range_remaining<Tag>(function_id) -> std::uint64_t`；`range_remaining_runtime(...)`。函数签名 `void(std::uint64_t begin, std::uint64_t end)`。
- 投递箱：`post<Tag>(F&&, Args&&...) -> bool`；`post_runtime(std::string_view tag_name, F&&, Args&&...) -> bool`；`pending_posts<Tag>() -> std::size_t`；`pending_posts_runtime(...)`。
- 观察者：`set_observer<Tag>(typename Tag::observer*)`；`set_observer_runtime(std::string_view tag_name, Observer*)`。
- 线程钩子：`thread_hooks{on_start, on_stop, context}`，配合 `basic_thread::create<Tag>(name, hooks)` 使用。

```cpp
m.add_range<worker_tag>("update", {0, 10000, 1024}, cfg,
    [](std::uint64_t begin, std::uint64_t end) { /* [begin, end) */ });
m.post<main_tag>(&hide_loading);
```

## 异步结果槽

`async_slot<T>` 的常用成员：`state()`（`async_state::empty / running / ready / failed / cancelled`）、`ready()`、`error()`、`result()`、`take()`、`set()`、`fail()`、`view_result()`、`cancel_requested()`、`cancel()`、`timeout(ns)`、`timeout_cancel(ns)`。`async_result<T>` 有 `operator bool`，`value` 与 `om`。

`cancel()`：空槽直接转 `cancelled` 并返回 `true`；运行中的槽只置请求位并返回 `false`（任务体用 `cancel_requested()` / `is_cancelled()` 观察）。槽被 `take()` 取走后回到 `empty`，此时 `then` / `then_ok` 返回 `invalid_argument`。

```cpp
thread::async_slot<int> slot;
m.async_run<worker_tag>(slot, [] { return 42; });
m.run_until_idle<worker_tag>();
if (slot.ready())
{
    const int value = slot.take();
}
```

- `async_run<Tag, F, Args...>(async_slot<async_result_of<F, Args...>>&, F&&, Args&&...) -> operating_message`，另有 `(..., const task_config&, F&&, Args&&...)` 重载；`async_run_runtime` 同余。
- `then<ToTag, F, Args...>(const async_slot_base&, std::string_view name, F&&, Args&&...) -> operating_message`；`then_ok` 同形（只在前驱成功时运行）；`then_runtime` / `then_ok_runtime`。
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
