---
id: class_pool_views
title: "container_views — 容器视图"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 4
icon: P
header: "part/container_views.hpp part/class_pool.hpp"
---
通用视图接口，全局命名空间。基于 `viewable_container` 概念约束，`dense<T>` 与 `class_pool<T>` 共用同一套视图函数；`class_pool<T>` 另有专属视图。

- **不修改原容器**：仅依赖容器公开 API
- **不复制数据**：视图只持有指针与长度
- **全 `noexcept`**：与原容器约束一致

## 通用视图接口

`viewable_container` 概念要求容器提供 `data()` / `size()` / `begin()` / `end()` / `operator[]` / `span()` / `rbegin()` / `rend()`；`dense<T>` 与 `class_pool<T>` 均满足此概念。

| 分类 | 接口 | 说明 |
|------|------|------|
| **遍历** | `for_each(c, f)` | 遍历所有活跃元素，调用 `f(v)` |
|  | `reverse_for_each(c, f)` | 反向遍历，调用 `f(v)` |
|  | `for_each_enumerated(c, f)` | 带索引遍历，调用 `f(index, v)` |
| **子范围** | `subspan(c, off, cnt)` / `subspan(c, off)` | 返回 `std::span<T>`，自动截断到 `size()`（与 `dense::subspan` / `std::span::subspan` 命名一致） |
|  | `first(c, n)` / `last(c, n)` | 前/后 `n` 个元素的 span |
| **步进** | `strided_span_view(c, start, step, cnt)` | 返回 `container_strided_span<C>`（两容器共用），按容器实际范围收敛（越界 `start` / `step=0` 得到空视图） |
|  | `strided_for_each(c, start, step, f)` | 运行时步长遍历 |
|  | `strided_for_each<Step>(c, f)` | 编译期步长遍历，`Step=1` 退化为 `for_each` |
| **变换** | `transform_for_each(c, tr, con)` | 对每个 `v` 调用 `con(tr(v))` |
|  | `transform_to(c, dst, n, tr)` | 将 `tr(v)` 写入 `dst`，要求 `n <= c.size()`，`dst` 必须为未构造内存 |
| **查找过滤** | `find(c, v)` / `find_if(c, pred)` / `find_if_not(c, pred)` | 线性查找，返回首命指针，未命中返回 `nullptr` |
|  | `count_if(c, pred)` | 条件计数 |
|  | `filter_for_each(c, pred, f)` | 仅对满足 `pred(v)` 的元素调用 `f(v)` |
| **规约** | `reduce(c, f, init)` | 顺序规约：`acc = f(acc, v)` |
|  | `min_element(c)` / `max_element(c)` / `minmax_element(c)` | 返回极值指针 |
|  | `sum(c)` | 算术求和（要求 `is_arithmetic_v<T>`） |
|  | `dot_product(c, other, n)` | 点积（要求 `is_arithmetic_v<T>`） |
| **窗口/分块** | `for_each_window<N>(c, f)` | 滑动窗口遍历，对每个 `[i, i+N)` 调用 `f(std::span<T, N>)` |
|  | `for_each_chunk<N>(c, f)` | 不重叠分块遍历 |
|  | `window_span<N>(c, off)` | 取滑动窗口 span（`std::span<T>`，不足 `N` 时截断） |
| **双容器** | `for_each_zip(a, b, f)` | 双容器同步遍历，调用 `f(x, y)` |
|  | `for_each_zip(a, ptr, n, f)` | 容器 + 裸指针同步 |
|  | `zip_with_to(a, b, dst, n, f)` | 将 `f(x, y)` 写入 `dst`（`dst` 必须为未构造内存） |
|  | `equal(a, b)` / `equal(a, ptr, n)` / `equal(a, span)` | 相等性比较 |
| **对齐** | `simd_for_each(c, f)` | 遍历（要求 `is_trivially_copyable_v<T>` 且 `sizeof(T) ≤ 32`） |
|  | `unaligned_tail_offset(c)` | 32 字节对齐处理后的尾部偏移 |
| **拷贝/移动** | `copy_to(c, dst, n)` / `copy_to(c, span)` | 批量拷贝（`dst` 必须为未构造内存） |
|  | `move_to(c, dst, n)` / `move_to(c, span)` | 批量移动（`dst` 必须为未构造内存） |
|  | `reverse_copy_to(c, dst, n)` / `reverse_copy_to(c, span)` | 反向拷贝（`dst` 必须为未构造内存） |

## 容器特征查询

`container_views.hpp` 提供的全局特征查询，`dense<T>` 与 `class_pool<T>` 共用：

| 接口 | 说明 |
|------|------|
| `container_traits<C>` | 特征模板：`always_dense` / `is_dense(c)` / `count(c)` / `is_constructed_at(c, i)` |
| `container_is_dense(c)` | 容器当前是否为密集布局 |
| `container_count(c)` | 容器元素数 |
| `container_is_constructed_at(c, i)` | 第 `i` 槽是否已构造 |

## class_pool 专属视图

`class_pool<T>` 的专属视图接口。

| 接口 | 说明 |
|------|------|
| `filter_indices_to(pool, dst, pred)` | 将满足 `pred(v)` 的索引追加到 `class_pool<size_t>& dst` |

## 使用示例

```cpp
// 视图接口位于全局命名空间, 无需 using namespace

class_pool<POD32> pool;
for (size_t i = 0; i < 1000; ++i) pool.emplace_back_unchecked({static_cast<float>(i)});

// 子范围遍历
auto sp = subspan(pool, 100, 50);
for (auto& v : sp) { /* ... */ }

// 编译期步长遍历 (步长 4)
strided_for_each<4>(pool, [](POD32& v) { /* ... */ });

// 查找与计数
POD32 target{42.0f};
POD32* p = find(pool, target);
size_t n = count_if(pool, [](const POD32& v) { return v.a[0] > 0; });

// 规约
POD32 sum = reduce(pool, [](POD32 acc, const POD32& v) -> POD32 { /* ... */ }, POD32{});

// 压缩稀疏池为密集数组
pool.sparse_erase_at(5);
POD32* compact = /* ... 分配内存 ... */;
copy_to(pool, compact, pool.size());
// compact[0..pool.count()) 为连续活跃元素

// dense 同样适用
dense<float> d(1000, 0.0f);
for (size_t i = 0; i < 1000; ++i) d[i] = static_cast<float>(i);
d.for_each([](float& v) { v *= 2.0f; });
strided_for_each<4>(d, [](float& v) { /* ... */ });
```

## 稀疏模式行为

`class_pool<T>` 稀疏模式（`is_dense() == false`）下视图行为：
- **子范围切片**（`subspan` / `first` / `last` / `window_span`）：直接切片，**不跳过空洞**，调用方需自行 `is_constructed_at(i)` 检查
- **窗口/分块遍历**（`for_each_window` / `for_each_chunk`）：窗口或块内存在空洞时，跳过该窗口/块
- **步进遍历**：越过空洞时自动跳过
- **过滤/查找/规约/zip/`simd_for_each`**：**自动跳过空洞**（仅遍历活跃元素）
- **`copy_to`**：按活跃顺序压缩写入 `dst`（`dst` 必须为未构造内存）

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 稀疏模式用 `subspan` 后直接遍历 | 包含未活跃槽 | 用 `for_each` / `filter_for_each` 走迭代器 |
| `simd_for_each` 用于稀疏模式 | 退化为 `for_each` | 仅密集模式适用 |
| 视图持有期间修改容器 | 迭代器/指针失效 | 视图生命周期 = 容器稳定期 |
| 期望 `last<N>` 越界返回空 span | 返回动态 `std::span<T>`，不足 `N` 时截断到实际长度 | 检查 `span.size()` 后使用 |
