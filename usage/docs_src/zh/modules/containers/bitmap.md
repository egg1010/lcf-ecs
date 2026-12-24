---
id: bitmap
title: "bitmap — 位图与位视图"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 2
icon: B
header: "part/bitmap.hpp"
---
头文件：`part/bitmap.hpp`。所有类型位于全局命名空间（不在 `part` 或 `memory` 下）。

本头文件提供三种位图类型，底层字类型默认 `std::uint64_t`（可通过配置指定）：

| 类型 | 特点 |
|------|------|
| `bitmap`（即 `basic_bitmap<bitmap_default_config>`） | 动态长度位图，小尺寸内联存储，增长时自动扩容 |
| `fixed_bitmap<BitCount, Config>` | 编译期固定位数，容量在类型中确定（`BitCount > 0`） |
| `bitmap_view<Config>` / `const_bitmap_view<Config>` | 非拥有的位视图，包装已有的字数组或 `std::span` |

> 区间接口（`set_range` / `count_range` 等）的 `[begin, end)` 是**左闭右开**区间；超界区间参数会被收拢到 `[0, bit_count()]` 内，不产生越界访问。

## 基本用法

```cpp
#include "part/bitmap.hpp"

bitmap b(100);
b.set(3);
b.set_range(10, 20);          // 设置第 10..19 位
b.reset(3);

if (b.test(10)) {
    std::size_t first = b.find_first();      // 10
    std::size_t n = b.count_range(0, 20);    // 10
}

fixed_bitmap<256> small;
small.set(200);
small.flip(0);

const_bitmap_view<bitmap_default_config> view(b.data(), b.bit_count());
bool occupied = view.test(12);
```

## 容量与生命周期（`bitmap`）

| 接口 | 说明 |
|------|------|
| `bitmap()` / `bitmap(std::size_t bit_count)` | 构造空位图或指定初始位数（新位均为 0） |
| 拷贝 / 移动构造、赋值、`swap(b)` | 值语义拷贝或资源移动 |
| `bit_count()` / `word_count()` / `capacity_words()` | 当前位数 / 当前占用的字数 / 容量字数 |
| `empty()` | 位数是否为 0 |
| `resize(std::size_t new_bit_count)` | 调整位数；新增位为 0，缩短时截断 |
| `reserve(std::size_t bit_capacity)` | 预留至少能容纳指定位数的空间 |
| `shrink_to_fit()` | 释放多余容量（能退回内联存储时退回内联） |
| `clear()` | 清空所有位并把位数归零 |
| `data()` / `data_ptr()` | 底层字数组指针 |
| `word(std::size_t i)` | 读取第 `i` 个字 |

## 单比特与区间操作

适用于 `bitmap`、`fixed_bitmap`、`bitmap_view`、`const_bitmap_view`（后两者只读视图不提供写接口）：

| 接口 | 说明 |
|------|------|
| `test(i)` | 第 `i` 位是否为 1（`bounds_check` 开启时越界返回 `false`） |
| `set(i)` / `set(i, bool value)` | 置 1 或设为指定布尔值 |
| `reset(i)` | 清 0 |
| `flip(i)` | 取反 |
| `set_range(begin, end)` / `reset_range(begin, end)` / `flip_range(begin, end)` | 对 `[begin, end)` 区间批量置 1 / 清 0 / 取反 |
| `count_range(begin, end)` | 统计区间内 1 的个数 |
| `any_range(begin, end)` / `all_range(begin, end)` / `none_range(begin, end)` | 区间内是否至少一个 / 全部 / 没有 1 |

## 统计、查找与遍历

| 接口 | 说明 |
|------|------|
| `count()` | 所有位中 1 的总数 |
| `any()` / `none()` / `all()` | 是否存在 1 / 是否全 0 / 是否全 1 |
| `find_first()` / `find_next(i)` | 找到首个 1 的位置，或从 `i`（含 `i`）起找下一个 1；找不到返回 `bitmap_npos`（`size_t(-1)`） |
| `find_first_zero()` / `find_next_zero(i)` | 同上，查找 0；找不到返回 `bitmap_npos` |
| `for_each_set_bit(Fn&& fn)` | 依次对每个为 1 的下标调用 `fn(index)` |

```cpp
bitmap b(256);
b.set_range(5, 12);
b.for_each_set_bit([](std::size_t index) {
    // 依次收到 5, 6, ..., 11
});

std::size_t pos = b.find_first();
while (pos != bitmap_npos) {
    pos = b.find_next(pos + 1);
}
```

## 位运算与比较

| 接口 | 说明 |
|------|------|
| `and_with(other)` / `or_with(other)` / `xor_with(other)` / `and_not_with(other)` | 原位执行 `&=`、`|=`、`^=`、`&= ~`（取两者长度的较小部分；`and_not` 按 `*this & ~other`） |
| `equals(other)` | 两座位内容是否相同 |
| `intersects(other)` | 是否存在某一位两者同时为 1 |

## 视图

`bitmap.view()` 返回 `bitmap_view`（非常量对象上）或 `const_bitmap_view`（常量对象上）；也可直接构造：

| 接口 | 说明 |
|------|------|
| `view()` | 非常量对象返回 `bitmap_view`，常量对象返回 `const_bitmap_view` |
| `const_view()` | 始终返回整幅只读视图 |
| `subview(begin, end)` | `bitmap` 上返回新的 `bitmap` 副本，位按 `[begin, end)` 重新编号；`bitmap_view` 上按字偏移取视图，`begin` 须为字位宽（默认 64）的整数倍 |

```cpp
std::uint64_t words[4] = {0, 0, 0, 0};
bitmap_view<bitmap_default_config> v(words, 256);
v.set(70);
v.set_range(0, 8);
```

```cpp
bitmap b(200);
b.set(1);
b.set(65);
bitmap part = b.subview(1, 67);   // 新位图：原第 1 位变为第 0 位
bool first = part.test(0);        // true
bool read_only = b.const_view().test(1);   // true
```

## 配置参数（可选）

`bitmap` 默认使用 `bitmap_default_config`，如需调整可派生自己的配置结构体并使用 `basic_bitmap<MyConfig>`：

| 字段 | 默认 | 作用 |
|------|------|------|
| `word_type` | `std::uint64_t` | 底层字类型 |
| `inline_words` | `1` | `basic_bitmap` 内联小对象字数（`0` 表示纯动态分配） |
| `bounds_check` | `false` | `true` 时 `test` / `set` / `reset` / `flip` 检查下标越界 |

> 开启 `bounds_check` 后，越界 `set` / `reset` / `flip` 为空操作，越界 `test` 返回 `false`；默认关闭时不检查，调用方须保证 `i < bit_count()`。
