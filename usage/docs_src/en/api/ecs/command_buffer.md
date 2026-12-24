---
id: command_buffer
title: "command_buffer — Deferred structural changes"
band: api
group: ecs
group_title: "ECS 实体组件系统"
group_title_en: "ECS"
band_title: "库接口"
band_title_en: "Library API"
order: 7
icon:
header: "ecs/command/command_buffer.hpp"
---
Structural changes such as adding/removing components and destroying entities are staged and applied to the manager all at once on `flush`. Suitable for batch submission at frame end and deferred execution in the main loop.

> For deletion during iteration inside a single `view`, you can use `for_each` directly (it natively supports adding/removing components and destroying entities during iteration; changes are applied after the iteration ends) and do not need `command_buffer`. For batch deletions or cross-view changes during iteration, prefer `command_buffer` with deferred submission to keep iteration performance; it also serves deferred batch operations across frames.

## Usage

```cpp
ecs::manager mgr;
auto a = mgr.create_entity();
auto b = mgr.create_entity();
auto c = mgr.create_entity();
mgr.add(a, Position{1, 0, 0});

// Create a command_buffer
auto cb = mgr.create_command_buffer();

// Record commands (not executed immediately)
cb.add_component<Position>(b, Position{2, 0, 0});
cb.add_component<Velocity>(a, Velocity{10, 0, 0});
cb.remove_component<Position>(a);
cb.delete_entity(c);

// State is unchanged before flush
// mgr.get_ptr<Position>(b) == nullptr
// mgr.get_ptr<Position>(a) != nullptr

// Apply all at once
cb.flush();

// After flush
// mgr.get_ptr<Position>(b) != nullptr, x == 2.0f
// mgr.get_ptr<Velocity>(a) != nullptr
// mgr.get_ptr<Position>(a) == nullptr
// !mgr.is_entity_valid(c)
```

**Interfaces:**

| Interface | Description |
|------|------|
| `create_command_buffer()` | Manager factory method; returns a command_buffer bound to this manager |
| `deferred_entity create_entity()` | Record a create-entity command; returns a placeholder entity id |
| `entity resolve(deferred_entity)` | Query the real entity corresponding to a placeholder entity; returns an invalid entity if not yet replayed, if creation failed, or if the entity has been deleted |
| `add_component<T>(entity/deferred_entity, T&&)` | Record an add-component command |
| `add_component_batch<T>(entities, components)` | Record a batch add-component command |
| `remove_component<T>(entity/deferred_entity)` | Record a remove-component command (soft_remove semantics) |
| `remove_component_batch<T>(entities)` | Record a batch remove-component command |
| `add_def_component(entity/deferred_entity, def_id/name, data)` | Record an add-def-component command |
| `delete_entity(entity/deferred_entity)` | Record a delete-entity command |
| `preallocate(n)` | Reserve command buffer capacity to avoid reallocation while recording |
| `capacity()` | Current command buffer capacity |
| `operating_message flush()` | Apply all commands in recorded order, then clear them; successful commands are retained, and the first error is returned on failure |
| `clear()` | Clear all unapplied commands and the placeholder mapping; old `deferred_entity` values become invalid |
| `size()` | Number of unapplied commands |
| `empty()` | Whether it is empty |

## Restrictions

| Wrong approach | Problem | Correct approach |
|---------|------|---------|
| Using `entity.is_valid()` after `flush` to determine whether an entity was destroyed | `delete_entity` takes the argument by value, so it modifies a copy | Check with `mgr.is_entity_valid(entity)` |
| Continuing to use the handle of a destroyed entity after `flush` | The version has expired; operations are invalid | Re-acquire a valid entity after `flush` |
| Using a command_buffer across managers | The apply function is bound to the manager at creation time | Create a command_buffer independently for each manager |
| Recording new commands into the same command_buffer during `flush` | The buffer is cleared when `flush` finishes, so new commands are lost | Record new commands only after `flush` completes |
