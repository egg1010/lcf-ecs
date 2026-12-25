---
id: quickstart
title: "Quick Start"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 0
icon: ★
---

LCF-ECS is a C++20 header-only library made of four independent libraries: **ECS** (entities and components), **Reflection**, **Serialization**, and **Thread** (tag-driven multithreaded scheduling). Add the repository's `include/` directory to your include search path; optional build-time switches are documented in [Configuration](config).

Each section below gives a complete `main()` program verified by compiling and running with clang++ and g++. The sidebar's **Quick Start** group also provides three focused step-by-step examples per module.

## Example Directory

| Module | Example 1 | Example 2 | Example 3 | Full API Reference |
|---|---|---|---|---|
| ECS | [Entities & Components](qs_ecs_entity) | [Views & Groups](qs_ecs_view) | [Command Buffer](qs_ecs_cmd) | [ecs::manager](manager) |
| Reflection | [Fields & Arrays](qs_ref_field) | [Method Invocation](qs_ref_method) | [Enums, Inheritance & Freeze](qs_ref_enum) | [Reflection](reflection_usage) |
| Serialization | [JSON & Errors](qs_ser_json) | [Formats & Files](qs_ser_fmt) | [World Archive](qs_ser_world) | [Serialization](serialization) |
| Thread | [Tasks & Instances](qs_th_task) | [Ranges & Posting](qs_th_range) | [Async Slots](qs_th_async) | [Thread Module](thread_manager) |

## ECS: create entities and iterate components

```cpp
#include "ecs/manager.hpp"
#include <cstdio>

struct Position
{
    float x;
    float y;
};

struct Velocity
{
    float dx;
    float dy;
};

int main()
{
    ecs::manager mgr;
    mgr.preallocate_entities(256);

    ecs::entity hero = mgr.create_entity();
    (void)mgr.add(hero, Position{10.0f, 20.0f});
    (void)mgr.add(hero, Velocity{2.0f, 3.0f});

    mgr.view<Position, Velocity>().for_each(
        [](Position& p, const Velocity& v)
        {
            p.x += v.dx;
            p.y += v.dy;
        });

    Position* p = mgr.get_ptr<Position>(hero);
    if (p != nullptr)
    {
        std::printf("pos = (%.1f, %.1f)\n", p->x, p->y);
    }

    (void)mgr.delete_entity(hero);
    return (p != nullptr) ? 0 : 1;
}
```

Header: `ecs/manager.hpp`, namespace: `ecs`.

- `create_entity` returns an `ecs::entity` handle checked with `is_valid()`.
- Use `add` and `get_ptr<T>` to attach and access components, and `has_all_components<T...>` to test ownership.
- `view<Ts...>().for_each(...)` iterates entities owning all listed components.

More examples: [Entities & Components](qs_ecs_entity), [Views & Groups](qs_ecs_view), [Command Buffer](qs_ecs_cmd).

## Reflection: register types and access fields by name

```cpp
#include "reflection/manager.hpp"
#include <cstdio>
#include <tuple>

struct Vec3
{
    float x;
    float y;
    float z;
};

int main()
{
    reflect::manager m;
    (void)m.add_type_as<Vec3>("Vec3");
    (void)m.add_fields<Vec3>(std::tuple{
        std::pair{"x", &Vec3::x},
        std::pair{"y", &Vec3::y},
        std::pair{"z", &Vec3::z}
    });

    Vec3 v{1.0f, 2.0f, 3.0f};
    auto q = m.get<Vec3>();

    q.get_by_name<float>(&v, "y") = 20.0f;

    float* missing = q.try_get_by_name<float>(&v, "w");
    if (missing == nullptr)
    {
        std::printf("y = %.1f\n", static_cast<double>(v.y));
    }

    return (missing == nullptr && v.y == 20.0f) ? 0 : 1;
}
```

Header: `reflection/manager.hpp`, namespace: `reflect`.

- `reflect::manager` owns an independent registry; `reflect::global()` is the shared registry read by serialization.
- `add_type_as` names a type and `add_fields` binds member pointers in batch.
- `query_view` offers `get_by_name` and soft-failure `try_get_by_name` (returns `nullptr`).

More examples: [Fields & Arrays](qs_ref_field), [Method Invocation](qs_ref_method), [Enums, Inheritance & Freeze](qs_ref_enum).

## Serialization: objects to JSON and back

```cpp
#include "serialization/manager.hpp"
#include <cstdio>
#include <string>

struct Item
{
    int id;
    float weight;
};

int main()
{
    reflect::global().register_type_only<Item>("Item");
    reflect::global().register_member_runtime<Item>("Item", "id", &Item::id);
    reflect::global().register_member_runtime<Item>("Item", "weight", &Item::weight);

    serialize::manager ser;
    ser.set_format(serialize::archive_format::json)
       .set_checksum(true);

    Item src{7, 1.5f};
    std::string text;
    if (!ser.save_object(text, src).ok())
    {
        return 1;
    }

    Item dst{};
    if (!ser.load_object(text, dst).ok())
    {
        return 2;
    }

    std::printf("id = %d, weight = %.1f\n", dst.id, static_cast<double>(dst.weight));
    return (dst.id == 7 && dst.weight == 1.5f) ? 0 : 3;
}
```

Header: `serialization/manager.hpp`, namespace: `serialize` (field registration lives in `reflect`).

- Register fields on `reflect::global()` first, then create a `serialize::manager`.
- `set_format` selects `json`, `protobuf`, or `flatbuffer`; `load_object` auto-detects the format.
- Calls return `operating_message` (check `.ok()`) and do not throw exceptions.

More examples: [JSON & Errors](qs_ser_json), [Formats & Files](qs_ser_fmt), [World Archive](qs_ser_world).

## Thread: tag-driven multithreaded tasks

```cpp
#include "thread/manager.hpp"
#include <atomic>
#include <cstdio>

struct worker_tag
{
    static constexpr thread::execution_mode mode = thread::execution_mode::ordered;
};

std::atomic<int> g_count{0};

void work()
{
    g_count.fetch_add(1, std::memory_order_relaxed);
}

int main()
{
    thread::manager m;

    auto w = thread::basic_thread::create<worker_tag>("worker-0");
    (void)m.add_thread<worker_tag>("worker-0", std::move(w));

    (void)m.post<worker_tag>(&work);
    (void)m.post<worker_tag>(&work);
    (void)m.post<worker_tag>(&work);

    m.run_until_idle<worker_tag>();
    std::printf("count = %d\n", g_count.load());

    m.shutdown();
    return (g_count.load() == 3) ? 0 : 1;
}
```

Header: `thread/manager.hpp`, namespace: `thread`. Task submission, thread management, and scheduling are member functions of `thread::manager`.

- A tag struct declares `static constexpr thread::execution_mode mode` (`ordered` or `random`, etc.).
- Create a handle with `thread::basic_thread::create<Tag>` and attach it via `m.add_thread<Tag>`.
- Submit work with `m.add_task` or `m.post`, drive execution with `m.run_until_idle`, and call `m.shutdown()` to stop threads.

More examples: [Tasks & Instances](qs_th_task), [Ranges & Posting](qs_th_range), [Async Slots](qs_th_async).
