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

LCF-ECS 是一个 C++20 头文件库，包含四个可独立使用的库：**ECS**（实体组件）、**Reflection**（运行时反射）、**Serialization**（序列化）与 **Thread**（标签驱动的多线程调度）。使用前在工程中把仓库的 `include/` 目录加入头文件搜索路径即可；可调整行为的宏见 [宏配置](config)。

本页给出四个库的总览示例，每个示例都是完整 `main()` 程序，已在 clang++ 与 g++ 下编译并运行通过。左侧「快速上手」目录下还为每个模块准备了 3 篇更具体的分步示例，可按需点选。

## 示例导航

| 模块 | 示例 1 | 示例 2 | 示例 3 | 完整接口参考 |
|---|---|---|---|---|
| ECS | [实体与组件](qs_ecs_entity) | [视图与分组](qs_ecs_view) | [延迟命令](qs_ecs_cmd) | [ecs::manager](manager) |
| Reflection | [字段与数组](qs_ref_field) | [方法调用](qs_ref_method) | [枚举、继承与冻结](qs_ref_enum) | [Reflection 使用](reflection_usage) |
| Serialization | [JSON 与错误处理](qs_ser_json) | [多格式与文件](qs_ser_fmt) | [ECS 世界存档](qs_ser_world) | [Serialization](serialization) |
| Thread | [任务调度与实例](qs_th_task) | [区间并行与投递](qs_th_range) | [异步结果与续体](qs_th_async) | [Thread 模块](thread_manager) |

## ECS：创建实体并遍历组件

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

头文件：`ecs/manager.hpp`，命名空间：`ecs`。

- 实体句柄 `ecs::entity` 由 `create_entity` 创建，`is_valid()` 判断是否有效。
- `add` / `get_ptr<T>` 挂载与访问组件，`has_all_components<T...>` 检查组件组合。
- `view<Ts...>().for_each(...)` 批量遍历拥有全部指定组件的实体。

更多用法：[实体与组件](qs_ecs_entity)、[视图与分组](qs_ecs_view)、[延迟命令](qs_ecs_cmd)。

## Reflection：注册类型并按键名读写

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

头文件：`reflection/manager.hpp`，命名空间：`reflect`。

- `reflect::manager` 管理独立的类型注册表；`reflect::global()` 返回全局共享注册表（序列化默认读取它）。
- `add_type_as` 指定类型名，`add_fields` 批量绑定成员指针。
- `query_view` 提供 `get_by_name` 与 `try_get_by_name`（软失败返回 `nullptr`）。

更多用法：[字段与数组](qs_ref_field)、[方法调用](qs_ref_method)、[枚举、继承与冻结](qs_ref_enum)。

## Serialization：对象与 JSON 互转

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

头文件：`serialization/manager.hpp`，命名空间：`serialize`（字段注册在 `reflect`）。

- 先在 `reflect::global()` 注册字段，再创建 `serialize::manager`。
- `set_format` 支持 `json`、`protobuf`、`flatbuffer` 三种格式，`load_object` 自动识别格式。
- 接口返回 `operating_message`（用 `.ok()` 判断），不抛异常。

更多用法：[JSON 与错误处理](qs_ser_json)、[多格式与文件](qs_ser_fmt)、[ECS 世界存档](qs_ser_world)。

## Thread：标签驱动的多线程任务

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

头文件：`thread/manager.hpp`，命名空间：`thread`。任务的添加、线程管理与调度接口均为 `thread::manager` 的成员函数。

- 标签结构体通过 `static constexpr thread::execution_mode mode` 指定执行模式（`ordered` 或 `random` 等）。
- 用 `thread::basic_thread::create<Tag>` 创建线程句柄，`m.add_thread<Tag>` 绑定到管理器与标签。
- 用 `m.add_task` 或 `m.post` 提交工作，`m.run_until_idle` 驱动执行，`m.shutdown()` 收尾。

更多用法：[任务调度与实例](qs_th_task)、[区间并行与投递](qs_th_range)、[异步结果与续体](qs_th_async)。
