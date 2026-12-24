---
id: view_tags
title: "view_tags — 视图标签类型"
band: api
group: ecs
group_title: "ECS 实体组件系统"
group_title_en: "ECS"
band_title: "库接口"
band_title_en: "Library API"
order: 5
icon: V
header: "ecs/view/view_tags.hpp"
---
位于 `ecs` 命名空间。用于构造 View / Group / runtime_view 的标签参数。

## 接口

| 标签 | 类型 | 说明 |
|------|------|------|
| `without<Types...>` | `without_t<Types...>` | 排除含有任一 Types 组件的实体 |
| `with<Types...>` | `with_t<Types...>` | 额外获取 Types 组件的指针（可能为 `nullptr`，判空责任在用户） |
| `exclude<Types...>` | `without_t<Types...>` | `without` 的别名 |
| `get<Types...>` | `with_t<Types...>` | `with` 的别名 |
| `owned<Types...>` | `owned_t<Types...>` | 标记 Types 为 Group 所拥有（重排 dense 数组） |
| `reorder<Types...>` | `reorder_t<Types...>` | 标记 Types 为 Group 可重排（轻量 owned 语义） |
| `ordered<Types...>` | `struct` | 标记排序顺序 |
| `Component<T>` | concept | `is_copy_constructible_v<T> \|\| is_move_constructible_v<T>` |

## 使用

```cpp
// 单组件视图, 排除含 Static 标记的实体
auto v = mgr.view<Position>(ecs::without<Static>{});

// 多组件视图, 额外获取 Velocity 引用
auto v = mgr.view<Position, Velocity>(ecs::with<Acceleration>{});

// OwningGroup: Position 的 dense 数组与 Velocity 连续排布
auto g = mgr.group<Position, Velocity>(ecs::owned<Position>{});

// ReorderGroup: 允许重排 Position
auto g = mgr.group<Position, Velocity>(ecs::reorder<Position>{});

// runtime_view 排除
auto rv = mgr.runtime_view_create({pos_id, vel_id}, {static_id});
// 等价于 view<Position, Velocity>(without<Static>{})
```

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| `without` 和 `with` 传同一类型 | 语义矛盾，行为未定义 | 不要对同一类型同时使用 |
| `owned` 标记非首模板参数 | Group 要求 owned 必须是首参数 | `group<First, Rest...>(owned<First>{})` |
| `reorder` 和 `owned` 对同一 Group 混用 | 语义冲突 | 一个 Group 只用 `owned` 或 `reorder`，不混用 |
