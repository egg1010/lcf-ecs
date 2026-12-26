#pragma once
// 依赖图：维护任务的前驱约束并判断任务是否可执行。

#include <new>

#include "../../part/dense.hpp"
#include "../task/task_store.hpp"

namespace thread
{
namespace detail
{
struct dependency_list
{
    task_handle* preds = nullptr;
    std::uint32_t count = 0;
    std::uint32_t task_index = 0;
};

class dependency_graph
{
public:
    dependency_graph() noexcept = default;
    dependency_graph(const dependency_graph&) = delete;
    dependency_graph& operator=(const dependency_graph&) = delete;

    ~dependency_graph()
    {
        for (std::size_t i = 0; i < records_.size(); ++i)
        {
            delete[] records_[i].preds;
            records_[i].preds = nullptr;
        }
    }

    bool set_predecessors(std::uint32_t task_index, const task_handle* predecessors, std::size_t count) noexcept
    {
        task_handle* copy = nullptr;
        if (count != 0)
        {
            if (predecessors == nullptr || count > 65536)
            {
                return false;
            }
            copy = new (std::nothrow) task_handle[count];
            if (copy == nullptr)
            {
                return false;
            }
            for (std::size_t i = 0; i < count; ++i)
            {
                copy[i] = predecessors[i];
            }
        }
        for (std::size_t i = 0; i < records_.size(); ++i)
        {
            if (records_[i].task_index == task_index)
            {
                delete[] records_[i].preds;
                records_[i].preds = copy;
                records_[i].count = static_cast<std::uint32_t>(count);
                return true;
            }
        }
        dependency_list rec{};
        rec.task_index = task_index;
        rec.preds = copy;
        rec.count = static_cast<std::uint32_t>(count);
        records_.emplace_back(rec);
        return true;
    }

    void clear_task(std::uint32_t task_index) noexcept
    {
        for (std::size_t i = 0; i < records_.size(); ++i)
        {
            if (records_[i].task_index == task_index)
            {
                delete[] records_[i].preds;
                records_[i].preds = nullptr;
                records_[i].count = 0;
                return;
            }
        }
    }

    [[nodiscard]] bool is_blocked(const task_store& tasks, const task_slot& task) const noexcept
    {
        for (std::size_t i = 0; i < records_.size(); ++i)
        {
            const dependency_list& rec = records_[i];
            if (rec.task_index != task.self_index || rec.count == 0)
            {
                continue;
            }
            for (std::uint32_t k = 0; k < rec.count; ++k)
            {
                const task_handle ph = rec.preds[k];
                if (!ph.valid())
                {
                    continue;
                }
                const task_slot* pred = tasks.slot_by_index(ph.index);
                if (pred == nullptr || pred->generation != ph.generation)
                {
                    continue; // 前驱已硬删除/被覆盖，不再阻塞后继
                }
                if (pred->active_calls != 0)
                {
                    return true;
                }
                // 前驱仍有未完成映射项或尚未完成过一轮且仍活跃 → 阻塞
                if (pred->first_entry != nullptr && pred->completed_rounds == 0)
                {
                    return true;
                }
            }
        }
        return false;
    }

private:
    dense<dependency_list> records_;
};
} // namespace detail
} // namespace thread
