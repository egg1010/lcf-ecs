---
id: qs_ref_field
title: "反射示例 1：字段与数组读写"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 4
icon: R
header: reflection/manager.hpp
---

本例演示 `reflect::manager` 的类型与字段注册、`add_fields` 批量登记、`query_view` 按名读写、软失败查询以及数组元素访问和字段元数据遍历。

## 接口速览

| 接口 | 作用 |
|---|---|
| `m.add_type_as<T>(name)` | 注册类型 `T` 并绑定指定名称，返回 `operating_message`。 |
| `m.add_fields<T>(tuple_of_pairs)` | 用 `std::tuple` 批量注册成员指针及其名称，返回 `operating_message`。 |
| `m.has<T>()` / `m.get<T>()` / `m.find(name)` | 检查类型是否已注册，并按类型或名称获取 `query_view`。 |
| `q.get_by_name<T>(obj, field)` | 按字段名返回字段引用 `T&`，可直接赋值修改。 |
| `q.try_get_by_name<T>(obj, field)` | 按字段名软查询，字段不存在时返回 `nullptr`。 |
| `q.array_set_by_name<T>(obj, name, idx, val)` | 按名称与下标写入数组字段的第 `idx` 个元素。 |
| `q.array_element_ptr_by_name(obj, name, idx)` | 返回数组元素地址 `void*`，下标越界或字段不存在时返回 `nullptr`。 |
| `m.get_fields<T>()` | 返回 `field_meta` 列表，可读取 `name`、`offset` 等公开字段。 |

## 完整示例

头文件：`reflection/manager.hpp`。以下程序为完整示例，已在本机编译并运行通过：

```cpp
#include "reflection/manager.hpp"
#include <cstdio>
#include <cstdlib>
#include <tuple>

struct vec3
{
    float x;
    float y;
    float z;
    float weights[3];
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
    reflect::manager m;

    check(m.add_type_as<vec3>("vec3").ok(), "注册类型并指定名称");
    check(m.add_fields<vec3>(std::tuple{
        std::pair{"x", &vec3::x},
        std::pair{"y", &vec3::y},
        std::pair{"z", &vec3::z},
        std::pair{"weights", &vec3::weights}
    }).ok(), "批量注册字段");

    check(m.has<vec3>(), "has<vec3> 为真");

    // 按类型或按名称获取查询视图
    auto q = m.get<vec3>();
    auto by_name = m.find("vec3");
    check(q.valid() && by_name.valid(), "query_view 有效");
    check(q.field_count() == 4, "共有 4 个字段");

    // 按字段名读写
    vec3 v{1.0f, 2.0f, 3.0f, {0.1f, 0.2f, 0.3f}};
    q.get_by_name<float>(&v, "y") = 20.0f;
    check(v.y == 20.0f, "get_by_name 修改字段成功");

    // 不存在的字段返回 nullptr（软失败，不终止程序）
    float* missing = q.try_get_by_name<float>(&v, "unknown");
    check(missing == nullptr, "未知字段返回 nullptr");

    // 数组字段按名读写单个元素
    q.array_set_by_name<float>(&v, "weights", 1, 9.5f);
    float* elem = static_cast<float*>(q.array_element_ptr_by_name(&v, "weights", 1));
    check(elem != nullptr && *elem == 9.5f, "数组元素写入并读取成功");

    // 遍历字段元数据
    std::size_t seen = 0;
    for (const reflect::field_meta& f : m.get_fields<vec3>())
    {
        std::printf("字段 %s 偏移 %u\n", f.name, static_cast<unsigned>(f.offset));
        ++seen;
    }
    check(seen == 4, "遍历到 4 个字段");

    std::printf("字段反射示例通过\n");
    return 0;
}
```

## 使用要点

- `query_view` 用 `valid()` 判断句柄是否指向已注册类型，`field_count()` 返回字段总数。
- 非 `try_` 前缀的 `get_by_name` 要求字段存在；不确定字段是否存在时优先使用 `try_` 版本并判空。
- `array_element_ptr_by_name` 返回 `void*`，按字段元素类型 `static_cast` 为对应指针后使用。

## 相关页面

[快速上手](quickstart)、[反射示例 2：方法注册与调用](qs_ref_method)、[反射示例 3：枚举、继承与冻结](qs_ref_enum)、[Reflection 使用](reflection_usage)、[元数据字段与容量](reflection_meta)。
