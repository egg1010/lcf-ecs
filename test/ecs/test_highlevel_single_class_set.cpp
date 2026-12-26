// test_highlevel_single_class_set.cpp - 高层封装测试: single_class_set
#include "test_common.hpp"
#include "include/ecs/storage/single_class_set.hpp"
#include "include/ecs/entity/entity.hpp"

using ecs::single_class_set;

struct pos
{
    float x;
    float y;
};

int main()
{
    t_begin("test_highlevel_single_class_set — 高层封装测试: single_class_set");

    t_section(1, "添加与访问");
    {
        single_class_set set;
        ecs::entity e1(0, 1);
        ecs::entity e2(1, 1);
        t_check("初始为空", set.empty() && set.size() == 0);

        operating_message e1_err = set.add(e1, pos{1.0f, 2.0f});
        t_check("add e1 成功", static_cast<bool>(e1_err));
        operating_message e2_err = set.add(e2, pos{3.0f, 4.0f});
        t_check("add e2 成功", static_cast<bool>(e2_err));
        t_check("size == 2", set.size() == 2);

        pos* p1 = set.get_ptr<pos>(e1);
        t_check("get_ptr e1 命中", p1 != nullptr && p1->x == 1.0f);
        pos* p2 = set.get_ptr_fast<pos>(e2);
        t_check("get_ptr_fast e2 命中", p2 != nullptr && p2->y == 4.0f);
    }

    t_section(2, "contains / 索引视图");
    {
        single_class_set set;
        ecs::entity e1(0, 1);
        set.add(e1, pos{5.0f, 6.0f});

        t_check("contains_entity 命中", set.contains_entity(e1));
        ecs::entity other(7, 1);
        t_check("contains_entity 未命中", !set.contains_entity(other));

        auto& idx = set.get_entity_indices();
        auto& ver = set.get_entity_versions();
        t_check("entity_indices 大小", idx.size() == 1 && idx[0] == 0);
        t_check("entity_versions 大小", ver.size() == 1 && ver[0] == 1);
    }

    t_section(3, "软删除与墓碑");
    {
        single_class_set set;
        ecs::entity e1(0, 1);
        ecs::entity e2(1, 1);
        set.add(e1, pos{1.0f, 1.0f});
        set.add(e2, pos{2.0f, 2.0f});

        operating_message rs_err = set.soft_remove(e1);
        t_check("soft_remove 成功", static_cast<bool>(rs_err));
        t_check("soft 后 size 保留槽位", set.size() == 2);
        t_check("soft 后 get_ptr 为 null", set.get_ptr<pos>(e1) == nullptr);
        t_check("soft 后 live_count == 1", set.live_count() == 1);
        t_check("soft 后 tombstone > 0", set.tombstone_count() >= 1);
        t_check("has_tombstones", set.has_tombstones());

        operating_message rh_err = set.hard_remove(e2);
        t_check("hard_remove 成功", static_cast<bool>(rh_err));
    }

    t_section(4, "墓碑不因重排复活");
    {
        single_class_set set;
        ecs::entity e1(0, 1);
        ecs::entity e2(1, 1);
        set.add(e1, pos{1.0f, 1.0f});
        set.add(e2, pos{2.0f, 2.0f});
        set.soft_remove(e1);

        dense<size_t> order;
        order.emplace_back(size_t{1});
        order.emplace_back(size_t{0});
        set.reorder_dense_by_indices<pos>(order);

        t_check("重排后墓碑仍不可访问", set.get_ptr<pos>(e1) == nullptr);
        t_check("重排后活条目仍可访问", set.get_ptr<pos>(e2) != nullptr);
        t_check("重排后活条目计数不变", set.live_count() == 1);
    }

    t_section(5, "capacity / pool version");
    {
        single_class_set set;
        set.increase_capacity(256);
        uint64_t v0 = set.get_pool_version();
        ecs::entity e1(0, 1);
        set.add(e1, pos{1.0f, 1.0f});
        uint64_t v1 = set.get_pool_version();
        t_check("add 后 pool_version 变化", v1 != v0);
        t_check("get_version 可读", set.get_version(0) == 1);
    }

    t_section(6, "移动保留实体版本");
    {
        single_class_set source;
        ecs::entity e(4, 7);
        source.add(e, pos{3.0f, 4.0f});

        single_class_set moved(std::move(source));
        t_check("移动后实体索引保留", moved.get_entity_indices().size() == 1
            && moved.get_entity_indices()[0] == 4);
        t_check("移动后实体版本保留", moved.get_entity_versions().size() == 1
            && moved.get_entity_versions()[0] == 7);

        single_class_set assigned;
        assigned = std::move(moved);
        t_check("移动赋值后实体版本保留", assigned.get_entity_versions().size() == 1
            && assigned.get_entity_versions()[0] == 7);
    }

    t_section(7, "clear 使缓存版本失效");
    {
        single_class_set set;
        ecs::entity e1(0, 1);
        ecs::entity e2(1, 1);
        set.add(e1, pos{1.0f, 1.0f});
        set.add(e2, pos{2.0f, 2.0f});
        const uint64_t before = set.get_pool_version();
        set.clear();
        t_check("clear 后为空", set.empty() && set.size() == 0);
        t_check("clear 后 pool_version 变化", set.get_pool_version() != before);
    }

    t_section(8, "空批处理");
    {
        single_class_set set;
        std::span<const ecs::entity> entities;
        std::span<const pos> components;
        operating_message error = set.add_batch(entities, components);
        t_check("空批处理成功", static_cast<bool>(error));
        t_check("空批处理不改变容量", set.size() == 0);
    }

    t_section(9, "version 0 活槽过滤判活边界");
    {
        single_class_set set;
        ecs::entity e1(0, 1);
        ecs::entity e0(5, 0); // index!=0 → is_valid 真, 独立使用时 version 0 合法
        set.add(e1, pos{1.0f, 1.0f});
        set.add(e0, pos{2.0f, 2.0f});
        // 存在 version 0 活槽 → versions_[i]!=0 不再是权威判活依据
        t_check("version0 活槽使 can_filter_by_version 失效", !set.can_filter_by_version());
        t_check("versions_[1] 确为 0", set.get_entity_versions()[1] == 0);
        t_check("version0 活槽仍判活 (槽1)", set.is_dense_slot_live(1));
        t_check("version1 活槽判活 (槽0)", set.is_dense_slot_live(0));
        // 软删除 version1 槽 → 死槽; version0 槽必须仍判活 (回退 sparse 权威)
        set.soft_remove(e1);
        t_check("软删除后槽0判死", !set.is_dense_slot_live(0));
        t_check("软删除后 version0 槽1仍判活", set.is_dense_slot_live(1));
        t_check("死槽 versions_[0] 归零", set.get_entity_versions()[0] == 0);
    }

    t_section(10, "死槽 versions_ 归零与标志粘性");
    {
        single_class_set set;
        ecs::entity e1(0, 1);
        ecs::entity e2(1, 1);
        set.add(e1, pos{1.0f, 1.0f});
        set.add(e2, pos{2.0f, 2.0f});
        t_check("无 version0 时 can_filter_by_version 成立", set.can_filter_by_version());
        set.soft_remove(e1);
        t_check("死槽 versions_[0]==0", set.get_entity_versions()[0] == 0);
        t_check("死槽判死 (直读 versions_)", !set.is_dense_slot_live(0));
        t_check("活槽判活 (直读 versions_)", set.is_dense_slot_live(1));
        t_check("软删除后仍可 version 过滤", set.can_filter_by_version());

        // 加入 version0 活实体 → 标志置位; 移除后标志仍粘性 (保守安全)
        ecs::entity e0(7, 0);
        set.add(e0, pos{3.0f, 3.0f});
        t_check("加入 version0 后过滤失效", !set.can_filter_by_version());
        set.soft_remove(e0);
        t_check("version0 实体移除后标志仍粘性", !set.can_filter_by_version());

        // clear 复位标志
        set.clear();
        t_check("clear 复位标志后可 version 过滤", set.can_filter_by_version());
        t_check("clear 后为空", set.empty());
    }

    t_section(11, "move 转移 version 0 标志");
    {
        single_class_set source;
        source.add(ecs::entity(3, 0), pos{1.0f, 1.0f}); // version0 活槽
        t_check("源含 version0 过滤失效", !source.can_filter_by_version());

        single_class_set moved(std::move(source));
        t_check("移动构造转移 version0 标志", !moved.can_filter_by_version());
        t_check("移动构造后 version0 槽仍判活", moved.is_dense_slot_live(0));

        single_class_set assigned;
        assigned.add(ecs::entity(0, 1), pos{9.0f, 9.0f});
        t_check("赋值前目标可 version 过滤", assigned.can_filter_by_version());
        assigned = std::move(moved);
        t_check("移动赋值转移 version0 标志", !assigned.can_filter_by_version());
        t_check("移动赋值后 version0 槽仍判活", assigned.is_dense_slot_live(0));
    }

    return t_end("single_class_set ");
}
