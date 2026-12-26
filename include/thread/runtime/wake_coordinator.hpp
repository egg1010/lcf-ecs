#pragma once
// 唤醒协调器：每张顺序表独立的 CV 与唤醒序号，只定向叫醒睡眠在该表上的执行流。

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <new>

#include "../../part/dense.hpp"
#include "../base/thread_types.hpp"

namespace thread
{
namespace detail
{
struct table_wake_slot
{
    std::mutex cv_mutex;
    std::condition_variable cv;
    std::atomic<std::uint64_t> wake_seq{0};
    std::atomic<int> sleepers{0};
};

class wake_coordinator
{
public:
    wake_coordinator() noexcept = default;
    wake_coordinator(const wake_coordinator&) = delete;
    wake_coordinator& operator=(const wake_coordinator&) = delete;

    ~wake_coordinator()
    {
        for (std::size_t i = 0; i < slots_.size(); ++i)
        {
            if (slots_[i] != nullptr)
            {
                slots_[i]->~table_wake_slot();
                ::operator delete(slots_[i]);
            }
        }
    }

    // 在根锁下为顺序表预建唤醒槽（必须先成功再使用表）
    bool ensure_slot(std::uint32_t table_index) noexcept
    {
        if (table_index == 0)
        {
            return false;
        }
        if (table_index < slots_.size() && slots_[table_index] != nullptr)
        {
            return true;
        }
        while (slots_.size() <= table_index)
        {
            slots_.emplace_back(nullptr);
        }
        void* mem = ::operator new(sizeof(table_wake_slot), std::nothrow);
        if (mem == nullptr)
        {
            return false;
        }
        slots_[table_index] = new (mem) table_wake_slot();
        return true;
    }

    void wake_table(std::uint32_t table_index) noexcept
    {
        table_wake_slot* slot = slot_at(table_index);
        if (slot != nullptr)
        {
            slot->wake_seq.fetch_add(1, std::memory_order_release);
            if (slot->sleepers.load(std::memory_order_acquire) != 0)
            {
                std::lock_guard<std::mutex> guard(slot->cv_mutex);
                slot->cv.notify_all();
            }
        }
        // 同时递增全局序号，唤醒跨多表订阅执行流的整表 idle 查询
        global_seq_.fetch_add(1, std::memory_order_release);
        if (global_sleepers_.load(std::memory_order_acquire) != 0)
        {
            std::lock_guard<std::mutex> guard(global_cv_mutex_);
            global_cv_.notify_all();
        }
    }

    void wake_all_tables() noexcept
    {
        global_seq_.fetch_add(1, std::memory_order_release);
        for (std::size_t i = 1; i < slots_.size(); ++i)
        {
            table_wake_slot* slot = slots_[i];
            if (slot != nullptr)
            {
                slot->wake_seq.fetch_add(1, std::memory_order_release);
                if (slot->sleepers.load(std::memory_order_acquire) != 0)
                {
                    std::lock_guard<std::mutex> guard(slot->cv_mutex);
                    slot->cv.notify_all();
                }
            }
        }
        if (global_sleepers_.load(std::memory_order_acquire) != 0)
        {
            std::lock_guard<std::mutex> guard(global_cv_mutex_);
            global_cv_.notify_all();
        }
    }

    [[nodiscard]] std::uint64_t wake_seq(std::uint32_t table_index) const noexcept
    {
        const table_wake_slot* slot = slot_at(table_index);
        return slot != nullptr ? slot->wake_seq.load(std::memory_order_acquire) : 0;
    }

    // 在不丢唤醒的前提下睡眠等待：调用方持有 root_lock（unique_lock<recursive_mutex>），
    // 返回时重新持有 root_lock。max_wait_ns 为建议睡眠时长，内部上限封顶避免漏醒长睡。
    template <typename RootLock>
    void wait_on_table(RootLock& root_lock, std::uint32_t table_index, std::uint64_t max_wait_ns) noexcept
    {
        table_wake_slot* slot = slot_at(table_index);
        const std::uint64_t capped_ns = max_wait_ns == 0 || max_wait_ns > 2000000ull ? 2000000ull : max_wait_ns;
        if (slot == nullptr)
        {
            std::unique_lock<std::mutex> guard(global_cv_mutex_);
            const std::uint64_t seq = global_seq_.load(std::memory_order_acquire);
            global_sleepers_.fetch_add(1, std::memory_order_relaxed);
            root_lock.unlock();
            global_cv_.wait_for(guard, std::chrono::nanoseconds(static_cast<std::int64_t>(capped_ns)));
            root_lock.lock();
            global_sleepers_.fetch_sub(1, std::memory_order_relaxed);
            (void)seq;
            return;
        }
        const std::uint64_t seq_before = slot->wake_seq.load(std::memory_order_acquire);
        std::unique_lock<std::mutex> guard(slot->cv_mutex);
        slot->sleepers.fetch_add(1, std::memory_order_relaxed);
        root_lock.unlock();
        if (slot->wake_seq.load(std::memory_order_acquire) == seq_before)
        {
            slot->cv.wait_for(guard, std::chrono::nanoseconds(static_cast<std::int64_t>(capped_ns)));
        }
        guard.unlock();
        root_lock.lock();
        slot->sleepers.fetch_sub(1, std::memory_order_relaxed);
    }

    // 多表订阅流使用的全局 CV 等待；返回时重新持有 root_lock
    template <typename RootLock>
    void wait_global(RootLock& root_lock, std::uint64_t max_wait_ns) noexcept
    {
        const std::uint64_t capped_ns = max_wait_ns == 0 || max_wait_ns > 2000000ull ? 2000000ull : max_wait_ns;
        std::unique_lock<std::mutex> guard(global_cv_mutex_);
        const std::uint64_t seq_before = global_seq_.load(std::memory_order_acquire);
        global_sleepers_.fetch_add(1, std::memory_order_relaxed);
        root_lock.unlock();
        if (global_seq_.load(std::memory_order_acquire) == seq_before)
        {
            global_cv_.wait_for(guard, std::chrono::nanoseconds(static_cast<std::int64_t>(capped_ns)));
        }
        guard.unlock();
        root_lock.lock();
        global_sleepers_.fetch_sub(1, std::memory_order_relaxed);
    }

private:
    [[nodiscard]] table_wake_slot* slot_at(std::uint32_t table_index) const noexcept
    {
        return table_index < slots_.size() ? slots_[table_index] : nullptr;
    }

private:
    dense<table_wake_slot*> slots_;
    std::mutex global_cv_mutex_;
    std::condition_variable global_cv_;
    std::atomic<std::uint64_t> global_seq_{0};
    std::atomic<int> global_sleepers_{0};
};
} // namespace detail
} // namespace thread
