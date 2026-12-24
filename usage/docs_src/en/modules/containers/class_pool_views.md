---
id: class_pool_views
title: "container_views — Container views"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 4
icon:
header: "part/container_views.hpp part/class_pool.hpp"
---
Generic view interfaces, in the global namespace. Constrained by the `viewable_container` concept, `dense<T>` and `class_pool<T>` share the same set of view functions; `class_pool<T>` has additional dedicated views.

- **Does not modify the original container**: relies only on the container's public API
- **Does not copy data**: views hold only pointers and lengths
- **All `noexcept`**: consistent with the original container constraints

## Generic view interfaces

The `viewable_container` concept requires the container to provide `data()` / `size()` / `begin()` / `end()` / `operator[]` / `span()` / `rbegin()` / `rend()`; both `dense<T>` and `class_pool<T>` satisfy this concept.

| Category | Interface | Description |
|------|------|------|
| **Traversal** | `for_each(c, f)` | Traverse all active elements, calling `f(v)` |
|  | `reverse_for_each(c, f)` | Reverse traversal, calling `f(v)` |
|  | `for_each_enumerated(c, f)` | Traversal with indices, calling `f(index, v)` |
| **Subrange** | `subspan(c, off, cnt)` / `subspan(c, off)` | Returns `std::span<T>`, automatically truncated to `size()` (naming consistent with `dense::subspan` / `std::span::subspan`) |
|  | `first(c, n)` / `last(c, n)` | Span of the first/last `n` elements |
| **Strided** | `strided_span_view(c, start, step, cnt)` | Returns `container_strided_span<C>` (shared by both containers), converging to the container's actual range (out-of-range `start` / `step=0` yields an empty view) |
|  | `strided_for_each(c, start, step, f)` | Runtime-stride traversal |
|  | `strided_for_each<Step>(c, f)` | Compile-time-stride traversal; `Step=1` degenerates to `for_each` |
| **Transform** | `transform_for_each(c, tr, con)` | Calls `con(tr(v))` for each `v` |
|  | `transform_to(c, dst, n, tr)` | Writes `tr(v)` into `dst`; requires `n <= c.size()`, and `dst` must be unconstructed memory |
| **Find/filter** | `find(c, v)` / `find_if(c, pred)` / `find_if_not(c, pred)` | Linear search, returns pointer to first match, `nullptr` if not found |
|  | `count_if(c, pred)` | Conditional count |
|  | `filter_for_each(c, pred, f)` | Calls `f(v)` only for elements satisfying `pred(v)` |
| **Reduction** | `reduce(c, f, init)` | Sequential reduction: `acc = f(acc, v)` |
|  | `min_element(c)` / `max_element(c)` / `minmax_element(c)` | Returns extreme-value pointers |
|  | `sum(c)` | Arithmetic sum (requires `is_arithmetic_v<T>`) |
|  | `dot_product(c, other, n)` | Dot product (requires `is_arithmetic_v<T>`) |
| **Windows/chunks** | `for_each_window<N>(c, f)` | Sliding-window traversal, calling `f(std::span<T, N>)` for each `[i, i+N)` |
|  | `for_each_chunk<N>(c, f)` | Non-overlapping chunk traversal |
|  | `window_span<N>(c, off)` | Returns the sliding-window span (`std::span<T>`, truncated when fewer than `N`) |
| **Two containers** | `for_each_zip(a, b, f)` | Synchronized traversal of two containers, calling `f(x, y)` |
|  | `for_each_zip(a, ptr, n, f)` | Container + raw pointer synchronization |
|  | `zip_with_to(a, b, dst, n, f)` | Writes `f(x, y)` into `dst` (`dst` must be unconstructed memory) |
|  | `equal(a, b)` / `equal(a, ptr, n)` / `equal(a, span)` | Equality comparison |
| **Alignment** | `simd_for_each(c, f)` | Traversal (requires `is_trivially_copyable_v<T>` and `sizeof(T) ≤ 32`) |
|  | `unaligned_tail_offset(c)` | Tail offset after 32-byte-aligned processing |
| **Copy/move** | `copy_to(c, dst, n)` / `copy_to(c, span)` | Bulk copy (`dst` must be unconstructed memory) |
|  | `move_to(c, dst, n)` / `move_to(c, span)` | Bulk move (`dst` must be unconstructed memory) |
|  | `reverse_copy_to(c, dst, n)` / `reverse_copy_to(c, span)` | Reverse copy (`dst` must be unconstructed memory) |

## Container trait queries

Global trait queries from `container_views.hpp`, shared by `dense<T>` and `class_pool<T>`:

| Interface | Description |
|------|------|
| `container_traits<C>` | Trait template: `always_dense` / `is_dense(c)` / `count(c)` / `is_constructed_at(c, i)` |
| `container_is_dense(c)` | Whether the container is currently dense |
| `container_count(c)` | Number of elements in the container |
| `container_is_constructed_at(c, i)` | Whether slot `i` is constructed |

## class_pool-specific views

View interfaces specific to `class_pool<T>`.

| Interface | Description |
|------|------|
| `filter_indices_to(pool, dst, pred)` | Appends indices satisfying `pred(v)` to `class_pool<size_t>& dst` |

## Usage example

```cpp
// view interfaces live in the global namespace, no using namespace needed

class_pool<POD32> pool;
for (size_t i = 0; i < 1000; ++i) pool.emplace_back_unchecked({static_cast<float>(i)});

// subrange traversal
auto sp = subspan(pool, 100, 50);
for (auto& v : sp) { /* ... */ }

// compile-time-stride traversal (stride 4)
strided_for_each<4>(pool, [](POD32& v) { /* ... */ });

// find and count
POD32 target{42.0f};
POD32* p = find(pool, target);
size_t n = count_if(pool, [](const POD32& v) { return v.a[0] > 0; });

// reduction
POD32 sum = reduce(pool, [](POD32 acc, const POD32& v) -> POD32 { /* ... */ }, POD32{});

// compact a sparse pool into a dense array
pool.sparse_erase_at(5);
POD32* compact = /* ... allocate memory ... */;
copy_to(pool, compact, pool.size());
// compact[0..pool.count()) holds the contiguous active elements

// dense works the same way
dense<float> d(1000, 0.0f);
for (size_t i = 0; i < 1000; ++i) d[i] = static_cast<float>(i);
d.for_each([](float& v) { v *= 2.0f; });
strided_for_each<4>(d, [](float& v) { /* ... */ });
```

## Sparse-mode behavior

View behavior for `class_pool<T>` in sparse mode (`is_dense() == false`):
- **Subrange slicing** (`subspan` / `first` / `last` / `window_span`): slices directly, **does not skip holes**; the caller must check `is_constructed_at(i)` itself
- **Window/chunk traversal** (`for_each_window` / `for_each_chunk`): skips a window or chunk when it contains a hole
- **Strided traversal**: automatically skips over holes
- **Filter/find/reduce/zip/`simd_for_each`**: **automatically skips holes** (traverses active elements only)
- **`copy_to`**: compacts into `dst` in active order (`dst` must be unconstructed memory)

## Restrictions

| Wrong usage | Problem | Correct usage |
|---------|------|---------|
| Traversing directly after `subspan` in sparse mode | Includes inactive slots | Use `for_each` / `filter_for_each` to go through iterators |
| Using `simd_for_each` in sparse mode | Degenerates to `for_each` | Only applies to dense mode |
| Modifying the container while a view is held | Iterators/pointers become invalid | View lifetime = container stability period |
| Expecting `last<N>` to return an empty span when out of range | Returns a dynamic `std::span<T>`, truncated to the actual length when fewer than `N` | Check `span.size()` before use |
