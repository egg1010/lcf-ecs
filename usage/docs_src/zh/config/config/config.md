---
id: config
title: "宏配置 — 可选编译期配置"
band: config
group: config
group_title: "编译期宏配置"
group_title_en: "Compile-time Macros"
band_title: "宏配置"
band_title_en: "Configuration"
order: 0
icon: #
header: "config/ecs_config.hpp"
---
本页只列出面向使用者的公开配置宏，按配置文件分组。每个配置文件都位于仓库 `include/config/` 目录下。

## 配置方式一览

不同宏的生效方式不同，请先看清所在文件类型：

| 宏 | 默认值 | 所在文件 | 生效方式 |
|------|--------|----------|----------|
| `LCF_MINIMAL_STACK` | `0` | `config/ecs_config.hpp` | 在包含头文件前 `#define`（或编译选项 `-DLCF_MINIMAL_STACK=1`） |
| `REFLECT_MAX_FIELDS` | `64` | `config/reflect_config.hpp` | 在包含反射头文件前 `#define`（或编译选项指定） |
| `UTF8PP_USE_LAYERED_ALLOCATOR` | 已定义 | `config/utf8pp_config.hpp` | 编辑该配置文件中的 `#define`（取消或保留注释） |
| `VOID_ANY_ENABLE_SSO` | 已定义 | `config/void_any_config.hpp` | 编辑该配置文件中的 `#define`（取消或保留注释） |
| `VOID_ANY_USE_LAYERED_ALLOCATOR` | 已定义 | `config/void_any_config.hpp` | 编辑该配置文件中的 `#define`（取消或保留注释） |

> `utf8pp_config.hpp` 与 `void_any_config.hpp` 在头文件被包含时无条件执行 `#define`，因此这两个文件里的开关请直接在配置文件内注释/取消注释，不要只用命令行 `-D` 覆盖。

## 全局栈内存控制（LCF_MINIMAL_STACK）

目标：尽可能降低栈使用。

- `0`（默认，桌面环境）：保留栈分配，内联展开保持默认。
- `1`：关闭大部分栈分配，把大数组移至堆分配。范围包括整个 ECS 模块（`include/ecs`）内随组件类型数量增长的局部缓冲、迭代器与迭代守卫的内联缓冲、组件交换与批处理临时缓冲（改用堆分配或无缓冲路径），以及基数排序辅助与 UTF-8 流处理中的大临时缓冲；同时关闭强制内联展开（`LCF_FORCE_INLINE` 退化为 `inline`，`LCF_FLATTEN` 置空）。
- 不受影响：对象成员里的定长小数组（如视图缓存的版本数组）与堆容器自身的元素类型，它们随对象或容器存放，不在库内栈帧上分配。
- 适用场景：栈空间受限的嵌入式或小型线程栈环境；桌面环境保持默认值 `0`。
- 内存分配失败回退：ECS 交换临时缓冲分配失败时退回小步分块处理；视图与分组的遍历缓冲分配失败时本次遍历直接返回（不产生回调），下次访问重试；迭代器与迭代守卫改用集合自带的堆溢出缓冲。

```cpp
#define LCF_MINIMAL_STACK 1
#include "ecs/manager.hpp"
```

## 反射聚合字段探测上限（REFLECT_MAX_FIELDS）

- 取值只能是 `16`、`32`、`64`、`128`、`256` 之一，默认 `64`。
- 只影响 `add_aggregate_type<T>()` 对聚合类型字段数的自动探测上限，不限制显式注册（`add_field` / `add_fields`）的字段总数。
- 字段数超过 256 的聚合类型请不要依赖自动探测，改用显式字段注册。

```cpp
#define REFLECT_MAX_FIELDS 128
#include "reflection/manager.hpp"
```

## void_any 存储配置

配置文件：`include/config/void_any_config.hpp`。

| 宏 | 保留 `#define` 时 | 注释掉 `#define` 时 |
|------|------|------|
| `VOID_ANY_ENABLE_SSO` | 启用小对象内联存储 | 禁用内联存储 |
| `VOID_ANY_USE_LAYERED_ALLOCATOR` | 堆分配走 `memory::layered_allocator` | 堆分配走 `std::malloc` / `std::free` |

## utf8pp 分配配置

配置文件：`include/config/utf8pp_config.hpp`。

| 宏 | 保留 `#define` 时 | 注释掉 `#define` 时 |
|------|------|------|
| `UTF8PP_USE_LAYERED_ALLOCATOR` | 堆分配走 `memory::layered_allocator` | 堆分配走 `std::malloc` / `std::free` |

## 使用注意

| 场景 | 结果 | 建议 |
|------|------|------|
| 在包含库头文件之后才 `#define` 宏 | 该次编译不生效 | 在使用前定义，或加到编译选项 |
| 同一个工程里不同编译单元宏值不一致 | 行为不一致风险 | 用编译选项统一定义，或统一配置文件 |
| 给 `REFLECT_MAX_FIELDS` 设非枚举值 | `static_assert` 编译报错 | 只用 16 / 32 / 64 / 128 / 256 |
