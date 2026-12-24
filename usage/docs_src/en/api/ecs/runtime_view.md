---
id: runtime_view
title: "runtime_view — Runtime view"
band: api
group: ecs
group_title: "ECS 实体组件系统"
group_title_en: "ECS"
band_title: "库接口"
band_title_en: "Library API"
order: 6
icon:
header: "ecs/view/runtime_view.hpp"
---
Dynamically specify a combination of component types at runtime for queries. There is no upper limit on the number of component types; the first 64 component types automatically maintain entity bitmasks, and component types beyond 64 also participate in all view/group queries.

## Entity mask

Each entity automatically maintains multiple component bitmask blocks when components are added/removed; `get_component_mask` returns the first block, and other blocks are read via `get_component_mask_block`:

```cpp
ecs::manager mgr;
auto e = mgr.create_entity();
mgr.add(e, Position{1, 0});
mgr.add(e, Velocity{2, 0});

uint64_t mask = mgr.get_component_mask(e);
// mask contains the bits for Position and Velocity

uint64_t pos_bit = mgr.get_component_bit<Position>();
bool has_pos = (mask & pos_bit) != 0;  // true
```

## Runtime view

```cpp
// Two-component runtime view
auto rv = mgr.runtime_view_create({
    type_id::get_type_id<Position>(),
    type_id::get_type_id<Velocity>()
});

rv.for_each([](entity e) {
    auto* p = rv.get_ptr<Position>(e);
    auto* v = rv.get_ptr<Velocity>(e);
    p->x += v->vx;
});
```

## Exclusion view

```cpp
// Entities that have Position but not Velocity
auto rv = mgr.runtime_view_create(
    { type_id::get_type_id<Position>() },
    { type_id::get_type_id<Velocity>() }
);

rv.for_each([](entity e) {
    // process entities that only have Position
});
```

## Interfaces

| Interface | Description |
|------|------|
| `runtime_view_create({ids...})` | Create a runtime view; pass the list of component type_ids that must be owned |
| `runtime_view_create({ids}, {exclude_ids})` | Create an exclusion-style runtime view |
| `runtime_view_create_from_terms(terms)` | Create a view via `runtime_term`, supporting OR / OPTIONAL / NOT |
| `for_each(func)` | Iterate all matching entities; the callback receives an `entity` or no arguments |
| `for_each_typed<Ts...>(func)` | Iterate and pass component references; the callback receives `entity, Ts&...` or `Ts&...` |
| `for_each_paged(offset, limit, func)` | Paged iteration |
| `for_each_changed(func)` | Iterate entities changed since the previous call |
| `size()` | Number of hit entities |
| `count()` | Exact number of hits |
| `empty()` | Whether the view is empty |
| `contains(entity)` | Check whether an entity matches the query |
| `get_ptr<T>(entity)` | Get the component pointer of an entity (returns `nullptr` if the component is absent; does not check whether the entity belongs to this view) |
| `get_first_entity()` | Return the first matching entity |
| `sort_by_component<T>(cmp)` | Sort by component value; results are stored in `sorted_entities_` |
| `get_sorted_entities()` | Get the sorted entity list (`const dense<entity>&`; requires `sort_by_component` to be called first) |
| `changed()` | Detect whether the component pool version has changed |
| `reset_change_tracking()` | Reset the change-detection baseline |
| `begin()` / `end()` | Iterators, supporting range-for |
| `rebuild()` | Reselect the smallest set (call after the number of components changes) |

> `get_component_mask(entity)` and `get_component_bit<T>()` are methods of `manager`, see [](manager) and §7.1.

## No upper limit on component types

The number of component types is not limited to 64. `get_component_bit<T>()` is only used for the first mask block, and returns 0 when type_id > 64; such components can still be added and queried normally, and participate in matching for all views/groups (`view` / `group` / `owning_group` / `reorder_group` / `runtime_view` / `view(without)`). Use `get_component_mask_block(entity, block)` to read other mask blocks.

```cpp
ecs::manager mgr;

// Assume more than 64 component types have been registered; CompA has type_id = 64, CompB has type_id = 65
mgr.add(e1, CompA{});
mgr.add(e2, CompB{});
mgr.add(e3, CompA{});
mgr.add(e3, CompB{});

// CompB is beyond 64, get_component_bit returns 0, but queries still work
auto rv = mgr.runtime_view_create({
    type_id::get_type_id<CompA>(),
    type_id::get_type_id<CompB>()
});
rv.for_each([](entity e) { /* hits e3 */ });

// group / view(without) likewise support component types beyond 64
auto g = mgr.group<CompA, CompB>();
mgr.view<CompA>(ecs::without<CompB>).for_each([](CompA&) {});
```

## for_each_typed — passing component references

`for_each` only passes back `entity`, so you must call `get_ptr` manually to obtain components. `for_each_typed<Ts...>` passes component references directly back; the order of `Ts` corresponds to the order of the type_ids passed to `runtime_view_create`.

```cpp
auto rv = mgr.runtime_view_create({
    type_id::get_type_id<Position>(),
    type_id::get_type_id<Velocity>()
});

// The callback receives entity + component references
rv.for_each_typed<Position, Velocity>([](entity e, Position& p, Velocity& v) {
    p.x += v.dx;
});

// The entity argument may also be omitted
rv.for_each_typed<Position>([](Position& p) {
    p.x += 1;
});
```

## for_each_paged — paged iteration

```cpp
auto rv = mgr.runtime_view_create({type_id::get_type_id<Position>()});

// 100 per page; process the second page
rv.for_each_paged(100, 100, [](entity e) {
    // process the entity
});
```

## Change detection

Changes are detected through component pool version numbers. The first call to `reset_change_tracking` records the baseline, and `changed` compares the current version with the baseline.

```cpp
auto rv = mgr.runtime_view_create({type_id::get_type_id<Position>()});

rv.reset_change_tracking();      // record baseline
// ... modify components ...
if (rv.changed()) {              // true if the version changed
    rv.for_each_changed([](entity e) {
        // iterate all matching entities (not incremental; full iteration)
    });
    // for_each_changed resets change tracking
}
```

## sort_by_component — sort by component

```cpp
auto rv = mgr.runtime_view_create({type_id::get_type_id<Position>()});

rv.sort_by_component<Position>([](const Position& a, const Position& b) {
    return a.x < b.x;  // ascending
});

// The sorted result is cached in the view
for (const auto& e : rv.get_sorted_entities()) {
    auto* p = mgr.get_ptr<Position>(e);
    // process in ascending x order
}
```

## count — exact number of hits

```cpp
auto rv = mgr.runtime_view_create({
    type_id::get_type_id<Position>(),
    type_id::get_type_id<Velocity>()
});

size_t n = rv.count();  // exact match count, computed by iteration
```

## iterator — iterators

```cpp
auto rv = mgr.runtime_view_create({type_id::get_type_id<Position>()});

// range-for
for (auto it = rv.begin(); it != rv.end(); ++it) {
    entity e = *it;
    auto* p = mgr.get_ptr<Position>(e);
}

// equivalent to
for (entity e : rv) {
    // process e
}
```

## runtime_term — OR / OPTIONAL / NOT queries

Construct query conditions via `runtime_term`, supporting OR (union), NOT (exclusion), and OPTIONAL operations.

```cpp
class_pool<ecs::runtime_term> terms;
// AND: op=0
terms.emplace_back(ecs::runtime_term{type_id::get_type_id<Position>(), 0, ecs::access_mode::read_write});
// OR: op=1
terms.emplace_back(ecs::runtime_term{type_id::get_type_id<Velocity>(), 1, ecs::access_mode::read_only});
// NOT: op=2
terms.emplace_back(ecs::runtime_term{type_id::get_type_id<Health>(), 2, ecs::access_mode::read_only});
// OPTIONAL: op=3
terms.emplace_back(ecs::runtime_term{type_id::get_type_id<Name>(), 3, ecs::access_mode::read_only});

auto rv = mgr.runtime_view_create_from_terms(std::move(terms));
rv.for_each([](entity e) {
    // hit: has Position OR Velocity, and does not have Health
});
```

| op value | Semantics | Description |
|-------|------|------|
| 0 | AND | Must be owned |
| 1 | OR | Matches at least one OR term |
| 2 | NOT | Must not be owned |
| 3 | OPTIONAL | Optional; does not affect matching |

## access_mode — read/write annotation

`runtime_term.access` annotates the component access mode, used for intent declaration.

```cpp
class_pool<ecs::runtime_term> terms;
terms.emplace_back(ecs::runtime_term{
    type_id::get_type_id<Position>(), 0, ecs::access_mode::read_only});
terms.emplace_back(ecs::runtime_term{
    type_id::get_type_id<Velocity>(), 0, ecs::access_mode::read_write});

auto rv = mgr.runtime_view_create_from_terms(std::move(terms));
```

| Value | Semantics |
|----|------|
| `access_mode::read_only` | Read-only access |
| `access_mode::read_write` | Read/write access |

## Restrictions

| Wrong approach | Problem | Correct approach |
|---------|------|---------|
| Relying on `size()` for an exact value | It returns an upper bound on the main-set size, not the exact match count | Use `count()` for the exact value, or iterate with `for_each` |
| Using `get_component_bit<T>() != 0` to test whether a component exists | Components with type_id > 64 always have a bit of 0 | Use `get_ptr<T>(e) != nullptr` or a view query instead |
| Forgetting `rebuild()` after the number of components changes | The main-set selection may not be optimal | Call `rebuild()` after adding or removing component types |
| Relying on `for_each_changed` for incremental semantics | It performs a full traversal of matching entities, not only changed ones | Change detection only tells you whether *any* change occurred |
| Modifying components after `sort_by_component` without re-sorting | The sort cache becomes inconsistent with the actual data | Call `sort_by_component` again after component changes |
