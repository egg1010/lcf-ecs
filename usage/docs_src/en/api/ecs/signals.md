---
id: signals
title: "signals — Lifecycle signals"
band: api
group: ecs
group_title: "ECS 实体组件系统"
group_title_en: "ECS"
band_title: "库接口"
band_title_en: "Library API"
order: 8
icon:
header: "ecs/manager.hpp"
---
Two-layer architecture: **immediate signals** (function-pointer callbacks) + **deferred signals** (ring buffer + overflow chain, batch processing).

Events with registered immediate callbacks fire synchronously; those without a registered callback are handled by `flush_*_signals`.

## Entity-level immediate signals

Callbacks fire immediately when an entity is created/destroyed. Context is passed through `void* user_data`.

**Interfaces:**

| Interface | Description |
|------|------|
| `set_on_entity_created(fn, user_data)` | Bind the entity-created callback: `void fn(entity, void* user_data)` |
| `set_on_entity_destroyed(fn, user_data)` | Bind the entity-destroyed callback: `void fn(entity, void* user_data)` |

```cpp
ecs::manager mgr;
mgr.preallocate_entities(100);

int created = 0, destroyed = 0;

// Captureless lambdas (convertible to function pointers)
auto on_created = [](entity e, void* data) noexcept {
    (*static_cast<int*>(data)) += 1;
};
auto on_destroyed = [](entity e, void* data) noexcept {
    (*static_cast<int*>(data)) += 1;
};

mgr.set_on_entity_created(+on_created, &created);
mgr.set_on_entity_destroyed(+on_destroyed, &destroyed);

entity e1 = mgr.create_entity();  // created == 1
entity e2 = mgr.create_entity();  // created == 2
mgr.delete_entity(e1);           // destroyed == 1
```

> **Note:** The callback must have the signature `void (*)(entity, void*) noexcept`. Use `+` to convert a captureless lambda into a function pointer.

## Component-level immediate signals

Callbacks fire immediately when a component is added/removed. The callback receives the entity, the component pointer, and `user_data`, and can modify component data directly inside the callback.

**Interfaces:**

| Interface | Description |
|------|------|
| `set_on_add<T>(fn, user_data)` | Bind the add callback for component T: `void fn(entity, void* component, void* user_data)` |
| `set_on_remove<T>(fn, user_data)` | Bind the remove callback for component T: `void fn(entity, void* component, void* user_data)` |

```cpp
ecs::manager mgr;
mgr.preallocate_entities(100);

int add_count = 0, remove_count = 0;

auto on_add = [](entity e, void* comp, void* data) noexcept {
    (*static_cast<int*>(data)) += 1;
    auto* pos = static_cast<Position*>(comp);
    pos->x = 100;  // modify the component directly
};
auto on_remove = [](entity e, void* comp, void* data) noexcept {
    (*static_cast<int*>(data)) += 1;
};

mgr.set_on_add<Position>(+on_add, &add_count);
mgr.set_on_remove<Position>(+on_remove, &remove_count);

entity e = mgr.create_entity();
mgr.add(e, Position{1, 2});        // add_count == 1, Position.x changed to 100
mgr.add(e, Position{3, 4});        // overwrite: falls back to on_remove(old) + on_add(new) when on_modify is not registered
mgr.hard_remove<Position>(e);      // remove_count == 2 (overwrite 1 + hard_remove 1)
```

> **Note:** The component pointer is valid during the callback and can be used to read or modify component data. `hard_remove` triggers `on_remove`; `soft_remove` only logically hides the component (it is not destroyed at that time), and **does not trigger** `on_remove` nor enter the deferred queue; the old object is destroyed later when its dead slot is reused and overwritten by `add` or reclaimed by `compact`.

## Overwrite and on_modify

Adding the same component to the same entity again is called an overwrite. The overwrite semantics are determined by whether `on_modify` is registered:

- **`on_modify<T>` registered**: the overwrite triggers only `on_modify`, not `on_remove`/`on_add`.
- **`on_modify<T>` not registered**: the overwrite falls back to `on_remove` (old component) + `on_add` (new component).

| Interface | Description |
|------|------|
| `set_on_modify<T>(fn, user_data)` | Bind the overwrite callback for component T: `void fn(entity, void* component, void* user_data)` |

```cpp
ecs::manager mgr;
mgr.preallocate_entities(10);
int add_cnt = 0, remove_cnt = 0, modify_cnt = 0;
mgr.set_on_add<Position>(+[](entity, void*, void* d) noexcept { (*static_cast<int*>(d))++; }, &add_cnt);
mgr.set_on_remove<Position>(+[](entity, void*, void* d) noexcept { (*static_cast<int*>(d))++; }, &remove_cnt);
mgr.set_on_modify<Position>(+[](entity, void*, void* d) noexcept { (*static_cast<int*>(d))++; }, &modify_cnt);

entity e = mgr.create_entity();
mgr.add(e, Position{1, 0});   // add_cnt == 1
mgr.add(e, Position{2, 0});   // modify_cnt == 1, add_cnt/remove_cnt unchanged
```

> **Don't:** use `on_add` to distinguish a new add from an overwrite. Once `on_modify` is registered, the overwrite path no longer goes through `on_add`.

## Entity-level deferred signals

Entity create/destroy events are pushed into a ring buffer and processed in batch when `flush_entity_signals` is called. Suitable for batch synchronization and scenarios that avoid reentrancy.

**Interfaces:**

| Interface | Description |
|------|------|
| `flush_entity_signals(handler)` | Process all pending entity signals in batch: `handler(uint32_t type, uint32_t entity_idx)` |
| `has_pending_entity_signals()` | Whether there are pending entity signals |

**Signal types:**
- `type=0`: entity created
- `type=1`: entity destroyed

```cpp
ecs::manager mgr;
mgr.preallocate_entities(100);

entity e1 = mgr.create_entity();  // pushed into the buffer
entity e2 = mgr.create_entity();  // pushed into the buffer
mgr.delete_entity(e1);           // pushed into the buffer

int created = 0, destroyed = 0;

// Batch processing
mgr.flush_entity_signals([&](uint32_t type, uint32_t entity_idx) {
    if (type == 0)
        created += 1;
    else if (type == 1)
        destroyed += 1;
});

// created == 2, destroyed == 1
assert(!mgr.has_pending_entity_signals());
```

> **Buffer capacity:** 1024 entries (a power of two). When the buffer is full, events move into internal overflow storage and `flush` consumes them too — nothing is dropped silently; use `has_pending_*_signals()` to tell whether signals are still pending.

## Component-level deferred signals

Component add/remove events are pushed into a ring buffer and processed in batch when `flush_component_signals` is called.

**Interfaces:**

| Interface | Description |
|------|------|
| `flush_component_signals(handler)` | Process all pending component signals in batch: `handler(uint32_t type, uint32_t entity_idx, uint32_t component_id)` |
| `has_pending_component_signals()` | Whether there are pending component signals |

**Signal types:**
- `type=0`: component added
- `type=1`: component removed

```cpp
ecs::manager mgr;
mgr.preallocate_entities(100);

entity e = mgr.create_entity();
mgr.add(e, Position{1, 2});    // pushed into the buffer
mgr.add(e, Velocity{10, 20});  // pushed into the buffer
mgr.add(e, Health{100, 100});  // pushed into the buffer
mgr.hard_remove<Position>(e);  // pushed into the buffer

int added = 0, removed = 0;

mgr.flush_component_signals([&](uint32_t type, uint32_t entity_idx, uint32_t component_id) {
    if (type == 0)
        added += 1;
    else if (type == 1)
        removed += 1;
});

// added == 3, removed == 1
assert(!mgr.has_pending_component_signals());
```

## Immediate vs deferred callbacks

After an immediate callback is registered, the corresponding event fires synchronously:

- After `set_on_add<T>` is registered: `add` triggers `on_add` synchronously.
- After `set_on_remove<T>` is registered: `hard_remove` triggers `on_remove` synchronously.
- After `set_on_entity_created` is registered: `create_entity` fires synchronously.
- After `set_on_entity_destroyed` is registered: `delete_entity` fires synchronously.

```cpp
ecs::manager mgr;
mgr.preallocate_entities(10);
int add_cb = 0;
mgr.set_on_add<Position>(+[](entity, void*, void* d) noexcept { (*static_cast<int*>(d))++; }, &add_cb);

entity e = mgr.create_entity();
mgr.add(e, Position{1, 0});   // add_cb == 1, not enqueued

int add_sig = 0;
mgr.flush_component_signals([&](uint32_t type, uint32_t, uint32_t) noexcept {
    if (type == 0) ++add_sig;
});
// add_sig == 0 (immediate callback already registered; not enqueued again)
```

> **Don't:** subscribe an immediate callback for an event and also expect `flush` to receive it. The design is mutually exclusive — an event takes only one path.

## Signal switches and overflow

**Signal switches** control whether deferred queues enqueue (they do not affect immediate callbacks):

| Interface | Description |
|------|------|
| `disable_comp_signals()` / `enable_comp_signals()` | Disable/enable enqueuing of component deferred signals |
| `disable_entity_signals()` / `enable_entity_signals()` | Disable/enable enqueuing of entity deferred signals |

**Overflow handling:** When the ring buffer is full, events move into internal overflow storage; `flush_*_signals` consumes both in one pass (the main buffer first, then the overflow part) and does not drop them silently. No overflow-counter interface is provided; use `has_pending_*_signals()` to tell whether pending signals remain.

```cpp
ecs::manager mgr;
mgr.disable_entity_signals();
auto e1 = mgr.create_entity();   // not enqueued
mgr.enable_entity_signals();
auto e2 = mgr.create_entity();   // enqueued
// has_pending_entity_signals() == true
```

> **Don't:** keep enqueuing for a long time without flushing, letting pending signals pile up.

## Component cleanup in delete_entity

`delete_entity` first iterates all components on the entity to trigger cleanup, then destroys the entity:

- Components with `on_remove<T>` registered: `on_remove` is triggered synchronously.
- Components without `on_remove<T>` registered: a remove signal is enqueued to the component deferred queue.

```cpp
ecs::manager mgr;
mgr.preallocate_entities(10);
int pos_removed = 0;
mgr.set_on_remove<Position>(+[](entity, void*, void* d) noexcept { (*static_cast<int*>(d))++; }, &pos_removed);

entity e = mgr.create_entity();
mgr.add(e, Position{1, 0});
mgr.add(e, Velocity{2, 0});   // Velocity has no on_remove registered
mgr.delete_entity(e);         // pos_removed == 1; Velocity remove signal enqueued

int removed_sig = 0;
mgr.flush_component_signals([&](uint32_t type, uint32_t, uint32_t) noexcept {
    if (type == 1) ++removed_sig;
});
// removed_sig == 1 (Velocity)
```

> **Don't:** access an already-destroyed entity inside an `on_remove` callback. The callback fires before the entity is destroyed, so the entity is still valid at that point; the entity is destroyed only after the callback returns.
>
> **Suggested flush order:** call `flush_component_signals` before `flush_entity_signals`. Component remove signals are enqueued before the entity is destroyed, so consuming component signals first avoids misattribution caused by entity id reuse.

## Immediate vs deferred signal selection guide

| Scenario | Recommended | Reason |
|------|----------|------|
| Logging/debugging | Immediate signals | Output is needed immediately; deferral is meaningless |
| Data validation | Immediate signals | Validation is needed at the moment the component is written |
| Network synchronization | Deferred signals | Batch sending reduces network overhead |
| Physics/render callbacks | Deferred signals | Avoid triggering reentrancy in the middle of ECS operations |
| File persistence | Deferred signals | Batch writing reduces I/O |
| Third-party integration | Deferred signals | Decouples ECS internal state from external systems |

## Restrictions

| Wrong approach | Problem | Correct approach |
|---------|------|---------|
| Adding/removing entities or components inside an immediate signal callback | May cause reentrancy | Use deferred signals and handle them during flush; flush has reentrancy protection and a budget limit |
| Assuming the deferred signal buffer is unbounded | The ring buffer holds a fixed 1024 entries; overflow goes to internal storage and piles up if it is not consumed for a long time | Flush regularly and bound the event volume per frame |
| Forgetting to `flush` deferred signals | Events pile up in the buffer and chain unprocessed | Call `flush_*_signals` at the start or end of each frame |
| Using a capturing lambda as an immediate signal callback | It cannot be converted to a function pointer | Use a captureless lambda + `user_data` to pass context |
| Expecting `soft_remove` to trigger `on_remove` | `soft_remove` only hides logically; it neither destroys nor triggers | Use `hard_remove` when a callback is needed |
| Both registering an immediate callback for an event and waiting for flush | The mutually exclusive design never notifies twice; flush does not receive that event | Pick one: register a callback for immediate behavior, or don't register for batch behavior |
| Accessing a destroyed entity inside an `on_remove` callback | The entity is destroyed only after the callback returns; inside the callback you see the pre-destruction state | You may safely read components inside the callback, but don't rely on the entity remaining valid afterwards |
| Pointing `user_data` at a local variable and letting it go out of scope | The callback holds a dangling pointer; later triggers write to wild memory and corrupt adjacent stack variables | Unbind before the block ends with `set_on_*(nullptr, nullptr)`, or point `user_data` at an object with a sufficiently long lifetime |
