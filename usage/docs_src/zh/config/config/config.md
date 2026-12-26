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
| `REFLECT_MAX_FIELDS` | `256` | `config/reflect_config.hpp` | 在包含反射头文件前 `#define` |
| `LCF_REFLECT_AGGREGATE_HARD_MAX` | `1024` | `config/reflect_config.hpp` | 在包含反射头文件前 `#define` |
| `LCF_REFLECT_MAX_INHERITANCE_DEPTH` | `128` | `config/reflect_config.hpp` | 在包含反射头文件前 `#define` |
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

## 反射配置（reflect_config.hpp）

配置文件：`include/config/reflect_config.hpp`。三个宏都有缺省值，如需覆盖请在包含任何反射头文件前 `#define` 同名宏。

| 宏 | 默认值 | 取值要求 | 作用范围 |
|------|--------|----------|----------|
| `REFLECT_MAX_FIELDS` | `256` | 任意整数 `[1, 1024]`（不要求 2 的幂） | 仅约束 `add_aggregate_type<T>` 自动展开字段的探测上限 |
| `LCF_REFLECT_AGGREGATE_HARD_MAX` | `1024` | 不超过 `1024` 的整数 | 聚合结构化绑定阶梯展开硬上限的声明值（与 `REFLECT_MAX_FIELDS` 解耦） |
| `LCF_REFLECT_MAX_INHERITANCE_DEPTH` | `128` | 正整数 | 继承链字段/方法按名查找、重载解析与继承关系视图（`inheritance_view`）向上递归的最大深度保护 |

要点：

- `REFLECT_MAX_FIELDS` 可以是 `1..1024` 内的任意整数（如 `200`、`300`、`512`），不再限制为 16/32/64/128/256；超出 `[1, 1024]` 会触发 `static_assert` 编译报错。
- `LCF_REFLECT_AGGREGATE_HARD_MAX` 默认 `1024`，要求 `<= 1024`（`aggregate.hpp` 中 `static_assert(LCF_REFLECT_AGGREGATE_HARD_MAX <= 1024)`），超过宏阶梯容量同样触发 `static_assert`。
- 显式注册（`add_field` / `add_fields` / `add_field_raw` / `add_private_offsets`）与所有方法注册的数量**不受 `REFLECT_MAX_FIELDS` 限制**，仅受可用内存约束。
- 若 `add_aggregate_type<T>` 自动展开时实际字段数超过 `REFLECT_MAX_FIELDS`，或者类型是位域/裸 C 数组成员/含数据成员基类/引用成员/非默认构造聚合等不满足自动展开条件的结构，库不会硬编译报错也不会返回失败码，而是照常登记类型基本信息、自动字段数为 0。这类类型改用 `add_type<T>()` + `add_fields<T>(...)`（或 `add_aggregate_type<T>()` 之后再 `add_fields`）手工补充字段即可；超过 256 个字段的大聚合若需自动展开，可把 `REFLECT_MAX_FIELDS` 调到 `<= 1024` 的更大整数，或用显式注册支持任意字段数。

```cpp
#define REFLECT_MAX_FIELDS 512
#define LCF_REFLECT_MAX_INHERITANCE_DEPTH 128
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
| `REFLECT_MAX_FIELDS` 设为 0、负数或大于 1024 | `static_assert` 编译报错 | 设为 `[1, 1024]` 内任意整数（默认 256） |
| `LCF_REFLECT_AGGREGATE_HARD_MAX` 设为大于 1024 | `static_assert` 编译报错 | 保持 `<= 1024`（默认 1024） |
| 依赖继承链深于 `LCF_REFLECT_MAX_INHERITANCE_DEPTH` 的按名查找 | 到达深度上限后停止向上递归，查不到更深的基类成员 | 保持继承层次在深度上限内，或调大该宏（默认 128） |
