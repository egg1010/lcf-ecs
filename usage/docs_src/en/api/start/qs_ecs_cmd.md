---
id: qs_ecs_cmd
title: "ECS Example 3: Command Buffer & Deferred Changes"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 3
icon: C
header: ecs/manager.hpp
---

This example demonstrates deferring component additions, removals, and entity deletions with `ecs::command_buffer`, plus performing structural changes safely inside `view::for_each`.

## API Overview

| Interface | Purpose |
|---|---|
| `mgr.create_command_buffer()` | Create a deferred `ecs::command_buffer`. |
| `cb.add_component<T>(e, comp)` | Queue adding component `T` to entity `e`; returns `operating_message`. |
| `cb.remove_component<T>(e)` | Queue removing component `T`; returns `operating_message`. |
| `cb.delete_entity(e)` | Queue deleting entity `e`; returns `operating_message`. |
| `cb.size()` / `cb.flush()` | Query queued command count and execute them all with `flush()`. |
| `mgr.view<T>().for_each(fn)` | Iterate entities with component `T`; entity deletion and component removal inside iteration are applied after the iteration finishes. |

## Complete Example

Header: `ecs/manager.hpp`. The following complete program was compiled and run locally:

```cpp
#include "ecs/manager.hpp"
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

struct health
{
    int hp;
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

    ecs::entity a = mgr.create_entity();
    ecs::entity b = mgr.create_entity();
    ecs::entity dead = mgr.create_entity();

    (void)mgr.add(a, position{1.0f, 1.0f});
    (void)mgr.add(b, position{2.0f, 2.0f});
    (void)mgr.add(b, health{10});
    (void)mgr.add(dead, position{3.0f, 3.0f});
    (void)mgr.add(dead, health{0});

    // Command buffer: queue changes first and apply them together on flush
    ecs::command_buffer cb = mgr.create_command_buffer();
    (void)cb.add_component<velocity>(a, velocity{4.0f, 5.0f});
    (void)cb.remove_component<health>(b);
    (void)cb.delete_entity(dead);
    check(cb.size() == 3, "command buffer records 3 commands");
    check(!mgr.has_component<velocity>(a), "component not added before flush");

    check(cb.flush().ok(), "flush succeeds");
    check(mgr.has_component<velocity>(a), "a has velocity after flush");
    check(!mgr.has_component<health>(b), "b loses health after flush");
    check(!mgr.is_entity_valid(dead), "dead is destroyed after flush");

    // Structural changes inside view iteration are deferred to the end of iteration
    (void)mgr.add(b, health{0});
    mgr.view<health>().for_each([&](ecs::entity e, health& h)
    {
        if (h.hp <= 0)
        {
            (void)mgr.hard_remove<health>(e);
        }
    });
    check(!mgr.has_component<health>(b), "hard_remove inside iteration takes effect");

    std::printf("Command buffer example passed\n");
    return 0;
}
```

## Usage Notes

- Commands are recorded without taking effect until `flush()`, verifiable via `has_component` and `is_entity_valid`.
- `flush()` returns an `operating_message`; check `.ok()` to confirm batch execution succeeded.
- If a view callback's first parameter is `ecs::entity`, component references follow starting from the second parameter.

## See Also

[Quick Start](quickstart), [ECS Example 1: Entities & Components](qs_ecs_entity), [ECS Example 2: Views & Groups](qs_ecs_view), [command_buffer](command_buffer), [views](views), [manager](manager).
