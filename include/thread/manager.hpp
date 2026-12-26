#pragma once
// thread 模块统一门面：持有各领域核心类组合而成的 detail::core，对外只暴露句柄接口。
// 编译期函数通过模板参数绑定进函数目录，运行时只持有 {index, generation} 句柄。

#include "base/thread_types.hpp"
#include "base/error_codes.hpp"
#include "base/coroutine.hpp"
#include "base/engine.hpp"
#include "base/coroutine_hooks.hpp"
#include "base/basic_thread.hpp"
#include "core/scheduler_core.hpp"

#include <chrono>
#include <span>
#include <tuple>
#include <type_traits>
#include <utility>

namespace thread
{
namespace detail
{
struct core;
} // namespace detail

struct sequence_stream
{
    table_handle table;
    basic_thread thread;

    [[nodiscard]] bool valid() const noexcept { return table.valid() && thread.valid(); }
};

detail::core* detail_core_of(manager& m) noexcept;

class manager
{
public:
    manager() noexcept;
    ~manager();

    manager(const manager&) = delete;
    manager& operator=(const manager&) = delete;
    manager(manager&&) = delete;
    manager&& operator=(manager&&) = delete;

    void shutdown() noexcept;
    [[nodiscard]] bool shutting_down() const noexcept;
    [[nodiscard]] memory_stats memory_usage() const noexcept;


    // ---------------- 函数目录与任务表 ----------------
    template <auto func>
    function_handle register_function() noexcept;

    template <auto func>
    function_handle overwrite_function(function_handle soft_fn) noexcept;
    operating_message soft_delete_function(function_handle func) noexcept;
    operating_message restore_soft_function(function_handle func) noexcept;
    operating_message hard_delete_function(function_handle func) noexcept;

    template <auto func, typename... BoundArgs>
        requires(sizeof...(BoundArgs) == 0 || (!std::is_same_v<std::remove_cvref_t<BoundArgs>, task_config> && ...))
    task_handle create_task(BoundArgs&&... args) noexcept;

    template <auto func, typename... BoundArgs>
    task_handle create_task(const task_config& cfg, BoundArgs&&... args) noexcept;

    template <auto func>
    task_handle create_range_task(std::uint64_t begin, std::uint64_t end, std::uint32_t grain = 0,
                                  const task_config& cfg = task_config{}) noexcept;

    template <auto func, typename... BoundArgs>
    task_handle overwrite_task(task_handle soft_task, BoundArgs&&... args) noexcept;

    operating_message soft_delete_task(task_handle h) noexcept;
    operating_message hard_delete_task(task_handle h) noexcept;
    operating_message cancel_task(task_handle h) noexcept;
    operating_message restore_soft_task(task_handle h) noexcept;

    operating_message set_task_period(task_handle h, std::uint64_t period_ns, bool long_running) noexcept;
    operating_message set_task_execution_limit(task_handle h, std::uint64_t execution_count) noexcept;
    operating_message set_task_after(task_handle h, std::span<const task_handle> predecessors) noexcept;

    [[nodiscard]] bool task_valid(task_handle h) const noexcept;
    [[nodiscard]] bool task_soft_deleted(task_handle h) const noexcept;
    [[nodiscard]] function_handle task_function(task_handle h) const noexcept;
    [[nodiscard]] std::uint64_t task_executed_rounds(task_handle h) const noexcept;

    // ---------------- 顺序表与映射维护 ----------------
    table_handle create_sequence_table(const sequence_table_config& cfg = {}) noexcept;
    [[nodiscard]] table_handle find_sequence_table(std::string_view name) const noexcept;
    operating_message set_sequence_profile(table_handle h, const sequence_table_config& cfg) noexcept;
    operating_message set_sequence_capabilities(table_handle h, tag_capability caps) noexcept;

    operating_message soft_delete_sequence(table_handle h) noexcept;
    operating_message hard_delete_sequence(table_handle h) noexcept;
    operating_message restore_soft_sequence(table_handle h) noexcept;
    table_handle overwrite_sequence(table_handle soft_h, const sequence_table_config& cfg) noexcept;
    [[nodiscard]] bool sequence_valid(table_handle h) const noexcept;

    entry_create_result bind_to_sequence(table_handle table, task_handle task, std::uint32_t order = 0,
                                         std::uint64_t rounds = 1) noexcept;
    entry_create_result bind_persistent_to_sequence(table_handle table, task_handle task,
                                                    std::uint32_t order = 0) noexcept;

    operating_message soft_delete_entry(entry_handle e) noexcept;
    operating_message hard_delete_entry(entry_handle e) noexcept;
    operating_message restore_soft_entry(entry_handle soft_e) noexcept;
    entry_handle overwrite_entry(entry_handle soft_e, task_handle new_task, std::uint32_t order = 0,
                                 std::uint64_t rounds = 1) noexcept;

    operating_message move_to_sequence(entry_handle entry, table_handle to_table, std::uint32_t order = 0) noexcept;
    operating_message move_task_to_sequence(table_handle from_table, table_handle to_table, task_handle task,
                                            std::uint32_t order = 0) noexcept;
    operating_message set_entry_order(table_handle table, task_handle task, std::uint32_t new_order) noexcept;
    operating_message remove_from_sequence(table_handle table, task_handle task) noexcept;

    // ---------------- 双向映射与状态查询 ----------------
    [[nodiscard]] std::uint32_t sequence_position(table_handle table, task_handle task) const noexcept;
    [[nodiscard]] task_handle task_at_position(table_handle table, std::uint32_t position) const noexcept;
    std::size_t sequences_of_task(task_handle task, table_handle* out_tables, std::size_t cap) const noexcept;

    [[nodiscard]] std::size_t task_count(table_handle table) const noexcept;
    [[nodiscard]] std::uint64_t pending_count(table_handle table) const noexcept;
    [[nodiscard]] std::uint64_t completed_count(table_handle table) const noexcept;

    // ---------------- 顺序执行流与工作线程 ----------------
    basic_thread create_worker(std::string_view name = {}, const thread_hooks& hooks = {},
                               tag_capability caps = tag_capability::all) noexcept;
    sequence_stream create_ordered_stream(std::string_view name, const sequence_table_config& cfg = {},
                                          const thread_hooks& hooks = {}) noexcept;
    basic_thread create_ordered_stream_thread(table_handle table, std::string_view name = {},
                                              const thread_hooks& hooks = {}) noexcept;

    operating_message subscribe_worker(basic_thread worker, table_handle table) noexcept;
    operating_message unsubscribe_worker(basic_thread worker, table_handle table) noexcept;
    operating_message request_stop_worker(basic_thread worker) noexcept;
    operating_message join_worker(basic_thread worker) noexcept;
    [[nodiscard]] basic_thread worker_of_sequence(table_handle table) const noexcept;
    [[nodiscard]] std::size_t active_worker_count() const noexcept;

    // ---------------- 执行驱动、投递与并行 ----------------
    bool run_sequence_one(table_handle table) noexcept;
    operating_message run_sequence_until_idle(table_handle table, std::chrono::nanoseconds timeout = {}) noexcept;
    operating_message wait_sequence_idle(table_handle table, std::chrono::nanoseconds timeout = {}) noexcept;

    template <auto func, typename... BoundArgs>
    operating_message post(table_handle table, BoundArgs&&... args) noexcept;

    bool parallel_for(table_handle table, std::uint64_t begin, std::uint64_t end, std::uint32_t grain,
                      void (*fn)(std::uint64_t, std::uint64_t) noexcept) noexcept;

    // ---------------- 信号系统与观察者 ----------------
    operating_message set_observer(void* ctx, void (*cb)(void*, const task_event_record&) noexcept) noexcept;
    operating_message set_sequence_observer(table_handle h, void* ctx,
                                            void (*cb)(void*, const task_event_record&) noexcept) noexcept;
    operating_message clear_observer() noexcept;
    operating_message clear_sequence_observer(table_handle h) noexcept;
    void set_signal_enabled(bool enabled) noexcept;
    [[nodiscard]] bool signal_enabled() const noexcept;
    void process_signals() noexcept;

private:
    friend detail::core* detail_core_of(manager& m) noexcept;
    [[nodiscard]] detail::core* core_ptr() const noexcept { return core_; }
    detail::core* core_ = nullptr;
};

inline detail::core* detail_core_of(manager& m) noexcept { return m.core_ptr(); }
} // namespace thread

#include "ops/lifecycle_ops.hpp"
#include "ops/task_ops.hpp"
#include "ops/sequence_ops.hpp"
#include "ops/stream_ops.hpp"
#include "ops/run_ops.hpp"
#include "ops/observer_ops.hpp"
