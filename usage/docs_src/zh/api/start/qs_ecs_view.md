---
id: qs_ecs_view
title: "ECS 示例 2：视图与分组"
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

本例演示多组件视图、`ecs::without` 排除条件、可选组件指针、`view_filtered` 条件过滤以及 `group` 缓存集合的使用方式，覆盖批量遍历与结果集刷新。

## 接口速览

| 接口 | 作用 |
|---|---|
| `mgr.view<Ts...>()` | 返回同时拥有 `Ts...` 全部组件的多组件视图。 |
| `view.for_each(fn)` | 对每个匹配实体调用回调；也可在首参接收 `ecs::entity`。 |
| `mgr.view<T>(ecs::without<U>)` | 匹配持有 `T` 但不持有 `U` 的实体（`ecs::without` 是内联常量对象，不加花括号）。 |
| `view.include_optional_component<U>()` | 为视图追加可选组件 `U`，回调对应参数为 `U*`（不存在时为 `nullptr`）。 |
| `mgr.view_filtered<T>(pred)` / `view.rebuild()` | 按谓词 `pred` 过滤实体；过滤条件变化后调用 `rebuild` 刷新。 |
| `mgr.group<Ts...>()` / `group.rebuild()` | 获取匹配 `Ts...` 的分组集合，组件变动后调用 `rebuild` 刷新成员。 |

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

struct static_body
{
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

    // 多组件视图：只遍历同时拥有两个组件的实体
    auto movers = mgr.view<position, velocity>();
    check(movers.size() == 2, "双组件视图匹配 2 个实体");
    movers.for_each([](position& p, const velocity& v)
    {
        p.x += v.vx;
        p.y += v.vy;
    });
    check(mgr.get_ptr<position>(e1)->x == 1.0f, "e1 移动后 x 为 1");

    // 排除视图：跳过带有 static_body 的实体
    std::size_t visited = 0;
    auto movable = mgr.view<position>(ecs::without<static_body>);
    movable.for_each([&](position&)
    {
        ++visited;
    });
    check(visited == 2, "排除 static_body 后剩 2 个");

    // 链式追加可选组件：回调中无该组件的实体对应指针为 nullptr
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
    check(with_hp == 1, "双组件实体中只有 e1 带 health");

    // 条件过滤视图：过滤条件变化后调用 rebuild
    auto fast = mgr.view_filtered<position>([](const position& p)
    {
        return p.x >= 3.0f;
    });
    fast.rebuild();
    check(fast.size() == 2, "条件过滤命中 e2 与 e3");

    // Group 缓存匹配实体集，增删组件后 rebuild 刷新
    auto group = mgr.group<position, velocity>();
    check(group.size() == 2, "group 初始包含 2 个实体");
    (void)mgr.add(e3, velocity{3.0f, 3.0f});
    group.rebuild();
    check(group.size() == 3, "rebuild 后 group 包含 3 个实体");

    std::printf("视图与分组示例通过\n");
    return 0;
}
```

## 使用要点

- 视图的 `size()` 返回当前匹配实体数量。
- 排除标签直接写 `ecs::without<组件类型>`，它是 `constexpr` 变量模板而不是函数调用。
- 可选组件回调参数顺序为「主体组件引用在前、可选组件指针在后」。

## 相关页面

[快速上手](quickstart)、[ECS 示例 1：实体与组件](qs_ecs_entity)、[ECS 示例 3：延迟命令与遍历期变更](qs_ecs_cmd)、[View 系统](views)、[Group 系统](groups)、[view_tags](view_tags)。
