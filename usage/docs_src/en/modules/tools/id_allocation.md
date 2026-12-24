---
id: id_allocation
title: "id_allocation<T> — ID allocator"
band: modules
group: tools
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 2
icon:
header: "part/id_.hpp"
---
Manages a recyclable ID pool to avoid unbounded ID growth. The default template parameter is `size_t`.

## Interfaces

| Interface | Description |
|------|------|
| `get_id()` | Get an ID (prefers a released one, otherwise increments) |
| `free_id(T id)` | Release an ID (returns it to the recycle pool) |
| `total_number_of_ids()` | Size of the recycle pool |
| `maximum_id()` | Largest ID allocated so far |

## Usage

```cpp
id_allocation<uint32_t> alloc;
uint32_t id1 = alloc.get_id();  // 1
uint32_t id2 = alloc.get_id();  // 2
alloc.free_id(id1);             // release 1
uint32_t id3 = alloc.get_id();  // 1 (reused)
```
