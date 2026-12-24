---
id: slab_allocator
title: "slab_allocator — 固定块分配器"
band: modules
group: allocators
group_title: "内存分配器"
group_title_en: "Memory Allocators"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 2
icon: L
header: "part/memory/slab_allocator.hpp"
---
命名空间 `memory`。所有接口 `noexcept`。

所有分配使用同一固定块大小。软删除与硬删除等价，块始终保留在分配器内供复用。

> 线程契约：单线程使用；多线程请各自持有独立实例，不跨线程共享或释放。
>
> 对齐契约：块起始地址按对齐参数对齐，对齐参数不小于 16 字节。

## 接口

| 接口 | 说明 |
|------|------|
| `explicit slab_allocator(size_t block_size, size_t alignment = 16, size_t blocks_per_chunk = 256)` | 构造；block_size 向上对齐到 alignment；alignment 小于 16 或非 2 的幂时按 16 处理 |
| `slab_allocator(slab_allocator&&)` | 移动构造 |
| `operator=(slab_allocator&&)` | 移动赋值 |
| `swap(slab_allocator& other)` | 交换两个分配器的状态 |
| `acquire()` | 分配一个块；失败返回 nullptr |
| `acquire_sized<Size>()` | 编译期大小分配；Size 大于块大小时返回 nullptr |
| `acquire_zeroed()` | 分配一个块并清零 |
| `create<T>(Args&&... args)` | 分配并构造 T；sizeof(T) 或 alignof(T) 超出块能力时返回 nullptr |
| `soft_delete(void* ptr)` | 软删除：回收块供复用；非法或重复指针安全忽略 |
| `hard_delete(void* ptr)` | 硬删除：与 `soft_delete` 等价 |
| `soft_delete_sized<Size>(void* ptr)` | 带编译期大小提示的软删除；Size 大于块大小时忽略 |
| `hard_delete_sized<Size>(void* ptr)` | 带编译期大小提示的硬删除；Size 大于块大小时忽略 |
| `dispose<T>(T* ptr)` | 仅调用析构函数，不回收内存 |
| `owns(const void* ptr)` | 仅存活块的起始地址返回 true |
| `size_of(const void* ptr)` | 返回块大小；非存活地址返回 0 |
| `stats()` | 返回 `memory_stats` |
| `empty()` | 是否全部块空闲 |
| `reset_stats()` | 清零分配与删除计数，峰值重置为当前存活字节 |
| `reset()` | 所有块回到空闲状态，不归还底层内存 |
| `release_all()` | 释放全部底层内存；计数与峰值保留 |
| `block_size()` | 实际块大小（对齐后） |
| `total_blocks()` | 当前总块数 |
| `free_blocks()` | 当前空闲块数 |

> 注：禁止拷贝；不支持变长分配；block_size 为 0 时分配器不可用，分配返回 nullptr；析构等价于 `release_all()`。

## 使用

```cpp
using namespace memory;

slab_allocator slab(64);

void* p = slab.acquire();
void* q = slab.acquire_zeroed();
slab.soft_delete(p);
slab.hard_delete(q);  // 与 soft_delete 等价

void* s = slab.acquire_sized<48>();  // 48 <= block_size
slab.soft_delete_sized<48>(s);

struct Foo { int x; Foo(int v) : x(v) {} };
Foo* foo = slab.create<Foo>(42);
if (foo)
{
    slab.dispose(foo);
    slab.soft_delete(foo);
}

// 统计与池信息
memory_stats st = slab.stats();
size_t total = slab.total_blocks();
size_t free_count = slab.free_blocks();
size_t block = slab.block_size();

// 整体回收
slab.reset();        // 保留底层内存
slab.release_all();  // 归还底层内存
```

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 用 `acquire_sized<Size>` 请求大于块大小的对象 | 返回 nullptr，不会分配 | 使用足够大的 block_size 或改用变长池 |
| 用 `create<T>` 构造超出块能力的类型 | sizeof/alignof 超限时返回 nullptr | 检查返回值或增大 block_size |
| 在同一分配器中混用不同大小的对象 | 块大小固定，不代表请求大小 | 每种块大小使用独立 `slab_allocator` |
| 用本分配器删除非本分配器的指针 | 会被安全忽略，但释放意图有误 | 先 `owns(p)` 验证 |
| 对同一指针重复删除 | 重复删除被安全忽略，但通常意味着生命周期管理有误 | 删除后置空 |
| 期望软删除归还内存给系统 | 软删除与硬删除都只把块放回空闲状态 | 需要归还时用 `release_all` |
| 拷贝 `slab_allocator` | 禁止拷贝 | 使用移动语义或引用传递 |
