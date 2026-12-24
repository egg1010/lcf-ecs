---
id: type_id
title: "type_id — 类型ID"
band: modules
group: type
group_title: "类型工具"
group_title_en: "Type Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 1
icon: I
header: "part/type/type_id.hpp"
---
为每种类型分配进程内唯一整数 ID（首次查询时确定，线程安全）。
另支持运行期按名字注册自定义类型，注册 ID 与模板类型 ID 互不冲突。

## 接口

| 接口 | 说明 |
|------|------|
| `type_id::get_type_id<T>()` | 获取类型 T 的唯一 ID（静态函数，线程安全） |
| `type_id::current_max_id()` | 返回当前已分配的最大 type_id（静态函数） |
| `type_id::mask_block_of(tid)` | type_id 所在实体掩码块索引 `(tid-1)/64`（constexpr） |
| `type_id::mask_offset_of(tid)` | type_id 在掩码块内的位偏移 `(tid-1)%64`（constexpr） |
| `type_id::mask_type_of(block, offset)` | 掩码块/偏移反查 type_id（上两者的逆映射，constexpr） |
| `type_id::register_type_def(name, def)` | 按名字注册自定义类型，返回类型 ID；同名重复注册返回已有 ID |
| `type_id::get_def_type_id(name)` | 按名字查询类型 ID（含注册类型与绑定名）；未注册返回 -1 |
| `type_id::bind_def_name(name, id)` | 将名字绑定到既有类型 ID（模板类型的稳定名/别名）；同名同 ID 幂等，同名异 ID 返回 false |
| `type_id::get_type_def(id)` | 按 ID 查询自定义类型的存储语义；非注册 ID 或纯绑定名返回 nullptr |
| `type_id::get_def_type_name(id)` | 按 ID 反查名字；非注册 ID 返回空串 |

## type_def 字段

| 字段 | 说明 |
|------|------|
| `size` | 元素字节大小（必须 > 0，且为 `alignment` 的整数倍） |
| `alignment` | 对齐要求（必须为 2 的幂） |
| `trivially_copyable` | true 时按 memcpy 方式搬运数据 |
| `construct` | 非平凡类型的默认构造（可选，`void(*)(void*) noexcept`） |
| `copy_construct` / `destruct` | 非平凡类型必填；复制构造签名为 `void(*)(void*, const void*) noexcept`，析构签名为 `void(*)(void*) noexcept` |

## 使用

```cpp
// 模板类型 ID
int id1 = type_id::get_type_id<int>();
int id2 = type_id::get_type_id<double>();
assert(type_id::get_type_id<int>() == id1);  // 同类型 ID 相同

int max_id = type_id::current_max_id();  // 已分配的最大 ID
```

```cpp
// 注册 trivially copyable 自定义类型
type_def def;
def.size = 12;
def.alignment = 4;
def.trivially_copyable = true;

int id = type_id::register_type_def("Velocity", def);
assert(type_id::get_def_type_id("Velocity") == id);        // 按名查询
assert(type_id::register_type_def("Velocity", def) == id); // 重复注册幂等

// 非平凡类型需提供复制构造/析构
type_def nontrivial;
nontrivial.size = 16;
nontrivial.alignment = 8;
nontrivial.trivially_copyable = false;
nontrivial.construct = my_construct;            // 可选
nontrivial.copy_construct = my_copy_construct;  // 非平凡必填
nontrivial.destruct = my_destruct;              // 非平凡必填
int id2x = type_id::register_type_def("Matrix", nontrivial);

// 按 ID 反查
const type_def* q = type_id::get_type_def(id);
std::string_view name = type_id::get_def_type_name(id);  // "Velocity"
```
