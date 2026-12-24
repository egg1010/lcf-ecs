---
id: memory_pool
title: "memory_pool — 通用内存池"
band: modules
group: allocators
group_title: "内存分配器"
group_title_en: "Memory Allocators"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 0
icon: K
header: "part/memory/memory_pool.hpp"
---
命名空间 `memory`。所有接口 `noexcept`。

通用变长内存池，提供分配、软删除、硬删除、重分配、容量管理与统计。

> 线程契约：单线程使用；多线程请各自持有独立实例，不跨线程共享或释放。
>
> 对齐契约：分配返回的地址至少按 16 字节对齐（`memory::base_alignment`）。

## memory_stats — 统计信息

本页所有分配器的 `stats()` 共用该结构。

| 字段 | 说明 |
|------|------|
| `reserved_bytes` | 池当前向系统保留的字节数 |
| `live_bytes` | 当前存活分配的可用字节数 |
| `reusable_bytes` | 当前可立即复用的空闲字节数 |
| `peak_live_bytes` | 存活字节数的历史峰值 |
| `acquire_count` | 成功分配次数 |
| `release_count` | 成功删除总次数（软删除 + 硬删除） |
| `soft_delete_count` | 软删除次数 |
| `hard_delete_count` | 硬删除次数 |

## 接口

| 接口 | 说明 |
|------|------|
| `explicit memory_pool(size_t chunk_size = 4096)` | 构造；chunk_size 为追加区块的大小提示 |
| `memory_pool(memory_pool&&)` | 移动构造 |
| `operator=(memory_pool&&)` | 移动赋值 |
| `swap(memory_pool& other)` | 交换两个池的状态 |
| `acquire(size_t bytes)` | 分配至少 bytes 字节；失败返回 nullptr |
| `acquire_sized<Size>()` | 编译期大小分配；Size 必须大于 0 |
| `acquire_zeroed(size_t bytes)` | 分配并将请求的前 bytes 字节清零 |
| `acquire_aligned(size_t bytes, size_t alignment)` | 按 alignment 对齐分配；alignment 必须为 2 的幂，小于 16 时按 16 处理 |
| `create<T>(Args&&... args)` | 分配并构造 T，自动满足 alignof(T)；失败返回 nullptr |
| `soft_delete(void* ptr)` | 软删除：回收分配并保留内存供后续复用；非法或重复指针安全忽略 |
| `hard_delete(void* ptr)` | 硬删除：回收分配并归还可合并空间；非法或重复指针安全忽略 |
| `soft_delete_sized<Size>(void* ptr)` | 带编译期大小提示的软删除；size_of(ptr) < Size 时忽略 |
| `hard_delete_sized<Size>(void* ptr)` | 带编译期大小提示的硬删除；size_of(ptr) < Size 时忽略 |
| `dispose<T>(T* ptr)` | 仅调用析构函数，不回收内存 |
| `owns(const void* ptr)` | 仅存活分配的起始地址返回 true |
| `size_of(const void* ptr)` | 返回存活分配的可用字节数；非存活地址返回 0 |
| `contains(const void* ptr)` | 判断地址是否落在本池管理的地址范围内 |
| `stats()` | 返回 `memory_stats` |
| `empty()` | 是否没有存活分配 |
| `free_block_count()` | 当前空闲块数量 |
| `chunk_size()` | 构造时指定的大小提示 |
| `reset_stats()` | 清零分配与删除计数，峰值重置为当前存活字节 |
| `reset()` | 回收所有存活分配并保留可复用容量，池可继续使用 |
| `release_all()` | 回收所有分配并归还全部底层内存；计数与峰值保留 |
| `increase_capacity(size_t bytes)` | 扩容到至少 bytes 保留字节；不大于当前保留量时无操作 |
| `reduce_capacity(size_t target)` | 缩容到至多 target 保留字节；不移动存活块 |
| `resize_inplace(void* ptr, size_t old_bytes, size_t new_bytes)` | 原位重分配；成功返回 true，失败返回 false 且原分配不变 |
| `resize(void* ptr, size_t old_bytes, size_t new_bytes)` | 重分配；失败返回 nullptr 且原分配不变 |
| `iterate_free(Fn&& fn)` | 遍历可复用空闲块，回调签名 `void(void* ptr, size_t bytes)` |

> 注：禁止拷贝；析构等价于 `release_all()`。
>
> `resize` 约定：`ptr` 为 nullptr 时按 `acquire(new_bytes)` 处理；`new_bytes` 为 0 时软删除并返回 nullptr；无法原位时分配新块、拷贝数据并软删除旧块。过对齐分配发生移动时仍保持原对齐要求。

## 使用

```cpp
using namespace memory;

memory_pool pool;

void* p = pool.acquire(64);
pool.soft_delete(p);

void* q = pool.acquire_sized<64>();
pool.hard_delete_sized<64>(q);

void* z = pool.acquire_zeroed(128);  // 前 128 字节为 0
pool.soft_delete(z);

void* a = pool.acquire_aligned(256, 64);
pool.soft_delete(a);

struct Foo { int x; };
Foo* foo = pool.create<Foo>();
if (foo)
{
    pool.dispose(foo);      // 仅析构
    pool.soft_delete(foo);  // 再回收内存
}

// 重分配
void* buf = pool.acquire(32);
void* bigger = pool.resize(buf, 32, 256);
if (bigger)
{
    buf = bigger;
}

// 统计
memory_stats s = pool.stats();
size_t live = s.live_bytes;
size_t reusable = s.reusable_bytes;

// 容量管理
pool.increase_capacity(1024 * 1024);
pool.reduce_capacity(64 * 1024);

// 遍历可复用空闲块
pool.iterate_free([](void* ptr, size_t bytes) {
    (void)ptr;
    (void)bytes;
});

// 整体回收
pool.release_all();
```

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 用 `delete` 释放 `create` 构造的对象 | 池内存不能用 `delete` 回收 | 先 `dispose` 再 `soft_delete` 或 `hard_delete` |
| `acquire` 后忘记删除 | 内存泄漏 | 每次分配配对一个删除 |
| 拷贝 `memory_pool` | 禁止拷贝 | 使用移动语义或引用传递 |
| 用非起始地址调用 `owns` / `size_of` | 仅存活分配的起始地址可识别 | 保存并使用分配返回的原指针 |
| 对同一指针重复删除 | 重复删除被安全忽略，但通常意味着生命周期管理有误 | 删除后置空 |
| 在 `iterate_free` 回调中分配或删除 | 遍历期间池状态不应改变 | 回调内只读取信息 |
| 认为 `contains` 等价于 `owns` | `contains` 是地址范围查询 | 判断存活分配用 `owns` |
