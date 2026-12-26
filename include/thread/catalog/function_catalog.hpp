#pragma once
// 函数槽目录：函数 ID = 槽位下标；槽位地址与位置永不移动，新值覆盖软删除槽或硬删除时递增 generation。

#include "../base/thread_types.hpp"
#include "../base/error_codes.hpp"
#include "../core/stable_slot_pool.hpp"
#include "../task/task_slot.hpp"

#include <new>
#include <tuple>
#include <type_traits>

namespace thread
{
namespace detail
{
template <typename T>
inline constexpr bool is_thread_task_v = false;
#if LCF_THREAD_COROUTINE
template <>
inline constexpr bool is_thread_task_v<::thread::task> = true;
#endif

struct function_slot
{
    std::uint32_t self_index = 0;
    bool allocated = false;
    bool soft_removed = false;
    bool hard_pending = false;
    std::uint32_t in_use_refs = 0;
    std::uint32_t ref_tasks = 0;
    void* identity_key = nullptr;
    void (*invoke)(void* args, std::uint64_t begin, std::uint64_t end, void* ctx) noexcept = nullptr;
    bool is_range = false;
    bool is_coroutine = false;

    void reset_fields() noexcept
    {
        self_index = 0;
        allocated = false;
        soft_removed = false;
        hard_pending = false;
        in_use_refs = 0;
        ref_tasks = 0;
        identity_key = nullptr;
        invoke = nullptr;
        is_range = false;
        is_coroutine = false;
    }
};

struct function_identity_entry
{
    void* key = nullptr;
    std::uint32_t slot_index = 0;
};

template <typename Fn>
struct func_sig;

template <typename R, typename... As>
struct func_sig<R(As...)>
{
    using result_t = R;
    using tuple_t = std::tuple<As...>;
    static constexpr bool is_range = sizeof...(As) == 2 &&
                                     std::is_same_v<std::tuple<As...>, std::tuple<std::uint64_t, std::uint64_t>>;
    static constexpr bool is_coro = is_thread_task_v<std::remove_cvref_t<R>>;
};
template <typename R, typename... As>
struct func_sig<R (*)(As...)> : func_sig<R(As...)> {};
template <typename R, typename... As>
struct func_sig<R (*)(As...) noexcept> : func_sig<R(As...)> {};

inline void dynamic_range_marker(std::uint64_t, std::uint64_t) noexcept {}

template <auto func>
struct func_tramp
{
    using sig = func_sig<decltype(func)>;

    // 静态无捕获转发，避免捕获默认引用捕获非类型模板参数 func（规避 MSVC NTTP 捕获触发 C2102）
    template <typename... Args>
    static void invoke_one(void* ctx_ptr, Args&&... xs) noexcept
    {
        call_context* ctx = static_cast<call_context*>(ctx_ptr);
        using R = std::invoke_result_t<decltype(func), Args...>;
        if constexpr (is_thread_task_v<std::remove_cvref_t<R>>)
        {
#if LCF_THREAD_COROUTINE
            ::thread::task t = func(std::forward<Args>(xs)...);
            if (ctx != nullptr)
            {
                ctx->coro_handle = t.release();
                ctx->is_coroutine = static_cast<bool>(ctx->coro_handle);
            }
#else
            (void)ctx;
#endif
        }
        else if constexpr (std::is_same_v<R, void>)
        {
            func(std::forward<Args>(xs)...);
        }
        else if constexpr (std::is_same_v<std::remove_cvref_t<R>, bool>)
        {
            const bool r = func(std::forward<Args>(xs)...);
            if (ctx != nullptr)
            {
                ctx->bool_result = r;
                ctx->has_bool_result = true;
            }
        }
        else
        {
            (void)func(std::forward<Args>(xs)...);
        }
    }

    static void run(void* args_ptr, std::uint64_t b, std::uint64_t e, void* ctx_ptr) noexcept
    {
        call_context* ctx = static_cast<call_context*>(ctx_ptr);
        if constexpr (sig::is_range)
        {
            if (ctx != nullptr && ctx->dynamic_range != nullptr)
            {
                ctx->dynamic_range(b, e);
            }
            else
            {
                invoke_one(ctx_ptr, b, e);
            }
        }
        else
        {
            using tuple_t = typename sig::tuple_t;
            if (args_ptr != nullptr)
            {
                auto* blk = static_cast<bound_arg_block<tuple_t>*>(args_ptr);
                std::apply([ctx_ptr](const auto&... items) { invoke_one(ctx_ptr, items...); }, blk->values);
            }
            else if constexpr (std::tuple_size_v<tuple_t> == 0)
            {
                invoke_one(ctx_ptr);
            }
        }
    }
};

class function_catalog
{
public:
    function_catalog() noexcept
    {
        active_keys_.increase_capacity(64);
    }

    template <auto func>
    static void* identity_key_of() noexcept
    {
        static char tag = 0;
        return &tag;
    }

    template <auto func>
    function_handle register_function() noexcept
    {
        void* const key = identity_key_of<func>();
        const std::uint32_t found_idx = find_active_by_key(key);
        if (found_idx != 0)
        {
            return function_handle{found_idx, pool_.generation_of(found_idx)};
        }
        std::uint32_t idx = 0;
        std::uint32_t gen = 0;
        function_slot* slot = pool_.acquire(idx, gen);
        if (slot == nullptr)
        {
            return function_handle{};
        }
        init_slot(slot, idx, key, &func_tramp<func>::run, func_sig<decltype(func)>::is_range, func_sig<decltype(func)>::is_coro);
        bind_active_key(key, idx);
        return function_handle{idx, pool_.generation_of(idx)};
    }

    template <auto func>
    function_handle overwrite_soft(function_handle soft_fn) noexcept
    {
        function_slot* slot = resolve(soft_fn);
        if (slot == nullptr || !slot->soft_removed || slot->hard_pending || slot->in_use_refs != 0)
        {
            return function_handle{};
        }
        void* const key = identity_key_of<func>();
        const std::uint32_t other = find_active_by_key(key);
        if (other != 0 && other != soft_fn.index)
        {
            return function_handle{};
        }
        (void)pool_.claim_soft_specific(soft_fn.index, soft_fn.generation);
        unbind_active_key(soft_fn.index);
        init_slot(slot, soft_fn.index, key, &func_tramp<func>::run, func_sig<decltype(func)>::is_range, func_sig<decltype(func)>::is_coro);
        bind_active_key(key, soft_fn.index);
        pool_.bump_generation(soft_fn.index);
        return function_handle{soft_fn.index, pool_.generation_of(soft_fn.index)};
    }

    function_slot* resolve(function_handle h) noexcept
    {
        if (!h.valid())
        {
            return nullptr;
        }
        return pool_.resolve(h.index, h.generation);
    }

    const function_slot* resolve(function_handle h) const noexcept
    {
        if (!h.valid())
        {
            return nullptr;
        }
        return pool_.resolve(h.index, h.generation);
    }

    function_slot* resolve_active(function_handle h) noexcept
    {
        function_slot* slot = resolve(h);
        if (slot == nullptr || slot->soft_removed || slot->hard_pending)
        {
            return nullptr;
        }
        return slot;
    }

    function_slot* slot_by_index(std::uint32_t idx) noexcept
    {
        return pool_.raw(idx);
    }

    function_handle handle_of_index(std::uint32_t idx) const noexcept
    {
        if (idx == 0 || idx > pool_.capacity_slots())
        {
            return function_handle{};
        }
        return function_handle{idx, pool_.generation_of(idx)};
    }

    const function_slot* resolve_active(function_handle h) const noexcept
    {
        const function_slot* s = pool_.raw(h.index);
        if (s == nullptr || pool_.generation_of(h.index) != h.generation) return nullptr;
        return s->soft_removed ? nullptr : s;
    }
    bool active(function_handle h) const noexcept { return resolve_active(h) != nullptr; }

    operating_message restore_soft(function_handle soft_fn) noexcept
    {
        function_slot* slot = resolve(soft_fn);
        if (slot == nullptr || !slot->soft_removed || slot->hard_pending)
        {
            return err_message(om_err_not_found);
        }
        if (slot->identity_key != nullptr && find_active_by_key(slot->identity_key) != 0)
        {
            return err_message(om_err_already_exists);
        }
        // 若该槽曾被压入软删除覆盖池则摘标；遗留栈项由 acquire 惰性跳过，不影响原地复活
        (void)pool_.claim_soft_specific(soft_fn.index, soft_fn.generation);
        slot->soft_removed = false;
        if (slot->identity_key != nullptr)
        {
            bind_active_key(slot->identity_key, soft_fn.index);
        }
        return ok_message();
    }

    operating_message soft_remove(function_handle h) noexcept
    {
        function_slot* slot = resolve(h);
        if (slot == nullptr || slot->hard_pending)
        {
            return err_message(om_err_not_found);
        }
        if (slot->soft_removed)
        {
            return ok_message();
        }
        slot->soft_removed = true;
        unbind_active_key(h.index);
        if (slot->in_use_refs == 0)
        {
            pool_.push_soft_overwrite(h.index);
        }
        return ok_message();
    }

    operating_message hard_remove(function_handle h, bool cascade_refs = false) noexcept
    {
        function_slot* slot = resolve(h);
        if (slot == nullptr || slot->hard_pending)
        {
            return err_message(om_err_not_found);
        }
        if (slot->ref_tasks != 0 && !cascade_refs)
        {
            return err_message(om_err_busy);
        }
        unbind_active_key(h.index);
        slot->soft_removed = true;
        slot->hard_pending = true;
        slot->identity_key = nullptr;
        pool_.bump_generation(h.index);
        if (slot->in_use_refs == 0 && slot->ref_tasks == 0)
        {
            pool_.push_free(h.index);
        }
        return ok_message();
    }

    void add_task_ref(std::uint32_t func_index) noexcept
    {
        function_slot* slot = pool_.raw(func_index);
        if (slot != nullptr)
        {
            ++slot->ref_tasks;
        }
    }

    void release_task_ref(std::uint32_t func_index) noexcept
    {
        function_slot* slot = pool_.raw(func_index);
        if (slot != nullptr && slot->ref_tasks != 0)
        {
            --slot->ref_tasks;
            if (slot->hard_pending && slot->in_use_refs == 0 && slot->ref_tasks == 0)
            {
                pool_.push_free(func_index);
            }
        }
    }

    void enter_call(std::uint32_t func_index) noexcept
    {
        function_slot* slot = pool_.raw(func_index);
        if (slot != nullptr)
        {
            ++slot->in_use_refs;
        }
    }

    void leave_call(std::uint32_t func_index) noexcept
    {
        function_slot* slot = pool_.raw(func_index);
        if (slot == nullptr || slot->in_use_refs == 0)
        {
            return;
        }
        --slot->in_use_refs;
        if (slot->in_use_refs == 0)
        {
            if (slot->hard_pending && slot->ref_tasks == 0)
            {
                pool_.push_free(func_index);
            }
            else if (slot->soft_removed)
            {
                pool_.push_soft_overwrite(func_index);
            }
        }
    }

    std::size_t live_count() const noexcept
    {
        std::size_t n = 0;
        for (std::size_t i = 1; i <= pool_.capacity_slots(); ++i)
        {
            const function_slot* s = pool_.raw(static_cast<std::uint32_t>(i));
            if (s != nullptr && !s->soft_removed && !s->hard_pending)
            {
                ++n;
            }
        }
        return n;
    }

    std::size_t capacity_count() const noexcept
    {
        return pool_.capacity_slots();
    }

private:
    static void init_slot(function_slot* slot, std::uint32_t idx, void* key,
                          void (*invoke_fn)(void*, std::uint64_t, std::uint64_t, void*) noexcept,
                          bool is_range, bool is_coro) noexcept
    {
        slot->reset_fields();
        slot->self_index = idx;
        slot->allocated = true;
        slot->identity_key = key;
        slot->invoke = invoke_fn;
        slot->is_range = is_range;
        slot->is_coroutine = is_coro;
    }

    [[nodiscard]] std::uint32_t find_active_by_key(void* key) const noexcept
    {
        for (std::size_t i = 0; i < active_keys_.size(); ++i)
        {
            if (active_keys_[i].key == key)
            {
                const std::uint32_t idx = active_keys_[i].slot_index;
                const function_slot* s = pool_.raw(idx);
                if (s != nullptr && !s->soft_removed && !s->hard_pending)
                {
                    return idx;
                }
            }
        }
        return 0;
    }

    void bind_active_key(void* key, std::uint32_t idx) noexcept
    {
        function_identity_entry e{};
        e.key = key;
        e.slot_index = idx;
        active_keys_.emplace_back(e);
    }

    void unbind_active_key(std::uint32_t idx) noexcept
    {
        for (std::size_t i = active_keys_.size(); i > 0; --i)
        {
            if (active_keys_[i - 1].slot_index == idx)
            {
                active_keys_[i - 1] = active_keys_[active_keys_.size() - 1];
                active_keys_.pop_back();
                return;
            }
        }
    }

private:
    stable_slot_pool<function_slot> pool_;
    dense<function_identity_entry> active_keys_;
};
} // namespace detail
} // namespace thread
