---
id: qs_ecs_entity
title: "ECS Example 1: Entities & Components"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 1
icon: E
header: ecs/manager.hpp
---

This example covers entity lifecycle and component access on `ecs::manager`: preallocating entity slots, creating single and batched entities, adding and removing components, pointer access, ownership queries, and entity deletion.

## API Overview

| Interface | Purpose |
|---|---|
| `mgr.preallocate_entities(n)` | Preallocate entity capacity so later creation reuses slots. |
| `mgr.create_entity()` | Create one entity and return an `ecs::entity` handle. |
| `mgr.create_entities(count, dense)` | Create `count` entities into container `dense`; returns `operating_message`. |
| `mgr.add(e, comp)` | Attach a component to an entity; returns `operating_message`. |
| `mgr.get_ptr<T>(e)` | Return pointer `T*` to the component, or `nullptr` if not present. |
| `mgr.has_component<T>(e)` / `mgr.has_all_components<T...>(e)` | Test whether an entity holds a single component or all listed components. |
| `mgr.hard_remove<T>(e)` | Immediately remove component `T`; returns `operating_message`. |
| `mgr.delete_entity(e)` / `mgr.is_entity_valid(e)` | Destroy an entity and check whether its handle is still valid. |

## Complete Example

Header: `ecs/manager.hpp`. The following complete program was compiled and run locally:

```cpp
#include "ecs/manager.hpp"
#include "part/dense.hpp"
#include <cstdio>
#include <cstdlib>

struct position
{
    float x;
    float y;
};

struct velocity
{
    float vx;
    float vy;
};

void check(bool ok, const char* label)
{
    if (!ok)
    {
        std::printf("failed: %s\n", label);
        std::exit(1);
    }
}

int main()
{
    ecs::manager mgr;
    mgr.preallocate_entities(256);

    // Create one entity and attach components to it
    ecs::entity hero = mgr.create_entity();
    check(hero.is_valid(), "create_entity returns a valid handle");
    check(mgr.add(hero, position{10.0f, 20.0f}).ok(), "add position");
    check(mgr.add(hero, velocity{1.0f, 2.0f}).ok(), "add velocity");

    // Read and modify a component through its pointer
    position* p = mgr.get_ptr<position>(hero);
    check(p != nullptr, "get_ptr is non-null");
    p->x += 5.0f;
    check(p->x == 15.0f, "position update takes effect");

    // Inspect component ownership
    check(mgr.has_component<position>(hero), "has_component matches");
    check(mgr.has_all_components<position, velocity>(hero), "has_all_components matches");

    // Create a batch of entities at once
    dense<ecs::entity> soldiers;
    check(mgr.create_entities(4, soldiers).ok(), "create 4 entities in batch");
    check(soldiers.size() == 4, "batch size is 4");

    // Remove a component and destroy the entity
    check(mgr.hard_remove<velocity>(hero).ok(), "remove velocity");
    check(!mgr.has_component<velocity>(hero), "velocity no longer present");
    check(mgr.delete_entity(hero).ok(), "delete hero");
    check(!mgr.is_entity_valid(hero), "handle invalid after deletion");

    for (ecs::entity e : soldiers)
    {
        check(mgr.delete_entity(e).ok(), "clean up batch entity");
    }

    std::printf("Entity and component example passed\n");
    return 0;
}
```

## Usage Notes

- Mutating APIs return `operating_message`; check success with `.ok()`.
- `get_ptr<T>` returns a writable pointer; writing through it updates the component in place.
- Once an entity is deleted its `ecs::entity` handle becomes invalid and `is_entity_valid` returns `false`.

## See Also

[Quick Start](quickstart), [ECS Example 2: Views & Groups](qs_ecs_view), [ECS Example 3: Command Buffer & Deferred Changes](qs_ecs_cmd), [manager](manager), [entity](entity), [single_class_set](single_class_set).
