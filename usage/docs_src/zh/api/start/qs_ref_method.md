---
id: qs_ref_method
title: "反射示例 2：方法注册与调用"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 5
icon: R
header: reflection/manager.hpp
---

本例演示成员方法的编译期与运行期注册、`invoke` / `invoke_void` 调用、参数不匹配与未知方法时的软失败 `try_invoke`、方法元数据遍历以及 `rename_method` 重命名。

## 接口速览

| 接口 | 作用 |
|---|---|
| `m.add_type<T>()` | 注册类型 `T`，返回 `operating_message`。 |
| `m.add_method<&T::fn>(name)` | 以编译期成员指针模板参数注册方法。 |
| `m.add_method(name, &T::fn)` | 以运行期成员指针实参注册方法（适合接收运行期参数的场景）。 |
| `m.invoke(out, obj, name, args...)` | 调用有返回值的方法，返回值写入 `out`，结果状态为 `operating_message`。 |
| `m.invoke_void(obj, name, args...)` | 调用返回 `void` 的方法，返回 `operating_message`。 |
| `m.try_invoke<R>(obj, name, args...)` | 软调用并返回 `std::optional<R>`，失败时为空；`query_view` 提供同名接口。 |
| `m.get_methods<T>()` / `m.rename_method(old, new, &T::fn)` | 遍历 `method_meta` 元数据；将成员方法重命名为新名称。 |

## 完整示例

头文件：`reflection/manager.hpp`。以下程序为完整示例，已在本机编译并运行通过：

```cpp
#include "reflection/manager.hpp"
#include <cstdio>
#include <cstdlib>
#include <optional>

struct calculator
{
    int base = 10;

    int add(int a, int b)
    {
        return base + a + b;
    }

    void reset(int new_base)
    {
        base = new_base;
    }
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

    check(m.add_type<calculator>().ok(), "注册 calculator");
    check(m.add_field("base", &calculator::base).ok(), "注册字段 base");
    check(m.add_method<&calculator::add>("add").ok(), "注册方法 add");
    check(m.add_method("reset", &calculator::reset).ok(), "运行期指针方式注册 reset");

    calculator c;

    // 有返回值的方法：结果写入第一个参数 out
    int sum = 0;
    check(m.invoke(sum, c, "add", 3, 4).ok(), "invoke 调用 add");
    check(sum == 17, "10 + 3 + 4 等于 17");

    // 无返回值方法：invoke_void
    check(m.invoke_void(c, "reset", 100).ok(), "invoke_void 调用 reset");
    check(c.base == 100, "reset 修改 base 成功");

    // 软失败调用：参数类型不匹配或方法不存在时返回空 optional
    std::optional<int> bad_args = m.try_invoke<int>(c, "add", 1.5, "text");
    std::optional<int> unknown_fn = m.try_invoke<int>(c, "not_exist", 1, 2);
    check(!bad_args.has_value(), "参数类型不匹配返回空 optional");
    check(!unknown_fn.has_value(), "不存在的方法返回空 optional");

    // 直接通过 query_view 调用
    auto q = m.get<calculator>();
    check(q.try_invoke<int>(&c, "add", 5, 6).value_or(0) == 111, "query_view try_invoke 成功");

    // 遍历方法元数据并重命名
    std::size_t method_count = 0;
    for (const reflect::method_meta& mm : m.get_methods<calculator>())
    {
        std::printf("方法 %s 参数个数 %u\n", mm.name, static_cast<unsigned>(mm.arg_count));
        ++method_count;
    }
    check(method_count == 2, "共注册 2 个方法");

    check(m.rename_method("add", "plus", &calculator::add).ok(), "方法重命名为 plus");
    check(m.invoke(sum, c, "plus", 1, 1).ok() && sum == 102, "重命名后仍可正常调用");

    std::printf("方法反射示例通过\n");
    return 0;
}
```

## 使用要点

- `invoke` 的第一个参数 `out` 用来接收返回值，因此调用有返回值方法时不要写成返回 `int` 的形式去取值。
- `try_invoke` 的参数个数与类型需要和注册时一致，否则返回空 `std::optional`，不会终止程序。
- `method_meta` 公开字段包含 `name` 与 `arg_count`，便于自检反射配置。

## 相关页面

[快速上手](quickstart)、[反射示例 1：字段与数组读写](qs_ref_field)、[反射示例 3：枚举、继承与冻结](qs_ref_enum)、[Reflection 使用](reflection_usage)、[元数据字段与容量](reflection_meta)。
