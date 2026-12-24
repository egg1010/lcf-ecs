---
id: stl_allocator
title: "stl_allocator — STL adapter"
band: modules
group: allocators
group_title: "内存分配器"
group_title_en: "Memory Allocators"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 5
icon:
header: "part/memory/stl_allocator.hpp"
---
Namespace `memory`.

Adapts the project's memory pool as a C++ STL Allocator, usable with standard containers such as `std::vector` / `std::list`.

> Threading contract: single-threaded use, do not share containers across threads.

## Interfaces

| Interface | Description |
|------|------|
| `stl_allocator()` | Default constructor, not bound to a pool; allocation triggers `handle_oom` |
| `explicit stl_allocator(Pool& pool)` | Binds to the specified memory pool |
| `stl_allocator(const stl_allocator<U, Pool>& other)` | Converting constructor (across types U → T) |
| `allocate(size_t n)` | Allocates memory for n objects of T and satisfies alignof(T); returns nullptr when n is 0, other failures call `handle_oom` |
| `deallocate(T* p, size_t n)` | Soft-deletes the memory of n objects of T (n does not participate in reclaiming) |
| `pool()` | Gets the bound memory pool pointer |
| `rebind<U>::other` | Rebinds the allocator type for type U |
| `address(T& x)` / `address(const T& x)` | Gets the object address |
| `max_size()` | Maximum number of allocatable elements |
| `construct<U>(U* p, Args&&... args)` | Constructs a U object at p |
| `destroy<U>(U* p)` | Destructs the object pointed to by p |
| `operator==` / `operator!=` | Compares whether two allocators are equivalent |

> Note: `stl_allocator` instances on the same memory pool are mutually equivalent; instances on different memory pools are not equivalent. The container's lifetime must not exceed the bound memory pool.

## Usage

```cpp
using namespace memory;

layered_allocator pool;

// For std::vector
using vec_alloc = stl_allocator<int, layered_allocator>;
std::vector<int, vec_alloc> v{vec_alloc(pool)};
v.push_back(1);
v.push_back(2);
v.push_back(3);

// For std::list
using list_alloc = stl_allocator<int, layered_allocator>;
std::list<int, list_alloc> l{list_alloc(pool)};
l.push_back(10);
```

## Restrictions

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Allocating with a default-constructed `stl_allocator` | Not bound to a pool, triggers `handle_oom` | Bind the pool with `stl_allocator(pool)` |
| The container outlives the bound memory pool | After the pool is destructed the container still holds its memory | Destroy the container first, then the pool |
| Manually calling `deallocate` to free memory not allocated by that container | Lifetime management error | Let the container manage allocation and release |
