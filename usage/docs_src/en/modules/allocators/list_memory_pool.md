---
id: list_memory_pool
title: "list_memory_pool — Variable-size Block Allocator"
band: modules
group: allocators
group_title: "内存分配器"
group_title_en: "Memory Allocators"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 1
icon:
header: "part/memory/list_memory_pool.hpp"
---
Header: `part/memory/list_memory_pool.hpp`. Namespace: `memory`.

`memory::list_memory_pool` (alias `memory::variable_block_allocator`) allocates and frees blocks of any byte size. It supports arbitrary sizes and alignments, size queries, in-place or relocating resize, capacity reservation/release, and optional runtime diagnostics. Regular allocations are aligned to at least 16 bytes (`memory::base_alignment`).

## Basic usage

```cpp
#include "part/memory/list_memory_pool.hpp"
#include <cstring>

memory::list_memory_pool pool;

void* p = pool.acquire(1000);                 // at least 1000 bytes
std::size_t bytes = pool.usable_size(p);      // actual usable bytes

p = pool.resize(p, 1000, 4096);               // grow to 4096 bytes preserving content
if (p) {
    pool.soft_delete(p);                     // return block to pool
}
pool.release_all();                          // release all retained memory
```

## Lifetime and capacity

| API | Description |
|------|-------------|
| `list_memory_pool()` | Default constructor; starts empty and grows on demand |
| `list_memory_pool(list_memory_pool&&)` / `operator=(list_memory_pool&&)` | Move construction / assignment (copying is disabled) |
| `swap(list_memory_pool& other)` / `a.swap(b)` | Swap all state between two allocators |
| `increase_capacity(std::size_t bytes)` | Pre-reserve memory so total retained bytes reach at least `bytes` |
| `reduce_capacity(std::size_t target)` | Attempt to reduce retained memory down to `target` (segments with live blocks are kept) |
| `reset()` | Mark every block free and reset counters (caller must stop using old pointers) |
| `release_all()` | Free all retained memory and reset all statistics |

## Allocation APIs

| API | Description |
|------|-------------|
| `acquire(std::size_t bytes)` | Allocate at least `bytes`; returns `nullptr` on failure (also when `bytes == 0`) |
| `acquire(std::size_t bytes, operating_message& error, ...)` | Same; on failure writes `om_err_out_of_memory` into `error` |
| `acquire_sized<Size>()` / `acquire_sized<Size>(operating_message&)` | Compile-time size allocation (`Size > 0`) |
| `acquire_zeroed(std::size_t bytes)` | Allocate and zero the first `bytes` bytes |
| `acquire_aligned(std::size_t bytes, std::size_t alignment)` / `acquire(bytes, alignment)` | Allocate with alignment; `alignment` must be a power of two and `bytes > 0`, otherwise `nullptr` |
| `create<T>(Args&&... args)` | Allocate and placement-construct a `T`; returns `nullptr` on failure |
| `dispose<T>(T* ptr)` | Call `ptr->~T()` without freeing memory (`nullptr` allowed) |

> For an object created with `create<T>`, call `pool.dispose(p)` and then `pool.soft_delete(p)` when done. Calling only `dispose` leaves the memory allocated.

```cpp
struct item { int id; float value; };
item* obj = pool.create<item>(7, 2.5f);
if (obj) {
    pool.dispose(obj);
    pool.soft_delete(obj);
}
```

## Deallocation APIs

| API | Description |
|------|-------------|
| `soft_delete(void* ptr)` / `hard_delete(void* ptr)` | Release pointer; returns `true` on success, `false` for `nullptr` or non-owned live block |
| `soft_delete(void* ptr, operating_message& error)` / `hard_delete(...)` | On failure writes `om_err_null_pointer` (for `nullptr`) or `om_err_not_found` (invalid pointer) |
| `soft_delete_sized<Size>(void* ptr)` / `hard_delete_sized<Size>(void* ptr)` | Size-templated release |

## Resizing

| API | Description |
|------|-------------|
| `resize_inplace(void* ptr, std::size_t old_bytes, std::size_t new_bytes)` | Resize without moving: returns `true` when `new_bytes` fits in the current usable size; `false` otherwise |
| `resize(void* ptr, std::size_t old_bytes, std::size_t new_bytes)` | Resize block: reuses in place when possible, otherwise allocates, copies old content, and frees the old block; `new_bytes == 0` frees and returns `nullptr`; on failure returns `nullptr` and keeps the old block |

> Always store the pointer returned by `resize`; custom alignment is preserved for over-aligned blocks.

## Queries and statistics

| API | Description |
|------|-------------|
| `owns(const void* ptr)` | Whether `ptr` is the start of a currently live allocation owned by this pool |
| `contains(const void* ptr)` | Whether the address lies inside any segment retained by this pool (even if freed) |
| `size_of(const void* ptr)` | Requested byte count of a live allocation (`0` otherwise) |
| `usable_size(const void* ptr)` | Safe usable byte capacity of a live allocation (`0` otherwise) |
| `empty()` | Whether there are zero live allocations |
| `reusable_bytes()` | Total currently free reusable bytes |
| `stats()` | Returns a `memory::memory_stats` snapshot (fields below) |
| `reset_stats()` | Resets acquire/release counters, peak and diagnostic counters (keeps `live_bytes`) |
| `iterate_free(Fn&& fn)` | Iterates free blocks, calling `void(void* ptr, std::size_t usable_bytes)` |

`memory_stats` (defined in `part/memory/memory_common.hpp`) fields:

| Field | Meaning |
|------|---------|
| `reserved_bytes` | Total bytes currently retained |
| `live_bytes` | Total usable bytes in live allocations |
| `reusable_bytes` | Total free reusable bytes |
| `peak_live_bytes` | Historical peak of live bytes |
| `acquire_count` / `release_count` | Cumulative acquire / release counts |
| `soft_delete_count` / `hard_delete_count` | Soft-delete / hard-delete counts |

## Diagnostics APIs

These helpers detect buffer overruns, invalid frees, and leaks in tests or debugging sessions. They are off by default:

| API | Description |
|------|-------------|
| `set_debug_enabled(bool enabled)` / `debug_enabled()` | Toggle diagnostics (writes/checks block canaries and quarantines released blocks) |
| `debug_bad_canary_count()` | Number of detected canary corruptions |
| `debug_invalid_free_count()` | Number of detected invalid frees (double free, foreign pointer, `nullptr`, etc.) |
| `debug_quarantine_size()` | Current number of blocks held in quarantine |
| `debug_flush_quarantine()` | Flush quarantined blocks back to the reusable pool |
| `acquire_tagged(std::size_t bytes, const char* tag)` | Allocate with a tag label (non-owning string pointer; keep the string alive) |
| `debug_tag_of(const void* ptr)` | Returns the tag attached to `ptr` (`nullptr` if none) |
| `debug_leak_tag_count(const char* tag)` | Count of unreleased blocks with that tag |
| `debug_leak_count()` | Total number of currently unreleased blocks |
| `debug_validate()` | Checks allocator internal consistency; returns `true` when healthy, `false` when corrupted |

```cpp
pool.set_debug_enabled(true);
void* p = pool.acquire_tagged(128, "player_component");
// ... use p ...
pool.soft_delete(p);
bool clean = pool.debug_validate(); // true
```

## Common choices

| Goal | Suggested call |
|------|----------------|
| Construct/destruct objects cleanly | Pair `create<T>` with `dispose<T>` + `soft_delete`, or use `memory::layered_allocator`'s `create_array` / `dispose_array` |
| Over-aligned SIMD buffers | `acquire_aligned(bytes, 64)` |
| Report allocation failure via status object | Use the `operating_message&` overload and check the returned pointer |
| High-frequency small fixed-size blocks (≤128 bytes) | Prefer `slab_allocator` or `layered_allocator`; this pool targets arbitrary-size blocks |
