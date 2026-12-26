---
id: stable_array
title: "stable_array — 分块地址稳定数组"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 1
icon: S
header: "part/stable_array.hpp"
---
头文件：`part/stable_array.hpp`。命名空间：全局命名空间。

模板签名：`template<typename T, size_t chunk_size = 16> class stable_array`。

`stable_array` 是按分块增长的一维容器：用 `ensure(count)` 把前 `count` 个元素准备好后，元素的地址在后续继续增长时也**不会改变**，适合需要长期持有元素指针的索引表、句柄表等场景。每个槽位在分配分块时即默认构造一个 `T`，因此只要求 `T` 可默认构造。

## 基本用法

```cpp
#include "part/stable_array.hpp"

stable_array<int, 64> arr;
if (!arr.ensure(100)) {
    return 1; // 容量或分配失败
}

int* first_ptr = &arr[0];
arr[50] = 123;

if (!arr.ensure(500)) {
    return 1;
} // 扩容后之前的指针依然有效
if (*first_ptr == 123) { /* 成立 */ }

arr.clear();          // 销毁全部元素并释放分块
```

## 接口一览

| 接口 | 说明 |
|------|------|
| `stable_array()` | 默认构造，初始大小为 0 |
| `~stable_array()` | 逐项析构所有元素并释放所有分块 |
| `ensure(size_t count)` | 确保前 `count` 项可用并返回 `true`；若 `count <= size()` 直接返回 `true`；容量超限或分块内存不足返回 `false`（不改动已有元素） |
| `size()` | 当前已保证可用的元素个数 |
| `operator[](size_t index)`（const / 非 const） | 按下标访问元素；调用方需保证 `index < size()` |
| `clear()` | 析构所有分块中的元素、释放内存并把大小清零 |

## 注意事项

| 项目 | 说明 |
|------|------|
| 拷贝 / 移动 | 禁止拷贝与移动，请在原位置使用或用指针/引用传递 |
| 元素类型要求 | 必须可默认构造（`T{}`） |
| 容量边界 | `ensure` 在 `count` 导致字节数溢出时直接返回 `false`，不做分配 |
| 与 `dense` 的区别 | 需要连续紧凑内存时用 `dense`；需要扩容后旧指针不失效时用 `stable_array` |