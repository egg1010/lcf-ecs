---
id: reorder
title: "reorder_group — 多组件重排序遍历"
band: api
group: ecs
group_title: "ECS 实体组件系统"
group_title_en: "ECS"
band_title: "库接口"
band_title_en: "Library API"
order: 10
icon: O
header: "ecs/group/reorder.hpp"
---
命名空间 `ecs`。对多个组件集合取交集，提供联合遍历。

## 接口

| 接口 | 说明 |
|------|------|
| `reorder_group(mgr, sets)` | 构造，绑定 manager 与组件集合数组 |
| `rebuild()` | 重建交集索引 |
| `share_with(other)` | 与另一个 reorder_group 共享交集状态 |
| `size()` | 交集实体数 |
| `empty()` | 交集是否为空 |
| `contains(e)` | 实体是否在交集中 |
| `get<T>(e)` | 获取实体 e 的 T 类型组件指针 |
| `front()` / `back()` | 交集首尾实体 |
| `for_each(func)` | 遍历交集，`func` 签名 `(entity, T&...)` 或 `(T&...)` |

## 使用

```cpp

ecs::manager mgr;
auto e1 = mgr.create_entity();
auto e2 = mgr.create_entity();
mgr.add<Position>(e1, Position{1, 0, 0});
mgr.add<Velocity>(e1, Velocity{2, 0, 0});
mgr.add<Position>(e2, Position{3, 0, 0});
mgr.add<Velocity>(e2, Velocity{4, 0, 0});

// 构造 reorder_group
std::array<single_class_set*, 2> sets = {
    mgr.get_single_class_set<Position>(),
    mgr.get_single_class_set<Velocity>()
};
reorder_group<Position, Velocity> rg(&mgr, sets);

// 遍历所有同时拥有 Position 和 Velocity 的实体
rg.for_each([](entity e, Position& p, Velocity& v) {
    p.x += v.dx;
    p.y += v.dy;
});

// 检查实体是否在交集中
bool has = rg.contains(e1);  // true

// 获取组件
Velocity* v = rg.get<Velocity>(e1);
```

## 注意事项

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 组件池修改后未调用 `rebuild` | 遍历旧数据 | 组件增删后调用 `rebuild()` |
| `for_each` 中修改组件池结构 | 安全：结构变更延迟到本次迭代结束后统一应用 | 直接在回调内增删；迭代中批量删除或跨 view/跨帧变更推荐用 `command_buffer` 延迟提交，保证迭代性能 |
| `share_with` 后独立 `rebuild` | 共享状态被覆盖 | 共享方不要独立 rebuild |
