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
命名空间 `reflect`。

查询接口返回的元数据结构字段，以及模块容量配置。高层接口见 [reflection — 反射模块使用](reflection_usage)。

## 元数据字段

`m.field<T>(name)` 返回 `const field_meta*`：

| 字段 | 说明 |
|------|------|
| `name` | 字段名 |
| `offset` | 相对对象起始的偏移量（字节） |
| `type_id` | 字段类型 id，数组字段为元素类型 id |
| `flags` | 位标志，用 `is_const()` / `is_private()` 查询 |
| `array_rank` | 数组维度数，0 为标量 |
| `total_elements` | 数组总元素数 |
| `extents[4]` | 各维元素数，前 `array_rank` 个有效 |
| `element_stride` | 元素步长（字节） |
| `trivially_copyable` | 字段（数组为元素）是否可平凡复制 |
| `attrs` | 字段属性列表，元素含 `key_hash` 与 `value` |

`m.method<T>(name)` 返回 `const method_meta*`：

| 字段 | 说明 |
|------|------|
| `name` | 方法名 |
| `arg_count` | 参数数量 |
| `return_type_id` | 返回类型 id，void 为 -1 |
| `is_const` / `is_static` | const 方法 / 静态方法 |
| `arg_type_ids` | 参数类型 id 数组，nullptr 表示未设置 |
| `vtable_offset` | 虚函数 vtable 偏移，-1 为非虚 |

`m.get_enum<E>()` 的 `for_each_value` 回调参数：

| 参数 | 说明 |
|------|------|
| `value` | 枚举值，按底层类型存储 |
| `name` | 枚举项名 |

## 容量与配置

| 配置 | 默认值 | 说明 |
|------|--------|------|
| `REFLECT_MAX_FIELDS` | 64 | 聚合类型自动遍历的字段数上限，取 16/32/64/128/256 |

字段与方法元数据按实际注册量增长，不设固定数量上限。字段数超过 256 时，用 `add_type<T>()` 与 `add_fields<T>(...)` 显式注册全部字段，不受自动遍历上限约束。进程级按名类型注册表另有限制，与单类型字段、方法数量无关。

配置在 `config/reflect_config.hpp`，可在包含反射头文件前定义同名宏覆盖。
