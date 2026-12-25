---
id: qs_ser_world
title: "Serialization Example 3: ECS World Archive"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 9
icon: S
header: serialization/manager.hpp
---

This example saves entities and components from an `ecs::manager` world into a single archive with world metadata, then restores them into a brand-new `ecs::manager` instance.

## API Overview

| Interface | Purpose |
|---|---|
| `serialize::register_type_name<T>(name)` | Assign a stable cross-archive type name to a component type. |
| `serialize::manager mgr(world)` | Pass an `ecs::manager&` to construct in world-archive mode (`has_world()` is true). |
| `mgr.world()->register_components<Ts...>()` | Declare which component types participate in the world archive. |
| `mgr.set_world_metadata(key, val)` | Write world metadata key/value pairs, read back via `get_metadata(key)`. |
| `mgr.save_world(out)` / `mgr.load_world(data)` | Save the whole world into `out` or restore it from `data`. |

## Complete Example

Header: `serialization/manager.hpp`. The following complete program was compiled and run locally:

```cpp
#include "serialization/manager.hpp"
#include "ecs/manager.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>

struct world_position
{
    float x;
    float y;
};

struct world_health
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
    // 1. Register component fields and stable type names for cross-run saves
    reflect::global().register_type_only<world_position>("world_position");
    reflect::global().register_member_runtime<world_position>("world_position", "x", &world_position::x);
    reflect::global().register_member_runtime<world_position>("world_position", "y", &world_position::y);

    reflect::global().register_type_only<world_health>("world_health");
    reflect::global().register_member_runtime<world_health>("world_health", "hp", &world_health::hp);

    serialize::register_type_name<world_position>("world_position");
    serialize::register_type_name<world_health>("world_health");

    // 2. Build the source world and attach components
    ecs::manager src_world;
    ecs::entity e1 = src_world.create_entity();
    ecs::entity e2 = src_world.create_entity();

    (void)src_world.add(e1, world_position{10.0f, 20.0f});
    (void)src_world.add(e1, world_health{100});
    (void)src_world.add(e2, world_position{30.0f, 40.0f});

    // 3. Save the whole world with metadata and checksums
    serialize::manager saver(src_world);
    check(saver.has_world(), "world mode enabled by constructor");
    saver.world()->register_components<world_position, world_health>();
    saver.set_format(serialize::archive_format::protobuf)
         .set_checksum(true);

    check(saver.set_world_metadata("scene", "level_01").ok(), "write world metadata");

    std::string archive_bytes;
    check(saver.save_world(archive_bytes).ok(), "save whole world");
    std::printf("archive size: %zu bytes\n", archive_bytes.size());

    // 4. Load into a fresh world
    ecs::manager dst_world;
    serialize::manager loader(dst_world);
    loader.world()->register_components<world_position, world_health>();
    check(loader.load_world(archive_bytes).ok(), "load whole world");

    check(dst_world.view<world_position>().size() == 2, "restored 2 position components");
    check(dst_world.view<world_health>().size() == 1, "restored 1 health component");

    const std::string* scene = loader.world()->get_metadata("scene");
    check(scene != nullptr && *scene == "level_01", "world metadata restored");

    std::printf("ECS world archive example passed\n");
    return 0;
}
```

## Usage Notes

- Both saver and loader call `world()->register_components<Ts...>()` with the same component type list.
- Read world metadata on load with `loader.world()->get_metadata(key)`, which returns `const std::string*` (`nullptr` when absent).
- Use separate `ecs::manager` instances for saving and loading to avoid overwriting the source world.

## See Also

[Quick Start](quickstart), [Serialization Example 1: JSON Objects & Error Handling](qs_ser_json), [Serialization Example 2: Formats, Arrays & Files](qs_ser_fmt), [serialization](serialization), [manager](manager).
