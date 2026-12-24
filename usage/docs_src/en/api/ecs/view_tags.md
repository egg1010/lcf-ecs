---
id: view_tags
title: "view_tags — View tag types"
band: api
group: ecs
group_title: "ECS 实体组件系统"
group_title_en: "ECS"
band_title: "库接口"
band_title_en: "Library API"
order: 5
icon:
header: "ecs/view/view_tags.hpp"
---
Located in the `ecs` namespace. Used to build tag arguments for View / Group / runtime_view.

## Interface

| Tag | Type | Description |
|------|------|------|
| `without<Types...>` | `without_t<Types...>` | Exclude entities that have any of the Types components |
| `with<Types...>` | `with_t<Types...>` | Additionally fetch pointers to the Types components (may be `nullptr`; null checking is the user's responsibility) |
| `exclude<Types...>` | `without_t<Types...>` | Alias of `without` |
| `get<Types...>` | `with_t<Types...>` | Alias of `with` |
| `owned<Types...>` | `owned_t<Types...>` | Marks Types as owned by the Group (rearranges the dense array) |
| `reorder<Types...>` | `reorder_t<Types...>` | Marks Types as reorderable by the Group (lightweight owned semantics) |
| `ordered<Types...>` | `struct` | Marks the sort order |
| `Component<T>` | concept | `is_copy_constructible_v<T> \|\| is_move_constructible_v<T>` |

## Usage

```cpp
// single-component view, excluding entities with the Static tag
auto v = mgr.view<Position>(ecs::without<Static>{});

// multi-component view, additionally fetching a Velocity reference
auto v = mgr.view<Position, Velocity>(ecs::with<Acceleration>{});

// OwningGroup: Position's dense array is laid out contiguously with Velocity
auto g = mgr.group<Position, Velocity>(ecs::owned<Position>{});

// ReorderGroup: allows reordering Position
auto g = mgr.group<Position, Velocity>(ecs::reorder<Position>{});

// runtime_view exclusion
auto rv = mgr.runtime_view_create({pos_id, vel_id}, {static_id});
// equivalent to view<Position, Velocity>(without<Static>{})
```

## Restrictions

| Anti-pattern | Problem | Correct approach |
|---------|------|---------|
| Passing the same type to `without` and `with` | Contradictory semantics, behavior undefined | Do not use both for the same type |
| Marking `owned` with a non-first template parameter | A Group requires owned to be the first parameter | `group<First, Rest...>(owned<First>{})` |
| Mixing `reorder` and `owned` on the same Group | Conflicting semantics | Use only `owned` or `reorder` per Group, never both |
