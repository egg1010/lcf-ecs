---
id: radix_sort
title: "radix_sort — Radix sort"
band: modules
group: algorithms
group_title: "算法"
group_title_en: "Algorithms"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 1
icon:
header: "part/radix_sort_helper.hpp"
---
Global namespace. All functions are `noexcept`.

## Interface

| Interface | Signature | Description |
|------|------|------|
| `is_radix_sortable_v<T>` | concept | `is_integral_v<T> || is_floating_point_v<T>`, whether T is radix sortable |
| `radix_key(T val)` | `auto` | Converts T into an order-preserving unsigned value (negatives flipped) |
| `radix_sort_entries` | `void radix_sort_entries<KeyType>(void* entries, size_t n)` | Sorts a `{KeyType key; size_t index;}` array ascending by key |
| `radix_sort_indices` | `void radix_sort_indices<KeyType>(size_t* indices, const KeyType* keys, size_t n, size_t* temp_buf)` | Index radix sort, ascending by keys[indices[i]] |

## radix configuration

| Type | Passes | Bits per pass | Total buckets |
|------|------|----------|--------|
| uint32_t / float | 3 | 11-11-10 | 2048+2048+1024 |
| uint64_t / double | 6 | 11-11-11-11-11-9 | 5×2048+512 |

## Usage

```cpp

// entries sort: struct { int key; size_t index; }
struct entry { int key; size_t index; };
entry entries[5] = {{5,0},{3,1},{1,2},{4,3},{2,4}};
radix_sort_entries<int>(entries, 5);
// entries ascending by key

// Index sort
size_t indices[] = {0, 1, 2, 3, 4};
float values[] = {5.0f, 3.0f, 1.0f, 4.0f, 2.0f};
size_t temp[5];
radix_sort_indices<float>(indices, values, 5, temp);
// indices: {2, 4, 1, 3, 0}
```

## Restrictions

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Calling `radix_sort_*` on non-arithmetic/floating point types | Compile error (concept constraint) | Use only with `int`/`uint`/`float`/`double` |
| Passing an empty `temp_buf` to `radix_sort_indices` | Writes to invalid memory | Allocate a temp buffer of `n * sizeof(size_t)` bytes |
| entries of `radix_sort_entries` do not have the `{KeyType key; size_t index;}` layout | Incorrect memory interpretation | Ensure the first struct field is KeyType and the second is size_t |
| Calling when n = 0 | Returns safely (short-circuits when n ≤ 1) | No problem, but pointless |
