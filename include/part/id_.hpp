#pragma once
#include "dense.hpp"
#include "force_inline.hpp"

template <typename T = size_t>
class id_allocation
{
private:
    T next_id_{0};
    dense<T> recycled_ids_;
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
            return id;
        }
        return next_id_++ + T{1};
    }

    LCF_FORCE_INLINE
    void free_id(T id) noexcept
    {
        // id 0 永不发; 未发放的 id 不回收; 重复回收会让同一 id 被发两次
        // 已发放 id 区间为 [1, next_id_], 故上界用 > 而非 >=
        if (id == T{0} || id > next_id_) return;
        // 回收栈长度上界 = 存活 id 数, 线性查重 O(n) 可接受
        for (size_t i = 0; i < recycled_ids_.size(); ++i)
        {
            if (recycled_ids_[i] == id) return;
        }
        recycled_ids_.emplace_back(id);
    }

    void clear() noexcept
    {
        next_id_ = 0;
        recycled_ids_.clear();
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
