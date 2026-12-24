---
id: arena_allocator
title: "arena_allocator — 线性分配器"
band: modules
group: allocators
group_title: "内存分配器"
group_title_en: "Memory Allocators"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 4
icon: B
header: "part/memory/arena_allocator.hpp"
---
命名空间 `memory`。所有接口 `noexcept`。

线性分配器，没有单个删除接口，只能通过 `restore` / `reset` 整体回收。支持自有内存与借用外部 buffer 两种模式。

> 线程契约：单线程使用；多线程请各自持有独立实例，不跨线程共享或释放。
>
> 对齐契约：`acquire` 返回的地址至少按 16 字节对齐（`memory::base_alignment`）。

## 接口

| 接口 | 说明 |
|------|------|
| `arena_allocator()` | 默认构造，空状态，不能分配 |
| `explicit arena_allocator(size_t capacity)` | 自有模式：分配 capacity 字节 |
| `arena_allocator(void* buffer, size_t size)` | 借用模式：使用外部 buffer，不持有所有权 |
| `arena_allocator(arena_allocator&&)` | 移动构造 |
| `operator=(arena_allocator&&)` | 移动赋值 |
| `swap(arena_allocator& other)` | 交换两个分配器的状态 |
| `acquire(size_t bytes)` | 分配至少 bytes 字节；空间不足或参数非法返回 nullptr |
| `acquire_zeroed(size_t bytes)` | 分配并将前 bytes 字节清零 |
| `acquire_aligned(size_t bytes, size_t alignment)` | 按 alignment 对齐分配；alignment 必须为 2 的幂，小于 16 时按 16 处理 |
| `create<T>(Args&&... args)` | 分配并构造 T，自动满足 alignof(T)；失败返回 nullptr |
| `create_array<T>(size_t count, Args&&... args)` | 使用同一组参数构造 count 个 T；失败返回 nullptr |
| `dispose<T>(T* ptr)` | 仅调用析构函数，不回收内存 |
| `dispose_array<T>(T* ptr, size_t count)` | 仅逆序调用 count 个元素的析构函数 |
| `owns(const void* ptr)` | 仅存活分配的起始地址返回 true |
| `stats()` | 返回 `memory_stats`；删除计数恒为 0 |
| `empty()` | 是否没有存活分配 |
| `reset_stats()` | 清零分配计数，峰值重置为当前存活字节 |
| `save_point()` | 保存当前分配点，返回可用于 `restore` 的值 |
| `restore(size_t point)` | 恢复到指定分配点；point 大于已使用字节或截断存活分配时无操作 |
| `reset()` | 整体回收，不调用析构，不归还底层内存 |
| `used()` | 已使用的字节数 |
| `capacity()` | 总容量字节数 |
| `remaining()` | 剩余可用字节数 |

> 注：禁止拷贝；没有单个删除接口；借用模式的 buffer 由调用方管理生命周期。

## 使用

```cpp
using namespace memory;

// 自有模式
arena_allocator ar(4096);
void* p = ar.acquire(128);
void* q = ar.acquire_aligned(64, 64);
void* z = ar.acquire_zeroed(32);
ar.reset();

// 借用模式
alignas(64) unsigned char buffer[2048];
arena_allocator borrowed(buffer, sizeof(buffer));
void* b = borrowed.acquire(100);

// 保存与恢复分配点
arena_allocator arena(8192);
const size_t mark = arena.save_point();
void* tmp = arena.acquire(256);
arena.restore(mark);

// 作用域守卫: 离开作用域自动恢复分配点
{
    arena_scope scope(arena);
    void* scoped = arena.acquire(128);
    (void)scoped;
}

// 对象与数组
struct Foo { int x; Foo(int v) : x(v) {} };
Foo* foo = arena.create<Foo>(7);
if (foo)
{
    arena.dispose(foo);
}

Foo* arr = arena.create_array<Foo>(3, 1);
if (arr)
{
    arena.dispose_array(arr, 3);
}

// 统计
memory_stats st = arena.stats();
size_t used = arena.used();
size_t remaining = arena.remaining();

// 双帧交替
double_buffered_arena dba(65536);
void* frame_data = dba.current().acquire(64);
dba.flip();
// frame_data 属于 dba.previous(), 本帧仍可读取
```

## arena_scope — 作用域守卫

| 接口 | 说明 |
|------|------|
| `explicit arena_scope(arena_allocator& a)` | 构造时保存分配点 |
| `~arena_scope()` | 析构时恢复保存的分配点 |

> 注：禁止拷贝。

## double_buffered_arena — 双帧交替

| 接口 | 说明 |
|------|------|
| `explicit double_buffered_arena(size_t capacity_per_frame)` | 构造，每帧容量为 capacity_per_frame |
| `flip()` | 切换当前帧，并重置新的当前帧 |
| `current()` | 当前帧（写入侧） |
| `previous()` | 上一帧（读取侧） |

> 注：两帧容量相同；`flip()` 后上一帧数据仍可读取。

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 对单个指针调用释放接口 | 线性分配器不提供单个删除 | 用 `restore` / `reset` 整体回收 |
| `reset` 或 `restore` 后继续使用旧指针 | 内存已被回收，指针悬空 | 回收后重新分配 |
| 把任意数值传给 `restore` | 会截断存活分配的值被忽略，容易误判回收结果 | 保存并使用 `save_point()` 的结果 |
| 借用模式析构后期望释放 buffer | 借用模式不持有所有权 | 由 buffer 所有者管理生命周期 |
| 期望 `stats()` 的删除计数增长 | 线性分配器没有单个删除 | 使用 `live_bytes` / `reusable_bytes` 观察状态 |
