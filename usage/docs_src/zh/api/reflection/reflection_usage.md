---
id: reflection_usage
title: "reflection — 接口与用法"
band: api
group: reflection
group_title: "Reflection 反射"
group_title_en: "Reflection"
band_title: "库接口"
band_title_en: "Library API"
order: 0
icon: R
header: "reflection/manager.hpp reflection/ops/views.hpp part/operating_message.hpp"
---
命名空间 `reflect`。库提供类型注册、字段与方法元数据查询、继承链可见性查找、方法调用、枚举查询、属性/比较/构造/转换/容器/继承等辅助视图，以及统一错误上报。包含 `"reflection/manager.hpp"` 即可获得 `manager`、`query_view`、`enum_view`、`field_view` / `method_view` 与全部视图定义。

## 1. 入口对象与存储范围

| 入口 | 类型 / 返回 | 说明 |
|------|-------------|------|
| `reflect::manager` | 类（默认构造 `reflect::manager m;`） | 高层注册与查询门面，内部自带一份独立的存储。多个 `manager` 实例之间的注册互不影响 |
| `reflect::global()` | `storage&` | 进程级共享的全局存储单例（`include/reflection/core/storage.hpp`） |
| `reflect::try_get<T>()` / `reflect::try_get_by_name(name)` | `query_view` | **只查询 `reflect::global()` 全局存储**（未注册时 `valid()` 为 `false`），不会查某个 `manager` 实例的私有存储 |

> 使用 `reflect::manager m;` 注册的类型，请用 `m.get<T>()`（按类型 `T`）或 `m.find(name)`（按类型注册名）查询。若直接用 `reflect::global()`（`storage&`）注册（它提供与 `manager` 对应的大部分 `add_*`/`remove_*`/`rename_*`/`get_*` 方法），则用全局 `reflect::try_get<T>()` 或 `query_view` / 视图工厂读取。
>
> 各视图的获取也有作用域区别：`m.get_hash<T>()`、`m.get_construct<T>()`、`m.get_convert<T>()` 等经 `q.meta()` 构造，绑定本 `manager` 的元数据。而 `reflect::get_compare<T>()`、`reflect::get_construct<T>()`、`reflect::get_inheritance<T>()` 等 `reflect::get_xxx<T>()` 无参模板工厂以 `global().get_type(...)` 取元数据，用于全局存储注册的类型；也可传入已有的 `const query_view&` 调用 `reflect::get_compare(q)`、`reflect::get_construct(q)` 等重载复用指定视图。

`manager` 上判断/获取类型的常用接口：

- `m.has<T>()` → `bool`；`m.type_count()` → `size_t`（已登记类型条目数）。
- `m.get<T>()` → `query_view`（**纯查询**，按 `type_id` 查本管理器的存储；未注册时返回 `valid() == false` 的视图，**不会自动登记类型**，也不上报错误）。
- `m.find(const char* type_name)` → `query_view`（**纯查询**，按注册名查，未找到返回 `valid() == false` 的视图，不上报错误）。
- `m.field<T>(name)` / `m.method<T>(name)` → `const field_meta*` / `const method_meta*`（支持查基类成员；只返回元数据指针，不给字段地址；未命中、名为空或 `T` 未注册时返回 `nullptr`，不上报）。
- 其他调用级便利接口：`m.invoke<R>(out, obj, name, args...)` / `m.invoke_void(obj, name, args...)`（均返回 `operating_message`，`obj` 为非 const 左值引用）、`m.try_invoke<R>(obj, name, args...)`（软失败不上报，`obj` 为 `T&`，`R = T&` 引用时返回 `T*`）。

## 2. 类型注册与“无上限”的精确边界

| 注册方式 | 接口 | 字段数/数量约束 | 自动字段命名 |
|----------|------|-----------------|--------------|
| 空类型骨架 | `add_type<T>()`、`add_type_as<T>(name)` | 只登记类型本身，不自动展开字段 | — |
| 聚合自动展开 | `add_aggregate_type<T>(name = nullptr)` | 受 **`REFLECT_MAX_FIELDS`**（默认 `256`，可设 `1..1024` 任意整数）约束 | 固定为 **`field_0`、`field_1`、…**（**不是 C++ 变量原名**） |
| 显式单字段 | `add_field<T>(name, &T::member)` / `add_field_raw<T>(...)` | **无固定上限**，仅受可用内存约束 | 调用方给定的 `name` |
| 显式批量字段 | `add_fields<T>(std::pair...)` 或 `add_fields<T>(tuple)` / `add_private_offsets<T>(...)` | **无固定上限**，仅受可用内存约束 | `pair` 首元素给定的名字 |
| 类内元组自描述 | `add_reflect_fields<T>()` | **无固定上限**，仅受可用内存约束 | `reflect_fields()` 元组里给定的名字 |
| 友元访问批量注册 | `add_accessed_members<T>()` | **无固定上限**，仅受可用内存约束 | `reflect_access<T>` 各列表给定的名字 |
| 方法注册 | `add_method<Fn>(name)` / `add_method(name, ptr)` / `add_methods(tuple)` / `add_static_method` / `add_virtual_method` | **方法数与同名重载数均无固定上限**；`arg_count` 为 `uint32_t`，**取消 255 参数上限**，256 及更多参数可正常注册调用 | `name`（同名重载并存） |

### `add_aggregate_type<T>` 自动展开的边界与回退

`add_aggregate_type<T>` 依赖 C++20 结构化绑定展开，因此只有在满足下列条件时才自动展开字段：

- 类型是聚合体、可默认构造；
- 实际非静态数据成员个数不超过 `REFLECT_MAX_FIELDS`（默认 `256`）；
- 成员中**不含位域、不含裸 C 数组成员**；
- **不含带数据成员的基类**（空基类或无数据基类不影响聚合展开识别）；
- 成员中**不含引用类型成员**。

不满足上述自动展开条件时，**绝不触发硬编译错误**，返回规则如下：

- **字段总数超过 `REFLECT_MAX_FIELDS`**：返回 **`om_err_reflect_limit`**，不登记该类型（`m.has<T>()` 为 `false`，零残留）。处理：① 若成员数在 `1..1024` 内，在包含反射头文件前 `#define REFLECT_MAX_FIELDS <N>` 调大探测上限（支持任意整数，不要求 2 的幂）；② 直接用 `add_type<T>()` 登记类型后按名字段 `add_field` / `add_fields` 注册，字段总数不受 `REFLECT_MAX_FIELDS` 约束。
- **含位域、裸 C 数组成员、带数据成员的基类**（或展开中检出引用成员无法绑定实际对象内地址）：返回 **`om_err_reflect_aggregate_unsupported`**，同样不登记该类型、零残留。处理：先 `m.add_type<T>()` 登记类型基本信息（大小/对齐/构造析构元数据），再手工注册字段：
  - 普通数据成员（**含裸 C 数组成员**，任意维 C 数组手工 `add_field` 也按数组字段注册）：`m.add_field<T>(name, &T::member)`；
  - 位域或需要自定义读写的成员：用 `m.add_field_accessor<T>(name, field_type_id, read_fn, write_fn)` 配读写回调注册（见 3.1 节），或用 `add_field_raw` 按已知布局偏移注册；
  - 私有成员：配合 `reflect_access<T>` 或类内 `friend`/`reflect_fields()`。
- **非聚合类型，或不可默认构造的聚合**：与 `add_type<T>()` 一致，只登记类型基本信息（`field_count == 0`）并成功返回 `ok`，不报错。

自动展开得到的 `field_0` 等名字**不对应成员变量原名**；凡依赖业务字段名（如 `field_by_name("hp")`）的场景，都应使用 `add_field` / `add_fields` / `reflect_fields` 显式命名注册。

### 字段与方法容量预留（`reserve_fields` / `reserve_methods`）

两个接口签名为：

```cpp
template<typename T> operating_message reserve_fields(size_t count) noexcept;
template<typename T> operating_message reserve_methods(size_t count) noexcept;
```

它们既可直接在 `reflect::manager` 上调用（`m.reserve_fields<T>(count)` / `m.reserve_methods<T>(count)`），也可在 `reflect::storage` 上同名调用（如 `m.store().reserve_fields<T>(count)` 或 `reflect::global().reserve_methods<T>(count)`；`m.store()` 返回该 `manager` 持有的 `storage&`）。

| 项目 | `reserve_fields<T>(count)` | `reserve_methods<T>(count)` |
|------|----------------------------|-----------------------------|
| 预留内容 | 为类型 `T` 预留至少 `count` 个字段的存储与索引容量 | 为类型 `T` 预留至少 `count` 个方法的存储与索引容量 |
| `count` 的含义 | 期望容纳的字段总数容量（不是“在现有基础上额外增加 `count` 个”）。已有容量不少于 `count` 时不会缩小已有容量 | 期望容纳的方法总数容量（同名重载的每个方法各占一项）；同理不会缩小已有容量 |
| 对数量的影响 | **不改变当前 `field_count()`**，不注册任何字段，`field(i)` 的下标遍历范围不变 | **不改变当前 `method_count()`**，不注册任何方法，`method(i)` 的下标遍历范围不变 |
| `T` 尚未登记时 | 确保 `T` 的类型记录已建立（仅类型骨架，`field_count()` 仍为 `0`，此后 `m.has<T>()` 为 `true`），随后可直接调用要求类型已登记的 `add_field<T>` 等接口 | 确保 `T` 的类型记录已建立（`method_count()` 仍为 `0`），随后可直接注册方法 |
| 后续注册 | 后续注册字段总数未超过预留容量时，可减少因容量不足导致的重分配；预留本身不会自动添加任何字段 | 同理减少后续注册方法时的重分配；`count == 0` 是合法入参（正常返回成功，容量不缩小） |

返回值与失败边界（均通过返回的 `operating_message` 判断，请用 `om.ok()` 检查）：

| 结果 | 触发条件与边界行为 |
|------|--------------------|
| `ok() == true`（成功） | 容量预留成功（或当前可用容量已满足 `count`），存储内容（字段/方法列表及其数量）不变 |
| `om_err_reflect_frozen` | 存储已冻结（调用过 `m.freeze()` 或对应 `storage` 的 `freeze()`）时返回并上报错误，容量不变。调用对应的 `unfreeze()` 解冻后可再次预留 |
| `om_err_out_of_memory` | 容量内存分配失败时返回并上报错误。容量预留是尽力而为的分配：失败不会清除已注册的字段/方法，也不会把 `field_count()`/`method_count()` 改成 `count`；调用前已有以及本次已成功扩大部分的容量均保留 |
| `om_err_reflect_busy` | `T` 已被 `m.retire_type<T>()` 标记为退休（`type_state::retired`）时返回并上报错误 |

示例：

```cpp
#include "reflection/manager.hpp"

struct Item { int a = 0; int b = 0; float c = 0.0f; };

int main()
{
    reflect::manager m;
    operating_message r1 = m.reserve_fields<Item>(8);   // 预留至少 8 个字段容量
    operating_message r2 = m.store().reserve_methods<Item>(4); // 通过 storage& 预留至少 4 个方法容量
    if (!r1.ok() || !r2.ok()) { return 1; }

    // 预留后 field_count() / method_count() 仍为 0，Item 的类型记录已存在
    if (m.get<Item>().field_count() != 0 || !m.has<Item>()) { return 2; }

    m.add_field<Item>("a", &Item::a);
    m.add_field<Item>("b", &Item::b);
    m.add_field<Item>("c", &Item::c);
    return m.get<Item>().field_count() == 3 ? 0 : 3;
}
```

## 3. 字段注册、私有成员与元组批量注册

所有注册接口都返回 `operating_message`，失败时不会终止程序。

类内 `reflect_fields()` 与 `reflect_access` 的完整示例：

```cpp
#include "reflection/manager.hpp"
#include <cstdio>
#include <tuple>
#include <utility>

struct Point
{
    int x = 0;
    double weight = 1.0;

private:
    int secret = 7;
    int twice(int k) const { return 2 * k; }
    static int origin() { return 0; }

    template<typename>
    friend struct ::reflect::reflect_access;

public:
    static auto reflect_fields()
    {
        return std::tuple{
            std::pair<const char*, int Point::*>{"x", &Point::x},
            std::pair<const char*, int Point::*>{"secret", &Point::secret}
        };
    }
};

template<>
struct reflect::reflect_access<Point>
{
    static auto fields()
    {
        return std::tuple{
            std::pair<const char*, double Point::*>{"weight", &Point::weight}
        };
    }
    static auto methods()
    {
        return std::tuple{
            std::pair<const char*, int (Point::*)(int) const>{"twice", &Point::twice}
        };
    }
    static auto static_methods()
    {
        return std::tuple{
            std::pair<const char*, decltype(&Point::origin)>{"origin", &Point::origin}
        };
    }
};

int main()
{
    reflect::manager m;
    if (!m.add_type<Point>().ok()) { return 1; }
    if (!m.add_reflect_fields<Point>().ok()) { return 2; }
    if (!m.add_accessed_members<Point>().ok()) { return 3; }

    reflect::query_view q = m.get<Point>();
    Point p;
    int* sec = q.try_get_by_name<int>(&p, "secret");
    if (sec != nullptr) { *sec = 10; }
    auto r = q.try_invoke<int>(&p, "twice", 6);
    return (sec != nullptr && *sec == 10 && r.has_value() && *r == 12
            && m.get<Point>().field_count() == 3 && m.get<Point>().method_count() == 2) ? 0 : 4;
}
```

### 私有成员注册的四种等价途径

1. **类内公开 `public: static auto reflect_fields()` 元组**（需为公开可访问的静态成员函数）：类内声明 `static auto reflect_fields() { return std::tuple{ std::pair{ "name", &T::member }, ... }; }`，外部调 `m.add_reflect_fields<T>()`。若 `T` 没有可调用的 `reflect_fields()`，返回 `om_err_unsupported_operation`。
2. **`reflect_access<T>` + `add_accessed_members<T>()`**：类内声明 `template<typename> friend struct ::reflect::reflect_access;`，类外特化 `template<> struct reflect::reflect_access<T>`，按需提供静态 `fields()`（字段对元组）、`methods()`（成员函数指针对元组）、`static_methods()`（静态/自由函数指针对元组）。`add_accessed_members<T>()` 只调用实际存在的那几类列表并合并结果；三者都不提供时返回 `om_err_unsupported_operation`。
3. **类内成员函数或 `friend` 函数中直接取地址**：在类的成员函数或友元函数内执行 `m.add_field<T>("secret", &T::secret)`、`m.add_method<&T::twice>("twice")`。
4. **偏移描述注册（不建议优先用）**：`add_field_raw<T>(name, offset, type_id, size, trivially_copyable)` 或 `add_private_offsets<T>(descs, count)`（结构见 [reflection — 元数据字段与容量](reflection_meta.md)），自动附加 `field_flag_private` 标志，但不具备成员指针访问的类型安全性。

> `std::pair{ "x", &T::x }` 用 CTAD 推导首元素为字符数组类型时内部按 `const char*` 读取；批量元组统一用 `std::tuple` 包裹。

## 3.1 任意维数组、访问器字段与按名查找字段

### 任意维数组字段（不再限制 4 维）

- 显式 `add_field<T>(name, &T::member)` 对任意维 C 数组（如 `int m[2][3][4][5][2]`，维数 ≥ 1 不设 4 维上限）和 `std::array<T, N>` 自动按数组字段注册。
- 运行时维度描述接口：`m.add_array_field<T>(name, offset, elem_type_id, extents, elem_stride = 0, tc = true)`（`extents` 为 `std::span<const size_t>`，支持任意维数；`elem_stride == 0` 时尝试取已注册元素类型的 `size`，仍取不到返回 `om_err_invalid_argument`；某维长度为 `0` 或总元素数乘法溢出返回 `om_err_out_of_range`）。底层存储 `storage` 对应接口为 `register_array_field_span<T>`。
- 维度与元素寻址查询（`query_view`）：

| 接口 | 返回类型 | 说明 |
|------|----------|------|
| `is_array(i)` / `is_array_by_name(name)` | `bool` | `array_rank > 0` 时为 `true` |
| `array_rank(i)` / `array_rank_by_name(name)` | `uint32_t` | 维数（`0` 为非数组） |
| `array_total_elements(i)` / `array_total_elements_by_name(name)` | `size_t` | 各维长度乘积（非数组为 `0`） |
| `array_element_stride(i)` / `array_element_stride_by_name(name)` | `size_t` | 单元素字节步长 |
| `array_extent(field_idx, dim)` / `array_extent_by_name(name, dim)` | `size_t` | 第 `dim` 维长度（`dim` 从 `0` 起，超出维数返回 `0`；也可直接调 也可直接调 `fm.extent_at(dim)`，语义相同） |
| `array_element_ptr(obj, field_idx, element_idx)` / `array_element_ptr_by_name` | `void*` / `const void*` | 按一维展开下标 `element_idx`（`size_t`）乘 `element_stride` 定位；越界返回 `nullptr` |
| `try_array_get<T>` / `try_array_set<T>`（及 `*_by_name`） | `T*` / `bool` | 软失败不上报；`array_get<T>` / `array_set` 为引用/void 接口（失败上报并给兜底值/不写入） |

### 访问器字段（位域、引用成员、计算属性）

位域不能取成员指针，普通 `get_ptr` 也无法表达“通过函数读写的值”。用访问器字段解决：

```cpp
#include "reflection/manager.hpp"
#include <cstdio>

// read_fn(obj, dst_value): 从 obj 所属对象读取字段值写到 dst_value 指向的 field_type_id 类型对象
// write_fn(obj, src_value): 把 src_value 的值写入 obj 所属对象的字段 (只读访问器传 nullptr)
// 回调类型签名:
// using field_read_func  = void (*)(const void* obj, void* dst_value) noexcept;
// using field_write_func = void (*)(void* obj, const void* src_value) noexcept;

struct Meter
{
    unsigned raw = 20;
    unsigned level() const noexcept { return raw >> 2; }
    void set_level(unsigned v) noexcept { raw = v << 2; }
};

int main()
{
    reflect::manager m;
    m.add_type<Meter>();
    const int tid_u32 = type_id::get_type_id<unsigned>();
    m.add_field_accessor<Meter>("level", tid_u32,
        +[](const void* obj, void* dst) noexcept {
            *static_cast<unsigned*>(dst) = static_cast<const Meter*>(obj)->level();
        },
        +[](void* obj, const void* src) noexcept {
            static_cast<Meter*>(obj)->set_level(*static_cast<const unsigned*>(src));
        });

    Meter meter;
    unsigned lv = 0;
    operating_message r = m.get<Meter>().read_field<unsigned>(&meter, "level", lv); // lv == 5
    operating_message w = m.get<Meter>().write_field<unsigned>(&meter, "level", 12u); // raw -> 48
    std::printf("read_ok=%d lv=%u write_ok=%d raw=%u\n", int(r.ok()), lv, int(w.ok()), meter.raw);
    return (r.ok() && w.ok() && lv == 5 && meter.raw == 48) ? 0 : 1;
}
```

- 参数校验：`name` 空 → `om_err_reflect_invalid_name`；`read_fn == nullptr` 或 `field_type_id <= 0` → `om_err_invalid_argument`。
- 只读语义：`write_fn == nullptr` 时自动置 `field_flag_const`（`fm.is_const()` 为 `true`），`fm.has_accessor()` 为 `true`。
- 读写值接口（自动识别普通字段与访问器字段）：

| 接口（`query_view`） | 返回 | 失败行为 |
|----------------------|------|----------|
| `try_get_value(obj, field_idx_or_name, R& out)` | `bool` | 软失败返回 `false`（含类型不符、空对象等），**不上报**，不改 `out` |
| `read_field(obj, field_idx_or_name, R& out)` | `operating_message` | 失败上报（字段不存在 `om_err_reflect_field_not_found`、下标越界 `om_err_out_of_range`、类型不符 `om_err_type_mismatch`、空对象 `om_err_null_pointer` 等），不改 `out` |
| `try_set_value(obj, field_idx_or_name, const R& value)` | `bool` | 软失败返回 `false`（只读字段、`is_const()` 或类型不符均返回 `false`），不上报 |
| `write_field(obj, field_idx_or_name, const R& value)` | `operating_message` | 失败上报（只读字段返回 `om_err_unsupported_operation`），不改目标字段 |

> 访问器字段没有可暴露的直接内存地址：`get_ptr` 与 `try_get_by_name`（返回指针的重载）对 `has_accessor()` 字段返回 `nullptr`，请用上面的值读写接口。`for_each_array_element` 不适用于非数组字段；其 `const void*` 对象重载回调第一个参数为 `const void*`，不会经 `const_cast` 暴露可写地址。

### 按名查找字段：`field_by_name`、`local_field_by_name` 与 `find_field`

`query_view` 上常用的按名查找接口都接受 `const char* name`（`name == nullptr`、空串 `""` 或视图 `valid() == false` 时均按未找到处理，返回空结果，**不上报错误**）。它们的区别在于**是否查基类**以及**返回元数据指针还是可寻址结果**：

| 接口（`query_view`） | 返回类型 | 查找范围与返回内容 |
|----------------------|----------|--------------------|
| `local_field_by_name(name)` | `const field_meta*` | **只在本类型直接声明的字段中查找**（不查基类字段）。找到返回字段元数据指针，未找到返回 `nullptr`；不给出字段地址 |
| `field_by_name(name)` | `const field_meta*` | **在本类型及基类字段中查找**（先本类型后基类，派生类同名字段优先遮蔽基类字段）。找到返回 `field_meta*` 元数据指针，未找到返回 `nullptr`；只给元数据，不给字段地址。`m.field<T>(name)` 即调用它 |
| `find_field(name)` | `resolved_field` | **含基类字段查找**（与 `field_by_name` 同名可见性规则一致），返回 `resolved_field` 值结果；除 `meta` 外还可用 `rf.address(obj)` 直接取得字段在对象中的地址 |
| `get_ptr(obj, field_name)`（另有 `const` 重载） | `void*` / `const void*` | 按名查找（含基类字段）并直接返回字段地址；`obj` 为空、字段未找到或字段是访问器字段（`has_accessor()`）时返回 `nullptr` |

使用要点：

- **要元数据还是要地址**：`local_field_by_name` 与 `field_by_name` 只返回 `const field_meta*` 句柄，适合检查字段名、`type_id`、`is_const()`、`has_accessor()` 等属性；要给对象里的字段取地址时，普通字段用 `get_ptr` 或 `find_field(name).address(obj)`（多继承/虚继承下 `address` 已处理基类子对象偏移调整）。
- **访问器字段（`meta->has_accessor()` 为 `true`）**：`field_by_name` 与 `local_field_by_name` 仍会返回它的 `field_meta*`，但该记录没有可暴露的直接内存地址——`get_ptr(obj, name)`、指针版 `try_get_by_name` 以及 `rf.address(obj)` 都返回 `nullptr`，请改用 `read_field` / `try_get_value` 读、`write_field` / `try_set_value` 写。
- **`resolved_field` 使用时机**：`find_field` 返回的 `resolved_field` 是按值传递的定位结果，适合在字段元数据不变的一段时间内对多个同类型对象重复调用 `rf.address(obj)`；当对相关类型执行字段新增、删除、改名、重绑定或基类变更后，请重新调用 `find_field` 获取新的 `resolved_field`（`meta` 指针本身也遵循“追加字段不影响已有记录，删除/重绑定会改变已有记录”的生命周期约定）。

`resolved_field`（定义于 `reflection/base/meta.hpp`）的公开成员：

| `resolved_field` 成员 | 类型 | 说明 |
|----------------------|------|------|
| `meta` | `const field_meta*` | 命中的字段元数据指针，未找到字段（或 `name` 无效、视图无效）时为 `nullptr`。注意命中访问器字段时 `meta` 也非空 |
| `merged_offset` | `ptrdiff_t` | 合并后的字节偏移分量（相对基类子对象调整后的位置；有基类子对象偏移时**不等于**相对 `obj` 首地址的总偏移）。访问器字段不可用地址访问；日常取地址请直接用 `address(obj)`，不要手工用 `merged_offset` 相加代替 |
| `valid()` / `explicit operator bool()` | `bool` | 是否找到字段（`meta != nullptr`）；`if (rf.valid())` 与 `if (rf)` 等价 |
| `address(obj)` | 传 `void*` 返回 `void*`；传 `const void*` 返回 `const void*` | 传入对象首地址（对应 `query_view` 所属类型的对象地址），返回该字段在对象内的地址（含基类子对象调整）。当 `!rf.valid()`（`meta == nullptr`）、`obj == nullptr` 或字段是访问器字段（`meta->has_accessor()`）时返回 `nullptr` |

示例（`base_x` 定义在基类 `Base` 中，用 `find_field` 直接寻址）：

```cpp
#include "reflection/manager.hpp"

struct Base { int base_x = 1; };
struct Derived : Base { int own_y = 2; };

int main()
{
    reflect::manager m;
    m.add_type<Base>();
    m.add_field<Base>("base_x", &Base::base_x);
    m.add_type<Derived>();
    m.add_base<Derived, Base>();
    m.add_field<Derived>("own_y", &Derived::own_y);

    reflect::query_view q = m.get<Derived>();
    Derived obj;

    // local_field_by_name 只查本类型直接字段，field_by_name 含基类字段
    const reflect::field_meta* local_own = q.local_field_by_name("own_y");
    const reflect::field_meta* local_base = q.local_field_by_name("base_x"); // nullptr：base_x 来自基类
    const reflect::field_meta* base_meta = q.field_by_name("base_x");        // 非空：field_by_name 含基类字段

    auto rf = q.find_field("base_x");
    if (rf.valid())
    {
        if (auto* p = static_cast<int*>(rf.address(&obj)); p != nullptr)
        {
            *p = 42;
        }
    }

    return (local_own != nullptr && local_base == nullptr && base_meta != nullptr
            && obj.base_x == 42) ? 0 : 1;
}
```

## 4. 方法注册：完整 cv/ref/noexcept 限定与引用返回值

成员函数指针支持全部 cv 组合（非限定、`const`、`volatile`、`const volatile`）、引用限定（无限定、`&`、`&&`）与 `noexcept` 组合的任意搭配。

```cpp
#include "reflection/manager.hpp"
#include <cstdio>

struct Resource
{
    int& slot() & noexcept { return id; }
    const int& slot() const & { return id; }
    int value() const volatile noexcept { return id; }
    int take() && { return id; }
    int id = 1;
};

int main()
{
    reflect::manager m;
    m.add_type<Resource>();
    m.add_method<static_cast<int&(Resource::*)() & noexcept>(&Resource::slot)>("slot_lvalue_ref");
    m.add_method<static_cast<const int&(Resource::*)() const &>(&Resource::slot)>("slot_const_lvalue_ref");
    m.add_method<&Resource::value>("value_cv_noexcept");
    m.add_method<&Resource::take>("take_rvalue_ref");

    Resource r;
    int* p1 = m.get<Resource>().try_invoke<int&>(&r, "slot_lvalue_ref");
    const int* p2 = m.get<Resource>().try_invoke<const int&>(&r, "slot_const_lvalue_ref");
    auto v = m.get<Resource>().try_invoke<int>(&r, "value_cv_noexcept");
    return (p1 != nullptr && *p1 == 1 && p2 != nullptr && *p2 == 1 && v.value_or(0) == 1) ? 0 : 1;
}
```

`method_meta` 公开限定标记字段：`is_static`、`is_const`、`is_volatile`、`is_noexcept`、`ref_qual`（`0` 无 / `1` `&` / `2` `&&`）、`return_kind`（`method_return_void` / `method_return_value` / `method_return_ref`）、`return_is_const`、`arg_count`（`uint32_t`）、`arg_type_ids`。详见 [reflection — 元数据字段与容量](reflection_meta.md)。

### 引用返回值调用（返回指针）

`R = T&` 与 `const T&` 引用返回值支持正常注册与调用：

| 调用接口 | `R = T&` 时返回 | `R = const T&` 时返回 | 失败行为 |
|----------|------------------|-----------------------|----------|
| `q.try_invoke<R>(obj, name, args...)` | `T*` | `const T*` | 未找到/类型不符/对象为空等返回 `nullptr`，**不上报错误**；`obj` 为 `const T*` 重载返回 `const` 版本指针 |
| `q.invoke<R>(obj, name, args...)` | `T&` | `const T&` | 上报错误并返回**静态默认构造 `T` 兜底对象引用**（`T` 需可默认构造，不可默认构造时用 `try_invoke` 或 `invoke_into` 的取值语义处理） |
| `q.invoke_into(out, obj, name, args...)` | 把引用目标对象的值拷入 `out` | 把引用目标对象的值拷入 `out` | `R` 为值类型（不能是引用类型，`static_assert` 约束）；`out` 需能接收对应值，失败返回错误 `om` 且不写 `out` |

> 注意：`try_invoke` / `invoke` / `invoke_into` 等按名调用接口按**实参精确类型**（去除 cv 与引用后的类型）与参数个数匹配重载，**重载之间保持注册先后顺序语义**（先注册的兼容重载优先）。匹配条件为**方法名 + 参数个数 + 规范化参数类型 id（去引用、去顶层 cv） + 返回类型兼容性**：
> - 参数**不做隐式数值转换**（`int` 实参不会匹配 `double` 形参）。
> - 字符串字面量等数组类型实参规范化后仍是数组类型，与 `const char*` 参数 id 不匹配——调用带 `const char*` 形参的方法时，先把字面量存成 `const char* s = "..."` 再传 `s`。
> - 同名且参数列表完全相同、仅靠 cv/ref/noexcept 或返回值区分的多个重载，同样按**注册先后顺序**在匹配时命中第一个兼容重载，解析阶段不按对象 cv/ref 类别自动筛选；建议为不同限定版本注册不同名字（如上例的 `slot_lvalue_ref` 与 `slot_const_lvalue_ref`）。
> - `&&` 限定方法在底层调用内部以 `std::move(*self)` 调用（会按右值限定语义执行），若不想消耗对象请调用 `&` 或非限定版本。
> - 按名字调用的 `invoke_void` / `invoke_void_call`（以及 `R = void` 的 `try_invoke` / `invoke`）只匹配返回类型为 `void` 的方法，不匹配有返回值的方法。想忽略返回值调用有返回值方法时，可直接用 `try_invoke<返回值类型>` 并丢弃结果，或使用下文的 `invoke_method_void` 按记录调用。

## 5. 方法注册接口一览（均返回 `operating_message`）

| 接口形式 | 说明 |
|----------|------|
| `m.add_method<&T::fn>("name")` | 编译期成员函数指针（`template<auto Fn>`，推荐，限定符自动识别） |
| `m.add_method("name", ptr)` | 运行期成员函数指针变量（参数顺序为 **名字在前、指针在后**）；`m.add_methods(tuple)` 批量注册 `(name, ptr)` 元组 | 
| `m.add_static_method<C, &C::sfn>("name")` / `m.add_static_method<C>("name", fn_ptr)` / `m.add_static_methods<C>(tuple)` | 静态成员函数或普通自由函数（归属到类型 `C`，未登记时自动登记；`is_static = true`，调用时 `obj` 传 `nullptr`；第二个模板参数为 `auto Fn` 非类型模板参数，须写 `add_static_method<C, &C::sfn>`） |
| `m.add_virtual_method<&T::fn>("name", vtable_offset)` | 两个参数必填（方法名与 `int vtable_offset` 字节偏移），存于 `method_meta::vtable_offset`，可配合 `virtual_dispatch_view` 查询虚槽信息 |
| `m.add_method<T>("name", lambda_or_functor)` | 用 lambda / 仿函数作为 `T` 的成员式（或静态式）方法注册（见下文说明） |

### lambda / 仿函数方法注册（`add_method<T>(name, fn)`）

不必有类内成员函数指针也能给类型 `T` 挂方法：

- **形参形式**：lambda 第一参数为 `T&`、`const T&` 或 `T*` 时作为**成员式方法**（调用时需非空对象 `obj`，继承 `this` 调整同样适用）；若 lambda 首参不是 `T`（或没有参数），作为归属 `T` 的**静态式方法**（`mm.is_static == true`，调用时 `obj` 可传 `nullptr`）。剩余参数计入 `arg_count` 并参与按参数类型匹配。
- **存储与约束**：lambda/仿函数以值内联拷贝存进 `method_meta` 内联缓冲（`fn_storage_size` 为 `32` 字节）：要求类型为类类型、**可平凡复制**、大小 `<= 32` 字节、有非重载非模板的 `operator()`；不满足时返回 `om_err_unsupported_operation`（不硬编译报错）。典型捕获一两个指针或几个整数的小 lambda 均可直接内联注册。
- **去重**：同一类型下同名且 lambda 对象字节完全相同的注册返回 `om_err_reflect_duplicate`；返回值支持 `void`、值类型与 `T&`/`const T&` 引用返回（引用返回同样受 `return_is_const` 保护）。

- 名称非法（空指针或空串）返回 `om_err_reflect_invalid_name`。
- 重复检测：对同一类型以**相同名字**注册**完全相同**的函数指针（lambda 按对象字节与大小比对）（按函数指针字节与大小比对，模板与运行时注册通道一致判定）会返回 `om_err_reflect_duplicate`；同名但参数列表不同（重载）可正常并存；同一函数指针以不同名字注册也允许。
- 字段 `add_field` / `add_fields` 要求 `T` 已通过 `add_type` / `add_type_as` / `add_aggregate_type` 预先登记（未登记返回 `om_err_reflect_type_not_found`）；而方法 `add_method` / `add_static_method` 会自动登记尚未登记的所属类型 `C`（未登记 `C` 也可直接注册方法），`add_field_raw` 也会自动登记缺失的类型骨架。

### 方法查找与重载选择：`method_by_name` 与 `find_overload`

- `q.method_by_name(const char* name)` / `m.method<T>(name)` → `const method_meta*`：**按名查找**（含基类，先查本类型再沿基类向上）。当存在同名重载时，**返回首个注册的同名方法**，不按实参类型挑选重载。未找到、`name` 为空或视图无效时返回 `nullptr`，**不上报错误**。
- `q.find_overload(const char* name, const int* given_ids, size_t n_args)` → `const method_meta*`：按给定参数类型 `type_id` 列表（元素为去 cv、去引用后的类型 id）匹配重载；找不到匹配重载返回 `nullptr`。
- `q.try_invoke<R>(obj, name, args...)` / `q.invoke<R>(obj, name, args...)` / `q.invoke_into(out, obj, name, args...)`：按**实参精确类型**（去除 cv 与引用后）和参数个数在重载之间匹配，重载之间遵循注册先后顺序（同名且参数完全相同的重载先注册先命中）。

### 直接按已拿到的 `method_meta*` 调用（省去每次按名匹配重载）

当通过 `method_by_name` 或遍历（`method_ptr(i)` / `method(i)` / `method_view`）已经拿到了具体的 `const method_meta*` 句柄时，可以用下面的接口直接调用该记录，**省去每次按方法名查找与匹配重载**（调用参数须与该记录签名一致，见下方注意事项）。即使记录属于基类，接口也会按记录中的声明类信息自动调整传入对象的子对象地址。

| 接口（`q` 为 `query_view`，`m` 为 `manager`） | 返回与行为 |
|------|------------|
| `q.invoke_method_into<R>(R& out, void* obj, const method_meta* m_ptr, Args&&... args)` / `m.invoke_method(R& out, T& obj, const method_meta* m_ptr, Args&&... args)`（模板均带 `noexcept`） | 返回 `operating_message`。把值返回写入 `out`；若记录是引用返回，把引用指向的值拷入 `out`。`R` 必须是非引用值类型（不能是引用类型或 `void`，`static_assert` 约束）。失败返回并上报：`m_ptr == nullptr` → `om_err_reflect_method_not_found`；非静态方法 `obj`/`obj_ptr` 为空 → `om_err_null_pointer`；`R` 与该记录返回类型不兼容、或对象地址无法换算到声明类子对象 → `om_err_type_mismatch`。**失败时不修改 `out`** |
| `q.invoke_method_void(void* obj, const method_meta* m_ptr, Args&&... args)` / `m.invoke_method_void(T& obj, const method_meta* m_ptr, Args&&... args)` | 返回 `operating_message`（`noexcept`）。直接调用该方法并忽略其返回值（`void` 返回与有返回值的方法记录都适用）。失败返回并上报：`m_ptr == nullptr` → `om_err_reflect_method_not_found`；非静态方法 `obj`/`obj_ptr` 为空 → `om_err_null_pointer`；子对象地址换算失败 → `om_err_type_mismatch` |
| `q.try_invoke_method<R = void>(void* obj, const method_meta* m_ptr, Args&&... args)` / `m.try_invoke_method<R = void>(T& obj, const method_meta* m_ptr, Args&&... args)` | 软失败、**不上报**，`noexcept`。返回类型形式与 `try_invoke<R>` 相同：默认 `R = void` 返回 `bool`（成功执行返回 `true`）；`R = T&` 返回 `T*`；`R = const T&` 返回 `const T*`；其它非引用值类型 `R` 返回 `std::optional<R>`。`m_ptr` 为 `nullptr`、非静态方法对象为空、对象不属于该记录声明类的继承链、或 `R` 与返回类型不兼容时返回对应失败值 |

注意事项：

- **实参必须与记录匹配**：按 `const method_meta*` 调用时**不再按实参类型匹配重载，也不校验实参个数与类型**。调用方必须保证 `args...` 的个数和类型与该记录的 `arg_count`、形参类型一致（以去 cv、去引用后的类型对应；如 `const char*` 形参请传 `const char*` 变量，不要传字符串字面量数组）。
- **对象参数形式**：`q.invoke_method_into` / `q.invoke_method_void` / `q.try_invoke_method` 的 `obj`（指针参数）应传入指向**查询视图所属类型 `T` 的对象**的指针（方法声明在基类时会自动完成子对象换算）；`m.invoke_method` 等 `manager` 接口的 `obj` 传 `T&` 左值引用（内部取 `&obj`）。静态方法记录（`m_ptr->is_static == true`）的 `obj` 指针参数可传 `nullptr`。
- **记录句柄有效期**：`const method_meta*` 在对应记录不被删除的前提下保持稳定；执行 `remove_method` 等删除操作后，后续记录的下标会前移，请重新获取 `m_ptr`。
- **引用返回的 const 保护**：`try_invoke_method` 对引用返回同样遵循 const 保护——`method_meta` 指向 `const T&` 返回时，`R` 用 `const T&` 可取到指针，用 `T&` 返回 `nullptr`。

示例（先用 `method_by_name` 取一次句柄，再多次直接调用）：

```cpp
#include "reflection/manager.hpp"

struct Calc
{
    int factor = 3;
    int apply(int v) const { return v * factor; }
};

int main()
{
    reflect::manager m;
    m.add_type<Calc>();
    m.add_method<&Calc::apply>("apply");

    Calc calc;
    const reflect::method_meta* m_ptr = m.get<Calc>().method_by_name("apply");
    if (m_ptr == nullptr) { return 1; }

    int out = 0;
    operating_message om1 = m.get<Calc>().invoke_method_into(out, &calc, m_ptr, 5); // out == 15
    operating_message om2 = m.invoke_method(out, calc, m_ptr, 7);                  // out == 21
    return (om1.ok() && om2.ok() && out == 21) ? 0 : 2;
}
```

## 6. 枚举注册与查询

`add_enum` 三个公开重载（均返回 `operating_message`）：

- `m.add_enum<E>(const char* name, std::initializer_list<std::pair<E, const char*>> items)`
- `m.add_enum<E>(const char* name, const std::pair<E, const char*>* items, size_t count)` — 支持运行期数组或 `std::vector` 的 `.data()` + `.size()`。
- `m.add_enum<E>(const char* name, std::span<const std::pair<E, const char*>> items)` — 非拥有视图批量传入。

规则要点（**增量合并 + 冲突整批拒绝**）：

- 枚举名或任一枚举项名为空（空指针或 `""`） → `om_err_reflect_invalid_name`（全部项统一预检，失败时不写入任何项）；`items == nullptr && count > 0` → `om_err_invalid_argument`。
- 首次注册某枚举类型 `E` 时创建枚举记录并写入各项；再次对同一 `E` 调用 `add_enum` 时执行**增量合并**：
  - 与已有项**完全相同的 `(value, name)`**（或同批内重复的相同 `(value, name)`）幂等跳过，不重复添加；
  - 出现**同值异名**或**同名异值**（与已有项冲突或本批内部冲突），**整批拒绝并返回 `om_err_reflect_duplicate`**，已有枚举项完全不变；首次注册时若批内自相冲突同样零写入（`find_enum` 查不到该枚举）；
  - 合并中途内存分配失败自动回滚本次新增的所有项到调用前大小；`count == 0`（`items` 可为 `nullptr`）允许登记空枚举后再增量补全。
- 需要彻底替换整个枚举定义时，先 `m.remove_enum<E>()` 再 `add_enum`。详细示例见 [反射示例 3](qs_ref_enum.md)。

`m.get_enum<E>()` 返回 `enum_view`（`valid()` 判断是否已注册；`value_to_name`、`name_to_value`、`for_each_value`、`value_count` 等纯查询均不上报错误，见 [reflection — 元数据字段与容量](reflection_meta.md)）。

## 7. 继承、可见性与按名查找

- `m.add_base<D, B>()`：要求 `D`、`B` 均已注册（未注册返回 `om_err_reflect_type_not_found`）且 `D*` 可隐式转 `B*`（public 继承，含 public 虚继承）。私有/保护继承用 `m.add_base_with_adjuster<D, B>(adjust_fn)`（`adjust_fn` 签名为 `void* (*)(void*) noexcept`），固定偏移场景用 `m.add_base_with_offset<D, B>(offset)`。删除基类边用 `m.remove_base<D, B>()`。
- 继承环（直接或间接形成环）返回失败 `operating_message`（`om_err_invalid_argument` 或 `om_err_reflect_duplicate`，以返回值为准），不会修改成环。
- **按名查找含基类（沿已注册基类向上）**：
  - `field_by_name` / `find_field` / `try_get_by_name` / `get_by_name` / `get_ptr`：派生类同名字段优先遮蔽基类；命中基类字段时自动计算带虚继承/多继承偏移调整的准确字段地址。（例外：`local_field_by_name` 只查本类型直接字段，不含基类。）
  - `method_by_name` / `find_overload` / `try_invoke` / `invoke` / `invoke_into`：沿基类向上找方法与同名重载（`method_by_name` 取首个注册的同名方法；`try_invoke` / `invoke` 按实参精确类型匹配重载），用基类调整后的子对象指针发起调用。
  - `attribute_view` 的**按字段名重载**（`has_attr(name, key)`、`get_attr(name, key)`、`get_attr_as<V>(name, key)`）同样支持基类字段。
  - 递归向上深度受 `LCF_REFLECT_MAX_INHERITANCE_DEPTH`（默认 `128`）保护。
- **下标遍历不含基类**：`field_count()`、`method_count()`、`field(i)`、`method(i)`、`field_ptr(i)`、`method_ptr(i)`、`field_view`（`m.get_fields<T>()`）、`method_view`（`m.get_methods<T>()`）、`try_get_at`/`get`、`compare_view`、`hash_view` 均只针对**本类型直接声明的字段/方法**（每个重载在 `method_count` 中各占一项）。序列化一个类的自有布局时直接用它们即可，不会把基类字段混进来或重复序列化。
- `field_meta::offset` 对基类字段是相对基类子对象的偏移，因此在基类对象指针（`B*`）上用 `fm->offset` 直接加减是准确的，但在派生类对象首地址（`D*` 强转 `char*`）上直接加该 `offset` 可能错位——多继承/虚继承下请优先用 `get_ptr` / `try_get_by_name` / `get_by_name` 拿已调整的地址。

## 8. 改名、删除、重绑定、退休/清理

这些接口同样返回 `operating_message`：

- 字段：`m.remove_field<T>(name)`、`m.rename_field<T>(old_name, new_name)`、`m.rebind_field<T>(name, new_member_ptr)`（把已注册字段 `name` 重绑到另一数据成员偏移；数组字段返回 `om_err_unsupported_operation`）。
- 类型改名：`m.rename_type<T>(new_name)`。
- 方法移除（二选一）：`m.remove_method<&T::fn>("name")`（非类型模板参数为成员函数指针）或 `m.remove_method("name", member_fn_ptr)`；静态方法移除为 `m.remove_static_method<C, &C::sfn>("name")`。按名字与具体指针/签名匹配，不影响同名其他重载。
- 方法改名（二选一）：`m.rename_method<&T::fn>(old_name, new_name)`（非类型模板参数指定成员函数指针）或 `m.rename_method(old_name, new_name, member_fn_ptr)`（参数顺序为 **旧名、新名、函数指针**）。注意 `manager` 的模板形参是 `auto Fn` 而不是类型名，不能写 `m.rename_method<T>`。
- 枚举与基类：`m.remove_enum<E>()`、`m.remove_base<D, B>()`。
- 自定义构造/析构与转换注册：`m.set_construct_destruct<T>(create_fn, destroy_fn)` 配置 `construct_view` 使用的构造/析构入口（`construct_func` / `destruct_func`）；`m.add_convert<From, To>()`（要求 `is_convertible || is_constructible`，即 `From` 可隐式转 `To` 或 `To` 可用 `const From&` 构造；`manager` 上此重载要求源类型 `From` 已登记，底层 `storage` 会自动确保类型槽）；`m.add_convert<From, To>(void (*fn)(const void*, void*) noexcept)` 或 `m.add_convert<From, To>(void (*fn)(const From&, To*) noexcept)`（自定义函数指针）；`m.add_convert<From, To, Fn>()`（`template<auto Fn>` 编译期函数对象/函数指针，支持 `(const From&) -> To` 返回值形式或 `(const From&, To*)` 写出形式）。同一 `(From, To)` 目标类型只允许一个转换：重复注册相同 `To` 返回 `om_err_reflect_duplicate`（`convert_view` 按 `target_type_id` 匹配唯一转换）。
- 类型生命周期：`m.retire_type<T>()`（标记退休，`type_meta::state = type_state::retired`，按名查找不再返回）、`m.purge_type<T>()`（清理类型元数据）。在类型仍被其他元数据引用/占用等忙碌情况下会返回 `om_err_reflect_busy`。

改名与删除后，后续按名查找立即反映最新的名称与成员集合（无需调用方做额外维护）；所有改名接口在目标新名已被本类型其他字段占用（或同名冲突）时返回 `om_err_reflect_duplicate`，在名非法时返回 `om_err_reflect_invalid_name`，在目标类型/字段/方法不存在时分别返回 `om_err_reflect_type_not_found` / `om_err_reflect_field_not_found` / `om_err_reflect_method_not_found`。

## 9. 属性、字段标志与属性视图

- 设置字段属性：`m.set_field_attr<T>(field_name, attr_key, value)`（返回 `operating_message`，只作用于**本类型直接字段**，找不到字段返回 `om_err_reflect_field_not_found`）。`attr_key` 非空。
- 设置字段标志：`m.set_field_flags<T>(field_name, flags)`（注意参数类型是 `uint8_t`，整体覆盖 `flags`，会覆盖掉原有的 `field_flag_const` 等位，调用时请带上需要保留的标志位）。
- 读取属性用 `attribute_view`（`m.get_attributes<T>()` 或 `reflect::get_attributes(q)`）：
  - `has_attr(field_name, key)` / `get_attr(field_name, key)` / `get_attr_as<V>(field_name, key)`：按名重载支持基类字段。
  - `has_attr(field_idx, key)` / `get_attr(field_idx, key)` / `get_attr_as<V>(field_idx, key)` / `for_each_attr(field_idx, f)`：按下标重载只对应本类型直接字段。
  - 找不到字段或键时 `has_attr` 返回 `false`、`get_attr`/`get_attr_as` 返回 `nullptr`，`for_each_attr` 不执行，均不上报错误。回调签名为 `f(uint64_t key_hash, void_any& value)`。
  - `get_attr_as<V>` 内部通过 `void_any` 的类型匹配取 `V` 指针：类型不符返回 `nullptr`。

## 10. 失败处理：错误码、软失败与兜底值

反射接口在越界、类型不匹配、调用失败或缺失操作表时不会终止程序，而是按接口形式上报错误并返回安全兜底值，或静默返回失败标志。按返回形式分为三类：

### A. 纯查询 / 软指针接口：静默返回空值或失败标志，不上报

- `field_ptr(i)` / `method_ptr(i)`（越界 `nullptr`）、`field_by_name(name)` / `local_field_by_name(name)` / `method_by_name(name)` / `find_overload(name, ids, n)`（未命中、名为空或视图无效返回 `nullptr`）。
- `find_field(name)`（未命中、名为空或视图无效时返回 `resolved_field` 的 `valid() == false` / `meta == nullptr`；命中访问器字段时 `valid() == true` 但 `address(obj)` 为 `nullptr`）。
- `find<T>()` / `find(name)`（`valid() == false` 的 `query_view`）。
- `try_get_at<R>` / `try_get_by_name<R>` / `get_ptr`（失败 `nullptr`）。
- `try_array_get` / `try_array_get_by_name` / `array_element_ptr` / `array_element_ptr_by_name`（失败 `nullptr`）。
- `try_array_set` / `try_array_set_by_name`（失败 `false`）。
- `try_invoke<R>`（未命中/不匹配/失败：`void` 版返回 `false`，引用版返回 `nullptr`，值版返回空 `std::optional<R>`）。
- `enum_view` 所有查询、`inheritance_view` 所有查询、`attribute_view` 所有查询、`virtual_dispatch_view`（找不到/非虚函数返回 `false` / `-1`）、`convert_view` 的 `can_convert_to` / `convert_to`（`convert_to` 失败返回 `false` 或 `std::nullopt`）。

### B. 引用/值返回的接口：上报错误码并返回静态兜底值

| 接口 | 失败时上报的错误码（典型） | 兜底返回值 |
|------|----------------------------|------------|
| `query_view::field(i)` / `field_view[i]` / `method(i)` / `method_view[i]` | `om_err_out_of_range` | 静态 `field_meta{}` / `method_meta{}` 默认对象引用（字段名为空指针、字段数为 0 等） |
| `query_view::get<R>` | `om_err_type_mismatch` | 静态默认构造 `R` 引用（要求 `R` 可默认构造） |
| `query_view::get_by_name<R>` | `om_err_reflect_field_not_found` | 静态默认构造 `R` 引用 |
| `array_get<T>` / `array_get_by_name<T>` | `om_err_out_of_range` | 静态默认构造 `T` 引用 |
| `array_set` / `array_set_by_name` | `om_err_out_of_range` | 返回 `void`，**不写入任何数据** |
| `query_view::invoke<R>` | `om_err_reflect_method_not_found` / `om_err_null_pointer` / `om_err_type_mismatch` 等 | `R` 为 `void` 则无返回值（内部走 `invoke_void_call`）；`R` 为值类型时返回 `R{}`；`R` 为引用类型时返回静态默认构造 `T` 对象引用（均要求去掉引用后的类型可默认构造） |
| `query_view::invoke_into(out, obj, name, args...)` / `invoke_void_call(obj, name, args...)` | 视图无效 `om_err_reflect_type_not_found`、名为空 `om_err_reflect_invalid_name`、无匹配方法 `om_err_reflect_method_not_found`、非静态方法对象空 `om_err_null_pointer`、返回类别不匹配/不可赋值等（以返回的 `operating_message` 为准） | 返回失败 `operating_message`；`out` 不被修改（只有成功调用才写入 `out`） |

> `invoke<R>` 的兜底细节：`R` 为非引用值类型时返回临时值 `R{}`（要求可默认构造）；`R` 为引用（`T&`/`const T&`）时返回静态 `bare_t`（去掉 cv 的 `T`）默认构造对象引用（要求可默认构造）；若方法本身是引用返回且底层返回空地址，`call_method` 语义下需留意空引用风险，需要绝对空值安全时优先用 `try_invoke<T&>`（返回 `nullptr`）或 `invoke_into` 拷贝取值。上述非安全兜底接口可能共享静态对象，判断接口成败请用 `try_*` 的指针/可选值或 `invoke_into`/`invoke_void_call` 的 `om.ok()`。

### C. 修改/注册接口：返回 `operating_message`，一般经 `report_error` 上报

所有 `add_*`、`remove_*`、`rename_*`、`rebind_*`、`set_field_*`、`add_enum`、`reserve_fields`、`reserve_methods` 等修改/预留接口返回 `operating_message`：

```cpp
#include "reflection/manager.hpp"
#include <cstdio>

struct Point { int x = 0; };

int main()
{
    reflect::manager m;
    m.add_type<Point>();
    m.add_field<Point>("x", &Point::x);
    // 再次注册同名字段 -> 返回 duplicate 并触发错误上报
    operating_message om = m.add_field<Point>("x", &Point::x);
    if (!om.ok())
    {
        std::printf("reflect failed: %s / %s (code=%u)\n",
                    ::om_error_name_cstr(om.code()),
                    ::om_error_desc_cstr(om.code()),
                    om.code());
    }
    return om.is_code(om_err_reflect_duplicate) ? 0 : 1;
}
```

> 建议输出字符串时用 `::om_error_name_cstr(om.code())` 或把 `std::string_view` 写入流，避免依赖 `string_view` 的 `data()` 以 `\0` 结尾（本目录内字符串字面量本身以 `\0` 结尾，但用 `cstr` 版本或 `{sv.data(), sv.size()}` 最稳妥）。

### 通用错误码在反射中的典型含义

| 错误码 | 反射场景 |
|--------|----------|
| `om_err_reflect_type_not_found` | 对未注册类型调用 `add_field`/`add_base` 等要求类型已存在的操作 |
| `om_err_reflect_field_not_found` | `remove_field`/`rename_field`/`set_field_attr`/`get_by_name` 指定字段不存在 |
| `om_err_reflect_method_not_found` | `remove_method`/`rename_method` 指定方法或签名不存在，`invoke` 未匹配到对应方法 |
| `om_err_reflect_enum_not_found` | `remove_enum` 等指定枚举不存在 |
| `om_err_reflect_duplicate` | 字段重名、类型名冲突、重复注册枚举/基类、新改名已被占用 |
| `om_err_reflect_frozen` | 在 `freeze()` 后调用任何修改注册表的接口，或调用 `reserve_fields` / `reserve_methods` 预留容量 |
| `om_err_reflect_busy` | 类型仍被其他元数据引用等忙碌场景下执行退休/清理等操作，或对已退休类型调用 `reserve_fields` / `reserve_methods` |
| `om_err_reflect_limit` | `add_aggregate_type` 聚合字段数超过 `REFLECT_MAX_FIELDS` 自动展开探测上限（显式字段/方法注册与方法参数个数不使用此限制） |
| `om_err_reflect_invalid_name` | 传入空指针名或空串名 |
| `om_err_reflect_aggregate_unsupported` | `add_aggregate_type` 聚合含位域、裸 C 数组成员、带数据基类（或无法绑定真实成员地址）时返回；**不登记类型、零残留** |
| `om_err_invalid_argument` | 偏移超过 `PTRDIFF_MAX`、`field_type_id <= 0`、继承环、空枚举数组指针配非零 count、访问器空 `read_fn` 等 |
| `om_err_unsupported_operation` | 调用不存在 `reflect_fields()` 的类型却调 `add_reflect_fields`、缺 `compare_view`/`hash_view` 所需操作表的非平凡字段比较/拷贝/哈希、`invoke_into` 返回类别不匹配或目标类型不可赋值等 |
| `om_err_out_of_memory` | 元数据、参数类型表或索引扩容分配内存失败，或 `reserve_fields` / `reserve_methods` 容量预留分配失败 |
| `om_err_type_mismatch` / `om_err_out_of_range` / `om_err_null_pointer` | 运行时类型不匹配、下标越界、对象或结果指针为空 |

## 11. 功能视图速查

以下视图通过 `m.get_xxx<T>()`（绑定 `manager` 存储）或 `reflect::get_xxx<T>()`（读 `global()` 存储）获取。`compare_view` / `hash_view` / `attribute_view` 的下标字段遍历只遍历**本类型直接字段**（数组字段逐元素处理）。

| 视图与获取接口 | 主要公开接口 | 说明与失败兜底 |
|----------------|--------------|----------------|
| `compare_view`：`m.get_compare<T>()` / `reflect::get_compare<T>()` | `bool equal(const void* a, const void* b)`、`void clone(const void* src, void* dst)`、`void copy_assign(const void* src, void* dst)`、`void destroy_fields(void* obj)` | 逐字段处理（优先使用字段注册时生成的 `equal_fn` / `copy_construct_fn` / `copy_assign_fn` / `destroy_fn` 操作表）：trivially copyable 无操作表字段回退按字节 `memcmp`/`memcpy`；**非 trivially copyable 且缺对应操作表时上报 `om_err_unsupported_operation` 并停止该项处理**（`equal` 返回 `false`，其余为 `void`）。注意 `clone` 的 `dst` 必须是**未构造的原始内存**；`copy_assign` 的 `dst` 必须**已构造**（且参数顺序是 `src` 在前 `dst` 在后，`src == dst` 自动早退）；`equal` 中 `a == b` 返回 `true`（空指针相等也为 `true`），单空指针返回 `false` |
| `hash_view`：`m.get_hash<T>()` / `reflect::get_hash<T>()` | `uint64_t hash(const void* obj)` | 逐直接字段计算 64 位哈希（数组字段逐元素混入；优先用 `hash_fn` 操作表，trivially copyable 回退按字节哈希）；非平凡字段无 `hash_fn` 时上报 `om_err_unsupported_operation` 并返回当前已累积值 |
| `construct_view`：`m.get_construct<T>()` / `reflect::get_construct<T>()` | `bool has_default_construct()`、`void* create()`（堆分配并默认构造）、`void* create_inplace(void* buf)`（就地构造到已对齐且足够大的缓冲区）、`void destroy(void* obj)`（仅析构不释放内存）、`void destroy_heap(void* obj)`（析构并释放堆对象） | 全部软接口：无默认构造函数时 `has_default_construct()` 为 `false`、`create`/`create_inplace` 返回 `nullptr`；`destroy`/`destroy_heap` 对空指针或无对应析构入口安全跳过，不终止程序 |
| `convert_view`：`m.get_convert<T>()` / `reflect::get_convert<T>()` | `bool can_convert_to(int target_type_id)` / `can_convert_to<U>()`、`bool convert_to(const void* src, int target_type_id, void* dst)`、`template<typename U> std::optional<U> convert_to(const void* src)` | 查询 `add_convert` 登记的转换关系（查本类型 `converters` 列表，不做隐式算术转换）。未注册目标转换时 `can_convert_to` 返回 `false`、`convert_to` 返回 `false` 或 `std::nullopt`（`src` 或 `dst` 为空同样软失败），均不上报。自定义转换可用 `add_convert` 的自定义函数指针 `void (*)(const void*, void*) noexcept` 等重载注册 |
| `container_view`：`m.get_container<T>(void* obj)`（或 `reflect::as_container(obj, type_id)` / `reflect::as_container(field_query_view, field_obj_ptr)`） | `valid()`、`is_container()`、`category()`、`element_type_id()`、`size()`、`get(index)`（`void*`）/`get_as<T>(index)`、`push_back(...)`、`clear()`、`reserve(n)`、`for_each(f)` | 软接口：非容器或越界时 `size()` 返回 `0`、`get` 返回 `nullptr`、`push_back`/`clear` 等安全空操作，不终止程序 |
| `inheritance_view`：`m.get_inheritance<T>()` | `is_derived_from<Base>()`、`is_base_of<Base>()`、`upcast<Base>(obj)`、`base_count()`、`derived_count()` 等 | 自反判断（同类型为 `true`），基类指针调整含 `adjust_fn`，详见 [反射示例 3](qs_ref_enum.md) |
| `virtual_dispatch_view`：`m.get_virtual_dispatch<T>()` | `bool is_virtual(const char* method_name)`、`int vtable_offset(const char* method_name)` | 只查询虚函数槽位偏移（含基类方法），非虚或未找到返回 `-1`；不自行解引用虚表，方法调用请用 `query_view` 调用接口 |

## 12. 配置宏与反射错误码查询

三个公开配置宏定义在 `include/config/reflect_config.hpp`（在包含反射头文件前 `#define`）：

- `REFLECT_MAX_FIELDS`：默认 `256`，任意 `1..1024` 整数（**不要求 16/32/64/128/256**，也不要求 2 的幂），仅约束 `add_aggregate_type` 自动展开探测上限。
- `LCF_REFLECT_AGGREGATE_HARD_MAX`：默认 `1024`，需 `<= 1024`，结构化绑定阶梯展开硬上限声明值。
- `LCF_REFLECT_MAX_INHERITANCE_DEPTH`：默认 `128`，继承链查找/重载解析/`inheritance_view` 的最大向上递归深度。

详见 [宏配置 — config](config.md)。

**10 个 `reflect_*` 错误码已全部并入统一错误目录 `om_error_catalog`**，直接用全局查询函数查中英文名称（声明于 `part/operating_message.hpp`，全局命名空间，`inline` 非 `constexpr`）：

- `::om_error_name(uint32_t)` / `::om_error_name(const operating_message&)` → `std::string_view` 英文名（如 `"reflect_duplicate"`，成功为 `"ok"`，未识别数字码为 `"unknown"`，未注册的用户位 `0x2000` 码为 `"user_error"`）。
- `::om_error_desc(uint32_t)` / `::om_error_desc(const operating_message&)` → `std::string_view` 中文说明（成功为 `"成功"`，未识别为 `"未知错误"`，未注册用户位码为 `"用户自定义错误"`）。
- 另有 `::om_error_name_cstr` / `::om_error_desc_cstr` 返回 `const char*`。
- `reflect::error_name` / `reflect::error_desc` 在 `foundation.hpp` 中也存在，内部就是调用 `::om_error_name` / `::om_error_desc`；新代码直接调全局函数即可。

统一错误上报与 `last_om_error()`、`set_om_error_hook` 等机制详见 [operating_message — 错误对象](operating_message.md) 与 [OM 扩展](om_extensions.md)。
