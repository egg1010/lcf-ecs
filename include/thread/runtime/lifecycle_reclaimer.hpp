#pragma once
// 生命周期回收器：登记需要硬删除的延迟任务，并在安全点（锁内且引用归零时）统一回收。

#include "../../part/dense.hpp"
#include "../task/task_store.hpp"

namespace thread
{
namespace detail
{
class lifecycle_reclaimer
{
public:
    void schedule_hard_task(std::uint32_t task_index) noexcept
    {
        for (std::size_t i = 0; i < pending_.size(); ++i)
        {
            if (pending_[i] == task_index)
            {
                return;
            }
        }
        if (pending_.size() == pending_.capacity())
        {
            pending_.increase_capacity(pending_.capacity() == 0 ? 32 : pending_.capacity() * 2);
        }
        pending_.emplace_back(task_index);
    }

    std::size_t drain(task_store& tasks) noexcept
    {
        std::size_t freed = 0;
        for (std::size_t i = 0; i < pending_.size();)
        {
            const std::uint32_t idx = pending_[i];
            if (tasks.recycle_hard_by_index(idx))
            {
                pending_[i] = pending_[pending_.size() - 1];
                pending_.pop_back();
                ++freed;
            }
            else
            {
                ++i;
            }
        }
        return freed;
    }

    std::size_t pending_count() const noexcept { return pending_.size(); }

private:
    dense<std::uint32_t> pending_;
};
} // namespace detail
} // namespace thread
