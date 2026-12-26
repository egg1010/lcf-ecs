#pragma once

#include <cstddef>
#include <cstdint>
#include <climits>
#include <type_traits>
#include <utility>

#include "dense.hpp"
#include "force_inline.hpp"

// id_table - 以整型 id 为键的稠密条目表（单线程）
// 条目连续存储, 额外维护 id → 下标 与 下标 → id 两张索引

template <typename T>
class id_table
{
public:
    id_table() noexcept = default;

    id_table(const id_table&) = delete;
    id_table& operator=(const id_table&) = delete;

    // 按 id 插入或更新；返回是否新建
    // id 超出 set_max_id 设定的上界时返回 false, 索引不增长 (避免稀疏大 id 内存膨胀)
    template <typename U> bool ensure(int id, U&& value) noexcept
    {
        if (id < 0)
        {
            return false;
        }
        if (!grow_index(id)) [[unlikely]]
        {
            return false;
        }
        const int32_t existing = index_[static_cast<size_t>(id)];
        if (existing >= 0)
        {
            values_[static_cast<size_t>(existing)] = T(std::forward<U>(value));
            return false;
        }
        const size_t next = values_.size();
        // 下标用 int32 存储, 超界直接拒绝 (放在写入前, 避免产生无索引的孤儿条目)
        if (next > static_cast<size_t>(INT32_MAX)) [[unlikely]]
        {
            return false;
        }
        values_.emplace_back(T(std::forward<U>(value)));
        ids_.emplace_back(id);
        index_[static_cast<size_t>(id)] = static_cast<int32_t>(next);
        return true;
    }

    T* find(int id) noexcept
    {
        const int32_t at = index_of(id);
        return at >= 0 ? &values_[static_cast<size_t>(at)] : nullptr;
    }

    const T* find(int id) const noexcept
    {
        const int32_t at = index_of(id);
        return at >= 0 ? &values_[static_cast<size_t>(at)] : nullptr;
    }

    int32_t index_of(int id) const noexcept
    {
        if (id < 0 || static_cast<size_t>(id) >= index_.size())
        {
            return -1;
        }
        return index_[static_cast<size_t>(id)];
    }

    int id_at(size_t index) const noexcept
    {
        return index < ids_.size() ? ids_[index] : -1;
    }

    // 越界上报 om_err_out_of_range 并返回独立兜底哑元; 调用方仍应先用 size() 校验
    const T& at(size_t index) const noexcept
    {
        if (index >= values_.size()) [[unlikely]]
        {
            (void)::report_error(om_err_out_of_range,
                                 ::om_error_site{"id_table::at", nullptr, index, std::source_location::current()});
            if constexpr (std::is_default_constructible_v<T>)
            {
                static T dummy{};
                return dummy;
            }
            else
            {
                alignas(T) static unsigned char buf[sizeof(T)]{};
                return *reinterpret_cast<const T*>(&buf);
            }
        }
        return values_[index];
    }

    // id 上界 (默认 INT_MAX): ensure 的 id >= max_id 时拒绝, 索引数组不增长
    void set_max_id(size_t v) noexcept
    {
        max_id_ = v;
    }

    [[nodiscard]] size_t max_id() const noexcept
    {
        return max_id_;
    }

    size_t size() const noexcept
    {
        return values_.size();
    }

    bool empty() const noexcept
    {
        return values_.empty();
    }

    void clear() noexcept
    {
        values_.clear();
        ids_.clear();
        index_.clear();
    }

    template <typename F> void for_each(F&& f) const noexcept
    {
        for (size_t i = 0; i < values_.size(); ++i)
        {
            f(ids_[i], values_[i]);
        }
    }

private:
    // 索引数组按 id+1 线性分配, 超出上界拒绝 (稀疏大 id 会把内存撑爆)
    [[nodiscard]] bool grow_index(int id) noexcept
    {
        const size_t need = static_cast<size_t>(id) + 1;
        if (need > max_id_) [[unlikely]]
        {
            return false;
        }
        if (index_.size() < need)
        {
            index_.resize_fill(need, -1);
        }
        return true;
    }

    dense<T> values_{};
    dense<int32_t> ids_{};
    dense<int32_t> index_{};
    size_t max_id_{static_cast<size_t>(INT_MAX)};
};
