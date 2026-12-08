#pragma once
#include "dense.hpp"
#include "force_inline.hpp"
#include <cstdint>

template <typename T = size_t>
class id_allocation
{
private:
    T next_id_{0};
    dense<T> recycled_ids_;
    dense<uint8_t> recycled_mark_;   // recycled_mark_[id]==1: id 当前在回收栈中 (O(1) 查重)
public:
    id_allocation() noexcept
    {
        recycled_ids_.increase_capacity(256);
    }

    id_allocation(id_allocation&&) noexcept = default;
    id_allocation& operator=(id_allocation&&) noexcept = default;

    id_allocation(id_allocation const&) = delete;
    id_allocation& operator=(id_allocation const&) = delete;

    [[nodiscard]] LCF_FORCE_INLINE
    T get_id() noexcept
    {
        if (!recycled_ids_.empty()) [[likely]]
        {
            T id = recycled_ids_.back();
            recycled_ids_.pop_back();
            recycled_mark_[id] = 0;
            return id;
        }
        T id = next_id_++ + T{1};
        if (static_cast<size_t>(id) >= recycled_mark_.size()) [[unlikely]]
        {
            size_t new_size = recycled_mark_.size() + recycled_mark_.size() / 2 + 16;
            if (new_size < static_cast<size_t>(id) + 1)
            {
                new_size = static_cast<size_t>(id) + 1;
            }
            recycled_mark_.resize_fill(new_size, uint8_t{0});
        }
        return id;
    }

    LCF_FORCE_INLINE
    void free_id(T id) noexcept
    {
        // id 0 永不发; 未发放的 id 不回收; 重复回收会让同一 id 被发两次
        // 已发放 id 区间为 [1, next_id_], 故上界用 > 而非 >=
        if (id == T{0} || id > next_id_) return;
        // O(1) 查重: 标记位判定 id 是否已在回收栈, 避免线性扫描在批量回收时退化 O(n²)
        if (recycled_mark_[id]) return;
        recycled_mark_[id] = 1;
        recycled_ids_.emplace_back(id);
    }

    void clear() noexcept
    {
        next_id_ = 0;
        recycled_ids_.clear();
        recycled_mark_.clear();
    }

    [[nodiscard]] LCF_FORCE_INLINE
    T total_number_of_ids() const noexcept
    {
        return static_cast<T>(recycled_ids_.size());
    }

    [[nodiscard]] LCF_FORCE_INLINE
    T maximum_id() const noexcept
    {
        return next_id_;
    }
};
