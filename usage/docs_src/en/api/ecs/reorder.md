---
id: reorder
title: "reorder — Component reordering"
band: api
group: ecs
group_title: "ECS 实体组件系统"
group_title_en: "ECS"
band_title: "库接口"
band_title_en: "Library API"
order: 10
icon:
header: "ecs/group/reorder.hpp"
---
Namespace `ecs`. Intersects multiple component sets and provides joint iteration.

## Interfaces

| Interface | Description |
|------|------|
| `reorder_group(mgr, sets)` | Construct; binds a manager and an array of component sets |
| `rebuild()` | Rebuild the intersection index |
| `share_with(other)` | Share intersection state with another reorder_group |
| `size()` | Number of entities in the intersection |
| `empty()` | Whether the intersection is empty |
| `contains(e)` | Whether an entity is in the intersection |
| `get<T>(e)` | Get the pointer to the T-typed component of entity e |
| `front()` / `back()` | First/last entity of the intersection |
| `for_each(func)` | Iterate the intersection; `func` signature `(entity, T&...)` or `(T&...)` |

## Usage

```cpp

ecs::manager mgr;
auto e1 = mgr.create_entity();
auto e2 = mgr.create_entity();
mgr.add<Position>(e1, Position{1, 0, 0});
mgr.add<Velocity>(e1, Velocity{2, 0, 0});
mgr.add<Position>(e2, Position{3, 0, 0});
mgr.add<Velocity>(e2, Velocity{4, 0, 0});

// Construct a reorder_group
std::array<single_class_set*, 2> sets = {
    mgr.get_single_class_set<Position>(),
    mgr.get_single_class_set<Velocity>()
};
reorder_group<Position, Velocity> rg(&mgr, sets);

// Iterate all entities that have both Position and Velocity
rg.for_each([](entity e, Position& p, Velocity& v) {
    p.x += v.dx;
    p.y += v.dy;
});

// Check whether an entity is in the intersection
bool has = rg.contains(e1);  // true

// Get a component
Velocity* v = rg.get<Velocity>(e1);
```

## Caveats

| Wrong approach | Problem | Correct approach |
|---------|------|---------|
| Not calling `rebuild` after modifying component pools | Iterates stale data | Call `rebuild()` after adding or removing components |
| Modifying component pool structure inside `for_each` | Safe: structural changes are deferred and applied uniformly after the current iteration ends | Add/remove directly inside the callback; for batch deletions during iteration or changes across views/frames, prefer `command_buffer` with deferred submission to keep iteration performance |
| Calling `rebuild` independently after `share_with` | Shared state gets overwritten | The sharing party should not rebuild independently |
