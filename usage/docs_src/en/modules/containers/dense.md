---
id: dense
title: "dense<T> — Dense container"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 0
icon:
header: "part/dense.hpp"
---
No namespace. All interfaces are `noexcept`. A general-purpose container that replaces `std::vector` in dense scenarios; it is the standalone container form of `class_pool`'s dense mode.

> Note: allocation/growth failure never terminates the program or prints a diagnostic. It reports error code `out_of_memory`, notifies any registered OOM hook (`memory::set_oom_hook`) and global error hook (`::set_om_error_hook`), and updates `last_om_error()`. A failed insert/growth operation takes no effect and previously stored valid data stays usable.

## Construction and assignment

| Interface | Description |
|------|------|
| `dense()` | Default constructor (empty) |
| `explicit dense(size_t capacity)` | Reserve capacity (allocates memory only, `size()` is 0) |
| `dense(size_t count, const T& value)` | `count` copies of `value` |
| `dense(InputIt first, InputIt last)` | Iterator range construction |
| `dense(std::initializer_list<T> init)` | Initializer list construction |
| `dense(const dense& other)` | Copy constructor (deep copy) |
| `dense(dense&& other)` | Move constructor |
| `operator=(const dense&)` | Copy assignment (deep copy) |
| `operator=(dense&&)` | Move assignment |

## Element access

| Interface | Description |
|------|------|
| `operator[](size_t index)` | Subscript access (no bounds checking) |
| `get(index)` | Returns element pointer; returns `nullptr` when `index >= size()`, the caller decides |
| `get(index, error_index)` | Falls back to `error_index` when out of range; falls back to 0 if `error_index` is also out of range |
| `front()` / `back()` | First/last element |
| `data()` | Raw pointer |
| `span()` / `span() const` | `std::span<T>` view |

## Capacity and state

| Interface | Description |
|------|------|
| `size()` | Number of elements |
| `capacity()` | Capacity |
| `empty()` | Whether empty |
| `valid()` | `data() != nullptr` |
| `size_bytes()` / `capacity_bytes()` | Used/capacity bytes |
| `max_size()` | Theoretical maximum element count |

## Modifiers

| Interface | Description |
|------|------|
| `emplace_back(Args&&...)` | Construct in place at the end (grows automatically when capacity is insufficient) |
| `emplace_back_unchecked(Args&&...)` | Construct in place at the end (caller guarantees sufficient capacity) |
| `append_bulk(const T* src, size_t count)` | Bulk copy append |
| `append_bulk_move(T* src, size_t count)` | Bulk move append |
| `append_generated(count, F&& generator)` | Bulk append values produced by a generator |
| `fill_bulk(value, start, count)` | Fill `count` copies of `value` starting at `start` |
| `emplace(pos, args...)` | Insert at an arbitrary position |
| `erase(first, last)` | Range erase (shifts subsequent elements) |
| `pop_back()` | Erase at the end |
| `erase_unordered(index)` | Unordered erase: moves the last element to this position and pops it; returns the moved last index |
| `clear()` | Clear (`size=0`, capacity retained) |
| `swap(dense&)` / free function `swap(a, b)` | Swap |

## Capacity control

| Interface | Description |
|------|------|
| `increase_capacity(new_capacity)` | Grow to `new_capacity` (grow only, never shrink, `size` unchanged) |
| `resize_fill(new_capacity, value)` | Grow `size` to `new_capacity` and fill new positions with `value` (returns directly when `new_capacity <= size`, destroying no objects) |
| `reduce_capacity(new_capacity)` | Shrink to `new_capacity` (shrink only, never grow; excess is truncated) |
| `reduce_capacity(new_capacity, dense<T>& dst)` | Shrink and migrate truncated elements to `dst` |

## Iterators

| Interface | Description |
|------|------|
| `begin()` / `end()` | Forward iterators (raw pointers) |
| `cbegin()` / `cend()` | const forward iterators |
| `for_each(F&& f)` / `for_each(F&& f) const` | Traverse all elements, calling `f(v)` |

## Reverse iteration

| Interface | Description |
|------|------|
| `rbegin()` / `rend()` | Reverse iterators |
| `rbegin() const` / `rend() const` | const reverse iterators |
| `crbegin()` / `crend()` | const reverse iterators (const overloads only) |
| `reverse_for_each(F&& f)` / `reverse_for_each(F&& f) const` | Reverse traversal, calling `f(v)` |

## Subrange views

Return `std::span` views without copying data.

| Interface | Description |
|------|------|
| `subspan(offset, count)` | Returns a span of `[offset, offset+count)`, automatically truncated to `size()` |
| `subspan(offset)` | Returns a span of `[offset, size())` |
| `first(n)` | First `n` elements |
| `last(n)` | Last `n` elements |

All interfaces provide const overloads. Template method calls require the `template` keyword: `d.window_span<8>(0)`.

## Strided views

Views that traverse with a fixed stride.

| Interface | Description |
|------|------|
| `strided_span_view(start, step, count)` | Returns `container_strided_span<dense<T>>` holding `{container pointer, start, step, count}` |
| `strided_for_each(start, step, F&& f)` | Runtime-stride traversal, calling `f(v)` |
| `strided_for_each<Step>(F&& f)` | Compile-time-stride traversal; `Step=1` degenerates to `for_each` |

`container_strided_span` itself provides `begin()/end()` iterators, `for_each(F&&)`, `operator[]`, `size()`, `data()`, `step()`, and so on.

## Transform views

Fuse transformation and consumption, avoiding intermediate temporary arrays.

| Interface | Description |
|------|------|
| `transform_for_each(FTransform&& tr, FConsume&& con)` | Calls `con(tr(v))` for each element `v` |
| `transform_to(R* dst, count, F&& tr)` | Writes `tr(v)` into `dst`; requires `count <= size()`, and `dst` must be unconstructed memory |

## Filtering and lookup

| Interface | Description |
|------|------|
| `find(const T& value)` | Linear search, returns pointer to first match, `nullptr` if not found |
| `find_if(Pred pred)` | Predicate search |
| `find_if_not(Pred pred)` | Negated predicate search |
| `count_if(Pred pred)` | Predicate count |
| `filter_for_each(Pred pred, F&& f)` | Calls `f(v)` only for elements satisfying `pred(v)` |
| `filter_indices_to(dense<size_t>& dst, Pred pred)` | Appends indices satisfying the predicate to `dst` |

## Reduction and extremes

| Interface | Description |
|------|------|
| `reduce(F&& f, U init)` | Sequential reduction: `acc = f(acc, v)` |
| `min_element()` / `max_element()` | Returns pointer to the minimum/maximum element |
| `minmax_element()` | Returns `{min_ptr, max_ptr}` |
| `sum()` | Arithmetic sum (requires `is_arithmetic_v<T>`) |
| `dot_product(const U* other, count)` | Dot product (requires `is_arithmetic_v<T>`) |

## Windows and chunks

| Interface | Description |
|------|------|
| `for_each_window<N>(F&& f)` | Sliding-window traversal, calling `f(std::span<T, N>)` for each `[i, i+N)`, `size()-N+1` times in total |
| `for_each_chunk<N>(F&& f)` | Non-overlapping chunk traversal, calling `f(std::span<T, N>)` for each `[i*N, (i+1)*N)`, `size()/N` times in total |
| `window_span<N>(offset)` | Returns the sliding-window span at offset `offset` (`std::span<T>`, truncated when fewer than `N`) |

## Enumerated views

| Interface | Description |
|------|------|
| `for_each_enumerated(F&& f)` | Traversal with indices, calling `f(index, value)` |

## Two-container synchronization

| Interface | Description |
|------|------|
| `for_each_zip(U* other, count, F&& f)` | Traverses `*this` and `other` in sync, calling `f(x, y)` |
| `for_each_zip(dense<U>& other, F&& f)` | dense version |
| `for_each_zip(std::span<U> other, F&& f)` | span version |
| `zip_with_to<R>(R* dst, const U* other, count, F&& f)` | Writes `f(x, y)` into `dst` (SoA→AoS conversion) |
| `equal(const T* other, count)` | Element-wise equality comparison |
| `equal(const dense<U>& other)` | dense version |
| `equal(std::span<const U> other)` | span version |

## Alignment

| Interface | Description |
|------|------|
| `simd_for_each(F&& f)` | Traversal (requires `is_trivially_copyable_v<T>`, sizeof ≤ 32) |
| `unaligned_tail_offset()` | Returns the starting offset of the tail that cannot be handled with alignment |

## Copy and move

| Interface | Description |
|------|------|
| `copy_to(T* dst, count)` | Bulk copy |
| `copy_to(std::span<T> dst)` | span version |
| `move_to(T* dst, count)` | Bulk move |
| `move_to(std::span<T> dst)` | span version |
| `reverse_copy_to(T* dst, count)` | Reverse copy |
| `reverse_copy_to(std::span<T> dst)` | span version |

## Usage

```cpp

dense<int> pool;                          // default construction
dense<int> reserved(100);                 // reserve capacity 100
dense<int> filled(5, 42);                 // 5 copies of 42
dense<int> init = {10, 20, 30};           // initializer list

pool.emplace_back(1);
pool.emplace_back(2);
pool.emplace_back(3);

// emplace_back copy/move
int v = 42;
pool.emplace_back(v);                        // append by copy
pool.emplace_back(std::move(v));             // append by move

// bulk append
dense<int> bulk;
bulk.fill_bulk(7, bulk.size(), 100);      // append 100 copies of 7
bulk.append_bulk(init.data(), init.size());

// capacity control
pool.increase_capacity(1000);
pool.reduce_capacity(pool.size());
pool.resize_fill(10, 99);                   // grow size to 10 and fill with 99

// element access
int v = pool[0];
int* p = pool.data();
std::span<int> s = pool.span();

// iteration
for (int x : pool) { /* ... */ }
pool.for_each([](int& x) { x *= 2; });

// reduce_capacity migrates elements
dense<int> src = {1, 2, 3, 4, 5};
dense<int> dst;
src.reduce_capacity(2, dst);              // src: {1, 2}, dst: {3, 4, 5}
```

## View usage example

```cpp

dense<float> d(1000, 0.0f);
for (size_t i = 0; i < 1000; ++i) d[i] = static_cast<float>(i);

// subrange views
std::span<float> head = d.first(10);
std::span<float> tail = d.last(10);
std::span<float> mid = d.subspan(100, 50);
std::span<float> fixed_head = d.first(4);   // dynamic span, truncated when fewer than 4

// reverse iteration
d.reverse_for_each([](float& v) { v = -v; });
for (auto it = d.rbegin(); it != d.rend(); ++it) { /* ... */ }

// strided traversal
d.strided_for_each(0, 4, [](float& v) { v *= 2.0f; });  // take one out of every 4
auto sv = d.strided_span_view(0, 4, 250);              // container_strided_span<dense<float>>

// fused transform + consume
d.transform_for_each(
    [](float& v) -> float { return v * 2.0f; },
    [](float x) { /* consume x */ });

// filtering
float* p = d.find(42.0f);
bool has = d.find(42.0f) != nullptr;
size_t cnt = d.count_if([](float v) { return v > 0; });
d.filter_for_each([](float v) { return v > 0; }, [](float& v) { v = 0; });

dense<size_t> indices;
d.filter_indices_to(indices, [](float v) { return v > 100; });

// reduction
float sum = d.sum();
float s = d.reduce([](float acc, const float& v) { return acc + v; }, 0.0f);
float* mn = d.min_element();
auto [mn_ptr, mx_ptr] = d.minmax_element();

// windows/chunks
d.for_each_window<4>([](std::span<float, 4> w) { /* sliding window */ });
d.for_each_chunk<4>([](std::span<float, 4> c) { /* non-overlapping chunk */ });

// enumeration
d.for_each_enumerated([](size_t i, float& v) { v += static_cast<float>(i); });

// two-container synchronization
dense<float> other(1000, 0.0f);
d.for_each_zip(other, [](float& a, float& b) { a += b; });
bool same = d.equal(other);

// traversal (requires trivially copyable)
d.simd_for_each([](float& v) { v *= 2.0f; });
size_t tail_off = d.unaligned_tail_offset();

// copy/move
dense<float> dst2(1000, 0.0f);
d.copy_to(dst2.data(), 1000);
d.reverse_copy_to(dst2.span());
```

## Restrictions

| Wrong usage | Problem | Correct usage |
|---------|------|---------|
| Call `emplace_back_unchecked` without confirming capacity | Out-of-bounds write crash | `increase_capacity` first, or use `emplace_back` |
| Write `emplace_back({a, b})` | A brace list has no type, so `Args` cannot be deduced | Write `emplace_back(T{a, b})` |
| Access elements truncated from `src` after `reduce_capacity(n, dst)` | Elements have migrated to `dst` | Access the corresponding elements in `dst` |
| `fill_bulk` range exceeds `capacity()` | Out-of-bounds write crash | `increase_capacity` first |
| Template method call missing the `template` keyword | Compile error | `d.first(N)` |
| Call `simd_for_each` on a non-trivially-copyable type | Compile error (concept constraint) | Use `for_each` instead |
| `subspan` with `offset` beyond `size()` | Returns an empty span (already truncated) | Check `offset < size()` before calling |
