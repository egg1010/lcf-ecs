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
LCF-ECS is a C++20 header-only library with four libraries you can use independently: **ECS** (entities and components), **Reflection**, **Serialization**, and **Thread** (tag-driven multithreading). Add the repository's `include/` directory to your include search path.

This page gives one minimal runnable example per library so you can get a feel for each one quickly. Full parameters and usage notes live in the sidebar sections.

## ECS: create entities and iterate components

Header: `ecs/manager.hpp`, namespace: `ecs`.

```cpp
#include "ecs/manager.hpp"
#include <cstdio>

struct Position { float x, y; };
struct Velocity { float dx, dy; };

int main()
{
    ecs::manager mgr;
    mgr.preallocate_entities(1024);

    ecs::entity e = mgr.create_entity();
    mgr.add(e, Position{1.0f, 2.0f});
    mgr.add(e, Velocity{3.0f, 4.0f});

    mgr.view<Position, Velocity>().for_each([](Position& pos, const Velocity& vel) {
        pos.x += vel.dx;
        pos.y += vel.dy;
    });

    Position* p = mgr.get_ptr<Position>(e);
    if (p) { std::printf("pos = %.1f\n", p->x); }

    (void)mgr.delete_entity(e);
}
```

An `ecs::entity` is a lightweight handle. Use `mgr.add` / `mgr.get_ptr` to access components, `mgr.view<T...>()` to iterate in bulk, and `command_buffer` for deferred structural changes during iteration. See [manager](manager) and [View system](views).

## Reflection: register a type and access fields by name

Headers: `reflection/manager.hpp` and `reflection/ops/views.hpp`, namespace: `reflect`.

```cpp
#include "reflection/manager.hpp"
#include "reflection/ops/views.hpp"
#include <tuple>

struct Vec3 { float x, y, z; };

int main()
{
    reflect::manager m;
    (void)m.add_type<Vec3>();
    (void)m.add_fields<Vec3>(std::tuple{
        std::pair{"x", &Vec3::x},
        std::pair{"y", &Vec3::y},
        std::pair{"z", &Vec3::z},
    });

    Vec3 v{1.0f, 2.0f, 3.0f};
    auto q = m.get<Vec3>();
    q.get_by_name<float>(&v, "y") = 20.0f;
}
```

`reflect::manager` owns an independent type registry; `reflect::global()` returns the process-wide shared registry (used by default by serialization). See [Reflection usage](reflection_usage).

## Serialization: objects to JSON and back

Header: `serialization/manager.hpp`, namespace: `serialize` (type registration lives in `reflect`).

```cpp
#include "serialization/manager.hpp"
#include "reflection/core/storage.hpp"
#include <string>

struct item { int id; float weight; };

int main()
{
    reflect::global().register_type_only<item>("item");
    reflect::global().register_member_runtime<item>("item", "id", &item::id);
    reflect::global().register_member_runtime<item>("item", "weight", &item::weight);

    serialize::manager m;
    m.set_format(serialize::archive_format::json);

    item one{7, 1.5f};
    std::string out;
    if (!m.save_object(out, one)) { return 1; }

    item back{};
    if (!m.load_object(out, back)) { return 1; }
}
```

Formats are `json`, `protobuf`, and `flatbuffer` (selected via `set_format`). To archive a whole ECS world, construct with `serialize::manager m(world);`. See [Serialization](serialization).

## Thread: tag-driven multithreaded tasks

Header: `thread/manager.hpp`, namespace: `thread`.

```cpp
#include "thread/manager.hpp"

struct main_tag {};
struct worker_tag { static constexpr thread::execution_mode mode = thread::execution_mode::random; };

static int g_count = 0;
static void work() noexcept { ++g_count; }

int main()
{
    thread::manager m;
    thread::basic_thread worker = thread::create_thread<worker_tag>("worker-0");
    thread::add_thread<worker_tag>(m, "worker-0", std::move(worker));
    thread::add_task<worker_tag, &work>(m, thread::task_config{});
    thread::run<worker_tag>(m);
    thread::shutdown(m);
}
```

Define a tag, create and register a thread for it, submit tasks to the tag, then drive execution with `run` / `run_until_idle` and finish with `shutdown`. See [Thread module](thread_manager).
