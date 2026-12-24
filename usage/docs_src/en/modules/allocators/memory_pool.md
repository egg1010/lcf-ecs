---
id: memory_pool
title: "memory_pool — General-purpose memory pool"
band: modules
group: allocators
group_title: "内存分配器"
group_title_en: "Memory Allocators"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 0
icon:
header: "part/memory/memory_pool.hpp"
---
Namespace `memory`. All interfaces are `noexcept`.

General-purpose variable-length memory pool providing allocation, soft delete, hard delete, reallocation, capacity management, and statistics.

> Threading contract: single-threaded use; for multiple threads, each thread should hold its own instance and not share or free across threads.
>
> Alignment contract: allocated addresses are aligned to at least 16 bytes (`memory::base_alignment`).

## memory_stats — Statistics

The `stats()` of every allocator on this page shares this structure.

| Field | Description |
|------|------|
| `reserved_bytes` | Bytes currently reserved from the system by the pool |
| `live_bytes` | Usable bytes of currently live allocations |
| `reusable_bytes` | Free bytes that can be reused immediately |
| `peak_live_bytes` | Historical peak of live bytes |
| `acquire_count` | Number of successful allocations |
| `release_count` | Total number of successful deletions (soft delete + hard delete) |
| `soft_delete_count` | Number of soft deletions |
| `hard_delete_count` | Number of hard deletions |

## Interfaces

| Interface | Description |
|------|------|
| `explicit memory_pool(size_t chunk_size = 4096)` | Construct; chunk_size is the size hint for appended chunks |
| `memory_pool(memory_pool&&)` | Move constructor |
| `operator=(memory_pool&&)` | Move assignment |
| `swap(memory_pool& other)` | Swap the state of two pools |
| `acquire(size_t bytes)` | Allocate at least bytes bytes; returns nullptr on failure |
| `acquire_sized<Size>()` | Compile-time size allocation; Size must be greater than 0 |
| `acquire_zeroed(size_t bytes)` | Allocate and zero the first bytes bytes of the request |
| `acquire_aligned(size_t bytes, size_t alignment)` | Allocate with alignment; alignment must be a power of 2, values below 16 are treated as 16 |
| `create<T>(Args&&... args)` | Allocate and construct T, automatically satisfying alignof(T); returns nullptr on failure |
| `soft_delete(void* ptr)` | Soft delete: reclaim the allocation and keep the memory for later reuse; invalid or duplicate pointers are safely ignored |
| `hard_delete(void* ptr)` | Hard delete: reclaim the allocation and return mergeable space; invalid or duplicate pointers are safely ignored |
| `soft_delete_sized<Size>(void* ptr)` | Soft delete with a compile-time size hint; ignored when size_of(ptr) < Size |
| `hard_delete_sized<Size>(void* ptr)` | Hard delete with a compile-time size hint; ignored when size_of(ptr) < Size |
| `dispose<T>(T* ptr)` | Only call the destructor, do not reclaim memory |
| `owns(const void* ptr)` | Returns true only for the start address of a live allocation |
| `size_of(const void* ptr)` | Returns the usable bytes of a live allocation; returns 0 for a non-live address |
| `contains(const void* ptr)` | Checks whether the address falls within the address range managed by this pool |
| `stats()` | Returns `memory_stats` |
| `empty()` | Whether there is no live allocation |
| `free_block_count()` | Current number of free blocks |
| `chunk_size()` | The size hint specified at construction |
| `reset_stats()` | Clears the allocation and deletion counters, resets the peak to the current live bytes |
| `reset()` | Reclaims all live allocations and keeps reusable capacity, the pool remains usable |
| `release_all()` | Reclaims all allocations and returns all underlying memory; counters and peak are preserved |
| `increase_capacity(size_t bytes)` | Grow to at least bytes reserved bytes; no-op when not larger than the current reservation |
| `reduce_capacity(size_t target)` | Shrink to at most target reserved bytes; live blocks are not moved |
| `resize_inplace(void* ptr, size_t old_bytes, size_t new_bytes)` | In-place reallocation; returns true on success, false on failure with the original allocation unchanged |
| `resize(void* ptr, size_t old_bytes, size_t new_bytes)` | Reallocation; returns nullptr on failure with the original allocation unchanged |
| `iterate_free(Fn&& fn)` | Iterate reusable free blocks, callback signature `void(void* ptr, size_t bytes)` |

> Note: copying is prohibited; destruction is equivalent to `release_all()`.
>
> `resize` convention: when `ptr` is nullptr it behaves like `acquire(new_bytes)`; when `new_bytes` is 0 it soft-deletes and returns nullptr; when in-place is not possible it allocates a new block, copies the data, and soft-deletes the old block. If an over-aligned allocation moves, the original alignment requirement is still preserved.

## Usage

```cpp
using namespace memory;

memory_pool pool;

void* p = pool.acquire(64);
pool.soft_delete(p);

void* q = pool.acquire_sized<64>();
pool.hard_delete_sized<64>(q);

void* z = pool.acquire_zeroed(128);  // first 128 bytes are 0
pool.soft_delete(z);

void* a = pool.acquire_aligned(256, 64);
pool.soft_delete(a);

struct Foo { int x; };
Foo* foo = pool.create<Foo>();
if (foo)
{
    pool.dispose(foo);      // destruct only
    pool.soft_delete(foo);  // then reclaim memory
}

// Reallocation
void* buf = pool.acquire(32);
void* bigger = pool.resize(buf, 32, 256);
if (bigger)
{
    buf = bigger;
}

// Statistics
memory_stats s = pool.stats();
size_t live = s.live_bytes;
size_t reusable = s.reusable_bytes;

// Capacity management
pool.increase_capacity(1024 * 1024);
pool.reduce_capacity(64 * 1024);

// Iterate reusable free blocks
pool.iterate_free([](void* ptr, size_t bytes) {
    (void)ptr;
    (void)bytes;
});

// Release everything
pool.release_all();
```

## Restrictions

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Freeing an object constructed by `create` with `delete` | Pool memory cannot be reclaimed with `delete` | `dispose` first, then `soft_delete` or `hard_delete` |
| Forgetting to delete after `acquire` | Memory leak | Pair every allocation with a deletion |
| Copying `memory_pool` | Copying is prohibited | Use move semantics or pass by reference |
| Calling `owns` / `size_of` with a non-start address | Only the start address of a live allocation is recognized | Keep and use the original pointer returned by the allocation |
| Deleting the same pointer twice | Duplicate deletion is safely ignored, but it usually indicates a lifetime management error | Null out the pointer after deletion |
| Allocating or deleting inside an `iterate_free` callback | The pool state must not change during iteration | Only read information inside the callback |
| Treating `contains` as equivalent to `owns` | `contains` is an address range query | Use `owns` to test for a live allocation |
