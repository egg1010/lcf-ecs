---
id: qs_ref_enum
title: "反射示例 3：枚举、继承与冻结"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 6
icon: R
header: reflection/manager.hpp
---

本例演示枚举注册与名称/数值互转、`add_base` 继承关系登记与向上转型，以及 `freeze` / `unfreeze` 在冻结期保护注册表免受写操作修改的接口行为。

## 接口速览

| 接口 | 作用 |
|---|---|
| `m.add_enum<E>(name, entries)` | 注册枚举及 `{值, 名称}` 列表，返回 `operating_message`。 |
| `m.get_enum<E>()` | 获取枚举视图，`value_to_name` 与 `name_to_value` 互查名称与值。 |
| `m.add_base<D, B>()` | 登记派生类 `D` 继承自基类 `B`，返回 `operating_message`。 |
| `m.get_inheritance<D>()` | 获取继承关系查询接口，`is_derived_from<B>()` 判断基类关系，`upcast<B>(ptr)` 向上转型。 |
| `m.freeze()` / `m.unfreeze()` / `m.frozen()` | 冻结或解冻注册表，并查询当前冻结状态。 |

## 完整示例

头文件：`reflection/manager.hpp`。以下程序为完整示例，已在本机编译并运行通过：

```cpp
#include "reflection/manager.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>

enum class color : std::uint32_t
{
    red = 1,
    green = 2,
    blue = 4
};

struct shape_base
{
    int id = 7;
};

struct circle : shape_base
{
    float radius = 2.5f;
};

void check(bool ok, const char* label)
{
    if (!ok)
    {
        std::printf("失败: %s\n", label);
        std::exit(1);
    }
}

struct extra_type
{
    int v;
};

int main()
{
    reflect::manager m;

    // 枚举名值互转
    check(m.add_enum<color>("color", {
        {color::red, "red"},
        {color::green, "green"},
        {color::blue, "blue"}
    }).ok(), "注册枚举 color");

    auto ev = m.get_enum<color>();
    const char* text = ev.value_to_name(color::blue);
    check(text != nullptr, "value_to_name 非空");

    color parsed{};
    check(ev.name_to_value("green", parsed), "名称转枚举值成功");
    check(parsed == color::green, "解析结果为 green");
    std::printf("blue 对应名称: %s\n", text);

    // 继承关系与向上转型
    check(m.add_type<shape_base>().ok(), "注册基类 shape_base");
    check(m.add_type<circle>().ok(), "注册派生类 circle");
    check(m.add_base<circle, shape_base>().ok(), "注册继承关系");

    auto ih = m.get_inheritance<circle>();
    check(ih.is_derived_from<shape_base>(), "circle 继承自 shape_base");

    circle c;
    shape_base* base = ih.upcast<shape_base>(&c);
    check(base != nullptr && base->id == 7, "upcast 返回有效基类指针");

    // 冻结保护：冻结后写操作返回明确错误码，查询不受影响
    m.freeze();
    check(m.frozen(), "freeze 后处于冻结状态");

    auto add_err = m.add_type<extra_type>();
    check(!add_err.ok(), "冻结后注册新类型失败");
    check(add_err.code() == om_err_reflect_frozen.code, "错误码为 om_err_reflect_frozen");

    m.unfreeze();
    check(!m.frozen() && m.add_type<extra_type>().ok(), "解冻后可继续注册");

    std::printf("枚举、继承与冻结示例通过\n");
    return 0;
}
```

## 使用要点

- `name_to_value(name, out)` 返回 `bool`，解析失败时 `out` 不依赖初始值，先用 `ok` 判断再使用结果。
- `upcast<B>(&derived)` 在类型间存在已登记继承关系时返回基类指针，否则返回 `nullptr`。
- 冻结期间调用 `add_type` 等写接口返回 `ok() == false` 且 `code()` 为 `om_err_reflect_frozen.code`，只读接口不受影响。

## 相关页面

[快速上手](quickstart)、[反射示例 1：字段与数组读写](qs_ref_field)、[反射示例 2：方法注册与调用](qs_ref_method)、[Reflection 使用](reflection_usage)、[元数据字段与容量](reflection_meta)、[operating_message](operating_message)。
