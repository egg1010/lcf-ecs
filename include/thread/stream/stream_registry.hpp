#pragma once
// 执行流注册表：管理顺序执行流（工作线程）的生命周期、订阅顺序表集合与软/硬删除。

#include <atomic>
#include <new>
#include <thread>

#include "../../part/dense.hpp"
#include "../base/basic_thread.hpp"
#include "../base/thread_types.hpp"
#include "../core/stable_slot_pool.hpp"

namespace thread
{
namespace detail
{
struct core;

struct stream_sub
{
    std::uint32_t table_index = 0;
};

struct stream_record
{
    std::uint32_t self_index = 0;
    std::uint32_t generation = 1;
    bool allocated = false;
    bool soft_removed = false;
    bool hard_pending = false;

    char name[64]{};
    thread_hooks hooks{};
    tag_capability capabilities = tag_capability::all;

    std::thread worker;
    std::atomic<bool> stop_requested{false};
    bool worker_joined = false;
    std::uint32_t primary_table = 0;
    std::size_t sub_cursor = 0;
    std::atomic<bool> exited{false};

    dense<stream_sub> subs;
    
    ~stream_record()
    {
        if (worker.joinable())
        {
            worker.detach();
        }
    }

    void reset_fields() noexcept
    {
        self_index = 0;
        allocated = false;
        soft_removed = false;
        hard_pending = false;
        name[0] = '\0';
        hooks = thread_hooks{};
        capabilities = tag_capability::all;
        stop_requested.store(false, std::memory_order_relaxed);
        worker_joined = false;
        primary_table = 0;
        sub_cursor = 0;
        exited.store(false, std::memory_order_relaxed);
        subs.clear();
        if (worker.joinable())
        {
            worker.detach();
        }
        sub_cursor = 0;
        exited.store(false, std::memory_order_relaxed);
    }
};

class stream_registry
{
public:
    stream_registry() = default;
    stream_registry(const stream_registry&) = delete;
    stream_registry& operator=(const stream_registry&) = delete;

    stream_record* resolve(stream_handle h) noexcept
    {
        if (!h.valid())
        {
            return nullptr;
        }
        return pool_.resolve(h.index, h.generation);
    }

    stream_record* raw_record(std::uint32_t idx) noexcept { return pool_.raw(idx); }

    stream_handle handle_of(std::uint32_t idx) const noexcept
    {
        if (idx == 0 || idx > pool_.capacity_slots())
        {
            return stream_handle{};
        }
        if (pool_.raw(idx) == nullptr)
        {
            return stream_handle{};
        }
        return stream_handle{idx, pool_.generation_of(idx)};
    }

    stream_record* alloc_stream(std::uint32_t& out_index) noexcept
    {
        std::uint32_t gen = 0;
        stream_record* sr = pool_.acquire(out_index, gen);
        if (sr == nullptr)
        {
            return nullptr;
        }
        sr->self_index = out_index;
        sr->generation = pool_.generation_of(out_index);
        sr->allocated = true;
        return sr;
    }

    void free_stream_slot(std::uint32_t idx) noexcept { pool_.push_free(idx); }

    void bump_generation(std::uint32_t idx) noexcept { pool_.bump_generation(idx); }

    bool subscribes(const stream_record& sr, std::uint32_t table_index) const noexcept
    {
        for (std::size_t i = 0; i < sr.subs.size(); ++i)
        {
            if (sr.subs[i].table_index == table_index)
            {
                return true;
            }
        }
        return false;
    }

    bool add_sub(stream_record& sr, std::uint32_t table_index) noexcept
    {
        if (subscribes(sr, table_index))
        {
            return true;
        }
        if (sr.subs.size() == sr.subs.capacity())
        {
            sr.subs.increase_capacity(sr.subs.capacity() == 0 ? 8 : sr.subs.capacity() * 2);
        }
        sr.subs.emplace_back(stream_sub{table_index});
        return true;
    }

    void remove_sub(stream_record& sr, std::uint32_t table_index) noexcept
    {
        for (std::size_t i = sr.subs.size(); i > 0; --i)
        {
            if (sr.subs[i - 1].table_index == table_index)
            {
                sr.subs[i - 1] = sr.subs[sr.subs.size() - 1];
                sr.subs.pop_back();
            }
        }
    }

    std::size_t capacity_count() const noexcept { return pool_.capacity_slots(); }

    stream_record* slot_by_position(std::size_t pos) noexcept
    {
        return pos < pool_.capacity_slots() ? pool_.raw(static_cast<std::uint32_t>(pos + 1)) : nullptr;
    }

private:
    stable_slot_pool<stream_record> pool_;
};
} // namespace detail
} // namespace thread
