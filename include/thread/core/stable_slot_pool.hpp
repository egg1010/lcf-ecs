#pragma once
// 稳定槽位池：下标即槽位位置，槽位地址永不移动；支持通用空闲复用与软删除覆盖复用栈。

#include <cstdint>
#include <new>

#include "../../part/dense.hpp"

namespace thread
{
namespace detail
{
struct slot_stack_item
{
    std::uint32_t index = 0;
    std::uint32_t generation = 0;
};

template <typename T>
class stable_slot_pool
{
public:
    struct slot_meta
    {
        T* ptr = nullptr;
        std::uint32_t generation = 0;
        bool in_free_pool = false;
        bool in_soft_pool = false;
    };

    stable_slot_pool() noexcept
    {
        slot_meta sentinel{};
        metas_.emplace_back(sentinel); // 下标 0 永久作为无效哨兵
    }
    stable_slot_pool(const stable_slot_pool&) = delete;
    stable_slot_pool& operator=(const stable_slot_pool&) = delete;

    ~stable_slot_pool()
    {
        for (std::size_t i = 1; i < metas_.size(); ++i)
        {
            if (metas_[i].ptr != nullptr)
            {
                metas_[i].ptr->~T();
                ::operator delete(metas_[i].ptr);
                metas_[i].ptr = nullptr;
            }
        }
    }

    T* resolve(std::uint32_t index, std::uint32_t generation) noexcept
    {
        if (index == 0 || index >= metas_.size())
        {
            return nullptr;
        }
        slot_meta& m = metas_[index];
        if (m.generation != generation || m.in_free_pool)
        {
            return nullptr;
        }
        return m.ptr;
    }

    const T* resolve(std::uint32_t index, std::uint32_t generation) const noexcept
    {
        if (index == 0 || index >= metas_.size())
        {
            return nullptr;
        }
        const slot_meta& m = metas_[index];
        if (m.generation != generation || m.in_free_pool)
        {
            return nullptr;
        }
        return m.ptr;
    }

    T* raw(std::uint32_t index) noexcept
    {
        return (index == 0 || index >= metas_.size()) ? nullptr : metas_[index].ptr;
    }

    const T* raw(std::uint32_t index) const noexcept
    {
        return (index == 0 || index >= metas_.size()) ? nullptr : metas_[index].ptr;
    }

    std::uint32_t generation_of(std::uint32_t index) const noexcept
    {
        return index < metas_.size() ? metas_[index].generation : 0;
    }

    std::size_t in_use_count() const noexcept
    {
        std::size_t n = 0;
        for (std::size_t i = 1; i < metas_.size(); ++i)
        {
            if (metas_[i].ptr != nullptr && !metas_[i].in_free_pool && !metas_[i].in_soft_pool)
            {
                ++n;
            }
        }
        return n;
    }

    void bump_generation(std::uint32_t index) noexcept
    {
        if (index != 0 && index < metas_.size())
        {
            ++metas_[index].generation;
            if (metas_[index].generation == 0)
            {
                metas_[index].generation = 1;
            }
        }
    }

    void push_soft_overwrite(std::uint32_t index) noexcept
    {
        if (index == 0 || index >= metas_.size())
        {
            return;
        }
        slot_meta& m = metas_[index];
        if (m.in_free_pool || m.in_soft_pool)
        {
            return;
        }
        m.in_soft_pool = true;
        soft_pool_.emplace_back(slot_stack_item{index, m.generation});
    }

    void push_free(std::uint32_t index) noexcept
    {
        if (index == 0 || index >= metas_.size())
        {
            return;
        }
        slot_meta& m = metas_[index];
        m.in_soft_pool = false;
        if (m.in_free_pool)
        {
            return;
        }
        m.in_free_pool = true;
        m.ptr->reset_fields();
        free_pool_.emplace_back(slot_stack_item{index, m.generation});
    }

    // 原地复活软删除槽：把槽从覆盖池中认领出来（清除 in_soft_pool，acquire 的惰性检查自动跳过遗留栈项）。
    bool claim_soft_specific(std::uint32_t index, std::uint32_t generation) noexcept
    {
        if (index == 0 || index >= metas_.size())
        {
            return false;
        }
        slot_meta& m = metas_[index];
        if (!m.in_soft_pool || m.in_free_pool || m.generation != generation || m.ptr == nullptr)
        {
            return false;
        }
        m.in_soft_pool = false;
        return true;
    }

    T* acquire(std::uint32_t& out_index, std::uint32_t& out_generation) noexcept
    {
        while (!soft_pool_.empty())
        {
            slot_stack_item top = soft_pool_.back();
            soft_pool_.pop_back();
            if (top.index == 0 || top.index >= metas_.size())
            {
                continue;
            }
            slot_meta& m = metas_[top.index];
            if (!m.in_soft_pool || m.in_free_pool || m.generation != top.generation || m.ptr == nullptr)
            {
                continue;
            }
            m.in_soft_pool = false;
            return prepare_slot(m, top.index, out_index, out_generation);
        }
        while (!free_pool_.empty())
        {
            slot_stack_item top = free_pool_.back();
            free_pool_.pop_back();
            if (top.index == 0 || top.index >= metas_.size())
            {
                continue;
            }
            slot_meta& m = metas_[top.index];
            if (!m.in_free_pool)
            {
                continue;
            }
            m.in_free_pool = false;
            return prepare_slot(m, top.index, out_index, out_generation);
        }
        return allocate_fresh(out_index, out_generation);
    }

    std::size_t capacity_slots() const noexcept { return metas_.size() == 0 ? 0 : metas_.size() - 1; }

    std::size_t live_slots() const noexcept
    {
        std::size_t n = 0;
        for (std::size_t i = 1; i < metas_.size(); ++i)
        {
            if (metas_[i].ptr != nullptr && !metas_[i].in_free_pool)
            {
                ++n;
            }
        }
        return n;
    }

private:
    T* prepare_slot(slot_meta& m, std::uint32_t idx, std::uint32_t& out_index, std::uint32_t& out_generation) noexcept
    {
        ++m.generation;
        if (m.generation == 0)
        {
            m.generation = 1;
        }
        m.ptr->reset_fields();
        out_index = idx;
        out_generation = m.generation;
        return m.ptr;
    }

    T* allocate_fresh(std::uint32_t& out_index, std::uint32_t& out_generation) noexcept
    {
        if (metas_.size() >= static_cast<std::size_t>(0xFFFFFFF0u))
        {
            return nullptr;
        }
        T* obj = static_cast<T*>(::operator new(sizeof(T), std::nothrow));
        if (obj == nullptr)
        {
            return nullptr;
        }
        new (obj) T();
        obj->reset_fields();
        slot_meta m{};
        m.ptr = obj;
        m.generation = 1;
        metas_.emplace_back(m);
        out_index = static_cast<std::uint32_t>(metas_.size() - 1);
        out_generation = 1;
        return obj;
    }

private:
    dense<slot_meta> metas_;
    dense<slot_stack_item> free_pool_;
    dense<slot_stack_item> soft_pool_;
};
} // namespace detail
} // namespace thread
