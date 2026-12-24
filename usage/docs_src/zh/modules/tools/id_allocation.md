---
id: id_allocation
title: "id_allocation<T> — ID分配器"
band: modules
group: tools
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 2
icon: D
header: "part/id_.hpp"
---
管理可回收的 ID 池，避免 ID 无限增长。默认模板参数为 `size_t`。

## 接口

| 接口 | 说明 |
|------|------|
| `get_id()` | 获取一个 ID（优先回收已释放的，否则递增） |
| `free_id(T id)` | 释放 ID（放入回收池） |
| `total_number_of_ids()` | 回收池大小 |
| `maximum_id()` | 已分配的最大 ID |

## 使用

```cpp
id_allocation<uint32_t> alloc;
uint32_t id1 = alloc.get_id();  // 1
uint32_t id2 = alloc.get_id();  // 2
alloc.free_id(id1);             // 释放 1
uint32_t id3 = alloc.get_id();  // 1（复用）
```
