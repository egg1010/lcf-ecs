#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <new>
#include <thread>

#include "part/dense.hpp"
#include "thread/execution/coroutine.hpp"
#include "thread/task/detail/context_store.hpp"
#include "part/operating_message.hpp"
#include "thread/task/task_admission.hpp"
#include "thread/task/task_dependency.hpp"
#include "thread/task/task_trace.hpp"
#include "thread/base/task_identity.hpp"
#include "thread/task/task_node.hpp"
#include "thread/task/task_queue.hpp"
#include "thread/task/task_table.hpp"

namespace thread
{

inline constexpr std::uint32_t task_default_inject_capacity = 4096;
inline constexpr std::uint32_t task_default_command_capacity = 1024;
inline constexpr std::uint32_t task_default_dependency_capacity = 8192;
inline constexpr std::size_t task_steal_scratch = 64;
inline constexpr std::size_t task_mailbox_batch = 16;

struct task_graph_config
{
    std::size_t worker_count{0};
    std::size_t task_capacity{4096};
    const role_config* roles{nullptr};
    std::uint32_t role_count{0};
    std::size_t local_capacity{1024};
    std::size_t inject_capacity{task_default_inject_capacity};
    std::size_t command_capacity{task_default_command_capacity};
    std::size_t dependency_capacity{task_default_dependency_capacity};
    std::size_t steal_batch{task_steal_scratch};
    std::size_t context_capacity{context_default_capacity};
    std::size_t resource_capacity{256};
    std::size_t access_capacity{4096};
    std::size_t body_version_capacity{8};
};

struct task_metrics
{
    std::atomic<std::uint64_t> declared_{0};
    std::atomic<std::uint64_t> activations_{0};
    std::atomic<std::uint64_t> completions_{0};
    std::atomic<std::uint64_t> coalesced_{0};
    std::atomic<std::uint64_t> queued_{0};
    std::atomic<std::uint64_t> rejected_{0};
    std::atomic<std::uint64_t> stale_{0};
    std::atomic<std::uint64_t> migrations_{0};
    std::atomic<std::uint64_t> forwarded_{0};
    std::atomic<std::uint64_t> forward_failures_{0};
    std::atomic<std::uint64_t> reorders_{0};
    std::atomic<std::uint64_t> reparents_{0};
    std::atomic<std::uint64_t> faults_{0};
    std::atomic<std::uint64_t> stolen_{0};
    std::atomic<std::uint64_t> steal_denied_{0};
    std::atomic<std::uint64_t> overruns_{0};
    std::atomic<std::uint64_t> cancellations_{0};
    std::atomic<std::uint64_t> deactivations_{0};
    std::atomic<std::uint64_t> forwarded_to_role_{0};
    std::atomic<std::uint64_t> dependency_waits_{0};
    std::atomic<std::uint64_t> wait_ns_total_{0};
};

struct task_view
{
    task_id id_{};
    task_state state_{task_state::dormant};
    thread::role role_{thread::role::general};
    order_mode mode_{order_mode::parallel};
    affinity_kind affinity_{affinity_kind::none};
    std::uint32_t worker_{task_worker_none};
    bool stealable_{true};
    task_id parent_{};
    order_key key_{};
    std::uint64_t activations_{0};
    const char* name_{nullptr};

    bool valid() const noexcept
    {
        return id_.valid();
    }
};

struct role_slot
{
    thread::role id_{thread::role::general};
    char name_[16]{};
    std::uint32_t first_worker_{0};
    std::uint32_t worker_count_{0};
    order_mode mode_{order_mode::parallel};
    order_policy policy_{order_policy::keyed};
    bool external_{false};
    bool frame_auto_{false};
    bool deterministic_{false};
    std::uint32_t frame_rate_{60};
    std::atomic<std::uint64_t> frame_{0};
    std::atomic<std::uint64_t> epoch_{0};
    std::atomic<std::uint64_t> thread_hash_{0};
    std::atomic<bool> attached_{false};
    task_sequencer* sequencer_{nullptr};
};

struct task_worker_slot
{
    ticket_deque stealable_{};
    ticket_deque bound_{};
    mpmc_ring<ticket> mailbox_{};
    std::atomic<std::uint64_t> executed_{0};
    std::atomic<std::uint64_t> stolen_{0};
    ticket scratch_[task_steal_scratch]{};
};

struct dep_edge
{
    std::uint32_t to_{invalid_task_index};
    std::uint32_t next_{0};
};

// 持久任务图：注册后节点不删除、编号不复用、地址不搬移
// 等待状态表：等待类型、辅助字、挂起状态、截止时间与统计
struct task_wait_tables
{
    dense<std::uint8_t> kind_{};
    dense<std::uint32_t> aux_{};
    dense<std::uint8_t> state_{};
    dense<std::uint64_t> deadline_{};
    dense<std::uint64_t> start_ns_{};
    dense<std::uint64_t> since_{};
    dense<std::uint8_t> pending_{};
    dense<std::uint32_t> frame_waiters_{};
    dense<std::uint32_t> join_parent_{};
};

// 资源访问表：读写声明与等待队列
struct task_access_tables
{
    dense<std::uint32_t> head_{};
    dense<resource_edge> edges_{};
    dense<std::uint32_t> wait_task_{};
    dense<std::uint8_t> wait_write_{};
};

using error_sink = void (*)(const operating_message&, void*) noexcept;

// 异步失败交付：任务体以 faulted 结束时按次调用一次，成功与正常取消不调用
using om_completion_error_fn = void (*)(operating_message, void*) noexcept;

struct task_graph
{
    task_graph() noexcept = default;

    task_graph(const task_graph&) = delete;
    task_graph& operator=(const task_graph&) = delete;

    ~task_graph()
    {
        destroy();
    }

    // ------------------------------------------------------------------
    // 生命周期
    // ------------------------------------------------------------------

    bool create_impl(const task_graph_config& config, operating_message& error) noexcept;

    operating_message create(const task_graph_config& config) noexcept
    {
        operating_message error;
        (void)create_impl(config, error);
        return error;
    }

    void destroy() noexcept;

    bool created() const noexcept;

    // ------------------------------------------------------------------
    // 拓扑查询
    // ------------------------------------------------------------------

    std::size_t worker_count() const noexcept;

    std::size_t role_count() const noexcept;

    std::size_t task_capacity() const noexcept;

    std::size_t task_count() const noexcept;

    role_slot* role_at(thread::role id) noexcept;

    const role_slot* role_at(thread::role id) const noexcept;

    order_mode role_mode(thread::role id) const noexcept;

    bool role_external(thread::role id) const noexcept;

    bool role_frame_auto(thread::role id) const noexcept;

    std::uint32_t role_frame_rate(thread::role id) const noexcept;

    thread::role worker_role(std::uint32_t worker) const noexcept;

    std::uint32_t task_statistics_live() const noexcept;

    // ------------------------------------------------------------------
    // 注册
    // ------------------------------------------------------------------

    task_id declare_impl(const char* name, const task_body& body, operating_message& error) noexcept
    {
        route_word route = route_word::make(thread::role::general, order_mode::parallel,
                                            affinity_kind::none, priority::normal,
                                            task_worker_none);
        parent_word parent{};
        return declare_full_impl(name, body, route, parent, invalid_order_key, 0, error);
    }

    task_id declare(const char* name, task_body body = {}) noexcept
    {
        operating_message error;
        return declare_impl(name, body, error);
    }

    task_id declare_full(const char* name, task_body body, route_word route, parent_word parent,
                         std::uint64_t key, std::uint32_t flags) noexcept
    {
        operating_message error;
        return declare_full_impl(name, body, route, parent, key, flags, error);
    }

    task_id declare_impl(const char* name, const task_body& body, thread::role target,
                         operating_message& error) noexcept;

    task_id declare(const char* name, task_body body, thread::role target) noexcept
    {
        operating_message error;
        return declare_impl(name, body, target, error);
    }

    task_id declare_full_impl(const char* name, const task_body& body, route_word route,
                              parent_word parent, std::uint64_t key, std::uint32_t flags,
                              operating_message& error) noexcept
    {
        // 多线程并发声明时串行化: 节点表与 deadline_/body_destroy_ 均为普通数组
        struct declare_guard
        {
            std::atomic_flag& flag;
            explicit declare_guard(std::atomic_flag& f) noexcept : flag(f)
            {
                while (flag.test_and_set(std::memory_order_acquire)) {}
            }
            ~declare_guard() noexcept { flag.clear(std::memory_order_release); }
            declare_guard(const declare_guard&) = delete;
            declare_guard& operator=(const declare_guard&) = delete;
        } guard{declare_lock_};

        if (!created_)
        {
            error.write_failure(om_err_not_running.code, msg_level::error, msg::here());
            return invalid_task;
        }
        if (!valid_route(route, true))
        {
            error.write_failure(om_err_invalid_argument.code, msg_level::error, msg::here());
            return invalid_task;
        }
        task_id id{};
        const std::uint32_t index = table_.size();
        const std::uint64_t resolved_key =
            key == invalid_order_key
                ? ((static_cast<std::uint64_t>(index) + 1ull) << 32)
                : key;
        task_node* node =
            table_.append(id, name, body, route, parent, resolved_key, flags);
        if (node == nullptr)
        {
            error.write_failure(om_err_queue_full.code, msg_level::error, msg::here());
            return invalid_task;
        }
        (void)contexts_.inherit(parent.parent(), index);
        node->set_activation(activation_policy::manual, activation_overlap::drop);
        node->set_frame_period(1);
        deadline_[index] = 0;
        body_destroy_[index] = body.destroy_;
        metrics_.declared_.fetch_add(1, std::memory_order_relaxed);
        return id;
    }

    // ------------------------------------------------------------------
    // 身份变更
    // ------------------------------------------------------------------

    bool set_body_impl(task_id id, const task_body& body, operating_message& error) noexcept;

    operating_message set_body(task_id id, task_body body) noexcept
    {
        operating_message error;
        (void)set_body_impl(id, body, error);
        return error;
    }

    bool migrate_impl(task_id id, thread::role target, operating_message& error) noexcept;

    operating_message migrate(task_id id, thread::role target) noexcept
    {
        operating_message error;
        (void)migrate_impl(id, target, error);
        return error;
    }

    bool rebind_impl(task_id id, thread::role target, operating_message& error) noexcept;

    operating_message rebind(task_id id, thread::role target) noexcept
    {
        operating_message error;
        (void)rebind_impl(id, target, error);
        return error;
    }

    bool set_role_impl(task_id id, thread::role target, operating_message& error) noexcept;

    operating_message set_role(task_id id, thread::role target) noexcept
    {
        operating_message error;
        (void)set_role_impl(id, target, error);
        return error;
    }

    bool pin_impl(task_id id, std::uint32_t worker, operating_message& error) noexcept;

    operating_message pin(task_id id, std::uint32_t worker) noexcept
    {
        operating_message error;
        (void)pin_impl(id, worker, error);
        return error;
    }

    bool set_stealable_impl(task_id id, bool value, operating_message& error) noexcept;

    operating_message set_stealable(task_id id, bool value) noexcept
    {
        operating_message error;
        (void)set_stealable_impl(id, value, error);
        return error;
    }

    bool set_order_mode_impl(task_id id, order_mode mode, operating_message& error) noexcept;

    operating_message set_order_mode(task_id id, order_mode mode) noexcept
    {
        operating_message error;
        (void)set_order_mode_impl(id, mode, error);
        return error;
    }

    bool set_priority_impl(task_id id, priority value, operating_message& error) noexcept;

    operating_message set_priority(task_id id, priority value) noexcept
    {
        operating_message error;
        (void)set_priority_impl(id, value, error);
        return error;
    }

    bool reorder_impl(task_id id, order_key key, operating_message& error) noexcept;

    operating_message reorder(task_id id, order_key key) noexcept
    {
        operating_message error;
        (void)reorder_impl(id, key, error);
        return error;
    }

    bool reparent_impl(task_id id, task_id parent, operating_message& error) noexcept;

    operating_message reparent(task_id id, task_id parent) noexcept
    {
        operating_message error;
        (void)reparent_impl(id, parent, error);
        return error;
    }

    bool add_dependency_impl(task_id before, task_id after, operating_message& error) noexcept;

    operating_message add_dependency(task_id before, task_id after) noexcept
    {
        operating_message error;
        (void)add_dependency_impl(before, after, error);
        return error;
    }

    bool set_activation(task_id id, activation_policy policy, std::uint32_t period,
                        activation_overlap overlap, operating_message& error) noexcept
    {
        task_node* node = node_of(id);
        if (node == nullptr)
        {
            error.write_failure(om_err_invalid_argument.code, msg_level::warn, msg::here());
            return false;
        }
        node->set_activation(policy, overlap);
        node->set_frame_period(period);
        if (policy == activation_policy::every_frames && id.index_ < periodic_flag_.size() &&
            periodic_flag_[id.index_] == 0)
        {
            if (periodic_.size() < periodic_.capacity())
            {
                periodic_.emplace_back(id.index_);
                periodic_flag_[id.index_] = 1;
            }
            else
            {
                error.write_failure(om_err_capacity_exceeded.code, msg_level::warn, msg::here());
                return false;
            }
        }
        return true;
    }

    bool add_access_impl(task_id id, resource_id resource, access_mode mode,
                    operating_message& error) noexcept;

    operating_message add_access(task_id id, resource_id resource, access_mode mode) noexcept
    {
        operating_message error;
        (void)add_access_impl(id, resource, mode, error);
        return error;
    }

    resource_table& resources() noexcept;

    // 时间预算：任务体通过 ctx.budget_exceeded() 查询，用于跳帧/降级
    bool set_budget_impl(task_id id, std::uint64_t budget_ns, operating_message& error) noexcept;

    operating_message set_budget(task_id id, std::uint64_t budget_ns) noexcept
    {
        operating_message error;
        (void)set_budget_impl(id, budget_ns, error);
        return error;
    }

    std::uint64_t budget_of(task_id id) const noexcept;

    bool set_deadline_impl(task_id id, std::uint64_t timeout_ns, operating_message& error) noexcept;

    operating_message set_deadline(task_id id, std::uint64_t timeout_ns) noexcept
    {
        operating_message error;
        (void)set_deadline_impl(id, timeout_ns, error);
        return error;
    }

    context_id create_context(std::uint64_t request_id, std::uint64_t trace_id,
                              std::uint64_t tenant_id) noexcept
    {
        return contexts_.create_context(request_id, trace_id, tenant_id);
    }

    bool set_context_impl(task_id id, context_id ctx, operating_message& error) noexcept;

    operating_message set_context(task_id id, context_id ctx) noexcept
    {
        operating_message error;
        (void)set_context_impl(id, ctx, error);
        return error;
    }

    context_id context_of(task_id id) const noexcept;

    void release_context(context_id ctx) noexcept;

    // ------------------------------------------------------------------
    // 协程等待：由 task_flow 的等待原语在 await_suspend 内调用
    // ------------------------------------------------------------------

    bool prepare_switch_impl(task_id id, thread::role target, operating_message& error) noexcept;

    operating_message prepare_switch(task_id id, thread::role target) noexcept
    {
        operating_message error;
        (void)prepare_switch_impl(id, target, error);
        return error;
    }

    bool prepare_frame_wait_impl(task_id id, thread::role target, operating_message& error) noexcept;

    operating_message prepare_frame_wait(task_id id, thread::role target) noexcept
    {
        operating_message error;
        (void)prepare_frame_wait_impl(id, target, error);
        return error;
    }

    bool prepare_frame_pair_impl(task_id id, thread::role first, thread::role second,
                            operating_message& error) noexcept;

    operating_message prepare_frame_pair(task_id id, thread::role first, thread::role second) noexcept
    {
        operating_message error;
        (void)prepare_frame_pair_impl(id, first, second, error);
        return error;
    }

    bool prepare_join_impl(task_id parent, task_id child, operating_message& error) noexcept;

    operating_message prepare_join(task_id parent, task_id child) noexcept
    {
        operating_message error;
        (void)prepare_join_impl(parent, child, error);
        return error;
    }

    // IO / 阻塞卸载的等待登记：完成事件通过 wake_waiting 回投
    bool prepare_external_wait_impl(task_id id, operating_message& error) noexcept;

    operating_message prepare_external_wait(task_id id) noexcept
    {
        operating_message error;
        (void)prepare_external_wait_impl(id, error);
        return error;
    }

    bool prepare_join_any_impl(task_id parent, std::span<const task_id> children,
                          operating_message& error) noexcept;

    operating_message prepare_join_any(task_id parent, std::span<const task_id> children) noexcept
    {
        operating_message error;
        (void)prepare_join_any_impl(parent, children, error);
        return error;
    }

    void clear_join_any(task_id parent) noexcept;

    bool prepare_timed_impl(task_id id, std::uint64_t delay_ns, operating_message& error) noexcept;

    operating_message prepare_timed(task_id id, std::uint64_t delay_ns) noexcept
    {
        operating_message error;
        (void)prepare_timed_impl(id, delay_ns, error);
        return error;
    }

    bool wake_waiting_impl(task_id id, operating_message& error) noexcept;

    operating_message wake_waiting(task_id id) noexcept
    {
        operating_message error;
        (void)wake_waiting_impl(id, error);
        return error;
    }

    bool waiting(task_id id) const noexcept;

    void set_work_submit(void* self, bool (*submit)(void*, job*) noexcept) noexcept;

    // ------------------------------------------------------------------
    // 看门狗观测面：只读字段与定时唤醒入口
    // ------------------------------------------------------------------

    std::uint64_t deadline_of(task_id id) const noexcept;

    std::uint64_t heartbeat_of(task_id id) const noexcept;

    std::uint64_t start_ns_of(task_id id) const noexcept;

    std::uint64_t wait_since_of(task_id id) const noexcept;

    void set_default_deadline(std::uint64_t timeout_ns) noexcept;

    // 定时等待到期唤醒：由看门狗周期调用
    std::size_t wake_timed(std::uint64_t now_ns) noexcept;

    void raise(msg_level level, uint32_t code, task_id id, const char* text) noexcept;

    // 卡住上报去重：首次标记返回 true
    bool mark_hung_impl(task_id id, operating_message& error) noexcept;

    operating_message mark_hung(task_id id) noexcept
    {
        operating_message error;
        (void)mark_hung_impl(id, error);
        return error;
    }

    bool submit_work_impl(job* target, operating_message& error) noexcept;

    operating_message submit_work(job* target) noexcept
    {
        operating_message error;
        (void)submit_work_impl(target, error);
        return error;
    }

    context_table& contexts() noexcept;

    bool disable_impl(task_id id, operating_message& error) noexcept;

    operating_message disable(task_id id) noexcept
    {
        operating_message error;
        (void)disable_impl(id, error);
        return error;
    }

    bool enable_impl(task_id id, operating_message& error) noexcept;

    operating_message enable(task_id id) noexcept
    {
        operating_message error;
        (void)enable_impl(id, error);
        return error;
    }

    bool cancel_impl(task_id scope, operating_message& error) noexcept;

    operating_message cancel(task_id scope) noexcept
    {
        operating_message error;
        (void)cancel_impl(scope, error);
        return error;
    }

    bool clear_cancel_impl(task_id scope, operating_message& error) noexcept;

    operating_message clear_cancel(task_id scope) noexcept
    {
        operating_message error;
        (void)clear_cancel_impl(scope, error);
        return error;
    }

    bool cancelled(task_id id) const noexcept;

    // ------------------------------------------------------------------
    // 激活
    // ------------------------------------------------------------------

    bool activate_impl(task_id id, operating_message& error) noexcept;

    operating_message activate(task_id id) noexcept
    {
        operating_message error;
        (void)activate_impl(id, error);
        return error;
    }

    bool activate_impl(task_id id, activate_options options, operating_message& error) noexcept;

    operating_message activate(task_id id, activate_options options) noexcept
    {
        operating_message error;
        (void)activate_impl(id, options, error);
        return error;
    }

    bool deactivate_impl(task_id id, operating_message& error) noexcept;

    operating_message deactivate(task_id id) noexcept
    {
        operating_message error;
        (void)deactivate_impl(id, error);
        return error;
    }

    // ------------------------------------------------------------------
    // 执行入口（worker 调用）
    // ------------------------------------------------------------------

    bool take_ticket(std::uint32_t worker, ticket& out) noexcept;

    void run_ticket(ticket value, std::uint32_t worker) noexcept;

    std::size_t pump_sequential(thread::role id, std::uint32_t worker, std::size_t budget) noexcept;

    std::size_t pump_role(thread::role id, std::size_t budget) noexcept;

    std::size_t pump_embedded(std::size_t budget) noexcept;

    // ------------------------------------------------------------------
    // 帧模型
    // ------------------------------------------------------------------

    std::uint64_t begin_frame(thread::role id) noexcept;

    void end_frame(thread::role id) noexcept;

    std::uint64_t frame_of(thread::role id) const noexcept;

    std::uint64_t epoch_of(thread::role id) const noexcept;

    // ------------------------------------------------------------------
    // 外部线程接入
    // ------------------------------------------------------------------

    bool attach_thread_impl(thread::role id, const char* label,
                            operating_message& error) noexcept
    {
        role_slot* slot = role_at(id);
        if (slot == nullptr)
        {
            error.write_failure(om_err_invalid_argument.code, msg_level::warn, msg::here());
            return false;
        }
        if (!slot->external_)
        {
            error.write_failure(om_err_invalid_argument.code, msg_level::warn, msg::here());
            return false;
        }
        bool expected = false;
        if (!slot->attached_.compare_exchange_strong(expected, true, std::memory_order_acq_rel,
                                                     std::memory_order_acquire))
        {
            error.write_failure(om_err_already_exists.code, msg_level::warn, msg::here());
            return false;
        }
        slot->thread_hash_.store(static_cast<std::uint64_t>(std::hash<std::thread::id>{}(
                                     std::this_thread::get_id())),
                                 std::memory_order_release);
        if (label != nullptr)
        {
            std::size_t i = 0;
            for (; i + 1 < sizeof(slot->name_) && label[i] != '\0'; ++i)
            {
                slot->name_[i] = label[i];
            }
            slot->name_[i] = '\0';
        }
        return true;
    }

    operating_message attach_thread(thread::role id, const char* label = nullptr) noexcept
    {
        operating_message error;
        (void)attach_thread_impl(id, label, error);
        return error;
    }

    void detach_thread(thread::role id) noexcept;

    bool thread_attached(thread::role id) const noexcept;

    // ------------------------------------------------------------------
    // 排空与统计
    // ------------------------------------------------------------------

    bool busy() const noexcept;

    // 空闲停放前的谓词：该 worker 是否有可执行工作
    bool has_worker_work(std::uint32_t worker) const noexcept;

    std::size_t drain(std::size_t limit = 1000000) noexcept
    {
        std::size_t executed = 0;
        for (std::size_t round = 0; round < limit; ++round)
        {
            std::size_t progress = 0;
            for (std::uint32_t i = 0; i < role_count_; ++i)
            {
                if (roles_[i].sequencer_ != nullptr)
                {
                    progress += pump_sequential(roles_[i].id_, roles_[i].first_worker_, 64);
                }
            }
            for (std::uint32_t w = 0; w < worker_count_ && progress < 64; ++w)
            {
                ticket value{};
                while (progress < 64 && take_ticket(w, value))
                {
                    run_ticket(value, w);
                    ++progress;
                }
            }
            progress += pump_embedded(64);
            executed += progress;
            if (progress == 0)
            {
                break;
            }
        }
        return executed;
    }

    task_view view(task_id id) noexcept;

    task_state state_of(task_id id) const noexcept;

    task_node* node_at(task_id id) noexcept;

    task_metrics& metrics() noexcept;

    const task_metrics& metrics() const noexcept;

    void set_draining(bool value) noexcept;

    bool draining() const noexcept;

    // 热重载：替换下一次激活使用的任务体；旧版本保留到 manager 销毁
    bool replace_body_impl(task_id id, const task_body& body, operating_message& error) noexcept;

    operating_message replace_body(task_id id, task_body body) noexcept
    {
        operating_message error;
        (void)replace_body_impl(id, body, error);
        return error;
    }

    std::uint32_t body_version(task_id id) noexcept;

    void set_trace(trace_recorder* recorder) noexcept;

    trace_recorder* trace() const noexcept;

    void set_admission(admission_controller* controller) noexcept;

    void set_error_sink(error_sink sink, void* user) noexcept;

    void set_completion_error(om_completion_error_fn fn, void* user) noexcept;

    // 入队后唤醒空闲 worker；由 manager 注入，图不感知线程实现
    void set_wake_hook(void* self, void (*wake)(void*, std::uint32_t) noexcept) noexcept;

    void wake_worker(std::uint32_t worker) noexcept;



  private:
    // ------------------------------------------------------------------
    // 建表
    // ------------------------------------------------------------------

    void release_task_wait_slot(std::uint32_t index) noexcept;

    bool acquire_all(std::uint32_t index) noexcept;

    void release_all(std::uint32_t index) noexcept;

    void wake_resource_waiters(resource_id resource) noexcept;

    void set_wait(std::uint32_t index, wait_kind kind, std::uint32_t aux) noexcept;

    void clear_wait(std::uint32_t index) noexcept;

    void register_waiter(std::uint32_t index) noexcept;

    void suspend_bookkeeping(task_node* node, std::uint32_t index) noexcept;

    std::uint32_t worker_of(const task_node* node) const noexcept;

    bool wake_waiting_index(std::uint32_t index) noexcept;

    void wake_frame_waiters(thread::role id) noexcept;

    void release_bodies() noexcept;

    bool create_workers(const task_graph_config& config) noexcept;

    bool create_roles(const task_graph_config& config) noexcept;

    // ------------------------------------------------------------------
    // 路由
    // ------------------------------------------------------------------

    task_node* node_of(task_id id) noexcept;

    const task_node* node_of(task_id id) const noexcept;

    task_worker_slot* worker_at(std::uint32_t worker) noexcept;

    bool worker_in_role(std::uint32_t worker, thread::role id) const noexcept;

    bool valid_route(const route_word& route, bool check_workers) const noexcept;

    route_target target_of(task_node* node) noexcept;

    std::uint32_t pick_worker(const role_slot* slot, std::uint32_t task_index) noexcept;

    bool route_to(task_node* node, std::uint32_t epoch) noexcept;

    // 本 worker 收到票据后按当前路由放回本地队列
    bool stash(std::uint32_t worker, ticket value) noexcept;

    void forward(task_node* node, ticket value, std::uint32_t worker, thread::role current) noexcept;

    // ------------------------------------------------------------------
    // 执行与完成
    // ------------------------------------------------------------------

    void execute(ticket value, std::uint32_t worker, thread::role current, bool from_sequential) noexcept;

    void run_body(task_node* node, std::uint32_t worker, thread::role current,
                  std::uint32_t index) noexcept
    {
        task_context& ctx = views_[index];
        ctx = task_context{};
        ctx.id_ = task_id{index};
        ctx.role_ = current;
        ctx.worker_ = worker;
        const role_slot* slot = role_at(current);
        ctx.frame_ = slot != nullptr ? slot->frame_.load(std::memory_order_acquire) : 0;
        ctx.node_ = node;
        ctx.scope_ = task_id{parent_word{node->parent_.load(std::memory_order_acquire)}.parent()};
        ctx.deadline_ns_ = index < deadline_.size() ? deadline_[index] : 0;
        ctx.budget_ns_ = index < budget_ns_.size() ? budget_ns_[index] : 0;
        ctx.activation_ = node->activation_count_.fetch_add(1, std::memory_order_relaxed) + 1;
        ctx.graph_ = this;
        ctx.context_ = contexts_.at(index);

        const std::uint64_t start = monotonic_now_ns();
        node->heartbeat_ns_.store(start, std::memory_order_relaxed);
        std::atomic_ref<std::uint64_t>(waits_.start_ns_[index]).store(start, std::memory_order_relaxed);
        ctx.start_ns_ = start;
        if (trace_ != nullptr)
        {
            trace_->record(trace_kind::start, task_id{index}, worker, current, 0);
        }
        std::atomic_ref<std::uint64_t>(waits_.since_[index]).store(0, std::memory_order_relaxed);

        task_context* const previous_context = current_task_slot();
        current_task_slot() = &ctx;
        task_body effective{};
        effective.kind_ = node->body_kind_;
        effective.invoke_ = node->invoke_;
        effective.object_ = node->body_object_;
        if (hot_bodies_ != nullptr && index < view_capacity_)
        {
            void* raw = hot_bodies_[index].load(std::memory_order_acquire);
            if (raw != nullptr)
            {
                const body_entry* entry = static_cast<const body_entry*>(raw);
                effective = entry->body_;
            }
        }

        bool suspended = false;
        if (effective.kind_ == task_body_coroutine || effective.kind_ == task_body_coroutine_ctx)
        {
            suspended = run_coroutine(node, ctx, effective);
        }
        else if (effective.kind_ == task_body_plain_ctx)
        {
            if (effective.invoke_.plain_ctx_ != nullptr)
            {
                effective.invoke_.plain_ctx_(ctx);
            }
        }
        else if (effective.invoke_.plain_ != nullptr)
        {
            effective.invoke_.plain_(ctx, effective.object_);
        }

        current_task_slot() = previous_context;
        const std::uint64_t elapsed = monotonic_now_ns() - start;
        if (trace_ != nullptr)
        {
            trace_->record(trace_kind::end, task_id{index}, worker, current, 0, elapsed);
        }
        node->total_run_ns_.fetch_add(elapsed, std::memory_order_relaxed);
        if (suspended)
        {
            suspend_bookkeeping(node, index);
            return;
        }
        clear_wait(index);
        const bool failed =
            (node->flags_.load(std::memory_order_acquire) &
             (flag_body_failed | flag_faulted)) != 0;
        if (!failed)
        {
            finish(node, 0);
            return;
        }
        const uint32_t fail_code =
            ctx.fail_code_ != 0 ? ctx.fail_code_ : om_err_task_body_faulted.code;
        finish(node, fail_code, ctx.fail_site_);
    }

    bool run_coroutine(task_node* node, task_context& ctx, const task_body& effective) noexcept;

    // 延迟激活：登记目标帧，由该角色 begin_frame 转入正常激活
    bool arm_delay(task_id id, std::uint32_t frames) noexcept;

    void queue_pending(task_node* node) noexcept    {
        std::uint16_t current = node->pending_runs_.load(std::memory_order_acquire);
        while (current < 0xFFFFu)
        {
            if (node->pending_runs_.compare_exchange_weak(current, static_cast<std::uint16_t>(current + 1),
                                                          std::memory_order_acq_rel,
                                                          std::memory_order_acquire))
            {
                return;
            }
        }
    }

    void finish(task_node* node, uint32_t error,
                std::source_location site = std::source_location::current()) noexcept;

    // 故障收敛并通知依赖/父任务/join
    void finish_fault(task_node* node, uint32_t error,
                      std::source_location site) noexcept;

    void rearm(task_node* node, bool new_activation = false) noexcept
    {
        std::uint32_t expected = static_cast<std::uint32_t>(task_state::running);
        if (!node->state_.compare_exchange_strong(expected,
                                                  static_cast<std::uint32_t>(task_state::ready),
                                                  std::memory_order_acq_rel,
                                                  std::memory_order_acquire))
        {
            metrics_.completions_.fetch_add(1, std::memory_order_release);
            return;
        }
        const std::uint32_t epoch = node->dispatch_epoch_.fetch_add(1, std::memory_order_acq_rel) + 1;
        if (!route_to(node, epoch))
        {
            node->state_.store(static_cast<std::uint32_t>(task_state::dormant),
                               std::memory_order_release);
            return;
        }
        if (new_activation)
        {
            metrics_.activations_.fetch_add(1, std::memory_order_relaxed);
        }
    }

    void notify_dependents(std::uint32_t index) noexcept;

    void notify_join_waiter(std::uint32_t index) noexcept;

    void notify_parent(task_node* node) noexcept;

    void start_children(task_id parent_id) noexcept;

    // ------------------------------------------------------------------
    // 顺序域命令
    // ------------------------------------------------------------------

    void drain_commands(task_sequencer& sequencer) noexcept;

    void handle_command(task_sequencer& sequencer, const task_command& command) noexcept;

    // ------------------------------------------------------------------
    // 依赖
    // ------------------------------------------------------------------

    bool is_ancestor(std::uint32_t candidate, std::uint32_t node) const noexcept;

    std::uint16_t depth_of(std::uint32_t node) const noexcept;

    bool periodic_listed(std::uint32_t index) const noexcept;

    void report(msg_level level, uint32_t code, const char* text, task_id id = invalid_task,
                thread::role id_role = thread::role::general,
                std::uint32_t worker = task_worker_none) noexcept
    {
        (void)id;
        (void)id_role;
        (void)worker;
        metrics_.rejected_.fetch_add(1, std::memory_order_relaxed);
        if (sink_ == nullptr)
        {
            return;
        }
        operating_message error;
        error.set_text_mode(om_text_mode::plain);
        error.write_failure_text(code, level, msg::here(),
                                 text != nullptr ? std::string_view{text} : std::string_view{});
        sink_(error, sink_user_);
    }

    task_graph_config config_{};
    task_table table_{};
    role_slot* roles_{nullptr};
    task_worker_slot* workers_{nullptr};
    mpmc_ring<ticket> inject_{};
    dense<std::uint32_t> dep_head_{};
    dense<dep_edge> edges_{};
    dense<std::uint64_t> deadline_{};
    dense<std::uint64_t> budget_ns_{};
    dense<task_body_destroy> body_destroy_{};
    dense<std::uint64_t> delay_frame_{};
    dense<std::uint32_t> delayed_{};
    std::atomic_flag delay_lock_{};
    context_store contexts_{};
    resource_table resources_{};
    dense<std::uint32_t> body_version_count_{};
    std::size_t body_version_capacity_{8};
    task_wait_tables waits_{};

    // 并发声明保护: declare 属构建期冷路径, 自旋锁成本可忽略
    std::atomic_flag declare_lock_{};
    task_access_tables access_{};
    std::atomic<std::uint64_t> default_deadline_ns_{0};
    task_context* views_{nullptr};
    std::uint32_t view_capacity_{0};
    struct body_entry
    {
        task_body body_{};
        std::uint32_t version_{0};
    };

    trace_recorder* trace_{nullptr};
    admission_controller* admission_{nullptr};
    std::atomic<void*>* hot_bodies_{nullptr};
    dense<body_entry*> body_versions_{};
    std::uint32_t body_version_counter_{0};
    void* submit_self_{nullptr};
    bool (*submit_job_)(void*, job*) noexcept{nullptr};
    dense<std::uint32_t> periodic_{};
    dense<std::uint8_t> periodic_flag_{};
    dense<std::uint8_t> worker_role_{};
    task_metrics metrics_{};
    error_sink sink_{nullptr};
    void* sink_user_{nullptr};
    om_completion_error_fn completion_fn_{nullptr};
    void* completion_user_{nullptr};
    std::atomic<std::uint64_t> route_cursor_{0};
    std::atomic<bool> draining_{false};
    void* wake_self_{nullptr};
    void (*wake_fn_)(void*, std::uint32_t) noexcept{nullptr};
    std::uint32_t worker_count_{0};
    std::uint32_t role_count_{0};
    bool created_{false};
};
} // namespace thread

#include "thread/task/detail/task_graph_runtime_impl.hpp"
#include "thread/task/detail/task_graph_define_impl.hpp"

