---
id: list_memory_pool
title: "list_memory_pool — 可变大小块分配器"
band: modules
group: allocators
group_title: "内存分配器"
group_title_en: "Memory Allocators"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 1
icon: J
header: "part/memory/list_memory_pool.hpp"
---
头文件：`part/memory/list_memory_pool.hpp`。命名空间：`memory`。

`memory::list_memory_pool`（别名 `memory::variable_block_allocator`）是按任意字节数分配与释放内存块的分配器：可以分配任意大小、任意对齐的内存，支持原地扩缩查询、块大小查询、容量预留与释放，以及可选的运行期诊断开关。普通地址默认按 16 字节（`memory::base_alignment`）对齐。

## 基本用法

```cpp
#include "part/memory/list_memory_pool.hpp"
#include <cstring>

memory::list_memory_pool pool;

void* p = pool.acquire(1000);                 // 至少 1000 字节
std::size_t bytes = pool.usable_size(p);      // 块实际可用字节数

p = pool.resize(p, 1000, 4096);               // 调整到 4096 字节，保留已有内容
if (p) {
    pool.soft_delete(p);                     // 释放回池
}
pool.release_all();                          // 一次性归还全部保留内存
```

## 生命周期与容量

| 接口 | 说明 |
|------|------|
| `list_memory_pool()` | 默认构造，初始不占用内存，按需增长 |
| `list_memory_pool(list_memory_pool&&)` / `operator=(list_memory_pool&&)` | 移动构造 / 移动赋值（禁止拷贝） |
| `swap(list_memory_pool& other)` / `a.swap(b)` | 交换两个分配器的全部状态 |
| `increase_capacity(std::size_t bytes)` | 预留容量，使保留内存总量至少达到 `bytes` |
| `reduce_capacity(std::size_t target)` | 尝试把保留容量下调到不超过 `target`（有存活块的部分保留） |
| `reset()` | 把池中全部块标记为空闲并清空计数（调用方须确保旧指针不再使用） |
| `release_all()` | 释放所有保留内存块并清零全部统计 |

## 分配接口

| 接口 | 说明 |
|------|------|
| `acquire(std::size_t bytes)` | 分配至少 `bytes` 字节；失败返回 `nullptr`（`bytes == 0` 也返回 `nullptr`） |
| `acquire(std::size_t bytes, operating_message& error, ...)` | 同上；失败返回 `nullptr` 并写入 `om_err_out_of_memory` |
| `acquire_sized<Size>()` / `acquire_sized<Size>(operating_message&)` | 编译期指定字节数的分配（`Size > 0`） |
| `acquire_zeroed(std::size_t bytes)` | 分配并清零前 `bytes` 字节 |
| `acquire_aligned(std::size_t bytes, std::size_t alignment)` / `acquire(bytes, alignment)` | 分配按指定对齐的内存；`alignment` 必须是 2 的幂且 `bytes > 0`，否则返回 `nullptr` |
| `create<T>(Args&&... args)` | 分配并原地构造一个 `T` 对象；失败返回 `nullptr` |
| `dispose<T>(T* ptr)` | 调用 `ptr->~T()` 析构对象，不释放内存（可传 `nullptr`） |

> 需要释放 `create<T>` 创建的对象时：先 `pool.dispose(p)`，再 `pool.soft_delete(p)`。如果只调用 `dispose` 会留下未释放的内存块。

```cpp
struct item { int id; float value; };
item* obj = pool.create<item>(7, 2.5f);
if (obj) {
    pool.dispose(obj);
    pool.soft_delete(obj);
}
```

## 释放接口

| 接口 | 说明 |
|------|------|
| `soft_delete(void* ptr)` / `hard_delete(void* ptr)` | 释放指针；成功返回 `true`，空指针或无效指针返回 `false` |
| `soft_delete(void* ptr, operating_message& error)` / `hard_delete(...)` | 失败时额外写入 `operating_message`（`nullptr` 写 `om_err_null_pointer`，无效地址写 `om_err_not_found`） |
| `soft_delete_sized<Size>(void* ptr)` / `hard_delete_sized<Size>(void* ptr)` | 按声明大小释放 |

## 大小调整

| 接口 | 说明 |
|------|------|
| `resize_inplace(void* ptr, std::size_t old_bytes, std::size_t new_bytes)` | 尝试原地调整：`new_bytes` 不超过当前可用大小时返回 `true`；需要扩容或参数不符返回 `false` |
| `resize(void* ptr, std::size_t old_bytes, std::size_t new_bytes)` | 调整大小：能原地完成则复用原地址，否则分配新块、复制旧内容并释放旧块；`new_bytes == 0` 时释放并返回 `nullptr`；失败返回 `nullptr`（原块保留） |

> `resize` 返回新地址后请更新你保存的指针；对超对齐块也能正确保持原对齐。

## 查询与统计

| 接口 | 说明 |
|------|------|
| `owns(const void* ptr)` | 该指针是否指向本分配器当前存活的分配（或超对齐分配）起点 |
| `contains(const void* ptr)` | 该地址是否落在本分配器已保留的内存段内（即使已释放） |
| `size_of(const void* ptr)` | 查询分配时请求的字节数（非本分配存活块返回 `0`） |
| `usable_size(const void* ptr)` | 查询该块当前可安全读写的字节数（非本分配存活块返回 `0`） |
| `empty()` | 当前是否没有任何存活分配 |
| `reusable_bytes()` | 当前立即可复用的空闲字节总量 |
| `stats()` | 返回 `memory::memory_stats` 统计快照（字段见下） |
| `reset_stats()` | 清零分配/释放计数器、峰值与诊断计数（`live_bytes` 保留） |
| `iterate_free(Fn&& fn)` | 遍历当前全部空闲块，回调签名 `void(void* ptr, std::size_t usable_bytes)` |

`memory_stats`（定义于 `part/memory/memory_common.hpp`）字段：

| 字段 | 含义 |
|------|------|
| `reserved_bytes` | 当前保留的总字节数 |
| `live_bytes` | 当前存活分配可用字节合计 |
| `reusable_bytes` | 当前可复用空闲字节合计 |
| `peak_live_bytes` | 历史存活字节峰值 |
| `acquire_count` / `release_count` | 累计分配次数 / 累计释放次数 |
| `soft_delete_count` / `hard_delete_count` | 软删除次数 / 硬删除次数 |

## 诊断接口

这些接口用于在测试或排查内存问题时检测越界写、非法释放与未释放块，默认关闭，可在测试环境按需打开：

| 接口 | 说明 |
|------|------|
| `set_debug_enabled(bool enabled)` / `debug_enabled()` | 开关诊断校验（开启后释放块写入标记并校验边界标记，暂时隔离回收） |
| `debug_bad_canary_count()` | 因越界写坏边界标记而检出的次数 |
| `debug_invalid_free_count()` | 检出的非法释放（重复释放、释放外指针、释放空指针等）次数 |
| `debug_quarantine_size()` | 当前隔离区中的块数量 |
| `debug_flush_quarantine()` | 清空隔离区，把隔离块放回可复用状态 |
| `acquire_tagged(std::size_t bytes, const char* tag)` | 分配并附带标签字符串（指针不拥有该字符串，调用方保证其生命周期） |
| `debug_tag_of(const void* ptr)` | 查询该指针附带的标签（未登记返回 `nullptr`） |
| `debug_leak_tag_count(const char* tag)` | 统计该标签下尚未释放的块数量 |
| `debug_leak_count()` | 当前尚未释放的块总数 |
| `debug_validate()` | 校验分配器内部状态一致性，正常返回 `true`，发现损坏返回 `false` |

```cpp
pool.set_debug_enabled(true);
void* p = pool.acquire_tagged(128, "player_component");
// ... 使用 p ...
pool.soft_delete(p);
bool clean = pool.debug_validate(); // true
```

## 常见用法对照

| 需求 | 推荐写法 |
|------|----------|
| 分配对象数组（构造 + 释放） | 循环用 `create<T>` / `dispose<T>` + `soft_delete`，或使用 `memory::layered_allocator` 的 `create_array` / `dispose_array` |
| 超对齐 SIMD 缓冲 | `acquire_aligned(bytes, 64)` |
| 分配失败不抛异常而向上报告 | 使用带 `operating_message&` 的重载并检查返回指针 |
| 小对象固定尺寸高频分配（≤128 字节） | 用 `slab_allocator` 或 `layered_allocator`；本分配器面向任意尺寸块 |
