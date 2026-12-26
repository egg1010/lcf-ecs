---
id: class_pool
title: "class_pool<T> — Core container"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 3
icon:
header: "part/class_pool.hpp"
---
A container supporting both dense and sparse storage modes, aimed at sparse scenarios (element management with holes). For dense scenarios use `dense<T>`.

> Note: allocation/growth failure never terminates the program or prints a diagnostic. It reports error code `out_of_memory`, notifies any registered OOM hook (`memory::set_oom_hook`) and global error hook (`::set_om_error_hook`), and updates `last_om_error()`. A failed insert/growth operation takes no effect and previously stored valid data stays usable.

**Two modes:**

| Mode | Trigger condition | Iteration behavior |
|------|---------|---------|
| **dense** | No holes (all slots constructed) | Linear scan over `[0, size())` |
| **sparse** | Holes exist (some slots unconstructed) | Automatically skips unconstructed slots, traversing only constructed elements |

**Mode switching:** Determined automatically, no manual intervention needed.

## Construction and assignment

| Interface | Description |
|------|------|
| `class_pool()` | Default constructor |
| `class_pool(size_t capacity)` | Reserve-capacity construction |
| `class_pool(size_t count, const T& value)` | Construct count copies of value |
| `class_pool(InputIt first, InputIt last)` | Iterator range construction |
| `class_pool(initializer_list<T>)` | Initializer list construction |
| `class_pool(const class_pool&)` | Copy constructor |
| `class_pool(class_pool&&)` | Move constructor |
| `operator=(const class_pool&)` | Copy assignment |
| `operator=(class_pool&&)` | Move assignment |

## Element access

| Interface | Description |
|------|------|
| `operator[](size_t)` | Subscript access (no bounds checking) |
| `get(size_t)` | Returns element pointer; returns `nullptr` when out of range or a hole, the caller decides |
| `get(size_t, size_t error_index)` | Bounds-protected access: when `index >= size()`, accesses `error_index` instead; falls back to 0 if `error_index` is also out of range; an empty container triggers a trap |
| `front()` | Reference to the first element |
| `back()` | Reference to the last element |
| `data()` | Raw data pointer |
| `span()` | Returns `std::span<T>` |
| `span() const` | Returns `std::span<const T>` |

## Capacity

| Interface | Description |
|------|------|
| `size()` | Used size |
| `capacity()` | Total capacity |
| `empty()` | Whether empty |
| `count()` | Number of constructed elements |
| `valid()` | Whether allocated |
| `size_bytes()` | Used bytes |
| `capacity_bytes()` | Total capacity bytes |
| `max_size()` | Theoretical maximum element count |

## Modifiers

| Interface | Description |
|------|------|
| `emplace_back(Args...)` | Construct an element at the end |
| `emplace_back_unchecked(Args...)` | Construct in place at the end (caller guarantees sufficient capacity, no automatic growth) |
| `append_bulk(const T* src, size_t count)` | Bulk copy append |
| `append_bulk_move(T* src, size_t count)` | Bulk move append |
| `append_generated(count, F&& generator)` | Bulk append values produced by a generator |
| `emplace(pos, Args...)` | Insert at the specified position (shifts subsequent elements) |
| `emplace_at(index, Args...)` | Construct at an arbitrary position (insert-or-assign: if occupied, destroy the old object first then reconstruct) |
| `sparse_erase_at(index)` | Sparse erase (does not move elements, creates a hole) |
| `soft_dense_delete(start, end)` | Soft-delete a range (retains object memory) |
| `pop_back()` | Erase the element at the end |
| `erase(pos)` | Erase at the specified position (shifts subsequent elements) |
| `erase(first, last)` | Range erase (shifts subsequent elements) |
| `erase_unordered(index)` | Unordered erase: moves the last active element to this position, returns the original last index |
| `clear()` | Clear all elements |
| `increase_capacity(capacity)` | Grow (grow only, never shrink, adds no elements) |
| `resize_fill(new_capacity, value)` | Grow `size` to `new_capacity` and fill new positions with `value` (grow only, never shrink; returns directly when `new_capacity <= size`, destroying no objects) |
| `reduce_capacity(capacity)` | Shrink (truncates excess elements) |
| `reduce_capacity(capacity, dst)` | Shrink, moving excess elements to dst |
| `fill_bulk(value, start, count)` | Fill `count` copies of `value` starting at `start` (grows automatically; non-trivial types destroy existing objects before reconstructing) |
| `prepare_dense(new_size)` | Prepare dense mode up to `new_size` (grow + default-construct new slots + mark as allocated, making the container enter dense mode) |
| `swap(other)` | Swap two containers |

## State queries

| Interface | Description |
|------|------|
| `is_constructed_at(index)` | Checks whether the specified position is constructed |
| `is_dense()` | Whether in dense mode (no holes) |
| `invalidate_count_cache()` | Invalidates the count cache |

## Effect of each operation on contiguity

| Operation | Effect on contiguity |
|------|---------------------|
| `emplace_back()` | Stays contiguous |
| `emplace(pos)` | Stays contiguous (elements shift right) |
| `pop_back()` | Stays contiguous |
| `clear()` | Resets to contiguous |
| `sparse_erase_at(index)` | **Creates a hole** → becomes sparse |
| `emplace_at(index)` | **May fill a hole** → may become contiguous |
| `reduce_capacity()` shrinking | **May eliminate holes** → may become contiguous |

## Insert/erase

| Interface | Description |
|------|------|
| `emplace(const_iterator pos, args...)` | Constructs in place at the specified position, returns an iterator to the new element |

## Iterators

| Interface | Description |
|------|------|
| `begin()` / `end()` | Forward iterators (dense mode iterates pointers directly, sparse mode automatically skips unconstructed slots) |
| `cbegin()` / `cend()` | const versions |
| `rbegin()` / `rend()` | Reverse iterators (sparse mode also automatically skips unconstructed slots) |
| `crbegin()` / `crend()` | const reverse versions |
| `for_each(F&& f)` / `for_each(F&& f) const` | Traverse all elements, calling `f(v)` |

## Traversal and view member functions

Member function interfaces aligned with `dense<T>`; sparse mode automatically skips holes.

### Traversal and reverse

| Interface | Description |
|------|------|
| `for_each(F&& f)` / `for_each(F&& f) const` | Traverse all elements, calling `f(v)` |
| `reverse_for_each(F&& f)` / `reverse_for_each(F&& f) const` | Reverse traversal, calling `f(v)` |

### Subrange views

Return `std::span` views without copying data.

| Interface | Description |
|------|------|
| `subspan(offset, count)` | Returns a span of `[offset, offset+count)`, automatically truncated to `size()` |
| `subspan(offset)` | Returns a span of `[offset, size())` |
| `first(n)` | First `n` elements |
| `last(n)` | Last `n` elements |

All interfaces provide const overloads. Template method calls require the `template` keyword: `p.first(8)`.

### Strided views

| Interface | Description |
|------|------|
| `strided_span_view(start, step, count)` | Returns `container_strided_span<class_pool<T>>` holding `{container pointer, start, step, count}`; out-of-range `start` resets to zero, `step=0` yields an empty view, `count` converges to the number of available slots |
| `strided_for_each(start, step, F&& f)` | Runtime-stride traversal, calling `f(v)` |
| `strided_for_each<Step>(F&& f)` | Compile-time-stride traversal; `Step=1` degenerates to `for_each` |

### Transform views

| Interface | Description |
|------|------|
| `transform_for_each(FTransform&& tr, FConsume&& con)` | Calls `con(tr(v))` for each element `v` |
| `transform_to(R* dst, count, F&& tr)` | Writes `tr(v)` into `dst` |

### Lookup and filtering

| Interface | Description |
|------|------|
| `find(const T& value)` | Linear search, returns pointer to first match, `nullptr` if not found |
| `find_if(Pred pred)` | Predicate search |
| `find_if_not(Pred pred)` | Negated predicate search |
| `count_if(Pred pred)` | Predicate count |
| `filter_for_each(Pred pred, F&& f)` | Calls `f(v)` only for elements satisfying `pred(v)` |
| `filter_indices_to(class_pool<size_t>& dst, Pred pred)` | Appends indices satisfying the predicate to `dst` |

### Reduction and extremes

| Interface | Description |
|------|------|
| `reduce(F&& f, U init)` | Sequential reduction: `acc = f(acc, v)` |
| `min_element()` / `max_element()` | Returns pointer to the minimum/maximum element |
| `minmax_element()` | Returns `{min_ptr, max_ptr}` |
| `sum()` | Arithmetic sum (requires `is_arithmetic_v<T>`) |
| `dot_product(const U* other, count)` | Dot product (requires `is_arithmetic_v<T>`) |

### Windows and chunks

| Interface | Description |
|------|------|
| `for_each_window<N>(F&& f)` | Sliding-window traversal, calling `f(std::span<T, N>)` for each `[i, i+N)` |
| `for_each_chunk<N>(F&& f)` | Non-overlapping chunk traversal, calling `f(std::span<T, N>)` for each `[i*N, (i+1)*N)` |
| `window_span<N>(offset)` | Returns the sliding-window span at offset `offset` (`std::span<T>`, truncated when fewer than `N`) |

### Enumeration and two-container synchronization

| Interface | Description |
|------|------|
| `for_each_enumerated(F&& f)` | Traversal with indices, calling `f(index, value)` |
| `for_each_zip(class_pool<U>& other, F&& f)` | Traverses two `class_pool` instances in sync, calling `f(x, y)` |
| `for_each_zip(U* other, count, F&& f)` | `class_pool` + raw pointer synchronization |
| `for_each_zip(std::span<U> other, F&& f)` | span version |
| `zip_with_to(R* dst, const U* other, count, F&& f)` | Writes `f(x, y)` into `dst` (SoA→AoS) |

### Equality comparison

| Interface | Description |
|------|------|
| `equal(const T* other, count)` | Element-wise equality comparison |
| `equal(const class_pool<U>& other)` | class_pool version |
| `equal(std::span<const U> other)` | span version |

### Alignment and SIMD

| Interface | Description |
|------|------|
| `simd_for_each(F&& f)` | Traversal (requires `is_trivially_copyable_v<T>`, sizeof ≤ 32); sparse degenerates to `for_each` |
| `unaligned_tail_offset()` | Returns the starting offset of the tail that cannot be handled with alignment |

### Copy and move

| Interface | Description |
|------|------|
| `copy_to(T* dst, count)` / `copy_to(std::span<T> dst)` | Bulk copy |
| `move_to(T* dst, count)` / `move_to(std::span<T> dst)` | Bulk move |
| `reverse_copy_to(T* dst, count)` / `reverse_copy_to(std::span<T> dst)` | Reverse copy |

### class_pool-specific

| Interface | Description |
|------|------|

## Free functions

| Interface | Description |
|------|------|
| `swap(class_pool&, class_pool&)` | Swap two containers |

## Usage

```cpp
class_pool<int> pool;
pool.emplace_back(10);
pool.emplace_back(20);

// emplace_back copy/move append
int v = 30;
pool.emplace_back(v);                  // append by copy
pool.emplace_back(std::move(v));       // append by move

// construct at an arbitrary position (insert-or-assign: if occupied, destroy the old object and reconstruct)
pool.emplace_at(3, 999);       // index 3 occupied, overwritten to 999
pool.emplace_at(3, 888);       // overwritten again to 888
pool.emplace_at(3, 777);  // same overwrite semantics, overwritten to 777

// sparse erase
pool.sparse_erase_at(100);
pool.is_dense();                   // false (a hole is created at index 100)

// filling the hole switches back to contiguous automatically
pool.emplace_at(100, 123);         // fill the hole
pool.is_dense();                   // true (hole gone, switched back automatically)

// unchecked fast append (caller guarantees sufficient capacity, no automatic growth)
class_pool<int> dense_pool;
dense_pool.emplace_back(1);
dense_pool.emplace_back(2);
dense_pool.emplace_back_unchecked(3);
dense_pool.emplace_back_unchecked(std::move(v));  // append by move
dense_pool.emplace_back_unchecked(4);
dense_pool.emplace_back_unchecked(5);

// bulk insert: reserve + unchecked combination
class_pool<int> batch_pool;
batch_pool.increase_capacity(1'000'000);
for (int i = 0; i < 1'000'000; ++i) {
    batch_pool.emplace_back_unchecked(i);
}

// bulk insert: fill_bulk appends in a single call
class_pool<int> fastest;
fastest.fill_bulk(0, fastest.size(), 1'000'000);  // directly append 1M zeros

// pre-grow (adds no elements)
class_pool<int> reserved;
reserved.increase_capacity(1000);    // capacity >= 1000, size unchanged
reserved.resize_fill(10, 0);   // grow size to 10 and fill with 0 (grow only, never shrink)

// positional insert
pool.emplace(std::next(pool.begin(), 1), 42);  // insert at position 1

// iteration
for (auto v : pool) { /* ... */ }

// span
std::span<int> s = pool.span();

// get(): returns nullptr when out of range or a hole
if (int* a = pool.get(0)) { *a = 42; }

// get(index, error_index): bounds-protected access
// if index >= size(), access error_index instead, avoiding out-of-bounds UB
int& b = pool.get(maybe_invalid_idx, 0);

// sparse-set queries
pool.is_constructed_at(100);  // true
pool.is_dense();              // check whether contiguous
```

## Which operation should I use?

| Scenario | Recommended operation | Reason |
|------|---------|------|
| Append at the end (value object already available) | `emplace_back(value)` | O(1), stays contiguous |
| Append at the end (construct directly) | `emplace_back(args...)` | O(1), stays contiguous, in-place construction avoids temporaries |
| Insert/erase at an arbitrary position while staying contiguous | `emplace(pos)` / `erase(pos)` | Shifts subsequent elements, O(n), stays contiguous |
| Sparse array (large index jumps) | `emplace_at()` / `sparse_erase_at()` | O(1), moves no other elements, but creates holes |
| Bulk fill at known indices | `emplace_at()` | Switches back to contiguous automatically after filling holes |
| Delete the whole container | `clear()` | Resets to contiguous |

## Restrictions

| Wrong usage | Problem | Correct usage |
|---------|------|---------|
| Expecting contiguous iteration after `sparse_erase_at()` | Creates a hole, iteration becomes sparse mode | Fill the hole with `emplace_at()`, or use `erase()` instead |
| Write `emplace_back({a, b})` | A brace list has no type, so `Args` cannot be deduced | Write `emplace_back(T{a, b})` |
| Frequent back-and-forth `sparse_erase_at()` + `emplace_at()` | Each switch triggers a mode scan | Batch operations, or consistently use `erase()`/`emplace()` to stay contiguous |
| `emplace_at()` at an index far beyond `size()` | Leaves many uninitialized slots in between, `size()` explodes | Pre-fill with `resize_fill(n, value)` |
| Using `data()` + `span()` for linear traversal in sparse mode | Uninitialized slots contain garbage data | Always traverse through iterators, or first confirm `is_dense()` is true |
| Expecting `increase_capacity(n)` to allocate exactly n | Actual capacity may be larger than n | Use `class_pool(n)` for exact reservation at construction, or accept rounding up |
| Expecting `emplace_at()` to preserve the old value | `emplace_at` is insert-or-assign, repeated construction destroys the old object | Check with `is_constructed_at()` first when preservation is needed |
| Call `emplace_back_unchecked` without confirming capacity | Out-of-bounds write crash (no automatic growth) | `increase_capacity` first, or use `emplace_back()` |
| Objects still occupy memory after a soft delete | `soft_dense_delete` retains objects without destroying them | Use `sparse_erase_at()` to really destroy, or `emplace_at()` / `fill_the_hole()` to reuse the hole |

## fill_the_hole — fill a hole or append

`fill_the_hole` fills the first hole (lowest index) when one exists, otherwise appends at the end via `emplace_back`.

### Interface

| Interface | Description |
|------|------|
| `fill_the_hole(args...)` | Fill the first hole or append at the end, returns `T&` |

Hole filling relies on existing interfaces: `sparse_erase_at` creates holes, `emplace_at` fills holes, `emplace_back` appends.

### Usage

```cpp
class_pool<int> pool;
pool.fill_the_hole(10);   // index 0
pool.fill_the_hole(20);   // index 1
pool.fill_the_hole(30);   // index 2

pool.sparse_erase_at(1);  // creates a hole
pool.fill_the_hole(99);   // fills index 1 (lowest hole)

// multiple holes: fill the lowest index
pool.sparse_erase_at(0);
pool.sparse_erase_at(2);
pool.fill_the_hole(7);    // fills index 0 (lowest)
pool.fill_the_hole(8);    // fills index 2

// iteration skips holes
pool.sparse_erase_at(1);
for (int& v : pool) { /* skip index 1 */ }

// fill_the_hole: fill the first hole if any, otherwise append
class_pool<int> pool2;
pool2.fill_the_hole(10);  // no hole → append
pool2.fill_the_hole(20);  // no hole → append
pool2.sparse_erase_at(0); // creates a hole at 0
pool2.fill_the_hole(99);  // fills the hole at 0
// pool2[0] == 99
```

### Restrictions

| Wrong usage | Problem | Correct usage |
|---------|------|---------|
| Expecting `fill_the_hole` to fill the most recently erased hole | Lowest index takes priority, not LIFO | Maintain your own stack if LIFO order is needed |
| Mixing in compacting `erase(iterator)` | Indices shift forward, changing hole positions | Use `sparse_erase_at` in hole-filling scenarios |
| Expecting `is_dense()` to be true after `sparse_erase_at` | A hole is created and it becomes sparse | It recovers automatically once `fill_the_hole` fills everything |
| Calling `sparse_erase_at` repeatedly on an already-erased position | Already-erased positions are not counted again | Check with `is_constructed_at` before erasing |
