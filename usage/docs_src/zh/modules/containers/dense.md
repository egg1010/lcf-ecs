---
id: dense
title: "dense<T> — 通用密集容器"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 0
icon: N
header: "part/dense.hpp"
---
无命名空间。所有接口 `noexcept`。针对密集场景替代 `std::vector` 的通用容器，是 `class_pool` 密集模式的独立容器形式。

> 注：分配/扩容失败不会终止程序、也不会打印诊断：模块统一上报错误码 `out_of_memory`，通知已注册的 OOM 钩子（`memory::set_oom_hook`）与全局错误钩子（`::set_om_error_hook`）并更新 `last_om_error()`；失败的插入/扩容操作不生效，原有有效数据保持可用。

## 构造与赋值

| 接口 | 说明 |
|------|------|
| `dense()` | 默认构造（空） |
| `explicit dense(size_t capacity)` | 预留容量（仅分配内存，`size()` 为 0） |
| `dense(size_t count, const T& value)` | `count` 个 `value` 拷贝 |
| `dense(InputIt first, InputIt last)` | 迭代器范围构造 |
| `dense(std::initializer_list<T> init)` | 初始化列表构造 |
| `dense(const dense& other)` | 拷贝构造（深拷贝） |
| `dense(dense&& other)` | 移动构造 |
| `operator=(const dense&)` | 拷贝赋值（深拷贝） |
| `operator=(dense&&)` | 移动赋值 |

## 元素访问

| 接口 | 说明 |
|------|------|
| `operator[](size_t index)` | 下标访问（无边界检查） |
| `get(index)` | 返回元素指针；`index >= size()` 返回 `nullptr`，判断交给调用方 |
| `get(index, error_index)` | 越界时回退访问 `error_index`，`error_index` 也越界时回落到 0 |
| `front()` / `back()` | 首尾元素 |
| `data()` | 原始指针 |
| `span()` / `span() const` | `std::span<T>` 视图 |

## 容量与状态

| 接口 | 说明 |
|------|------|
| `size()` | 元素数 |
| `capacity()` | 容量 |
| `empty()` | 是否为空 |
| `valid()` | `data() != nullptr` |
| `size_bytes()` / `capacity_bytes()` | 已用/容量字节数 |
| `max_size()` | 理论最大元素数 |

## 修改器

| 接口 | 说明 |
|------|------|
| `emplace_back(Args&&...)` | 尾部原地构造（容量不足自动扩容） |
| `emplace_back_unchecked(Args&&...)` | 尾部原地构造（调用方保证容量足够） |
| `append_bulk(const T* src, size_t count)` | 批量拷贝追加 |
| `append_bulk_move(T* src, size_t count)` | 批量移动追加 |
| `append_generated(count, F&& generator)` | 批量追加生成器产生值 |
| `fill_bulk(value, start, count)` | 从 `start` 开始填充 `count` 个 `value` |
| `emplace(pos, args...)` | 任意位置插入 |
| `erase(first, last)` | 区间删除（移动后续元素） |
| `pop_back()` | 尾部删除 |
| `erase_unordered(index)` | 无序删除：末尾元素移到该位置并弹出，返回被移动的末下标 |
| `clear()` | 清空（`size=0`，capacity 保留） |
| `swap(dense&)` / 自由函数 `swap(a, b)` | 交换 |

## 容量控制

| 接口 | 说明 |
|------|------|
| `increase_capacity(new_capacity)` | 扩容到 `new_capacity`（只扩容不缩容，不改变 `size`） |
| `resize_fill(new_capacity, value)` | 增长 `size` 到 `new_capacity` 并以 `value` 填充新增位置（`new_capacity <= size` 时直接返回不销毁任何对象） |
| `reduce_capacity(new_capacity)` | 缩容到 `new_capacity`（只减不增，超出部分截断） |
| `reduce_capacity(new_capacity, dense<T>& dst)` | 缩容并将截断元素迁移到 `dst` |

## 迭代器

| 接口 | 说明 |
|------|------|
| `begin()` / `end()` | 正向迭代器（裸指针） |
| `cbegin()` / `cend()` | const 正向迭代器 |
| `for_each(F&& f)` / `for_each(F&& f) const` | 遍历所有元素，调用 `f(v)` |

## 反向迭代

| 接口 | 说明 |
|------|------|
| `rbegin()` / `rend()` | 反向迭代器 |
| `rbegin() const` / `rend() const` | const 反向迭代器 |
| `crbegin()` / `crend()` | const 反向迭代器（仅 const 重载） |
| `reverse_for_each(F&& f)` / `reverse_for_each(F&& f) const` | 反向遍历，调用 `f(v)` |

## 子范围视图

返回 `std::span` 视图，不复制数据。

| 接口 | 说明 |
|------|------|
| `subspan(offset, count)` | 返回 `[offset, offset+count)` 的 span，自动截断到 `size()` |
| `subspan(offset)` | 返回 `[offset, size())` 的 span |
| `first(n)` | 前 `n` 个元素 |
| `last(n)` | 后 `n` 个元素 |

所有接口均提供 const 重载。模板方法调用需 `template` 关键字：`d.window_span<8>(0)`。

## 步进视图

按固定步长跳跃遍历的视图。

| 接口 | 说明 |
|------|------|
| `strided_span_view(start, step, count)` | 返回 `container_strided_span<dense<T>>`，持有 `{容器指针, start, step, count}` |
| `strided_for_each(start, step, F&& f)` | 运行时步长遍历，调用 `f(v)` |
| `strided_for_each<Step>(F&& f)` | 编译期步长遍历，`Step=1` 退化为 `for_each` |

`container_strided_span` 自身提供 `begin()/end()` 迭代器、`for_each(F&&)`、`operator[]`、`size()`、`data()`、`step()` 等。

## 变换视图

融合变换与消费，避免中间临时数组。

| 接口 | 说明 |
|------|------|
| `transform_for_each(FTransform&& tr, FConsume&& con)` | 对每个元素 `v` 调用 `con(tr(v))` |
| `transform_to(R* dst, count, F&& tr)` | 将 `tr(v)` 写入 `dst`，要求 `count <= size()`，`dst` 必须为未构造内存 |

## 过滤与查找

| 接口 | 说明 |
|------|------|
| `find(const T& value)` | 线性查找，返回首命指针，未命中返回 `nullptr` |
| `find_if(Pred pred)` | 谓词查找 |
| `find_if_not(Pred pred)` | 谓词反查找 |
| `count_if(Pred pred)` | 谓词计数 |
| `filter_for_each(Pred pred, F&& f)` | 仅对满足 `pred(v)` 的元素调用 `f(v)` |
| `filter_indices_to(dense<size_t>& dst, Pred pred)` | 将满足谓词的索引追加到 `dst` |

## 规约与极值

| 接口 | 说明 |
|------|------|
| `reduce(F&& f, U init)` | 顺序规约：`acc = f(acc, v)` |
| `min_element()` / `max_element()` | 返回最小/最大元素指针 |
| `minmax_element()` | 返回 `{min_ptr, max_ptr}` |
| `sum()` | 算术求和（要求 `is_arithmetic_v<T>`） |
| `dot_product(const U* other, count)` | 点积（要求 `is_arithmetic_v<T>`） |

## 窗口与分块

| 接口 | 说明 |
|------|------|
| `for_each_window<N>(F&& f)` | 滑动窗口遍历，对每个 `[i, i+N)` 调用 `f(std::span<T, N>)`，共 `size()-N+1` 次 |
| `for_each_chunk<N>(F&& f)` | 不重叠分块遍历，对每个 `[i*N, (i+1)*N)` 调用 `f(std::span<T, N>)`，共 `size()/N` 次 |
| `window_span<N>(offset)` | 取偏移 `offset` 处的滑动窗口 span（`std::span<T>`，不足 `N` 时截断） |

## 枚举视图

| 接口 | 说明 |
|------|------|
| `for_each_enumerated(F&& f)` | 带索引遍历，调用 `f(index, value)` |

## 双容器同步

| 接口 | 说明 |
|------|------|
| `for_each_zip(U* other, count, F&& f)` | 同步遍历 `*this` 与 `other`，调用 `f(x, y)` |
| `for_each_zip(dense<U>& other, F&& f)` | dense 版本 |
| `for_each_zip(std::span<U> other, F&& f)` | span 版本 |
| `zip_with_to<R>(R* dst, const U* other, count, F&& f)` | 将 `f(x, y)` 写入 `dst`（SoA→AoS 转换） |
| `equal(const T* other, count)` | 逐元素相等比较 |
| `equal(const dense<U>& other)` | dense 版本 |
| `equal(std::span<const U> other)` | span 版本 |

## 对齐

| 接口 | 说明 |
|------|------|
| `simd_for_each(F&& f)` | 遍历（要求 `is_trivially_copyable_v<T>`，sizeof ≤ 32） |
| `unaligned_tail_offset()` | 返回无法对齐处理的尾部起始偏移 |

## 拷贝与移动

| 接口 | 说明 |
|------|------|
| `copy_to(T* dst, count)` | 批量拷贝 |
| `copy_to(std::span<T> dst)` | span 版本 |
| `move_to(T* dst, count)` | 批量移动 |
| `move_to(std::span<T> dst)` | span 版本 |
| `reverse_copy_to(T* dst, count)` | 反向拷贝 |
| `reverse_copy_to(std::span<T> dst)` | span 版本 |

## 使用

```cpp

dense<int> pool;                          // 默认构造
dense<int> reserved(100);                 // 预留容量 100
dense<int> filled(5, 42);                 // 5 个 42
dense<int> init = {10, 20, 30};           // 初始化列表

pool.emplace_back(1);
pool.emplace_back(2);
pool.emplace_back(3);

// emplace_back 拷贝/移动
int v = 42;
pool.emplace_back(v);                        // 拷贝追加
pool.emplace_back(std::move(v));             // 移动追加

// 批量追加
dense<int> bulk;
bulk.fill_bulk(7, bulk.size(), 100);      // 追加 100 个 7
bulk.append_bulk(init.data(), init.size());

// 容量控制
pool.increase_capacity(1000);
pool.reduce_capacity(pool.size());
pool.resize_fill(10, 99);                   // size 增长到 10 并填充 99

// 元素访问
int v = pool[0];
int* p = pool.data();
std::span<int> s = pool.span();

// 迭代
for (int x : pool) { /* ... */ }
pool.for_each([](int& x) { x *= 2; });

// reduce_capacity 迁移元素
dense<int> src = {1, 2, 3, 4, 5};
dense<int> dst;
src.reduce_capacity(2, dst);              // src: {1, 2}, dst: {3, 4, 5}
```

## 视图使用示例

```cpp

dense<float> d(1000, 0.0f);
for (size_t i = 0; i < 1000; ++i) d[i] = static_cast<float>(i);

// 子范围视图
std::span<float> head = d.first(10);
std::span<float> tail = d.last(10);
std::span<float> mid = d.subspan(100, 50);
std::span<float> fixed_head = d.first(4);   // 动态 span，不足 4 个时截断

// 反向迭代
d.reverse_for_each([](float& v) { v = -v; });
for (auto it = d.rbegin(); it != d.rend(); ++it) { /* ... */ }

// 步进遍历
d.strided_for_each(0, 4, [](float& v) { v *= 2.0f; });  // 每 4 个取一个
auto sv = d.strided_span_view(0, 4, 250);              // container_strided_span<dense<float>>

// 变换 + 消费融合
d.transform_for_each(
    [](float& v) -> float { return v * 2.0f; },
    [](float x) { /* consume x */ });

// 过滤
float* p = d.find(42.0f);
bool has = d.find(42.0f) != nullptr;
size_t cnt = d.count_if([](float v) { return v > 0; });
d.filter_for_each([](float v) { return v > 0; }, [](float& v) { v = 0; });

dense<size_t> indices;
d.filter_indices_to(indices, [](float v) { return v > 100; });

// 规约
float sum = d.sum();
float s = d.reduce([](float acc, const float& v) { return acc + v; }, 0.0f);
float* mn = d.min_element();
auto [mn_ptr, mx_ptr] = d.minmax_element();

// 窗口/分块
d.for_each_window<4>([](std::span<float, 4> w) { /* 滑动窗口 */ });
d.for_each_chunk<4>([](std::span<float, 4> c) { /* 不重叠分块 */ });

// 枚举
d.for_each_enumerated([](size_t i, float& v) { v += static_cast<float>(i); });

// 双容器同步
dense<float> other(1000, 0.0f);
d.for_each_zip(other, [](float& a, float& b) { a += b; });
bool same = d.equal(other);

// 遍历（要求 trivially copyable）
d.simd_for_each([](float& v) { v *= 2.0f; });
size_t tail_off = d.unaligned_tail_offset();

// 拷贝/移动
dense<float> dst2(1000, 0.0f);
d.copy_to(dst2.data(), 1000);
d.reverse_copy_to(dst2.span());
```

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 未确认容量就调用 `emplace_back_unchecked` | 越界写崩 | 先 `increase_capacity` 或用 `emplace_back` |
| 写 `emplace_back({a, b})` | 花括号列表没有类型，模板推导不出 `Args` | 写 `emplace_back(T{a, b})` |
| `reduce_capacity(n, dst)` 后访问 `src` 被截断的元素 | 元素已迁移到 `dst` | 访问 `dst` 中对应元素 |
| `fill_bulk` 范围超出 `capacity()` | 越界写崩 | 先 `increase_capacity` |
| 模板方法调用缺少 `template` 关键字 | 编译错误 | `d.first(N)` |
| 对非 trivially copyable 类型调用 `simd_for_each` | 编译错误（concept 约束） | 使用 `for_each` 代替 |
| `subspan` 的 `offset` 超过 `size()` | 返回空 span（已截断） | 调用前检查 `offset < size()` |
