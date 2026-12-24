---
id: layered_allocator
title: "layered_allocator — 分层分配器"
band: modules
group: allocators
group_title: "内存分配器"
group_title_en: "Memory Allocators"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 3
icon: Y
header: "part/memory/layered_allocator.hpp"
---
命名空间 `memory`。所有接口 `noexcept`。

按请求大小自动选择定长块或变长块路径的分层分配器，统一提供分配、删除、重分配与统计接口。

> 线程契约：单线程使用；多线程请各自持有独立实例，不跨线程共享或释放。
>
> 对齐契约：分配返回的地址至少按 16 字节对齐（`memory::base_alignment`）。

## 接口

| 接口 | 说明 |
|------|------|
| `layered_allocator()` | 默认构造 |
| `layered_allocator(layered_allocator&&)` | 移动构造 |
| `operator=(layered_allocator&&)` | 移动赋值 |
| `acquire(size_t bytes)` | 分配至少 bytes 字节；失败返回 nullptr |
| `acquire_sized<Size>()` | 编译期大小分配；Size 必须大于 0 |
| `acquire_zeroed(size_t bytes)` | 分配并将请求的前 bytes 字节清零 |
| `acquire_aligned(size_t bytes, size_t alignment)` | 按 alignment 对齐分配；alignment 必须为 2 的幂 |
| `create<T>(Args&&... args)` | 分配并构造 T，自动满足 alignof(T)；失败返回 nullptr |
| `create_array<T>(size_t count, Args&&... args)` | 使用同一组参数构造 count 个 T；失败返回 nullptr |
| `soft_delete(void* ptr)` | 软删除：按指针归属回收，保留内存供复用；非法或重复指针安全忽略 |
| `hard_delete(void* ptr)` | 硬删除：按指针归属回收；非法或重复指针安全忽略 |
| `soft_delete_sized<Size>(void* ptr)` | 带编译期大小提示的软删除；size_of(ptr) < Size 时忽略 |
| `hard_delete_sized<Size>(void* ptr)` | 带编译期大小提示的硬删除；size_of(ptr) < Size 时忽略 |
| `dispose<T>(T* ptr)` | 仅调用析构函数，不回收内存 |
| `dispose_array<T>(T* ptr, size_t count)` | 仅逆序调用 count 个元素的析构函数 |
| `owns(const void* ptr)` | 仅存活分配的起始地址返回 true |
| `size_of(const void* ptr)` | 返回存活分配的可用容量；非存活地址返回 0 |
| `stats()` | 返回 `memory_stats`（各路径合计） |
| `empty()` | 是否没有存活分配 |
| `reset_stats()` | 清零分配与删除计数，峰值重置为当前存活字节 |
| `reset()` | 回收所有存活分配并保留可复用容量，分配器可继续使用 |
| `release_all()` | 回收所有分配并归还全部底层内存；计数与峰值保留 |
| `resize_inplace(void* ptr, size_t old_bytes, size_t new_bytes)` | 原位重分配；当前块容量满足请求时返回 true |
| `resize(void* ptr, size_t old_bytes, size_t new_bytes)` | 重分配；失败返回 nullptr 且原分配不变 |
| `slab_max()` | 定长块路径支持的最大请求字节数 |
| `big_pool()` | 只读访问变长块路径，返回 `const list_memory_pool&` |
| `slab(size_t i)` | 只读访问定长块路径，返回 `const slab_allocator&`，i 取值 0..3 |

> 注：禁止拷贝；`create_array` 需配对 `dispose_array` 与 `soft_delete`/`hard_delete`；析构等价于 `release_all()`。
>
> `resize` 约定：`ptr` 为 nullptr 时按 `acquire(new_bytes)` 处理；`new_bytes` 为 0 时软删除并返回 nullptr；无法原位时分配新块、拷贝数据并软删除旧块。过对齐分配发生移动时仍保持原对齐要求。
>
> OOM 契约：分配失败统一错误码 `om_err_out_of_memory`。`acquire`/`acquire_sized` 失败返回 nullptr 并通知已注册的 OOM 钩子（仅通知，不改变返回值）；带 `operating_message&` 的 `acquire`/`acquire_sized` 重载失败时另写入该错误码（error 级）。详见 oom_handler 章节。

## 使用

```cpp
using namespace memory;

layered_allocator alloc;

void* small = alloc.acquire(64);
void* big = alloc.acquire(8192);
alloc.soft_delete(small);
alloc.hard_delete(big);

void* s = alloc.acquire_sized<64>();
alloc.soft_delete_sized<64>(s);

void* a = alloc.acquire_aligned(512, 64);
alloc.hard_delete(a);

struct Foo { int x; Foo(int v) : x(v) {} };
Foo* foo = alloc.create<Foo>(1);
if (foo)
{
    alloc.dispose(foo);
    alloc.soft_delete(foo);
}

Foo* arr = alloc.create_array<Foo>(4, 2);
if (arr)
{
    alloc.dispose_array(arr, 4);
    alloc.soft_delete(arr);
}

// 重分配
void* buf = alloc.acquire(128);
void* bigger = alloc.resize(buf, 128, 4096);
if (bigger)
{
    buf = bigger;
}

// 统计与只读路径查询
memory_stats st = alloc.stats();
size_t limit = alloc.slab_max();
const list_memory_pool& pool = alloc.big_pool();
const slab_allocator& block_pool = alloc.slab(0);
memory_stats pool_stats = pool.stats();
size_t block_size = block_pool.block_size();

// 整体回收
alloc.release_all();
```

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 用本分配器删除非本分配器分配的指针 | 会被安全忽略，但释放意图有误 | 先 `owns(ptr)` 验证 |
| 对同一指针重复删除 | 重复删除被安全忽略，但通常意味着生命周期管理有误 | 删除后置空 |
| 只对 `create_array` 的元素调用 `dispose_array` | 元素已析构，但内存仍未回收 | `dispose_array` 后再 `soft_delete` 或 `hard_delete` |
| 忽略 `resize` 的失败返回值 | 失败时原分配仍有效，继续使用新指针会出错 | 检查返回值，失败时保留原指针 |
| 拷贝 `layered_allocator` | 禁止拷贝 | 使用移动语义或引用传递 |
