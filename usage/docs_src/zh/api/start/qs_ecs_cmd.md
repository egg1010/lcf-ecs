---
id: qs_ecs_cmd
title: "ECS 示例 3：延迟命令与遍历期变更"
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

本例演示 `ecs::command_buffer` 延迟执行组件增删与实体销毁，以及如何在视图 `for_each` 回调内安全地做移除组件等结构性变更。

## 接口速览

| 接口 | 作用 |
|---|---|
| `mgr.create_command_buffer()` | 创建一个延迟命令缓冲区 `ecs::command_buffer`。 |
| `cb.add_component<T>(e, comp)` | 记录「给实体添加组件 `T`」命令，返回 `operating_message`。 |
| `cb.remove_component<T>(e)` | 记录「移除组件 `T`」命令，返回 `operating_message`。 |
| `cb.delete_entity(e)` | 记录「销毁实体 `e`」命令，返回 `operating_message`。 |
| `cb.size()` / `cb.flush()` | 查询已排队命令数量，并用 `flush()` 一次性执行所有命令。 |
| `mgr.view<T>().for_each(fn)` | 遍历持有组件 `T` 的实体；遍历期删除实体或移除组件自动延后到迭代结束后生效。 |

## 完整示例

头文件：`ecs/manager.hpp`。以下程序为完整示例，已在本机编译并运行通过：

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
        std::printf("失败: %s\n", label);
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

    // 延迟命令：先排队记录，flush 时统一生效
    ecs::command_buffer cb = mgr.create_command_buffer();
    (void)cb.add_component<velocity>(a, velocity{4.0f, 5.0f});
    (void)cb.remove_component<health>(b);
    (void)cb.delete_entity(dead);
    check(cb.size() == 3, "命令缓冲区记录了 3 条命令");
    check(!mgr.has_component<velocity>(a), "flush 前组件尚未添加");

    check(cb.flush().ok(), "flush 执行成功");
    check(mgr.has_component<velocity>(a), "flush 后 a 获得 velocity");
    check(!mgr.has_component<health>(b), "flush 后 b 移除 health");
    check(!mgr.is_entity_valid(dead), "flush 后 dead 已被销毁");

    // 视图遍历内做结构性变更：删除/移除组件延迟到本次迭代结束统一生效
    (void)mgr.add(b, health{0});
    mgr.view<health>().for_each([&](ecs::entity e, health& h)
    {
        if (h.hp <= 0)
        {
            (void)mgr.hard_remove<health>(e);
        }
    });
    check(!mgr.has_component<health>(b), "遍历中硬删除 b 的 health 生效");

    std::printf("延迟命令示例通过\n");
    return 0;
}
```

## 使用要点

- `flush()` 之前命令只记录不生效，用 `has_component` / `is_entity_valid` 可验证这一点。
- `flush()` 返回 `operating_message`，检查 `.ok()` 确认批量执行成功。
- 视图遍历回调中若首参写 `ecs::entity`，第二参起依次为各组件引用。

## 相关页面

[快速上手](quickstart)、[ECS 示例 1：实体与组件](qs_ecs_entity)、[ECS 示例 2：视图与分组](qs_ecs_view)、[command_buffer](command_buffer)、[View 系统](views)、[ecs::manager](manager)。
