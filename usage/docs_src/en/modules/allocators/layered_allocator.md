---
id: layered_allocator
title: "layered_allocator — Layered allocator"
band: modules
group: allocators
group_title: "内存分配器"
group_title_en: "Memory Allocators"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 3
icon:
header: "part/memory/layered_allocator.hpp"
---
Namespace `memory`. All interfaces are `noexcept`.

A layered allocator that automatically selects the fixed-block or variable-length block path according to the request size, providing a unified allocation, deletion, reallocation, and statistics interface.

> Threading contract: single-threaded use; for multiple threads, each thread should hold its own instance and not share or free across threads.
>
> Alignment contract: allocated addresses are aligned to at least 16 bytes (`memory::base_alignment`).

## Interfaces

| Interface | Description |
|------|------|
| `layered_allocator()` | Default constructor |
| `layered_allocator(layered_allocator&&)` | Move constructor |
| `operator=(layered_allocator&&)` | Move assignment |
| `acquire(size_t bytes)` | Allocate at least bytes bytes; returns nullptr on failure |
| `acquire_sized<Size>()` | Compile-time size allocation; Size must be greater than 0 |
| `acquire_zeroed(size_t bytes)` | Allocate and zero the first bytes bytes of the request |
| `acquire_aligned(size_t bytes, size_t alignment)` | Allocate with alignment; alignment must be a power of 2 |
| `create<T>(Args&&... args)` | Allocate and construct T, automatically satisfying alignof(T); returns nullptr on failure |
| `create_array<T>(size_t count, Args&&... args)` | Construct count objects of T with the same argument list; returns nullptr on failure |
| `soft_delete(void* ptr)` | Soft delete: reclaims according to the pointer's origin and keeps the memory for reuse; invalid or duplicate pointers are safely ignored |
| `hard_delete(void* ptr)` | Hard delete: reclaims according to the pointer's origin; invalid or duplicate pointers are safely ignored |
| `soft_delete_sized<Size>(void* ptr)` | Soft delete with a compile-time size hint; ignored when size_of(ptr) < Size |
| `hard_delete_sized<Size>(void* ptr)` | Hard delete with a compile-time size hint; ignored when size_of(ptr) < Size |
| `dispose<T>(T* ptr)` | Only call the destructor, do not reclaim memory |
| `dispose_array<T>(T* ptr, size_t count)` | Only call the destructors of count elements in reverse order |
| `owns(const void* ptr)` | Returns true only for the start address of a live allocation |
| `size_of(const void* ptr)` | Returns the usable capacity of a live allocation; returns 0 for a non-live address |
| `stats()` | Returns `memory_stats` (sum of all paths) |
| `empty()` | Whether there is no live allocation |
| `reset_stats()` | Clears the allocation and deletion counters, resets the peak to the current live bytes |
| `reset()` | Reclaims all live allocations and keeps reusable capacity, the allocator remains usable |
| `release_all()` | Reclaims all allocations and returns all underlying memory; counters and peak are preserved |
| `resize_inplace(void* ptr, size_t old_bytes, size_t new_bytes)` | In-place reallocation; returns true when the current block capacity satisfies the request |
| `resize(void* ptr, size_t old_bytes, size_t new_bytes)` | Reallocation; returns nullptr on failure with the original allocation unchanged |
| `slab_max()` | Maximum request bytes supported by the fixed-block path |
| `big_pool()` | Read-only access to the variable-length block path, returns `const list_memory_pool&` |
| `slab(size_t i)` | Read-only access to the fixed-block path, returns `const slab_allocator&`, i ranges from 0 to 3 |

> Note: copying is prohibited; `create_array` must be paired with `dispose_array` and `soft_delete`/`hard_delete`; destruction is equivalent to `release_all()`.
>
> `resize` convention: when `ptr` is nullptr it behaves like `acquire(new_bytes)`; when `new_bytes` is 0 it soft-deletes and returns nullptr; when in-place is not possible it allocates a new block, copies the data, and soft-deletes the old block. If an over-aligned allocation moves, the original alignment requirement is still preserved.
>
> OOM contract: allocation failures use the unified error code `om_err_out_of_memory`. `acquire`/`acquire_sized` return nullptr on failure and notify the registered OOM hook (notification only; the return value is unchanged); the `acquire`/`acquire_sized` overloads taking `operating_message&` additionally write that error code (error level) on failure. See the oom_handler section for details.

## Usage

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

// Reallocation
void* buf = alloc.acquire(128);
void* bigger = alloc.resize(buf, 128, 4096);
if (bigger)
{
    buf = bigger;
}

// Statistics and read-only path queries
memory_stats st = alloc.stats();
size_t limit = alloc.slab_max();
const list_memory_pool& pool = alloc.big_pool();
const slab_allocator& block_pool = alloc.slab(0);
memory_stats pool_stats = pool.stats();
size_t block_size = block_pool.block_size();

// Release everything
alloc.release_all();
```

## Restrictions

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Deleting a pointer allocated by another allocator with this allocator | It is safely ignored, but the intent to free is wrong | Verify with `owns(ptr)` first |
| Deleting the same pointer twice | Duplicate deletion is safely ignored, but it usually indicates a lifetime management error | Null out the pointer after deletion |
| Only calling `dispose_array` on the elements of `create_array` | The elements are destructed, but the memory is still not reclaimed | Call `soft_delete` or `hard_delete` after `dispose_array` |
| Ignoring the failure return value of `resize` | On failure the original allocation is still valid, using the new pointer would be wrong | Check the return value and keep the original pointer on failure |
| Copying `layered_allocator` | Copying is prohibited | Use move semantics or pass by reference |
