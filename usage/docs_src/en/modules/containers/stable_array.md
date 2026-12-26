---
id: stable_array
title: "stable_array — Chunked Stable-Address Array"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 1
icon: S
header: "part/stable_array.hpp"
---
Header: `part/stable_array.hpp`. Global namespace.

Template: `template<typename T, size_t chunk_size = 16> class stable_array`.

`stable_array` grows in fixed-size chunks: after `ensure(count)` prepares the first `count` elements, their addresses remain stable even when the array grows further. It is useful for pointer-heavy index tables and handle tables. Every slot is default-constructed when its chunk is allocated, so `T` must be default-constructible.

## Basic usage

```cpp
#include "part/stable_array.hpp"

stable_array<int, 64> arr;
if (!arr.ensure(100)) {
    return 1;
}

int* first_ptr = &arr[0];
arr[50] = 123;

if (!arr.ensure(500)) {
    return 1;
} // earlier pointers remain valid
if (*first_ptr == 123) { /* true */ }

arr.clear();
```

## API reference

| API | Description |
|------|-------------|
| `stable_array()` | Default construct with size 0 |
| `~stable_array()` | Destroy all elements and release all chunks |
| `ensure(size_t count)` | Ensure first `count` elements exist; returns `true` immediately if `count <= size()`; returns `false` on overflow or allocation failure without changing existing elements |
| `size()` | Number of guaranteed elements |
| `operator[](size_t index)` (const / non-const) | Element access; caller must ensure `index < size()` |
| `clear()` | Destroy elements, release chunks, reset size to 0 |

## Notes

| Topic | Note |
|------|------|
| Copy / move | Disabled; pass by reference or pointer |
| Element type | Must be default-constructible (`T{}`) |
| Overflow safety | `ensure` rejects byte-count overflows without allocating |
| Choosing a container | Use `dense` when you need contiguous storage; use `stable_array` when existing pointers must never move |