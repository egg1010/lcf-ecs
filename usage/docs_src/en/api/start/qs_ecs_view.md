---
id: qs_ecs_view
title: "ECS Example 2: Views & Groups"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 2
icon: W
header: ecs/manager.hpp
---

This example demonstrates multi-component views, `ecs::without` exclusions, optional component pointers, `view_filtered` predicates, and cached `group` result sets.

## API Overview

| Interface | Purpose |
|---|---|
| `mgr.view<Ts...>()` | Return a view over entities owning all components `Ts...`. |
| `view.for_each(fn)` | Invoke `fn` for each matching entity; an `ecs::entity` parameter can be listed first. |
| `mgr.view<T>(ecs::without<U>)` | Match entities with `T` and without `U` (`ecs::without` is an inline constant object; no braces). |
| `view.include_optional_component<U>()` | Append optional component `U`; its callback parameter is `U*` (`nullptr` when absent). |
| `mgr.view_filtered<T>(pred)` / `view.rebuild()` | Filter by predicate `pred`; call `rebuild` after changing filter criteria. |
| `mgr.group<Ts...>()` / `group.rebuild()` | Get the group matching `Ts...`; call `rebuild` after component membership changes. |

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

struct static_body
{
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
    ecs::entity e1 = mgr.create_entity();
    ecs::entity e2 = mgr.create_entity();
    ecs::entity e3 = mgr.create_entity();

    (void)mgr.add(e1, position{0.0f, 0.0f});
    (void)mgr.add(e1, velocity{1.0f, 1.0f});
    (void)mgr.add(e1, health{100});

    (void)mgr.add(e2, position{5.0f, 5.0f});
    (void)mgr.add(e2, velocity{2.0f, 2.0f});

    (void)mgr.add(e3, position{8.0f, 8.0f});
    (void)mgr.add(e3, static_body{});

    // Multi-component view: visits only entities that own both components
    auto movers = mgr.view<position, velocity>();
    check(movers.size() == 2, "view<position, velocity> matches 2 entities");
    movers.for_each([](position& p, const velocity& v)
    {
        p.x += v.vx;
        p.y += v.vy;
    });
    check(mgr.get_ptr<position>(e1)->x == 1.0f, "e1 position.x becomes 1 after move");

    // Exclusion view: skip entities carrying static_body
    std::size_t visited = 0;
    auto movable = mgr.view<position>(ecs::without<static_body>);
    movable.for_each([&](position&)
    {
        ++visited;
    });
    check(visited == 2, "2 entities remain after excluding static_body");

    // Chain an optional component: its pointer is nullptr when absent
    std::size_t with_hp = 0;
    auto optional_view = mgr.view<position, velocity>()
                             .include_optional_component<health>();
    optional_view.for_each([&](position&, velocity&, health* h)
    {
        if (h != nullptr)
        {
            ++with_hp;
        }
    });
    check(with_hp == 1, "among dual-component entities only e1 has health");

    // Filtered view: call rebuild after filter criteria change
    auto fast = mgr.view_filtered<position>([](const position& p)
    {
        return p.x >= 3.0f;
    });
    fast.rebuild();
    check(fast.size() == 2, "filtered view matches e2 and e3");

    // Group caches matched entities; rebuild refreshes after component changes
    auto group = mgr.group<position, velocity>();
    check(group.size() == 2, "group initially holds 2 entities");
    (void)mgr.add(e3, velocity{3.0f, 3.0f});
    group.rebuild();
    check(group.size() == 3, "group holds 3 entities after rebuild");

    std::printf("View and group example passed\n");
    return 0;
}
```

## Usage Notes

- A view's `size()` returns the number of currently matched entities.
- Write exclusion tags as `ecs::without<Component>`; it is a `constexpr` variable template, not a function call.
- Optional-component callbacks receive primary component references first, followed by optional component pointers.

## See Also

[Quick Start](quickstart), [ECS Example 1: Entities & Components](qs_ecs_entity), [ECS Example 3: Command Buffer & Deferred Changes](qs_ecs_cmd), [views](views), [groups](groups), [view_tags](view_tags).
