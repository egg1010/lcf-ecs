---
id: reflection_meta
title: "reflection — 元数据字段与容量"
band: api
group: reflection
group_title: "Reflection 反射"
group_title_en: "Reflection"
band_title: "库接口"
band_title_en: "Library API"
order: 1
icon: R
header: "reflection/manager.hpp reflection/base/foundation.hpp reflection/base/meta.hpp"
---
命名空间 `reflect`。本页说明公开元数据记录（`field_meta`、`method_meta` 等）的常用查询字段、查询接口返回值语义以及数量与配置边界。

## 元数据指针与引用的使用约定

- 通过 `query_view`、`field_view`、`method_view` 拿到的元数据记录指针/引用指向模块管理的记录，用户只读使用，不要释放或改写其内部字段。
- 字段与方法记录支持后续追加：**追加**新字段或新方法不会搬移已有记录。执行**删除**（`remove_field`、`remove_method` 等）后，后续记录的下标会前移；执行 `rebind_field` 会原地更新该字段的偏移（数组字段不支持重绑定）。
- `add_aggregate_type` 自动展开的字段名依次为 `field_0`、`field_1`、…；显式 `add_field` / `add_fields` 登记的字段名就是调用方给定的名字。

## field_meta（字段元数据）

获取入口：
- `q.field_ptr(i)` / `fv.at(i)`：返回 `const field_meta*`，越界或无效返回 `nullptr`，不上报（只看本类型直接字段）。
- `q.field(i)` / `fv[i]`：返回 `const field_meta&`，越界上报 `om_err_out_of_range` 并返回静态兜底记录引用。
- `q.field_by_name(name)` / `m.field<T>(name)`：返回 `const field_meta*`（含基类字段查找，派生类同名字段优先），未找到、名为空或视图无效返回 `nullptr`，不上报。**只返回元数据指针，不给字段地址**。
- `q.local_field_by_name(name)`：返回 `const field_meta*`（**只查本类型直接声明的字段，不查基类**），未找到、名为空或视图无效返回 `nullptr`，不上报；同样只返回元数据指针。
- `q.find_field(name)` / `q.get_ptr(obj, field_name)`：需要直接拿对象内字段地址时使用（两者都含基类字段查找）。`q.get_ptr` 返回 `void*`（`const` 重载返回 `const void*`）；`q.find_field` 返回 `resolved_field`（含 `meta` 成员与 `address(obj)` 方法）。访问器字段没有可暴露的地址，上述指针/`address` 均返回 `nullptr`，请用 `read_field` / `write_field` 读写。用法细节见 [reflection — 接口与用法](reflection_usage.md) 3.1 节。

| 公开字段 / 方法 | 类型 | 说明 |
|-----------------|------|------|
| `name` | `const char*` | 字段名（字符串池驻留） |
| `offset` | `ptrdiff_t` | 相对所属类型子对象起点的字节偏移（从基类查到的字段记录相对基类子对象；访问器字段不用 offset）。继承体系下拿对象内准确地址请用 `get_ptr` / `try_get_by_name` / `resolved_field::address` |
| `type_id` | `int` | 字段类型（数组为元素类型）的 `type_id` |
| `flags` | `uint8_t` | `field_flag_const`（`1u << 0`）、`field_flag_private`（`1u << 1`）、`field_flag_accessor`（`1u << 2`，访问器标志，查询用 `has_accessor()`） |
| `array_rank` | `uint32_t` | 数组维数：`0` 非数组；`>= 1` 支持任意维（无 4 维上限） |
| `total_elements` | `size_t` | 数组元素总数（非数组为 `0`） |
| `extent_at(dim)` | `size_t` | 第 `dim` 维（从 `0` 起，支持任意维数）长度；`dim >= array_rank` 或字段为非数组时返回 `0` |
| `element_stride` | `size_t` | 单元素字节步长（数组有效） |
| `trivially_copyable` | `bool` | 字段（数组为元素）是否可平凡拷贝 |
| `read_accessor()` / `write_accessor()` | `field_read_func` / `field_write_func` | 访问器回调查询方法（返回 `nullptr` 表示非访问器；`write_accessor()` 为空表示只读）。日常读写直接用 `read_field` / `write_field` |
| `attrs()` | `const dense<attr_entry>&` | 该字段当前属性列表（只读引用；无属性时 `size()` 为 `0`；设置属性用 `set_field_attr`） |
| `cold` | `field_cold_meta*` | 扩展元数据块指针（普通标量字段为 `nullptr`；`field_meta` 本身是 56 字节平凡可复制记录，维度/属性/访问器通过上述方法查询） |
| `has_accessor()` | `bool` | 是否为访问器字段（用 `read_field`/`try_get_value` 读、`write_field`/`try_set_value` 写） |
| `is_const()` / `is_private()` | `bool` | 标志位查询 |

字段属性的读写通过 `set_field_attr` 与 `attribute_view`（见 [reflection — 接口与用法](reflection_usage.md)）进行；只读查看已存属性也可用 `fm.attrs()`（每项 `attr_entry` 含 `key_hash` 与 `value` `void_any`）。

## method_meta（方法元数据）

获取入口：

- `q.method_ptr(i)`（或 `mv.at(i)`）→ `const method_meta*`：只看本类型直接方法；越界或视图无效返回 `nullptr`，不上报。
- `q.method(i)` → `const method_meta&`：越界上报 `om_err_out_of_range` 并返回静态兜底引用。
- `q.method_by_name(name)` / `m.method<T>(name)` → `const method_meta*`：含基类查找（先本类型再基类）；存在同名重载时**返回首个注册的同名方法**，不按实参类型挑选重载；未命中、名为空或视图无效返回 `nullptr`，不上报。
- `q.find_overload(name, given_ids, n_args)` → `const method_meta*`：按参数类型 `type_id` 列表（去 cv、去引用后）精确匹配重载（含基类），未命中返回 `nullptr`，不上报。

拿到 `const method_meta*` 后可以直接发起调用，省去每次按名查找与匹配重载：`q.invoke_method_into<R>(out, obj_ptr, m_ptr, args...)` / `m.invoke_method(out, obj, m_ptr, args...)`（`R` 为非引用值类型，写入 `out`）、`invoke_method_void`（忽略返回值）、`try_invoke_method<R>`（软失败不上报）。注意按记录调用**不校验实参个数与类型**，调用方须保证实参与该记录签名一致；参数、返回值与错误码细节见 [reflection — 接口与用法](reflection_usage.md) 第 5 节。

| 公开查询字段 | 类型 | 说明 |
|--------------|------|------|
| `name` | `const char*` | 方法名（同名重载各占一条记录） |
| `arg_count` | `uint32_t` | 参数个数，不设 255 上限 |
| `return_type_id` | `int` | 返回类型 `type_id`（`void` 为 `-1`；`T&`/`const T&` 为被引用类型去 cv 后的 `type_id`） |
| `return_kind` | `uint8_t` | 返回类别常量：`method_return_void`（`0`）、`method_return_value`（`1`）、`method_return_ref`（`2`，含 `T&` 与 `const T&`） |
| `return_is_const` | `bool` | 引用返回指向的对象是否为 `const`（`return_kind == method_return_ref` 时有意义） |
| `is_static` | `bool` | 是否静态/自由函数 |
| `is_const` | `bool` | 成员函数是否 `const` 限定 |
| `is_volatile` | `bool` | 成员函数是否 `volatile` 限定 |
| `is_noexcept` | `bool` | 成员函数是否 `noexcept` 限定 |
| `ref_qual` | `uint8_t` | 引用限定：`0` 无、`1` 为 `&`、`2` 为 `&&` |
| `arg_type_ids` | `const int*` | 参数类型 id 列表（每项为去引用、去顶层 cv 后的 `type_id`；`arg_count` 为 `0` 时指针可为 `nullptr`） |
| `vtable_offset` | `int` | 通过 `add_virtual_method` 记录的虚表槽位偏移；普通方法为 `-1` |
| `declaring_type_id` | `int` | 声明该方法的所属类型 `type_id`（与类型 `type_id_value()` 对应；调用直接按记录接口时用于对象地址换算） |

## field_view 与 method_view

`m.get_fields<T>()` 返回 `field_view`，`m.get_methods<T>()` 返回 `method_view`。两者只遍历**本类型直接字段 / 直接方法**（不含基类），支持范围 `for`：

| 接口 | 说明 |
|------|------|
| `size()` / `empty()` | 元素个数 / 是否为空 |
| `begin()` / `end()` | 迭代器（解引用得到 `const field_meta&` 或 `const method_meta&`） |
| `at(i)` | 返回 `const field_meta*` / `const method_meta*`；越界返回 `nullptr`，不上报 |
| `operator[](i)` | 返回 `const` 记录引用；越界上报 `om_err_out_of_range` 并返回静态兜底记录引用 |

## 枚举与 type_state 常量

`type_meta::state` 取 `type_state` 下的常量：`type_state::empty`（`0`）、`type_state::live`（`1`）、`type_state::retired`（`2`）。日常判断类型可用性用 `q.valid()` 或 `m.has<T>()` 即可。

枚举查询通过 `m.get_enum<E>()` 的 `enum_view` 进行；注册枚举类型 `E` 不需要单独调用类型注册接口（枚举元数据独立存放）。`name_to_value` 与 `value_to_name` 均按枚举底层整数类型做标准整型转换，有符号负枚举值可正确往返对应。

## 数量与配置边界汇总

| 项目 | 规则 |
|------|------|
| 显式注册字段数量（`add_field` / `add_fields` / `add_field_raw` / `add_private_offsets`） | 不设固定上限，仅受可用内存约束 |
| 方法数量与同名重载数量 | 不设固定上限，仅受可用内存约束 |
| 字段/方法容量预留（`reserve_fields<T>(count)` / `reserve_methods<T>(count)`） | 在 `manager` 或其 `store()` 返回的 `storage` 上调用，为 `T` 预留至少 `count` 个字段/方法的容量；**不改变 `field_count()`/`method_count()`**，`T` 未登记时会先建立其类型记录。冻结返回 `om_err_reflect_frozen`，分配失败返回 `om_err_out_of_memory`（详见 [reflection — 接口与用法](reflection_usage.md) 第 2 节） |
| 方法参数个数 | `arg_count` 为 `uint32_t`，无 255 上限；参数类型 id 表在注册时创建，内存不足返回 `om_err_out_of_memory` |
| `REFLECT_MAX_FIELDS` | 默认 `256`，可取 `1..1024` 任意整数（不要求 2 的幂），超出触发 `static_assert`；只约束 `add_aggregate_type<T>` 自动展开字段数，不影响显式注册 |
| `LCF_REFLECT_MAX_INHERITANCE_DEPTH` | 默认 `128`（正整数）：继承链按名查找、方法匹配与继承视图递归查找的深度保护上限 |
| 嵌套路径 `get_by_path` | 字段路径层级上限为 `256`（超出返回 `nullptr`） |

## offset_desc（按偏移批量注册用结构）

`offset_desc` 定义于 `reflection/base/foundation.hpp`：

| 字段 | 类型 | 含义 |
|------|------|------|
| `name` | `const char*` | 字段名 |
| `offset` | `size_t` | 字节偏移（无符号 `size_t` 入参，超过 `PTRDIFF_MAX` 时拒绝并返回 `om_err_invalid_argument`；记录中存为 `ptrdiff_t`，超过 4 GiB 不截断） |
| `type_id` | `int` | 字段类型 id（须 `> 0`） |
| `size` | `uint32_t` | 字段字节大小（记入 `element_stride`） |
| `trivially_copyable` | `bool` | 是否可平凡拷贝 |

`m.add_private_offsets<T>(descs, count)` 或 `m.add_field_raw<T>(desc.name, desc.offset, desc.type_id, desc.size, desc.trivially_copyable)` 使用以上字段按偏移登记字段（`field_flag_private` 自动置位）。

## 反射错误码与字符串显示

以下 10 个反射专有错误码全部并入全局统一错误目录，可直接用 `::om_error_name` / `::om_error_desc` 查询：

| 错误码常量 | 英文名（`om_error_name`） | 中文说明含义（`om_error_desc` 返回值） |
|------------|--------------------------|----------------------------------------|
| `om_err_reflect_type_not_found` | `"reflect_type_not_found"` | 目标类型未注册 |
| `om_err_reflect_field_not_found` | `"reflect_field_not_found"` | 字段未找到 |
| `om_err_reflect_method_not_found` | `"reflect_method_not_found"` | 方法未找到或参数不匹配 |
| `om_err_reflect_enum_not_found` | `"reflect_enum_not_found"` | 枚举未注册 |
| `om_err_reflect_duplicate` | `"reflect_duplicate"` | 重复定义（类型名、字段名、方法指针或枚举项冲突） |
| `om_err_reflect_frozen` | `"reflect_frozen"` | 反射表已冻结，禁止写入 |
| `om_err_reflect_busy` | `"reflect_busy"` | 类型已退役或状态不允许当前操作 |
| `om_err_reflect_limit` | `"reflect_limit"` | 数量或容量限制：`add_aggregate_type` 字段数超过 `REFLECT_MAX_FIELDS` 自动展开探测上限（显式字段/方法数与方法参数个数不受此限） |
| `om_err_reflect_invalid_name` | `"reflect_invalid_name"` | 名称非法（空字符串或空指针） |
| `om_err_reflect_aggregate_unsupported` | `"reflect_aggregate_unsupported"` | `add_aggregate_type` 遇到位域/裸 C 数组成员/带数据基类（或无法绑定真实成员地址）时返回；**不登记类型、零残留** |

查询示例：

```cpp
#include "reflection/manager.hpp"
#include <cstdio>

int main()
{
    reflect::manager m;
    m.add_type_as<int>("the_int");
    operating_message err = m.add_type_as<double>("the_int"); // 名字被占用

    std::printf("%.*s\n", static_cast<int>(::om_error_name(err).size()), ::om_error_name(err).data());
    std::printf("%.*s\n", static_cast<int>(::om_error_desc(err).size()), ::om_error_desc(err).data());

    // 注册错误钩子统一接收错误码与现场 subject/item/index
    set_om_error_hook(+[](const operating_message& om, const om_error_site& site, void*) noexcept
    {
        std::printf("hook err=%s item=%s\n",
                    ::om_error_name(om).data(),
                    site.item != nullptr ? site.item : "");
    }, nullptr);

    m.set_field_flags<int>("missing", 0); // 字段不存在 -> 钩子被调用并打印 item=missing
    set_om_error_hook(nullptr);
    return err.ok() ? 1 : 0;
}
```
