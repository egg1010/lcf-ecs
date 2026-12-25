---
id: qs_ser_world
title: "序列化示例 3：ECS 整世界存档"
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

本例演示把 `ecs::manager` 中的实体与组件整体保存为一份存档、附带世界元数据，并在另一个全新的 `ecs::manager` 实例中完整恢复。

## 接口速览

| 接口 | 作用 |
|---|---|
| `serialize::register_type_name<T>(name)` | 为组件类型登记跨存档稳定的类型名。 |
| `serialize::manager mgr(world)` | 构造时传入 `ecs::manager&` 进入整世界存档模式，`has_world()` 为真。 |
| `mgr.world()->register_components<Ts...>()` | 声明本次世界存档包含哪些组件类型。 |
| `mgr.set_world_metadata(key, val)` | 写入世界元数据键值对，加载端可用 `get_metadata(key)` 读回。 |
| `mgr.save_world(out)` / `mgr.load_world(data)` | 保存整个世界到字符串 `out` 或从 `data` 恢复世界。 |

## 完整示例

头文件：`serialization/manager.hpp`。以下程序为完整示例，已在本机编译并运行通过：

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
        std::printf("失败: %s\n", label);
        std::exit(1);
    }
}

int main()
{
    // 1. 注册组件字段反射与稳定类型名（跨进程存档推荐显式指定稳定名）
    reflect::global().register_type_only<world_position>("world_position");
    reflect::global().register_member_runtime<world_position>("world_position", "x", &world_position::x);
    reflect::global().register_member_runtime<world_position>("world_position", "y", &world_position::y);

    reflect::global().register_type_only<world_health>("world_health");
    reflect::global().register_member_runtime<world_health>("world_health", "hp", &world_health::hp);

    serialize::register_type_name<world_position>("world_position");
    serialize::register_type_name<world_health>("world_health");

    // 2. 构造源世界并挂载组件
    ecs::manager src_world;
    ecs::entity e1 = src_world.create_entity();
    ecs::entity e2 = src_world.create_entity();

    (void)src_world.add(e1, world_position{10.0f, 20.0f});
    (void)src_world.add(e1, world_health{100});
    (void)src_world.add(e2, world_position{30.0f, 40.0f});

    // 3. 保存整个世界，附带元数据与校验
    serialize::manager saver(src_world);
    check(saver.has_world(), "构造时传入世界后启用整存档模式");
    saver.world()->register_components<world_position, world_health>();
    saver.set_format(serialize::archive_format::protobuf)
         .set_checksum(true);

    check(saver.set_world_metadata("scene", "level_01").ok(), "写入世界元数据");

    std::string archive_bytes;
    check(saver.save_world(archive_bytes).ok(), "保存整个世界");
    std::printf("存档大小: %zu 字节\n", archive_bytes.size());

    // 4. 在全新的世界中加载
    ecs::manager dst_world;
    serialize::manager loader(dst_world);
    loader.world()->register_components<world_position, world_health>();
    check(loader.load_world(archive_bytes).ok(), "加载整个世界");

    check(dst_world.view<world_position>().size() == 2, "恢复 2 个位置组件");
    check(dst_world.view<world_health>().size() == 1, "恢复 1 个生命组件");

    const std::string* scene = loader.world()->get_metadata("scene");
    check(scene != nullptr && *scene == "level_01", "读取世界元数据正确");

    std::printf("ECS 整存档示例通过\n");
    return 0;
}
```

## 使用要点

- 存档端与加载端都要调用一次 `world()->register_components<Ts...>()` 声明同一组组件类型。
- 加载端读取世界元数据使用 `loader.world()->get_metadata(key)`，返回 `const std::string*`（不存在时为 `nullptr`）。
- 存档端与加载端建议使用各自独立的 `ecs::manager`，避免覆盖源世界数据。

## 相关页面

[快速上手](quickstart)、[序列化示例 1：JSON 对象与错误处理](qs_ser_json)、[序列化示例 2：多格式、数组与文件](qs_ser_fmt)、[Serialization 序列化](serialization)、[ecs::manager](manager)。
