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

本例演示 `reflect::manager` 的类型与字段注册、`add_fields` 批量登记、`query_view` 按名读写、继承字段访问、软失败查询、数组元素访问以及字段元数据遍历。

## 完整示例

```cpp
#include "reflection/manager.hpp"
#include <array>
#include <cstdio>
#include <string_view>
#include <tuple>
#include <utility>

struct BaseInfo
{
    int id = 7;
};

struct Item : BaseInfo
{
    double width = 1.5;
    double height = 2.5;
    int values[4] = {10, 20, 30, 40};
};

int main()
{
    reflect::manager m;

    // 1. 登记类型与显式命名字段（也可写 m.add_aggregate_type<Item>() 自动展开为 field_0 等名字）
    auto om = m.add_type<BaseInfo>();
    om += m.add_field<BaseInfo>("id", &BaseInfo::id);

    om += m.add_type<Item>();
    om += m.add_fields<Item>(std::tuple{
        std::pair<const char*, double Item::*>{"width", &Item::width},
        std::pair<const char*, double Item::*>{"height", &Item::height}
    });
    om += m.add_field<Item>("values", &Item::values); // C 数组字段按数组注册

    if (!om)
    {
        // 所有注册接口返回 operating_message，不 abort；可统一查英文名与中文说明
        std::printf("register failed: %.*s (%.*s)\n",
                    int(::om_error_name(om).size()), ::om_error_name(om).data(),
                    int(::om_error_desc(om).size()), ::om_error_desc(om).data());
        return 1;
    }

    // 2. 重名直接字段不会静默覆盖，返回 om_err_reflect_duplicate（不 abort）
    operating_message dup = m.add_field<Item>("width", &Item::width);
    std::printf("dup ok=%d code=%u\n", int(dup.ok()), dup.code());

    // 3. 视图查询：按名访问支持基类字段并自动调整偏移
    Item item;
    reflect::query_view q = m.get<Item>();

    // get_by_name 返回引用（失败上报 om_err_reflect_field_not_found 并返回静态兜底引用，不 abort）
    double* w = q.try_get_by_name<double>(&item, "width"); // 软失败：未找到/类型不符返回 nullptr，不上报
    if (w != nullptr) { *w = 3.25; }
    q.get_by_name<double>(&item, "height") = 4.5;

    // 基类字段 "id" 用按名接口访问即可正确定位（多继承/虚继承也能正确调整地址）
    if (int* idp = q.try_get_by_name<int>(&item, "id"))
    {
        *idp = 99;
    }

    std::printf("width=%.2f height=%.2f id=%d\n",
                item.width, item.height, item.id);

    // 4. 数组字段：不能用 try_get_by_name（数组字段返回 nullptr），用 array_* 接口
    if (int* e2 = q.try_array_get_by_name<int>(&item, "values", 2)) // 软失败，不上报
    {
        std::printf("values[2]=%d\n", *e2);
    }
    bool set_ok = q.try_array_set_by_name(&item, "values", 1, 200); // 成功 true，失败 false 不写入不上报
    std::printf("set values[1] ok=%d now=%d\n", int(set_ok), item.values[1]);

    // array_set 返回 void：失败时上报 om_err_out_of_range 而不写入；需要返回值请用 try_array_set
    q.array_set_by_name(&item, "values", 0, 100);

    // 对每个数组元素执行回调（第二个参数为直接字段下标）
    for (size_t i = 0; i < q.field_count(); ++i)
    {
        const reflect::field_meta* fm = q.field_ptr(i);
        if (fm != nullptr && fm->array_rank > 0)
        {
            q.for_each_array_element(&item, i, [](void* elem, uint32_t idx, int /*type_id*/)
            {
                *static_cast<int*>(elem) += int(idx);
            });
        }
    }

    // 5. 下标枚举只遍历本类型直接字段；越界不再 abort
    std::printf("direct field_count=%zu (base id not included)\n", q.field_count());
    for (size_t i = 0; i < q.field_count(); ++i)
    {
        const reflect::field_meta* fm = q.field_ptr(i); // 软指针接口：越界返回 nullptr 不上报
        if (fm != nullptr)
        {
            std::printf("  [%zu] %s tid=%d array_rank=%u\n", i, fm->name, fm->type_id, unsigned(fm->array_rank));
        }
    }

    const reflect::field_meta* miss = q.field_by_name("no_such_field");
    std::printf("missing field ptr is null: %d\n", int(miss == nullptr)); // 纯查询不报错，返回 nullptr
    return 0;
}
```

## 要点与注意事项

- **注册返回值统一是 `operating_message`**：不再返回 `void`、不再 `abort`。`m.add_type<T>()` 只登记类型本身；随后 `m.add_field` 按成员指针注册字段（数组成员指针如 `&Item::values` 自动识别维数、元素类型与步长）。若字段写错名字或重复，旧有同名直接字段不会被覆盖，而是返回 `om_err_reflect_duplicate`。
- **先注册类型再 `add_field`**：`add_field` / `add_fields` 在类型 `T` 尚未注册时返回 `om_err_reflect_type_not_found`（请先用 `add_type<T>()` 或 `add_aggregate_type<T>()`）。若希望自动展开聚合字段但接受 `field_0` 命名，可用 `add_aggregate_type<Item>()`（其自动展开数受 `REFLECT_MAX_FIELDS` 限制，默认 256、可配 1..1024 任意整数；显式 `add_field` 数量不受此上限约束）。
- **按名查包含基类，下标只算本类**：
  - `field_by_name`、`try_get_by_name`、`get_by_name`、`get_ptr`、`array_*_by_name` 都支持沿 `add_base` 等注册的基类链向上查找，并正确调整多继承/虚继承子对象地址；派生类同名字段优先遮蔽基类。向上递归深度受 `LCF_REFLECT_MAX_INHERITANCE_DEPTH`（默认 128）保护。
  - `field_count()`、`field_ptr(i)`、`field(i)`、`get<R>(obj, i)` 与 `m.get_fields<T>()` 只对应**本类型直接字段**。
- **三套失败语义任选**：
  1. 软失败指针/布尔接口（`try_get_by_name`、`try_array_get*`、`try_array_set*`、`field_ptr`、`get_ptr`、`field_by_name`）：失败返回 `nullptr`/`false`/`void`，**不上报错误钩子**，适合热路径与探测式访问。
  2. 引用返回接口（`get<R>`、`get_by_name<R>`、`array_get*`）：失败经统一 `report_error` 上报（如 `om_err_reflect_field_not_found`、`om_err_out_of_range`），并返回静态默认构造兜底对象引用，**绝不 abort**。`R` 需可默认构造；不可默认构造类型请用 `try_*` 指针接口。
  3. `array_set` / `array_set_by_name` 返回 **`void`**：失败时仅上报 `om_err_out_of_range` 且不修改数据；若需要知道是否写入成功，使用返回 `bool` 的 `try_array_set*`。
- **字段元数据**：`field_meta::offset` 对直接字段相对本类型起点，对通过 `field_by_name` 取到的**基类**字段相对该基类子对象起点——访问基类字段实例值时优先使用 `try_get_by_name`/`get_ptr` 自动算好地址，不要拿基类字段的 `offset` 直接加派生对象地址（多继承下会错位）。
