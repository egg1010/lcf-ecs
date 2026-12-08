// test_module_ecs_iter_safety.cpp - 迭代期结构变更安全 (延迟变更设计) 功能测试
//   覆盖: for_each/range-for 迭代期删除/新增/销毁/swap/clear 延迟到迭代结束;
//         嵌套迭代仅最外层 flush; owning/group/runtime 配对稳定;
//         filter_view 自动重建(B5); command_buffer flush 重置(C-1);
//         filter_changed 实体身份键控(D-2); reorder share_with 一致(D-3)。
#include "test_common.hpp"
#include "include/ecs/manager.hpp"
#include "include/ecs/entity/entity.hpp"
#include <array>
#include <vector>
#include <algorithm>

struct pos
{
    float x;
    float y;
};

struct vel
{
    float x;
    float y;
};

static bool unique_indices(const std::vector<uint32_t>& v) noexcept
{
    std::vector<uint32_t> s = v;
    std::sort(s.begin(), s.end());
    return std::adjacent_find(s.begin(), s.end()) == s.end();
}

int main()
{
    t_begin("test_module_ecs_iter_safety — 迭代期结构变更安全");

    t_section(1, "single_view for_each 迭代期删除当前 (B2)");
    {
        ecs::manager mgr;
        std::array<ecs::entity, 16> es{};
        for (size_t i = 0; i < es.size(); ++i)
        {
            es[i] = mgr.create_entity();
            mgr.add(es[i], pos{static_cast<float>(i), 0.0f});
        }
        int visits = 0;
        mgr.view<pos>().for_each([&](ecs::entity e, pos&) {
            ++visits;
            mgr.hard_remove<pos>(e);
        });
        t_check("删除当前仍全访问", visits == 16);
        t_check("迭代后全部删除", mgr.view<pos>().size() == 0);
    }

    t_section(2, "single_view for_each 迭代期删除他者 (B1)");
    {
        ecs::manager mgr;
        std::array<ecs::entity, 16> es{};
        for (size_t i = 0; i < es.size(); ++i)
        {
            es[i] = mgr.create_entity();
            mgr.add(es[i], pos{static_cast<float>(i), 0.0f});
        }
        int visits = 0;
        mgr.view<pos>().for_each([&](ecs::entity e, pos& p) {
            ++visits;
            p.x = 100.0f + p.x;
            if (e == es[0])
            {
                mgr.hard_remove<pos>(e);
            }
        });
        t_check("删除他者仍全访问", visits == 16);
        t_check("尾槽实体写入正确", mgr.get_ptr_fast<pos>(es[15])->x == 115.0f);
        t_check("迭代后删除生效", mgr.view<pos>().size() == 15);
        t_check("被删实体不可访问", mgr.get_ptr<pos>(es[0]) == nullptr);
    }

    t_section(3, "range-for 迭代期删除 (B1b)");
    {
        ecs::manager mgr;
        std::array<ecs::entity, 16> es{};
        for (size_t i = 0; i < es.size(); ++i)
        {
            es[i] = mgr.create_entity();
            mgr.add(es[i], pos{static_cast<float>(i), 0.0f});
        }
        std::vector<uint32_t> visited;
        bool first = true;
        for (ecs::entity e : mgr.view<pos>())
        {
            visited.push_back(e.index());
            if (first)
            {
                first = false;
                for (size_t k = 0; k < 8; ++k)
                {
                    mgr.hard_remove<pos>(es[k]);
                }
            }
        }
        t_check("range-for 全访问", visited.size() == 16);
        t_check("range-for 无重复", unique_indices(visited));
        t_check("迭代后删除生效", mgr.view<pos>().size() == 8);
    }

    t_section(4, "嵌套 for_each 仅最外层 flush (B2b)");
    {
        ecs::manager mgr;
        std::array<ecs::entity, 8> es{};
        for (size_t i = 0; i < es.size(); ++i)
        {
            es[i] = mgr.create_entity();
            mgr.add(es[i], pos{static_cast<float>(i), 0.0f});
        }
        int outer_visits = 0;
        int inner_visits = 0;
        mgr.view<pos>().for_each([&](ecs::entity e, pos&) {
            ++outer_visits;
            if (e == es[3])
            {
                mgr.view<pos>().for_each([&](ecs::entity ie, pos&) {
                    ++inner_visits;
                    if (ie == es[1])
                    {
                        mgr.hard_remove<pos>(ie);
                    }
                });
            }
        });
        t_check("外层全访问", outer_visits == 8);
        t_check("内层全访问", inner_visits == 8);
        t_check("嵌套删除延迟到最外层后", mgr.view<pos>().size() == 7);
        t_check("被删实体不可访问", mgr.get_ptr<pos>(es[1]) == nullptr);
    }

    t_section(5, "迭代期新增延迟");
    {
        ecs::manager mgr;
        std::array<ecs::entity, 4> es{};
        for (size_t i = 0; i < es.size(); ++i)
        {
            es[i] = mgr.create_entity();
            mgr.add(es[i], pos{static_cast<float>(i), 0.0f});
        }
        ecs::entity added{};
        int visits = 0;
        mgr.view<pos>().for_each([&](ecs::entity e, pos&) {
            ++visits;
            if (e == es[0])
            {
                added = mgr.create_entity();
                mgr.add(added, pos{99.0f, 0.0f});
            }
        });
        t_check("新增不在本轮访问", visits == 4);
        t_check("迭代后新增生效", mgr.view<pos>().size() == 5);
        t_check("新增组件可访问", mgr.get_ptr<pos>(added) != nullptr
                                 && mgr.get_ptr<pos>(added)->x == 99.0f);
    }

    t_section(6, "迭代期销毁实体延迟");
    {
        ecs::manager mgr;
        std::array<ecs::entity, 4> es{};
        for (size_t i = 0; i < es.size(); ++i)
        {
            es[i] = mgr.create_entity();
            mgr.add(es[i], pos{static_cast<float>(i), 0.0f});
        }
        int visits = 0;
        mgr.view<pos>().for_each([&](ecs::entity e, pos&) {
            ++visits;
            if (e == es[0])
            {
                mgr.delete_entity(e);
            }
        });
        t_check("销毁延迟仍全访问", visits == 4);
        t_check("迭代后实体销毁", !mgr.is_entity_valid(es[0]));
        t_check("迭代后组件清理", mgr.get_ptr<pos>(es[0]) == nullptr);
        t_check("存活数正确", mgr.alive_count() == 3);
    }

    t_section(7, "owning_group 迭代期删除非主组件 (B3)");
    {
        ecs::manager mgr;
        std::array<ecs::entity, 8> es{};
        for (size_t i = 0; i < es.size(); ++i)
        {
            es[i] = mgr.create_entity();
            mgr.add(es[i], pos{static_cast<float>(i), 0.0f});
            mgr.add(es[i], vel{10.0f + static_cast<float>(i), 0.0f});
        }
        int visits = 0;
        bool pairing = true;
        auto og = mgr.group<pos, vel>(ecs::owned<pos>);
        og.for_each([&](ecs::entity e, pos& p, vel& v) {
            ++visits;
            if (v.x != 10.0f + p.x) pairing = false;
            if (e == es[0])
            {
                mgr.hard_remove<vel>(es[5]);
            }
        });
        t_check("owning 全访问不崩溃", visits == 8);
        t_check("owning 配对正确", pairing);
        t_check("迭代后非主组件删除", mgr.get_ptr<vel>(es[5]) == nullptr);
    }

    t_section(8, "group 迭代期删除配对稳定 (B3b)");
    {
        ecs::manager mgr;
        std::array<ecs::entity, 4> es{};
        for (size_t i = 0; i < es.size(); ++i)
        {
            es[i] = mgr.create_entity();
            mgr.add(es[i], pos{static_cast<float>(i), 0.0f});
            mgr.add(es[i], vel{10.0f + static_cast<float>(i), 0.0f});
        }
        int visits = 0;
        bool pairing = true;
        mgr.group<pos, vel>().for_each([&](ecs::entity e, pos& p, vel& v) {
            ++visits;
            if (v.x != 10.0f + p.x) pairing = false;
            if (e == es[0])
            {
                mgr.hard_remove<vel>(es[2]);
            }
        });
        t_check("group 全访问", visits == 4);
        t_check("group 无错配", pairing);
        t_check("迭代后删除生效", mgr.get_ptr<vel>(es[2]) == nullptr);
    }

    t_section(9, "runtime_view for_each_typed 迭代期删除 (B4)");
    {
        ecs::manager mgr;
        std::array<ecs::entity, 4> es{};
        for (size_t i = 0; i < es.size(); ++i)
        {
            es[i] = mgr.create_entity();
            mgr.add(es[i], pos{static_cast<float>(i), 0.0f});
            mgr.add(es[i], vel{10.0f + static_cast<float>(i), 0.0f});
        }
        auto rv = mgr.runtime_view_create(std::array<int, 2>{
            type_id::get_type_id<pos>(), type_id::get_type_id<vel>()});
        int visits = 0;
        bool pairing = true;
        rv.for_each_typed<pos, vel>([&](ecs::entity e, pos& p, vel&) {
            ++visits;
            if (p.x != mgr.get_ptr_fast<pos>(e)->x) pairing = false;
            if (e == es[0])
            {
                mgr.hard_remove<pos>(es[2]);
            }
        });
        t_check("runtime 全访问", visits == 4);
        t_check("runtime 配对正确", pairing);
        t_check("迭代后删除生效", mgr.get_ptr<pos>(es[2]) == nullptr);
    }

    t_section(10, "filter_view 迭代外删除后自动重建 (B5)");
    {
        ecs::manager mgr;
        std::array<ecs::entity, 4> es{};
        const float xs[4] = {10.0f, 0.1f, 11.0f, 0.2f};
        for (size_t i = 0; i < es.size(); ++i)
        {
            es[i] = mgr.create_entity();
            mgr.add(es[i], pos{xs[i], 0.0f});
        }
        auto fv = mgr.view_filtered<pos>([](pos& p) { return p.x > 1.0f; });
        mgr.hard_remove<pos>(es[0]);
        int visits = 0;
        bool violation = false;
        fv.for_each([&](ecs::entity, pos& p) {
            ++visits;
            if (!(p.x > 1.0f)) violation = true;
        });
        t_check("自动重建后命中数正确", visits == 1);
        t_check("无谓词违反/幽灵", !violation);
    }

    t_section(11, "command_buffer flush 重置局部 id, 占位增长有界 (C-1)");
    {
        ecs::manager mgr;
        ecs::command_buffer cb(&mgr);
        ecs::deferred_entity first = cb.create_entity();
        cb.add_component(first, pos{1.0f, 0.0f});
        t_check("首次 flush 成功", static_cast<bool>(cb.flush()));
        // 保留原有契约: flush 后占位仍解析到已创建实体
        ecs::entity created = cb.resolve(first);
        t_check("flush 后占位解析到已创建实体",
                mgr.is_entity_valid(created) && mgr.get_ptr<pos>(created) != nullptr
                && mgr.get_ptr<pos>(created)->x == 1.0f);
        ecs::deferred_entity second = cb.create_entity();
        t_check("flush 后 local_id 重置", second.local_id == first.local_id);
        t_check("flush 后 buffer_id 不变", second.buffer_id == first.buffer_id);
        cb.add_component(second, pos{2.0f, 0.0f});
        t_check("二次 flush 成功", static_cast<bool>(cb.flush()));
        // 多轮 create+flush: local_id 恒定 → resolved_ 槽位复用, 增长有界
        bool bounded = true;
        ecs::entity last{};
        for (int i = 0; i < 2000; ++i)
        {
            ecs::deferred_entity d = cb.create_entity();
            if (d.local_id != first.local_id)
            {
                bounded = false;
            }
            cb.add_component(d, pos{static_cast<float>(i), 0.0f});
            if (!cb.flush())
            {
                bounded = false;
            }
            last = cb.resolve(d);
        }
        t_check("多轮 flush local_id 恒定 (增长有界)", bounded);
        t_check("末轮占位解析有效", mgr.is_entity_valid(last)
                && mgr.get_ptr<pos>(last) != nullptr
                && mgr.get_ptr<pos>(last)->x == 1999.0f);
    }

    t_section(12, "filter_changed 实体身份键控 (D-2)");
    {
        ecs::manager mgr;
        mgr.preallocate_entities(4);
        std::array<ecs::entity, 4> es{};
        for (size_t i = 0; i < es.size(); ++i)
        {
            es[i] = mgr.create_entity();
            mgr.add(es[i], pos{static_cast<float>(i), 0.0f});
        }
        auto fc = mgr.view<pos>().filter_changed();
        fc.for_each([&](ecs::entity, pos&) {});
        mgr.hard_remove<pos>(es[0]);
        std::vector<uint32_t> reported;
        fc.for_each([&](ecs::entity e, pos&) { reported.push_back(e.index()); });
        t_check("compaction 后未修改实体不误报", reported.empty());
    }

    t_section(13, "reorder share_with 存储一致 (D-3)");
    {
        ecs::manager mgr;
        std::array<ecs::entity, 4> es{};
        for (size_t i = 0; i < es.size(); ++i)
        {
            es[i] = mgr.create_entity();
            mgr.add(es[i], pos{static_cast<float>(i), 0.0f});
            mgr.add(es[i], vel{10.0f + static_cast<float>(i), 0.0f});
        }
        auto rg1 = mgr.group<pos, vel>(ecs::reorder<pos>);
        auto rg2 = mgr.group<pos, vel>(ecs::reorder<pos>);
        rg2.share_with(rg1);
        int c1 = 0;
        int c2 = 0;
        bool pairing = true;
        rg1.for_each([&](ecs::entity, pos& p, vel& v) {
            ++c1;
            if (v.x != 10.0f + p.x) pairing = false;
        });
        rg2.for_each([&](ecs::entity, pos& p, vel& v) {
            ++c2;
            if (v.x != 10.0f + p.x) pairing = false;
        });
        t_check("share_with 计数一致", c1 == c2 && c1 == 4);
        t_check("share_with 配对正确", pairing);
    }

    t_section(14, "迭代期 swap/clear 延迟");
    {
        ecs::manager mgr;
        std::array<ecs::entity, 6> es{};
        for (size_t i = 0; i < es.size(); ++i)
        {
            es[i] = mgr.create_entity();
            mgr.add(es[i], pos{static_cast<float>(i), 0.0f});
        }
        int visits = 0;
        mgr.view<pos>().for_each([&](ecs::entity e, pos&) {
            ++visits;
            if (e == es[0])
            {
                mgr.get_single_class_set<pos>()->swap_dense_and_pool(0, 5);
            }
        });
        t_check("迭代期 swap 延迟仍全访问", visits == 6);
        t_check("swap 后数据完整", mgr.view<pos>().size() == 6);

        ecs::manager mgr2;
        std::array<ecs::entity, 6> es2{};
        for (size_t i = 0; i < es2.size(); ++i)
        {
            es2[i] = mgr2.create_entity();
            mgr2.add(es2[i], pos{static_cast<float>(i), 0.0f});
        }
        int visits2 = 0;
        mgr2.view<pos>().for_each([&](ecs::entity e, pos&) {
            ++visits2;
            if (e == es2[0])
            {
                mgr2.get_single_class_set<pos>()->clear();
            }
        });
        t_check("迭代期 clear 延迟不崩溃仍全访问", visits2 == 6);
        t_check("迭代后 clear 生效", mgr2.view<pos>().size() == 0);
    }

    t_section(15, "迭代期扩容延迟 (increase_capacity)");
    {
        ecs::manager mgr;
        std::array<ecs::entity, 8> es{};
        for (size_t i = 0; i < es.size(); ++i)
        {
            es[i] = mgr.create_entity();
            mgr.add(es[i], pos{static_cast<float>(i), 0.0f});
        }
        size_t visits = 0;
        mgr.view<pos>().for_each([&](ecs::entity, pos&) {
            ++visits;
            if (visits == 1)
            {
                mgr.preallocate_components<pos>(4096);
            }
        });
        t_check("迭代期扩容不崩溃且全访问", visits == 8);
        auto* set = mgr.get_single_class_set<pos>();
        t_check("flush 后容量已应用", set->get_typed_pool_ptr<pos>()->capacity() >= 4096);
        t_check("扩容后数据完整", mgr.view<pos>().size() == 8);
    }

    t_section(16, "迭代期直调 set 删除经 owner 同步掩码 (D-1)");
    {
        ecs::manager mgr;
        std::array<ecs::entity, 4> es{};
        for (size_t i = 0; i < es.size(); ++i)
        {
            es[i] = mgr.create_entity();
            mgr.add(es[i], pos{static_cast<float>(i), 0.0f});
        }
        auto* set = mgr.get_single_class_set<pos>();
        int visits = 0;
        mgr.view<pos>().for_each([&](ecs::entity e, pos&) {
            ++visits;
            if (e == es[0])
            {
                set->hard_remove(e);
            }
        });
        t_check("直调删除迭代期延迟全访问", visits == 4);
        t_check("flush 后存储删除", set->live_count() == 3);
        t_check("flush 后掩码同步", !mgr.has_component<pos>(es[0]));
        auto rv = mgr.runtime_view_create(std::array<int, 1>{type_id::get_type_id<pos>()});
        t_check("runtime 视图一致", rv.size() == 3);
    }

    return t_end("iter_safety ");
}
