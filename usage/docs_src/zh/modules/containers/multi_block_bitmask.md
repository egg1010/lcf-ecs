---
id: multi_block_bitmask
title: "multi_block_bitmask — 多块位掩码存储"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 7
icon: B
header: "part/multi_block_bitmask.hpp"
---
无命名空间。多块位掩码容器，适用于布隆过滤、稀疏集合、组件标签、属性位图等场景。

> 注：分配/扩容失败不会终止程序、也不会打印诊断：模块统一上报错误码 `out_of_memory`，通知已注册的 OOM 钩子（`memory::set_oom_hook`）与全局错误钩子（`::set_om_error_hook`）并更新 `last_om_error()`；失败的插入/扩容操作不生效，原有有效数据保持可用。

## 接口

### 静态辅助

| 接口 | 说明 |
|------|------|
| `static constexpr uint32_t bits_per_block` | 每块位数（64） |
| `static constexpr uint32_t block_count_for_bits(size_t bit_count)` | 给定位数算所需块数 |

### 块管理

| 接口 | 说明 |
|------|------|
| `reserve_blocks(uint32_t num_blocks)` | 预分配掩码块数（仅扩容，不缩容） |
| `num_blocks() const` | 当前每槽掩码块数（= 1 + overflow_block_count_） |
| `overflow_entity_count() const` | 已分配 overflow 的槽位数 |

### 容量管理

| 接口 | 说明 |
|------|------|
| `ensure_entity(uint32_t slot)` | 确保槽位容量（必要时自动扩容） |
| `resize_entities(uint32_t new_count)` | 批量扩容到 `new_count` 个槽位 |
| `increase_capacity(size_t new_slot_capacity)` | 扩容到指定槽位容量（只增不减，不改变 `size`） |
| `reduce_capacity(size_t new_slot_capacity)` | 缩容到指定容量（超出部分截断） |
| `clear()` | 清空所有数据（`size=0`，`capacity`/`num_blocks` 保留） |
| `size() const` | 当前槽位数 |
| `capacity() const` | 槽位容量 |
| `empty() const` | 是否为空 |
| `size_bytes() const` | 已用内存（字节） |
| `capacity_bytes() const` | 容量内存（字节） |

### 单位写入（带边界检查）

| 接口 | 说明 |
|------|------|
| `set_bit(slot, block_idx, bit_offset)` | 设置位（必要时自动扩容 slot） |
| `clear_bit(slot, block_idx, bit_offset)` | 清除位 |
| `clear_entity(slot)` | 清零该槽位所有块 |

### 单位写入（无边界检查）

调用方保证 `slot < size()` 且 `block_idx < num_blocks()`。

| 接口 | 说明 |
|------|------|
| `set_bit_no_check(slot, block_idx, bit_offset)` | 设置位 |
| `clear_bit_no_check(slot, block_idx, bit_offset)` | 清除位 |

### 整块写入

替代读-改-写，直接写入整块值。

| 接口 | 说明 |
|------|------|
| `set_block_value(slot, block_idx, uint64_t value)` | 整块赋值 |
| `or_block_value(slot, block_idx, uint64_t mask)` | 原地或 |
| `and_block_value(slot, block_idx, uint64_t mask)` | 原地与 |
| `xor_block_value(slot, block_idx, uint64_t mask)` | 原地异或 |

### 批量位操作（同块多位）

| 接口 | 说明 |
|------|------|
| `set_bits_at(slot, block_idx, std::span<const uint32_t> offsets)` | 批量设置多位 |
| `clear_bits_at(slot, block_idx, std::span<const uint32_t> offsets)` | 批量清除多位 |
| `toggle_bits_at(slot, block_idx, std::span<const uint32_t> offsets)` | 批量翻转多位 |

### 整槽多块读写

| 接口 | 说明 |
|------|------|
| `assign_slot(slot, std::span<const uint64_t> data)` | 写入整槽所有块（`data[0]`→block 0，`data[1]`→block 1，…；若 `data.size() > num_blocks()` 自动 `reserve_blocks`） |
| `copy_slot_to(slot, std::span<uint64_t> dst) const` | 读取整槽所有块到 `dst`（`dst.size()` 决定读取块数，不足部分补零） |

### 查询接口

| 接口 | 说明 |
|------|------|
| `get_block(slot, block_idx) const` | 获取块值（越界返回 0） |
| `test_bit(slot, block_idx, bit_offset) const` | 测试位是否置位 |
| `any_set_in_block(slot, block_idx) const` | 块是否非零 |
| `any_set(slot) const` | 槽位是否有任意位置位（含 overflow） |
| `is_zero(slot) const` | 槽位是否全零 |
| `count_set_bits(slot) const` | 槽位置位数（含 overflow，基于 `std::popcount`） |
| `slot_satisfies(slot, req, exc, block_count) const` | 槽位掩码是否满足：包含 `req` 的全部置位且与 `exc` 无交集；`req`/`exc` 为按块展开的掩码数组，`block_count` 为参与比较的块数 |
| `find_first_set(slot, out_block, out_offset) const` | 找首个置位，写入 `out_block`/`out_offset`，返回是否找到 |
| `find_last_set(slot, out_block, out_offset) const` | 找末个置位 |
| `find_next_set(slot, after_block, after_offset, out_block, out_offset) const` | 从指定位置之后找下一个置位 |

### 遍历接口

回调受 `std::invocable` concepts 约束，编译期捕获签名错误。

| 接口 | 回调签名 | 说明 |
|------|---------|------|
| `for_each_set_bit(slot, func) const` | `func(uint32_t block_idx, uint32_t bit_offset)` | 遍历该槽位所有置位 |
| `for_each_set_slot(func) const` | `func(uint32_t slot)` | 遍历所有非空槽位 |
| `for_each_set_bit_global(func) const` | `func(uint32_t slot, uint32_t block_idx, uint32_t bit_offset)` | 全局遍历所有置位 |
| `count_set_bits_global() const` | — | 全局置位总数 |

### 视图接口

| 接口 | 说明 |
|------|------|
| `inline_span() noexcept` / `inline_span() const noexcept` | 返回 block 0 全局视图 `std::span<uint64_t>` / `std::span<const uint64_t>` |
| `overflow_span(slot) noexcept` / `overflow_span(slot) const noexcept` | 返回某槽位的 overflow 块视图（block 1+），未分配则返回空 span |

### 复制与交换

| 接口 | 说明 |
|------|------|
| `multi_block_bitmask(const multi_block_bitmask&)` | 深拷贝构造 |
| `operator=(const multi_block_bitmask&)` | 深拷贝赋值 |
| `multi_block_bitmask(multi_block_bitmask&&)` | 移动构造 |
| `operator=(multi_block_bitmask&&)` | 移动赋值 |
| `swap(multi_block_bitmask&) noexcept` | 成员交换 |
| `clone() const` | 显式深拷贝工厂 |
| 自由函数 `swap(a, b) noexcept` | 自由交换 |

### 集合运算（原地，处理共同 slot 与共同块）

| 接口 | 说明 |
|------|------|
| `and_with(const multi_block_bitmask& o)` | `this &= o`（`this` 中 `o` 不存在的 slot 清零） |
| `or_with(const multi_block_bitmask& o)` | `this \|= o`（仅处理共同 slot，不扩容） |
| `xor_with(const multi_block_bitmask& o)` | `this ^= o` |
| `subtract(const multi_block_bitmask& o)` | `this &= ~o`（差集） |
| `overlaps(const multi_block_bitmask& o) const` | 是否与 `o` 有任意共同置位 |
| `equals(const multi_block_bitmask& o) const` | 是否相等 |

### 内存压缩

| 接口 | 说明 |
|------|------|
| `compact_slot(slot)` | 若该槽位 overflow 全零则释放 |
| `compact_all()` | 全局压缩所有全零 overflow |

## 使用

```cpp
multi_block_bitmask masks;
masks.reserve_blocks(2);                    // 预分配 2 块 = 支持 128 位
masks.ensure_entity(0);
masks.set_bit(0, 0, 5);                     // 槽 0 块 0 位 5
masks.set_bit(0, 1, 10);                    // 槽 0 块 1 位 10
uint64_t b0 = masks.get_block(0, 0);
uint64_t b1 = masks.get_block(0, 1);
masks.clear_entity(0);                      // 清零整槽

// 查询
bool has = masks.test_bit(0, 0, 5);
bool any = masks.any_set(0);
uint32_t cnt = masks.count_set_bits(0);
uint32_t blk, off;
if (masks.find_first_set(0, blk, off)) { /* ... */ }

// 批量位操作
uint32_t offsets[] = {1, 3, 5, 7};
masks.set_bits_at(0, 0, offsets);

// 整块写入
masks.set_block_value(0, 0, 0xFFFFFFFFULL);
masks.or_block_value(0, 0, 0x1ULL << 10);

// 整槽读写
uint64_t data[] = {0xFF, 0xAA};
masks.assign_slot(0, data);
uint64_t out[2];
masks.copy_slot_to(0, out);

// 视图
std::span<const uint64_t> inline_view = masks.inline_span();
std::span<const uint64_t> ovf_view = masks.overflow_span(0);

// 遍历
masks.for_each_set_bit(0, [](uint32_t blk, uint32_t off) { /* ... */ });
masks.for_each_set_slot([](uint32_t slot) { /* ... */ });
masks.for_each_set_bit_global([](uint32_t slot, uint32_t blk, uint32_t off) { /* ... */ });
size_t total = masks.count_set_bits_global();

// 集合运算
multi_block_bitmask a, b;
a.reserve_blocks(2); b.reserve_blocks(2);
a.ensure_entity(0); b.ensure_entity(0);
a.set_bit(0, 0, 1); b.set_bit(0, 0, 2);
a.or_with(b);                             // a 现在 = {1, 2}
bool inter = a.overlaps(b);
bool sup = a.contains_all(b);
bool eq = a.equals(b);

// 复制与交换
multi_block_bitmask c = a.clone();
multi_block_bitmask d = std::move(c);
d.swap(a);
swap(d, a);                               // 自由 swap

// 内存压缩
masks.clear_bit(0, 1, 10);
masks.compact_slot(0);                     // overflow 全零则释放
masks.compact_all();                       // 全局压缩

// 扩容 / 缩容 / 状态查询 (与 class_pool / dense 命名一致)
masks.increase_capacity(50000);
size_t cap = masks.capacity();
size_t n   = masks.size();
masks.reduce_capacity(masks.size());
masks.reduce_capacity(1000);
masks.clear();
bool isEmpty = masks.empty();
size_t used  = masks.size_bytes();
size_t total_cap = masks.capacity_bytes();
size_t ovf_count = masks.overflow_entity_count();

// 静态辅助
constexpr uint32_t blk = multi_block_bitmask::block_count_for_bits(200);  // = 4
```

## 批量注册推荐用法

逐个 `ensure_entity` 每次都做边界检查 + size 读取 + 可能的扩容。批量注册时用三步法减少重复检查:

```cpp
multi_block_bitmask masks;
masks.reserve_blocks(2);                   // 步骤 0: 预分配块数 (必须先于步骤 1)

// 三步法批量注册 N 个槽位
masks.increase_capacity(N);                // 步骤 1: 扩 capacity
masks.resize_entities(N);                  // 步骤 2: 撑 size
for (uint32_t i = 0; i < N; ++i)
{
    masks.set_bit_no_check(i, 0, i & 63);  // 步骤 3: 跳过边界检查写入
}
```

| 步骤 | 作用 | 跳过后果 |
|------|------|----------|
| `increase_capacity(N)` | 预留容量 | 不预留时按需扩展 |
| `resize_entities(N)` | 把 `size()` 撑到 N,使 `set_bit_no_check` 访问合法 | `set_bit_no_check` 越界写崩 |
| `set_bit_no_check(...)` | 跳过边界检查的写入 | 退回 `set_bit` 的带检查路径 |

> 注:`increase_capacity` 只扩 capacity 不动 size,`set_bit_no_check` 要求 `slot < size()`。
> 因此步骤 1 和步骤 2 **都不可省略**,否则 `set_bit_no_check` 越界。

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 注册组件后再调 `reserve_blocks` | 触发现有溢出槽位扩容 | 启动时预估类型数，注册前调 `reserve_blocks` |
| 对未 `ensure_entity` 的槽位调 `set_bit_no_check` | 越界写崩 | 先 `ensure_entity`,或批量场景用 `increase_capacity` + `resize_entities` 三步法 |
| `increase_capacity(N)` 后直接 `set_bit_no_check` | capacity 扩了但 size 未撑,越界写崩 | 必须再调 `resize_entities(N)` 撑 size |
| 对 `block_idx >= num_blocks()` 调 `set_bit` | 静默丢弃（不会扩容块数） | 先 `reserve_blocks` 扩容 |
| 假设 `get_block(slot, b)` 跨进程稳定 | 布局可能变化 | 仅当前进程内有效 |
| `reduce_capacity(n)` 传小于当前 `size` 的值 | 超出部分被截断丢失 | 缩容前确认 `n >= size()`，或先 `reduce_capacity(size())` |
| `clear()` 后假设 `num_blocks()` 归 1 | `clear` 只清数据不重置块数 | 重置块数需重新构造实例 |
| 集合运算后假设 `this` 的 `num_blocks()` 与 `o` 一致 | 集合运算不扩容块数，仅处理共同块 | 需要扩容先调 `reserve_blocks` |
| `overflow_span(slot)` 返回的 span 跨 `reserve_blocks` 使用 | `reserve_blocks` 会重分配 overflow 内存，span 失效 | 视图即时使用，不跨写操作持有 |
