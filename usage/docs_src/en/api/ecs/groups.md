---
id: groups
title: "Group system"
band: api
group: ecs
group_title: "ECS 实体组件系统"
group_title_en: "ECS"
band_title: "库接口"
band_title_en: "Library API"
order: 3
icon:
header: "ecs/group/group.hpp"
---
A Group precomputes the matching entity set at construction, so iteration is branch-free.

## Non-OwningGroup (`group`)

Created via `mgr.group<First, Rest...>()`; caches the dense indices of matching entities.

**Interfaces:**

| Interface | Description |
|------|------|
| `size()` | Number of matching entities |
| `empty()` | Whether it is empty |
| `contains(entity)` | Whether the specified entity is contained |
| `for_each(func)` | Traverse matching entities (auto-detects the entity parameter: `func(Ts&...)` or `func(entity, Ts&...)`) |
| `get<T>(entity)` | Get the pointer of component T of the specified entity |
| `front()` | First matching entity |
| `back()` | Last matching entity |
| `rebuild()` | Rebuild the cache (call after adding/removing components) |

```cpp
// Two-component Group
auto g = mgr.group<Position, Velocity>();
g.for_each([](Position& p, Velocity& v) {
    p.x += v.vx;
    p.y += v.vy;
});

// With the entity parameter
g.for_each([](entity e, Position& p, Velocity& v) {
    std::cout << "Entity " << e.index() << ": pos=(" << p.x << "," << p.y << ")\n";
});

// Rebuild after adding/removing components
mgr.add(new_entity, Position{0, 0});
mgr.add(new_entity, Velocity{1, 0});
g.rebuild();

// Three-component Group
auto g3 = mgr.group<Position, Velocity, Health>();
g3.for_each([](entity e, Position& p, Velocity& v, Health& h) {
    // entities owning all three components
});
```

## OwningGroup (`group` + `owned`)

Created via `mgr.group<First, Rest...>(ecs::owned<First>)`; reorders the dense array of the primary set `First` so that matching entities are contiguous at the front of the array.

**Note:** The component type marked by the `owned` tag will be reordered, and the component data order will change. If other code depends on that component's dense order, use it with care.

**Interfaces:**

| Interface | Description |
|------|------|
| `size()` | Number of matching entities |
| `empty()` | Whether it is empty |
| `contains(entity)` | Whether the specified entity is contained |
| `for_each(func)` | Traverse matching entities (auto-detects the entity parameter) |
| `get<T>(entity)` | Get the pointer of component T of the specified entity |
| `front()` | First matching entity |
| `back()` | Last matching entity |
| `rebuild()` | Rebuild the cache (call after adding/removing components) |

```cpp
// OwningGroup: Position gets reordered
auto og = mgr.group<Position, Velocity>(ecs::owned<Position>);
og.for_each([](Position& p, Velocity& v) {
    p.x += v.vx;
});

// With the entity parameter
og.for_each([](entity e, Position& p, Velocity& v) {
    std::cout << "Entity " << e.index() << ": pos=(" << p.x << "," << p.y << ")\n";
});

// Three-component OwningGroup
auto og3 = mgr.group<Position, Velocity, Health>(ecs::owned<Position>);
og3.for_each([](entity e, Position& p, Velocity& v, Health& h) {
    // entities owning all three components
});
```

## ReorderGroup (`group` + `reorder`)

Created via `mgr.group<First, Rest...>(ecs::reorder<First>)`; reorders the primary set like OwningGroup but with lighter semantics — it only expresses "reordering is allowed" and implies no lifetime ownership.

**Interfaces:**

| Interface | Description |
|------|------|
| `size()` | Number of matching entities |
| `empty()` | Whether it is empty |
| `contains(entity)` | Whether the specified entity is contained |
| `for_each(func)` | Traverse matching entities (auto-detects the entity parameter) |
| `get<T>(entity)` | Get the pointer of component T of the specified entity |
| `front()` | First matching entity |
| `back()` | Last matching entity |
| `rebuild()` | Rebuild the cache (call after adding/removing components) |
| `share_with(other_reorder_group)` | Share reorder state with another ReorderGroup of the same type |

```cpp
// ReorderGroup: Position gets reordered
auto rg = mgr.group<Position, Velocity>(ecs::reorder<Position>);
rg.for_each([](Position& p, Velocity& v) {
    p.x += v.vx;
});

// With the entity parameter
rg.for_each([](entity e, Position& p, Velocity& v) {
    std::cout << "Entity " << e.index() << ": pos=(" << p.x << "," << p.y << ")\n";
});

// Three-component ReorderGroup
auto rg3 = mgr.group<Position, Velocity, Health>(ecs::reorder<Position>);
rg3.for_each([](entity e, Position& p, Velocity& v, Health& h) {
    // entities owning all three components
});
```

**Sharing reordering across multiple Groups:** Multiple ReorderGroups of the same component types can share reorder state via `share_with()`, avoiding repeated reordering.

```cpp
auto rg1 = mgr.group<Position, Velocity>(ecs::reorder<Position>);
auto rg2 = mgr.group<Position, Velocity>(ecs::reorder<Position>);
rg2.share_with(rg1);  // rg2 shares rg1's reorder state
// Both have the same size() and iteration results, sharing one cache
```

## What not to do with Groups

| Bad practice | Problem | Correct approach |
|---------|------|---------|
| Forgetting `rebuild()` after adding/removing components | The Group cache is stale and may miss new entities or contain deleted ones | Call `rebuild()` after every batch add/remove |
| Relying on the dense order in an OwningGroup / ReorderGroup | `owned` / `reorder` reorders the primary set's dense array | If the order must be preserved, use a Non-OwningGroup |
| Using a Group for components that are frequently added/removed | Every add/remove requires `rebuild()` | Use Groups for stable components and Views for frequently changing ones |
