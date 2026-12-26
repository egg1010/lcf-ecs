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

本例演示枚举注册与名称/数值互转、运行时枚举数组批量注册、`add_base` 继承关系登记与向上转型、派生类查询基类成员，以及 `freeze` / `unfreeze` 在冻结期保护注册表免受写操作修改的接口行为。

## 完整示例

```cpp
#include "reflection/manager.hpp"
#include <cstdio>
#include <vector>

enum class Color : int
{
    red = 1,
    green = 2,
    blue = 3
};

struct Shape
{
    int tag = 1;
    int area() const noexcept { return tag; }
};

struct Circle : Shape
{
    int radius = 5;
};

int main()
{
    reflect::manager m;

    // 1. 枚举注册（initializer_list 重载；失败返回非成功 operating_message，不 abort）
    operating_message e1 = m.add_enum<Color>("Color", {
        {Color::red, "red"},
        {Color::green, "green"},
        {Color::blue, "blue"}
    });
    std::printf("enum register ok=%d\n", int(e1.ok()));

    // 再次传入完全相同的 (值, 名) 幂等跳过、成功返回 (增量合并, 不报错)
    operating_message e_same = m.add_enum<Color>("Color", { {Color::red, "red"} });
    std::printf("enum same ok=%d\n", int(e_same.ok()));

    // 同名异值或同值异名冲突才返回 om_err_reflect_duplicate, 且不改动已有枚举表
    operating_message e_dup = m.add_enum<Color>("Color", { {Color::red, "scarlet"} });
    std::printf("enum conflict ok=%d code=%u\n", int(e_dup.ok()), e_dup.code());

    // 枚举查询视图：纯查询接口全部不报错
    reflect::enum_view ev = m.get_enum<Color>();
    if (ev.valid())
    {
        const char* name = ev.value_to_name(Color::green); // 模板按枚举类型推导
        Color col = Color::red;
        bool found = ev.name_to_value("blue", col); // 成功写入 col 并返回 true；未命中返回 false 且不改 col
        std::printf("color green=%s, blue found=%d val=%d, count=%zu\n",
                    name ? name : "(null)", int(found), int(col), ev.value_count());

        // 未命中时不修改原输出变量
        Color untouched = Color::green;
        bool miss = ev.name_to_value("not_an_enum_item", untouched);
        std::printf("miss=%d untouched_is_green=%d\n", int(miss), int(untouched == Color::green));

        ev.for_each_value([](uint64_t v, const char* n) {
            std::printf("  value=%llu name=%s\n", static_cast<unsigned long long>(v), n ? n : "");
        });
    }

    // 2. 继承登记与按名成员查找：add_base<D, B>() 要求 D、B 均已注册且为 public 继承
    m.add_type<Shape>();
    m.add_field<Shape>("tag", &Shape::tag);
    m.add_method<&Shape::area>("area");

    m.add_type<Circle>();
    m.add_field<Circle>("radius", &Circle::radius);
    operating_message b_ok = m.add_base<Circle, Shape>(); // 内部用 static_cast 调整子对象指针，虚基类/多继承同样正确

    Circle c;
    reflect::query_view qc = m.get<Circle>();
    int* tag_ptr = qc.try_get_by_name<int>(&c, "tag"); // 命中基类 Shape 的 tag
    if (tag_ptr != nullptr) { *tag_ptr = 42; }

    int area = qc.try_invoke<int>(&c, "area").value_or(-1); // 基类方法也可直接调用（若需返回值 int）
    int area2 = 0;
    (void)qc.invoke_into<int>(area2, &c, "area"); // 推荐错误码接口

    // 继承关系查询视图
    reflect::inheritance_view iv = m.get_inheritance<Circle>();
    bool is_shape = iv.is_derived_from<Shape>();
    Shape* up = iv.upcast<Shape>(&c); // 模板版本返回 Base*，失败返回 nullptr（也有 void* upcast(void*, int) 重载）
    std::printf("tag=%d area=%d is_derived=%d up=%p direct_bases=%zu\n",
                c.tag, area2, int(is_shape), static_cast<void*>(up), iv.base_count());
    std::printf("try_invoke area=%d invoke_into area2=%d base_ok=%d\n", area, area2, int(b_ok.ok()));

    // 3. 冻结与解冻：冻结期所有注册/改名/删除等修改接口返回 om_err_reflect_frozen（不 abort）
    m.freeze();
    operating_message frozen_add = m.add_field<Circle>("extra", &Circle::radius);
    std::printf("frozen=%d add_while_frozen_code=%u is_frozen_code=%d\n",
                int(m.frozen()), frozen_add.code(), int(frozen_add.code() == om_err_reflect_frozen));

    // 注意：冻结只挡写操作，查询仍然正常！
    int* still_reads = qc.try_get_by_name<int>(&c, "radius");
    std::printf("read while frozen ok=%d\n", int(still_reads != nullptr));

    m.unfreeze();
    std::printf("after unfreeze frozen=%d\n", int(m.frozen()));
    return 0;
}
```

## 要点与注意事项

### 1. 枚举注册与运行时数组重载

- 三个公开重载：
  - `m.add_enum<E>(const char* name, std::initializer_list<std::pair<E, const char*>> items)`
  - `m.add_enum<E>(const char* name, const std::pair<E, const char*>* items, size_t count)` —— 运行时数组重载，可直接传 `std::vector<std::pair<E, const char*>>` 的 `.data()` 和 `.size()`：
  - `m.add_enum<E>(const char* name, std::span<const std::pair<E, const char*>> items)` —— `std::span` 只读视图重载：
    ```cpp
#include "reflection/manager.hpp"
#include <cstdio>
#include <span>
#include <vector>

enum class Color : int { red = 1, green = 2, blue = 3, alpha = 4 };

int main()
{
    reflect::manager m;
    std::vector<std::pair<Color, const char*>> items = {
        {Color::red, "red"}, {Color::green, "green"}
    };
    // 运行时数组 / vector 指针+数量重载，或 std::span 重载
    operating_message om = m.add_enum<Color>("ColorRuntime", items.data(), items.size());
    std::pair<Color, const char*> more[] = { {Color::blue, "blue"}, {Color::alpha, "alpha"} };
    om += m.add_enum<Color>("ColorRuntime", std::span<const std::pair<Color, const char*>>(more));
    std::printf("ok=%d count=%zu\n", int(om.ok()), m.get_enum<Color>().value_count()); // ok=1 count=4
    return om.ok() ? 0 : 1;
}
    ```
- 参数校验：
  - 枚举名 `name` 为空或空串、任一枚举项名 `items[i].second` 为空 → 返回 `om_err_reflect_invalid_name`。
  - `items == nullptr` 且 `count > 0` → 返回 `om_err_invalid_argument`；`count == 0` 允许（登记零项枚举）。
  - **再次调用 `add_enum` 走增量合并**：与已有项完全相同的 `(值, 名)` 幂等跳过、成功返回；只把新的 `(值, 名)` 项追加进去（先注册空列表 `count == 0` 后再追加同样支持）。需要彻底替换整个枚举时先 `m.remove_enum<E>()`。
  - **冲突整批拒绝**：与已有项（或同批内部）出现“同值异名”或“同名异值”时，本次调用整体返回 `om_err_reflect_duplicate`，不写入任何新项、也不修改已有项；首次注册批内自相冲突同样不登记该枚举。
  - 若分配内存中途失败，本次已追加的枚举项会自动回滚到调用前的大小，并返回失败 `operating_message`；同批内完全相同的 `(值, 名)` 去重只登记一次。
- 有符号底层类型的负枚举值会按底层整数类型转换为 `uint64_t` 存储，`value_to_name` 与 `name_to_value` 采用同一套转换，负值往返一致。

### 2. 继承登记三接口与虚继承

| 接口 | 约束与行为 |
|------|------------|
| `m.add_base<D, B>()` | `static_assert(std::is_base_of_v<B, D>)`；要求 `D`、`B` 已注册（否则 `om_err_reflect_type_not_found`），且 `D*` 可隐式转换为 `B*`（即 public 无歧义继承；public 虚继承同样满足，内部 `static_cast` lambda 自动处理虚基类偏移）。对私有/保护继承返回 `om_err_unsupported_operation`（可改用 `add_base_with_adjuster`）。重复添加同一基类或形成继承环返回非成功 `operating_message`（继承环为 `om_err_invalid_argument`） |
| `m.add_base_with_offset<D, B>(ptrdiff_t offset)` | 按固定字节偏移记录基类子对象位置，适合确认布局的嵌套/固定偏移场景（`D`、`B` 需已注册，否则返回 `om_err_reflect_type_not_found`） |
| `m.add_base_with_adjuster<D, B>(void* (*adjust)(void*) noexcept)` | 自定义指针调整函数（或传空函数指针配合实现约定），适合私有继承、特殊布局或跨模块自定义调整。字段/方法查找命中该基类时自动用 `adjust` 计算基类子对象地址 |

- 删除基类关系用 `m.remove_base<D, B>()`，同样返回 `operating_message`。
- **继承可见性 vs 下标枚举**：
  - `field_by_name`、`try_get_by_name`、`get_by_name`、`get_ptr`、`method_by_name`、`find_overload` 以及所有方法调用接口都会沿已注册基类向上查找，正确调整子对象地址；派生类同名字段/同名方法优先。
  - `field_count()`、`method_count()`、`field(i)`、`method(i)`、`m.get_fields<T>()`、`m.get_methods<T>()` 只统计/遍历**本类型直接成员**。序列化本类自有布局时用下标遍历，做通用属性/方法调用时用按名接口。
- `inheritance_view`（由 `m.get_inheritance<T>()` 获取，绑定本 `manager` 的存储）常用接口：
  - `is_derived_from<Base>()` / `is_derived_from(int base_tid)` 与 `is_base_of<Base>()` / `is_base_of(int derived_tid)`：注意对**类型自身**调用也返回 `true`（自反语义），所有纯查询不上报。
  - `upcast<Base>(void* derived_obj)` 返回 `Base*`、`upcast(void* derived_obj, int base_type_id)` 返回 `void*`：派生类指针转基类指针（含 `adjust_fn` 调整）；`derived_obj == nullptr` 或未找到目标基类时返回 `nullptr`，基类 id 等于本类型时返回原指针。
  - `base_count()`、`derived_count()`（只算直接基类/直接派生类）、`base_type_id_at(idx)`、`derived_type_id_at(idx)`（越界返回 `-1`）、`for_each_base(f)`（回调 `f(int base_tid, ptrdiff_t offset)`）、`for_each_derived(f)`（回调 `f(int derived_tid)`）。
  - 递归解析深度受 `LCF_REFLECT_MAX_INHERITANCE_DEPTH`（默认 `128`）限制。

### 3. 冻结语义

- `m.freeze()` / `m.unfreeze()` / `m.frozen()`（`void freeze() noexcept`、`void unfreeze() noexcept`、`bool frozen() const noexcept`）控制该 `manager` 所属 `storage` 的只读状态（也可通过 `m.store()` 取得 `storage&` 后调用 `store().freeze()` 等接口，效果相同）。
- 冻结期间，所有会修改注册表的公开接口（`add_*`、`remove_*`、`rename_*`、`rebind_*`、`set_field_*` 等）直接返回 `om_err_reflect_frozen` 并通过统一错误通道上报，**不会 abort**，已有元数据保持不变。
- 所有查询接口（`get`、`find`、`field_by_name`、`method_by_name`、`enum_view` 等）在冻结期间照常工作。
