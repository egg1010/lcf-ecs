---
id: quickstart
title: "快速上手"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 0
icon: ★
---
LCF-ECS 是一个 C++20 头文件库，包含四个可独立使用的库：**ECS**（实体组件）、**Reflection**（反射）、**Serialization**（序列化）与 **Thread**（多线程任务）。使用前在工程中把仓库的 `include/` 加入头文件搜索路径即可。

本文给每个库一段可直接运行的最小示例，帮你快速建立整体印象；各接口的完整参数与注意事项见左侧对应章节。

## ECS：创建实体并遍历组件

头文件：`ecs/manager.hpp`，命名空间：`ecs`。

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

核心概念：实体 `ecs::entity` 是轻量句柄；用 `mgr.add` / `mgr.get_ptr` 读写组件，用 `mgr.view<T...>()` 批量遍历，用 `command_buffer` 在遍历过程中安全地延迟增删实体。详见 [manager](manager)、[View 系统](views)。

## Reflection：注册类型并按键名读写

头文件：`reflection/manager.hpp`（以及 `reflection/ops/views.hpp`），命名空间：`reflect`。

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

`reflect::manager` 管理一套独立的类型注册表；`reflect::global()` 返回全局共享注册表（序列化模块默认读取它）。详见 [Reflection 使用](reflection_usage)。

## Serialization：对象与 JSON 互转

头文件：`serialization/manager.hpp`，命名空间：`serialize`（类型注册在 `reflect`）。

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

支持 `json`、`protobuf`、`flatbuffer` 三种格式（`set_format` 切换）。保存整个 ECS 世界时使用 `serialize::manager m(world);`。详见 [Serialization 序列化](serialization)。

## Thread：标签驱动的多线程任务

头文件：`thread/manager.hpp`，命名空间：`thread`。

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

先定义标签并创建/登记线程，再向标签提交任务，最后用 `run` / `run_until_idle` 驱动执行并用 `shutdown` 收尾。详见 [Thread 多线程模块](thread_manager)。
