---
id: arena_allocator
title: "arena_allocator — Linear allocator"
band: modules
group: allocators
group_title: "内存分配器"
group_title_en: "Memory Allocators"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 4
icon:
header: "part/memory/arena_allocator.hpp"
---
Namespace `memory`. All interfaces are `noexcept`.

Linear allocator with no single-deletion interface; memory can only be reclaimed as a whole through `restore` / `reset`. Supports both owned memory and borrowing an external buffer.

> Threading contract: single-threaded use; for multiple threads, each thread should hold its own instance and not share or free across threads.
>
> Alignment contract: addresses returned by `acquire` are aligned to at least 16 bytes (`memory::base_alignment`).

## Interfaces

| Interface | Description |
|------|------|
| `arena_allocator()` | Default constructor, empty state, cannot allocate |
| `explicit arena_allocator(size_t capacity)` | Owned mode: allocate capacity bytes |
| `arena_allocator(void* buffer, size_t size)` | Borrowed mode: uses an external buffer, does not take ownership |
| `arena_allocator(arena_allocator&&)` | Move constructor |
| `operator=(arena_allocator&&)` | Move assignment |
| `swap(arena_allocator& other)` | Swap the state of two allocators |
| `acquire(size_t bytes)` | Allocate at least bytes bytes; returns nullptr when space is insufficient or arguments are invalid |
| `acquire_zeroed(size_t bytes)` | Allocate and zero the first bytes bytes |
| `acquire_aligned(size_t bytes, size_t alignment)` | Allocate with alignment; alignment must be a power of 2, values below 16 are treated as 16 |
| `create<T>(Args&&... args)` | Allocate and construct T, automatically satisfying alignof(T); returns nullptr on failure |
| `create_array<T>(size_t count, Args&&... args)` | Construct count objects of T with the same argument list; returns nullptr on failure |
| `dispose<T>(T* ptr)` | Only call the destructor, do not reclaim memory |
| `dispose_array<T>(T* ptr, size_t count)` | Only call the destructors of count elements in reverse order |
| `owns(const void* ptr)` | Returns true only for the start address of a live allocation |
| `stats()` | Returns `memory_stats`; the deletion counters are always 0 |
| `empty()` | Whether there is no live allocation |
| `reset_stats()` | Clears the allocation counters, resets the peak to the current live bytes |
| `save_point()` | Saves the current allocation point, returns a value usable by `restore` |
| `restore(size_t point)` | Restores to the specified allocation point; no-op when point exceeds the used bytes or would truncate a live allocation |
| `reset()` | Reclaim everything, does not call destructors, does not return underlying memory |
| `used()` | Number of used bytes |
| `capacity()` | Total capacity in bytes |
| `remaining()` | Number of remaining usable bytes |

> Note: copying is prohibited; there is no single-deletion interface; in borrowed mode the buffer's lifetime is managed by the caller.

## Usage

```cpp
using namespace memory;

// Owned mode
arena_allocator ar(4096);
void* p = ar.acquire(128);
void* q = ar.acquire_aligned(64, 64);
void* z = ar.acquire_zeroed(32);
ar.reset();

// Borrowed mode
alignas(64) unsigned char buffer[2048];
arena_allocator borrowed(buffer, sizeof(buffer));
void* b = borrowed.acquire(100);

// Save and restore the allocation point
arena_allocator arena(8192);
const size_t mark = arena.save_point();
void* tmp = arena.acquire(256);
arena.restore(mark);

// Scope guard: restores the allocation point on scope exit
{
    arena_scope scope(arena);
    void* scoped = arena.acquire(128);
    (void)scoped;
}

// Objects and arrays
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

// Statistics
memory_stats st = arena.stats();
size_t used = arena.used();
size_t remaining = arena.remaining();

// Double buffering
double_buffered_arena dba(65536);
void* frame_data = dba.current().acquire(64);
dba.flip();
// frame_data belongs to dba.previous(), still readable this frame
```

## arena_scope — Scope guard

| Interface | Description |
|------|------|
| `explicit arena_scope(arena_allocator& a)` | Saves the allocation point on construction |
| `~arena_scope()` | Restores the saved allocation point on destruction |

> Note: copying is prohibited.

## double_buffered_arena — Double buffering

| Interface | Description |
|------|------|
| `explicit double_buffered_arena(size_t capacity_per_frame)` | Construct, each frame has capacity_per_frame capacity |
| `flip()` | Switch the current frame and reset the new current frame |
| `current()` | Current frame (write side) |
| `previous()` | Previous frame (read side) |

> Note: both frames have the same capacity; after `flip()` the previous frame's data is still readable.

## Restrictions

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Calling a release interface on a single pointer | The linear allocator provides no single deletion | Reclaim as a whole with `restore` / `reset` |
| Continuing to use an old pointer after `reset` or `restore` | The memory has been reclaimed, the pointer is dangling | Allocate again after reclaiming |
| Passing an arbitrary value to `restore` | Values that would truncate a live allocation are ignored, making the reclaim result easy to misjudge | Save and use the result of `save_point()` |
| Expecting the buffer to be freed after destruction in borrowed mode | Borrowed mode does not take ownership | Let the buffer's owner manage the lifetime |
| Expecting the deletion counters of `stats()` to grow | The linear allocator has no single deletion | Observe the state via `live_bytes` / `reusable_bytes` |
