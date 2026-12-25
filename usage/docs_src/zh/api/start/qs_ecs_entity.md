---
id: qs_ecs_entity
title: "ECS 示例 1：实体与组件"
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

本例演示 `ecs::manager` 的实体生命周期与组件存取：预分配实体槽位、创建单个与批量实体、挂载与移除组件、按指针读写、查询持有情况以及销毁实体并验证句柄失效。

## 接口速览

| 接口 | 作用 |
|---|---|
| `mgr.preallocate_entities(n)` | 预分配实体容量，后续创建直接复用槽位。 |
| `mgr.create_entity()` | 创建一个实体并返回 `ecs::entity` 句柄。 |
| `mgr.create_entities(count, dense)` | 批量创建 `count` 个实体并写入容器 `dense`，返回 `operating_message`。 |
| `mgr.add(e, comp)` | 给实体挂载组件，返回 `operating_message`。 |
| `mgr.get_ptr<T>(e)` | 返回组件指针 `T*`，实体未持有该组件时为 `nullptr`。 |
| `mgr.has_component<T>(e)` / `mgr.has_all_components<T...>(e)` | 判断实体是否持有单个或全部给定组件。 |
| `mgr.hard_remove<T>(e)` | 立即移除组件 `T`，返回 `operating_message`。 |
| `mgr.delete_entity(e)` / `mgr.is_entity_valid(e)` | 销毁实体并检查句柄是否仍然有效。 |

## 完整示例

头文件：`ecs/manager.hpp`。以下程序为完整示例，已在本机编译并运行通过：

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
        std::printf("失败: %s\n", label);
        std::exit(1);
    }
}

int main()
{
    ecs::manager mgr;
    mgr.preallocate_entities(256);

    // 创建单个实体并挂载组件
    ecs::entity hero = mgr.create_entity();
    check(hero.is_valid(), "create_entity 返回有效句柄");
    check(mgr.add(hero, position{10.0f, 20.0f}).ok(), "添加 position");
    check(mgr.add(hero, velocity{1.0f, 2.0f}).ok(), "添加 velocity");

    // 按指针读取与修改组件
    position* p = mgr.get_ptr<position>(hero);
    check(p != nullptr, "get_ptr 非空");
    p->x += 5.0f;
    check(p->x == 15.0f, "修改 position 生效");

    // 检查组件持有情况
    check(mgr.has_component<position>(hero), "has_component 命中");
    check(mgr.has_all_components<position, velocity>(hero), "has_all_components 命中");
    check(mgr.has_component<velocity>(hero), "velocity 已挂载");

    // 批量创建实体
    dense<ecs::entity> soldiers;
    check(mgr.create_entities(4, soldiers).ok(), "批量创建 4 个实体");
    check(soldiers.size() == 4, "批量创建数量正确");

    // 移除组件与销毁实体
    check(mgr.hard_remove<velocity>(hero).ok(), "移除 velocity");
    check(!mgr.has_component<velocity>(hero), "移除后不再持有 velocity");
    check(mgr.delete_entity(hero).ok(), "删除 hero");
    check(!mgr.is_entity_valid(hero), "删除后句柄失效");

    for (ecs::entity e : soldiers)
    {
        check(mgr.delete_entity(e).ok(), "清理批量实体");
    }

    std::printf("实体与组件示例通过\n");
    return 0;
}
```

## 使用要点

- 组件修改类的接口返回 `operating_message`，用 `.ok()` 判断成功与否。
- `get_ptr<T>` 返回可写指针，直接修改指针指向的对象即修改组件本体。
- 实体销毁后原 `ecs::entity` 句柄失效，`is_entity_valid` 返回 `false`。

## 相关页面

[快速上手](quickstart)、[ECS 示例 2：视图与分组](qs_ecs_view)、[ECS 示例 3：延迟命令与遍历期变更](qs_ecs_cmd)、[ecs::manager](manager)、[ecs::entity](entity)、[ecs::single_class_set](single_class_set)。
