---
id: class_pool
title: "class_pool<T> — 核心容器"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 3
icon: P
header: "part/class_pool.hpp"
---
支持密集与稀疏两种存储模式的容器，针对稀疏场景（带空洞的元素管理）。密集场景请使用 `dense<T>`。

> 注：分配/扩容失败不会终止程序、也不会打印诊断：模块统一上报错误码 `out_of_memory`，通知已注册的 OOM 钩子（`memory::set_oom_hook`）与全局错误钩子（`::set_om_error_hook`）并更新 `last_om_error()`；失败的插入/扩容操作不生效，原有有效数据保持可用。

**两种模式：**

| 模式 | 触发条件 | 迭代行为 |
|------|---------|---------|
| **dense（密集）** | 无空洞（所有槽位均已构造） | 线性扫描 `[0, size())` |
| **sparse（稀疏）** | 存在空洞（有未构造的槽位） | 自动跳过未构造槽位，仅遍历已构造元素 |

**模式切换：** 自动判断，无需手动干预。

## 构造与赋值

| 接口 | 说明 |
|------|------|
| `class_pool()` | 默认构造 |
| `class_pool(size_t capacity)` | 预留容量构造 |
| `class_pool(size_t count, const T& value)` | 构造 count 个 value 副本 |
| `class_pool(InputIt first, InputIt last)` | 迭代器范围构造 |
| `class_pool(initializer_list<T>)` | 初始化列表构造 |
| `class_pool(const class_pool&)` | 拷贝构造 |
| `class_pool(class_pool&&)` | 移动构造 |
| `operator=(const class_pool&)` | 拷贝赋值 |
| `operator=(class_pool&&)` | 移动赋值 |

## 元素访问

| 接口 | 说明 |
|------|------|
| `operator[](size_t)` | 下标访问（无边界检查） |
| `get(size_t)` | 返回元素指针；越界或空洞返回 `nullptr`，判断交给调用方 |
| `get(size_t, size_t error_index)` | 越界保护访问：`index >= size()` 时改访问 `error_index`，`error_index` 也越界时回落到 0；空容器触发陷阱 |
| `front()` | 首元素引用 |
| `back()` | 尾元素引用 |
| `data()` | 原始数据指针 |
| `span()` | 返回 `std::span<T>` |
| `span() const` | 返回 `std::span<const T>` |

## 容量

| 接口 | 说明 |
|------|------|
| `size()` | 已使用大小 |
| `capacity()` | 总容量 |
| `empty()` | 是否为空 |
| `count()` | 已构造元素数 |
| `valid()` | 是否已分配 |
| `size_bytes()` | 已使用字节数 |
| `capacity_bytes()` | 总容量字节数 |
| `max_size()` | 理论最大元素数 |

## 修改器

| 接口 | 说明 |
|------|------|
| `emplace_back(Args...)` | 尾部构造元素 |
| `emplace_back_unchecked(Args...)` | 尾部原地构造（调用方保证容量足够，不自动扩容） |
| `append_bulk(const T* src, size_t count)` | 批量拷贝追加 |
| `append_bulk_move(T* src, size_t count)` | 批量移动追加 |
| `append_generated(count, F&& generator)` | 批量追加生成器产生值 |
| `emplace(pos, Args...)` | 在指定位置插入（移动后续元素） |
| `emplace_at(index, Args...)` | 任意位置构造（insert-or-assign：已占用则先析构旧对象再重建） |
| `sparse_erase_at(index)` | 稀疏删除（不移动元素，产生空洞） |
| `soft_dense_delete(start, end)` | 软删除范围（保留对象内存） |
| `pop_back()` | 删除尾部元素 |
| `erase(pos)` | 删除指定位置（移动后续元素） |
| `erase(first, last)` | 区间删除（移动后续元素） |
| `erase_unordered(index)` | 无序删除：末尾活跃元素移到该位置，返回原末下标 |
| `clear()` | 清空所有元素 |
| `increase_capacity(capacity)` | 扩容（只扩容不缩容，不增加元素） |
| `resize_fill(new_capacity, value)` | 增长 `size` 到 `new_capacity` 并以 `value` 填充新增位置（只增长不缩容，`new_capacity <= size` 时直接返回不销毁任何对象） |
| `reduce_capacity(capacity)` | 缩容（截断超出元素） |
| `reduce_capacity(capacity, dst)` | 缩容，超出元素移至 dst |
| `fill_bulk(value, start, count)` | 从 `start` 开始填充 `count` 个 `value`（自动扩容；非平凡类型会先析构已有对象再重新构造） |
| `prepare_dense(new_size)` | 预备密集模式到 `new_size`（扩容 + 默认构造新槽位 + 标记为已分配，使容器进入密集模式） |
| `swap(other)` | 交换两个容器 |

## 状态查询

| 接口 | 说明 |
|------|------|
| `is_constructed_at(index)` | 检查指定位置是否已构造 |
| `is_dense()` | 是否处于密集模式（无空洞） |
| `invalidate_count_cache()` | 使 count 缓存失效 |

## 各操作对 contiguity 的影响

| 操作 | 对 contiguity 的影响 |
|------|---------------------|
| `emplace_back()` | 保持连续 |
| `emplace(pos)` | 保持连续（元素右移） |
| `pop_back()` | 保持连续 |
| `clear()` | 重置为连续 |
| `sparse_erase_at(index)` | **产生空洞** → 变稀疏 |
| `emplace_at(index)` | **可能填充空洞** → 可能变连续 |
| `reduce_capacity()` 缩小 | **可能消除空洞** → 可能变连续 |

## 插入/删除

| 接口 | 说明 |
|------|------|
| `emplace(const_iterator pos, args...)` | 在指定位置原位构造，返回指向新元素的迭代器 |

## 迭代器

| 接口 | 说明 |
|------|------|
| `begin()` / `end()` | 正向迭代器（dense 模式直接指针遍历，sparse 模式自动跳过未构造槽位） |
| `cbegin()` / `cend()` | const 版本 |
| `rbegin()` / `rend()` | 反向迭代器（sparse 模式同样自动跳过未构造槽位） |
| `crbegin()` / `crend()` | const 反向版本 |
| `for_each(F&& f)` / `for_each(F&& f) const` | 遍历所有元素，调用 `f(v)` |

## 遍历与视图成员函数

与 `dense<T>` 对齐的成员函数接口，稀疏模式自动跳过空洞。

### 遍历与反向

| 接口 | 说明 |
|------|------|
| `for_each(F&& f)` / `for_each(F&& f) const` | 遍历所有元素，调用 `f(v)` |
| `reverse_for_each(F&& f)` / `reverse_for_each(F&& f) const` | 反向遍历，调用 `f(v)` |

### 子范围视图

返回 `std::span` 视图，不复制数据。

| 接口 | 说明 |
|------|------|
| `subspan(offset, count)` | 返回 `[offset, offset+count)` 的 span，自动截断到 `size()` |
| `subspan(offset)` | 返回 `[offset, size())` 的 span |
| `first(n)` | 前 `n` 个元素 |
| `last(n)` | 后 `n` 个元素 |

所有接口均提供 const 重载。模板方法调用需 `template` 关键字：`p.first(8)`。

### 步进视图

| 接口 | 说明 |
|------|------|
| `strided_span_view(start, step, count)` | 返回 `container_strided_span<class_pool<T>>`，持有 `{容器指针, start, step, count}`；`start` 越界归零、`step=0` 视为空视图、`count` 收敛到可用槽位数 |
| `strided_for_each(start, step, F&& f)` | 运行时步长遍历，调用 `f(v)` |
| `strided_for_each<Step>(F&& f)` | 编译期步长遍历，`Step=1` 退化为 `for_each` |

### 变换视图

| 接口 | 说明 |
|------|------|
| `transform_for_each(FTransform&& tr, FConsume&& con)` | 对每个元素 `v` 调用 `con(tr(v))` |
| `transform_to(R* dst, count, F&& tr)` | 将 `tr(v)` 写入 `dst` |

### 查找与过滤

| 接口 | 说明 |
|------|------|
| `find(const T& value)` | 线性查找，返回首命指针，未命中返回 `nullptr` |
| `find_if(Pred pred)` | 谓词查找 |
| `find_if_not(Pred pred)` | 谓词反查找 |
| `count_if(Pred pred)` | 谓词计数 |
| `filter_for_each(Pred pred, F&& f)` | 仅对满足 `pred(v)` 的元素调用 `f(v)` |
| `filter_indices_to(class_pool<size_t>& dst, Pred pred)` | 将满足谓词的索引追加到 `dst` |

### 规约与极值

| 接口 | 说明 |
|------|------|
| `reduce(F&& f, U init)` | 顺序规约：`acc = f(acc, v)` |
| `min_element()` / `max_element()` | 返回最小/最大元素指针 |
| `minmax_element()` | 返回 `{min_ptr, max_ptr}` |
| `sum()` | 算术求和（要求 `is_arithmetic_v<T>`） |
| `dot_product(const U* other, count)` | 点积（要求 `is_arithmetic_v<T>`） |

### 窗口与分块

| 接口 | 说明 |
|------|------|
| `for_each_window<N>(F&& f)` | 滑动窗口遍历，对每个 `[i, i+N)` 调用 `f(std::span<T, N>)` |
| `for_each_chunk<N>(F&& f)` | 不重叠分块遍历，对每个 `[i*N, (i+1)*N)` 调用 `f(std::span<T, N>)` |
| `window_span<N>(offset)` | 取偏移 `offset` 处的滑动窗口 span（`std::span<T>`，不足 `N` 时截断） |

### 枚举与双容器同步

| 接口 | 说明 |
|------|------|
| `for_each_enumerated(F&& f)` | 带索引遍历，调用 `f(index, value)` |
| `for_each_zip(class_pool<U>& other, F&& f)` | 同步遍历两个 `class_pool`，调用 `f(x, y)` |
| `for_each_zip(U* other, count, F&& f)` | `class_pool` + 裸指针同步 |
| `for_each_zip(std::span<U> other, F&& f)` | span 版本 |
| `zip_with_to(R* dst, const U* other, count, F&& f)` | 将 `f(x, y)` 写入 `dst`（SoA→AoS） |

### 相等比较

| 接口 | 说明 |
|------|------|
| `equal(const T* other, count)` | 逐元素相等比较 |
| `equal(const class_pool<U>& other)` | class_pool 版本 |
| `equal(std::span<const U> other)` | span 版本 |

### 对齐与 SIMD

| 接口 | 说明 |
|------|------|
| `simd_for_each(F&& f)` | 遍历（要求 `is_trivially_copyable_v<T>`，sizeof ≤ 32），稀疏退化为 `for_each` |
| `unaligned_tail_offset()` | 返回无法对齐处理的尾部起始偏移 |

### 拷贝与移动

| 接口 | 说明 |
|------|------|
| `copy_to(T* dst, count)` / `copy_to(std::span<T> dst)` | 批量拷贝 |
| `move_to(T* dst, count)` / `move_to(std::span<T> dst)` | 批量移动 |
| `reverse_copy_to(T* dst, count)` / `reverse_copy_to(std::span<T> dst)` | 反向拷贝 |

### class_pool 独有

| 接口 | 说明 |
|------|------|

## 自由函数

| 接口 | 说明 |
|------|------|
| `swap(class_pool&, class_pool&)` | 交换两个容器 |

## 使用

```cpp
class_pool<int> pool;
pool.emplace_back(10);
pool.emplace_back(20);

// emplace_back 拷贝/移动追加
int v = 30;
pool.emplace_back(v);                  // 拷贝追加
pool.emplace_back(std::move(v));       // 移动追加

// 任意位置构造（insert-or-assign：已占用则销毁旧对象并重建）
pool.emplace_at(3, 999);       // 索引 3 已占用，覆盖为 999
pool.emplace_at(3, 888);       // 再次覆盖为 888
pool.emplace_at(3, 777);  // 同为覆盖语义，覆盖为 777

// 稀疏删除
pool.sparse_erase_at(100);
pool.is_dense();                   // false（索引 100 处产生空洞）

// 填满空洞后自动切回连续
pool.emplace_at(100, 123);         // 填充空洞
pool.is_dense();                   // true（空洞消失，自动切回）

// unchecked 快速追加（调用方保证容量足够，不自动扩容）
class_pool<int> dense_pool;
dense_pool.emplace_back(1);
dense_pool.emplace_back(2);
dense_pool.emplace_back_unchecked(3);
dense_pool.emplace_back_unchecked(std::move(v));  // 移动追加
dense_pool.emplace_back_unchecked(4);
dense_pool.emplace_back_unchecked(5);

// 批量插入：reserve + unchecked 组合
class_pool<int> batch_pool;
batch_pool.increase_capacity(1'000'000);
for (int i = 0; i < 1'000'000; ++i) {
    batch_pool.emplace_back_unchecked(i);
}

// 批量插入：fill_bulk 单次调用批量追加
class_pool<int> fastest;
fastest.fill_bulk(0, fastest.size(), 1'000'000);  // 直接追加 1M 个 0

// 预扩容（不增加元素）
class_pool<int> reserved;
reserved.increase_capacity(1000);    // capacity >= 1000，size 不变
reserved.resize_fill(10, 0);   // size 增长到 10 并填充 0（只增长不缩容）

// 位置插入
pool.emplace(std::next(pool.begin(), 1), 42);  // 在位置 1 插入

// 迭代
for (auto v : pool) { /* ... */ }

// span
std::span<int> s = pool.span();

// get(): 越界或空洞返回 nullptr
if (int* a = pool.get(0)) { *a = 42; }

// get(index, error_index): 越界保护访问
// 若 index >= size() 则改访问 error_index 位置, 避免越界 UB
int& b = pool.get(maybe_invalid_idx, 0);

// 稀疏集查询
pool.is_constructed_at(100);  // true
pool.is_dense();              // 检查是否连续
```

## 应该用什么操作？

| 场景 | 推荐操作 | 原因 |
|------|---------|------|
| 尾部追加元素（已有值对象） | `emplace_back(value)` | O(1)，保持连续 |
| 尾部追加元素（直接构造） | `emplace_back(args...)` | O(1)，保持连续，原地构造避免临时对象 |
| 任意位置插入/删除并保持连续 | `emplace(pos)` / `erase(pos)` | 移动后续元素，保持连续 |
| 稀疏数组（大索引跳跃） | `emplace_at()` / `sparse_erase_at()` | O(1)，不移动其他元素，但产生空洞 |
| 批量填充已知索引 | `emplace_at()` | 填充空洞后自动切回连续 |
| 删除整个容器 | `clear()` | 重置为连续 |

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| `sparse_erase_at()` 后仍期望连续迭代 | 产生空洞，迭代变稀疏模式 | 用 `emplace_at()` 填充空洞，或用 `erase()` 替代 |
| 写 `emplace_back({a, b})` | 花括号列表没有类型，模板推导不出 `Args` | 写 `emplace_back(T{a, b})` |
| 频繁 `sparse_erase_at()` + `emplace_at()` 来回切换 | 每次切换触发模式扫描 | 批量操作，或统一使用 `erase()`/`emplace()` 保持连续 |
| `emplace_at()` 在远超 `size()` 的索引上构造 | 中间留大量未初始化槽位，`size()` 暴增 | 用 `resize_fill(n, value)` 预填充 |
| 在 sparse 模式下使用 `data()` + `span()` 做线性遍历 | 未初始化槽位包含垃圾数据 | 始终通过迭代器遍历，或先确认 `is_dense()` 为 true |
| `increase_capacity(n)` 期望精确分配到 n | 实际容量可能大于 n | 构造时用 `class_pool(n)` 精确预留，或接受向上取整 |
| `emplace_at()` 期望保留旧值 | `emplace_at` 是 insert-or-assign，重复构造会销毁旧对象 | 需要保留时先用 `is_constructed_at()` 检查 |
| 未确认容量就调用 `emplace_back_unchecked` | 越界写崩（不自动扩容） | 先 `increase_capacity`，或用 `emplace_back()` |
| 软删除后对象仍占内存 | `soft_dense_delete` 保留对象不析构 | 用 `sparse_erase_at()` 真正析构，或 `emplace_at()` / `fill_the_hole()` 填洞复用 |

## fill_the_hole — 填洞或追加

`fill_the_hole` 优先填第一个空洞（最低索引），无洞则 `emplace_back` 末尾追加。

### 接口

| 接口 | 说明 |
|------|------|
| `fill_the_hole(args...)` | 填第一个空洞或末尾追加，返回 `T&` |

填洞依赖现有接口：`sparse_erase_at` 产生空洞、`emplace_at` 填洞、`emplace_back` 追加。

### 使用

```cpp
class_pool<int> pool;
pool.fill_the_hole(10);   // index 0
pool.fill_the_hole(20);   // index 1
pool.fill_the_hole(30);   // index 2

pool.sparse_erase_at(1);  // 产生空洞
pool.fill_the_hole(99);   // 填到 index 1 (最低空洞)

// 多空洞: 填最低索引
pool.sparse_erase_at(0);
pool.sparse_erase_at(2);
pool.fill_the_hole(7);    // 填到 index 0 (最低)
pool.fill_the_hole(8);    // 填到 index 2

// 迭代跳过空洞
pool.sparse_erase_at(1);
for (int& v : pool) { /* 跳过 index 1 */ }

// fill_the_hole: 有洞填第一个洞, 无洞追加
class_pool<int> pool2;
pool2.fill_the_hole(10);  // 无洞 → 追加
pool2.fill_the_hole(20);  // 无洞 → 追加
pool2.sparse_erase_at(0); // 产生空洞 at 0
pool2.fill_the_hole(99);  // 填洞 at 0
// pool2[0] == 99
```

### 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 期望 `fill_the_hole` 填最近删除的空洞 | 最低索引优先，非 LIFO | 如需 LIFO 顺序，自行维护栈 |
| 混用 compacting `erase(iterator)` | 索引前移导致空洞位置变化 | 填洞场景用 `sparse_erase_at` |
| `sparse_erase_at` 后期望 `is_dense()` 为 true | 产生空洞变稀疏 | `fill_the_hole` 填满后自动恢复 |
| 对已删除位置重复 `sparse_erase_at` | 已删除位置不重复计数 | 删除前可 `is_constructed_at` 检查 |
