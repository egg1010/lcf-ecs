---
id: slab_allocator
title: "slab_allocator — Fixed-block allocator"
band: modules
group: allocators
group_title: "内存分配器"
group_title_en: "Memory Allocators"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 2
icon:
header: "part/memory/slab_allocator.hpp"
---
Namespace `memory`. All interfaces are `noexcept`.

All allocations use the same fixed block size. Soft delete and hard delete are equivalent; blocks always stay inside the allocator for reuse.

> Threading contract: single-threaded use; for multiple threads, each thread should hold its own instance and not share or free across threads.
>
> Alignment contract: block start addresses are aligned to the alignment parameter, which is not smaller than 16 bytes.

## Interfaces

| Interface | Description |
|------|------|
| `explicit slab_allocator(size_t block_size, size_t alignment = 16, size_t blocks_per_chunk = 256)` | Construct; block_size is aligned up to alignment; alignment below 16 or not a power of 2 is treated as 16 |
| `slab_allocator(slab_allocator&&)` | Move constructor |
| `operator=(slab_allocator&&)` | Move assignment |
| `swap(slab_allocator& other)` | Swap the state of two allocators |
| `acquire()` | Allocate one block; returns nullptr on failure |
| `acquire_sized<Size>()` | Compile-time size allocation; returns nullptr when Size is larger than the block size |
| `acquire_zeroed()` | Allocate one block and zero it |
| `create<T>(Args&&... args)` | Allocate and construct T; returns nullptr when sizeof(T) or alignof(T) exceeds the block capability |
| `soft_delete(void* ptr)` | Soft delete: reclaim the block for reuse; invalid or duplicate pointers are safely ignored |
| `hard_delete(void* ptr)` | Hard delete: equivalent to `soft_delete` |
| `soft_delete_sized<Size>(void* ptr)` | Soft delete with a compile-time size hint; ignored when Size is larger than the block size |
| `hard_delete_sized<Size>(void* ptr)` | Hard delete with a compile-time size hint; ignored when Size is larger than the block size |
| `dispose<T>(T* ptr)` | Only call the destructor, do not reclaim memory |
| `owns(const void* ptr)` | Returns true only for the start address of a live block |
| `size_of(const void* ptr)` | Returns the block size; returns 0 for a non-live address |
| `stats()` | Returns `memory_stats` |
| `empty()` | Whether all blocks are free |
| `reset_stats()` | Clears the allocation and deletion counters, resets the peak to the current live bytes |
| `reset()` | All blocks return to the free state, underlying memory is not returned |
| `release_all()` | Releases all underlying memory; counters and peak are preserved |
| `block_size()` | Actual block size (after alignment) |
| `total_blocks()` | Current total number of blocks |
| `free_blocks()` | Current number of free blocks |

> Note: copying is prohibited; variable-length allocation is not supported; when block_size is 0 the allocator is unusable and allocation returns nullptr; destruction is equivalent to `release_all()`.

## Usage

```cpp
using namespace memory;

slab_allocator slab(64);

void* p = slab.acquire();
void* q = slab.acquire_zeroed();
slab.soft_delete(p);
slab.hard_delete(q);  // equivalent to soft_delete

void* s = slab.acquire_sized<48>();  // 48 <= block_size
slab.soft_delete_sized<48>(s);

struct Foo { int x; Foo(int v) : x(v) {} };
Foo* foo = slab.create<Foo>(42);
if (foo)
{
    slab.dispose(foo);
    slab.soft_delete(foo);
}

// Statistics and pool info
memory_stats st = slab.stats();
size_t total = slab.total_blocks();
size_t free_count = slab.free_blocks();
size_t block = slab.block_size();

// Release everything
slab.reset();        // keeps the underlying memory
slab.release_all();  // returns the underlying memory
```

## Restrictions

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Requesting an object larger than the block size with `acquire_sized<Size>` | Returns nullptr, nothing is allocated | Use a large enough block_size or switch to a variable-length pool |
| Constructing a type that exceeds the block capability with `create<T>` | Returns nullptr when sizeof/alignof exceed the limit | Check the return value or increase block_size |
| Mixing objects of different sizes in the same allocator | The block size is fixed and does not represent the request size | Use a separate `slab_allocator` for each block size |
| Deleting a pointer not from this allocator with this allocator | It is safely ignored, but the intent to free is wrong | Verify with `owns(p)` first |
| Deleting the same pointer twice | Duplicate deletion is safely ignored, but it usually indicates a lifetime management error | Null out the pointer after deletion |
| Expecting soft delete to return memory to the system | Both soft delete and hard delete only put the block back into the free state | Use `release_all` when the memory must be returned |
| Copying `slab_allocator` | Copying is prohibited | Use move semantics or pass by reference |
