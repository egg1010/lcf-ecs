---
id: bitmap
title: "bitmap — Bitsets and Bit Views"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 2
icon: B
header: "part/bitmap.hpp"
---
Header: `part/bitmap.hpp`. All types are in the global namespace.

This header provides three bitmap types with `std::uint64_t` words by default:

| Type | Description |
|------|-------------|
| `bitmap` (`basic_bitmap<bitmap_default_config>`) | Dynamic-size bitmap with small inline storage and automatic growth |
| `fixed_bitmap<BitCount, Config>` | Fixed bit count known at compile time (`BitCount > 0`) |
| `bitmap_view<Config>` / `const_bitmap_view<Config>` | Non-owning views over an existing word array or `std::span` |

> Range methods (`set_range`, `count_range`, etc.) take half-open `[begin, end)` intervals. Out-of-range bounds are clamped to `[0, bit_count()]`.

## Quick example

```cpp
#include "part/bitmap.hpp"

bitmap b(100);
b.set(3);
b.set_range(10, 20);          // bits 10..19
b.reset(3);

if (b.test(10)) {
    std::size_t first = b.find_first();      // 10
    std::size_t n = b.count_range(0, 20);    // 10
}

fixed_bitmap<256> small;
small.set(200);
small.flip(0);

const_bitmap_view<bitmap_default_config> view(b.data(), b.bit_count());
bool occupied = view.test(12);
```

## Capacity and lifetime (`bitmap`)

| API | Description |
|------|-------------|
| `bitmap()` / `bitmap(std::size_t bit_count)` | Construct empty or with initial zeroed bits |
| Copy / move construction, assignment, `swap(b)` | Value copy or move |
| `bit_count()` / `word_count()` / `capacity_words()` | Current bits / occupied words / capacity in words |
| `empty()` | Whether bit count is 0 |
| `resize(std::size_t new_bit_count)` | Resize bit count; new bits are zeroed |
| `reserve(std::size_t bit_capacity)` | Reserve capacity in bits |
| `shrink_to_fit()` | Free unused capacity (returns to inline storage when small) |
| `clear()` | Reset all bits and set bit count to 0 |
| `data()` / `data_ptr()` | Underlying word array pointer |
| `word(std::size_t i)` | Read word `i` |

## Bit and range operations

Available on all bitmap types (views: write operations only on mutable `bitmap_view`):

| API | Description |
|------|-------------|
| `test(i)` | Whether bit `i` is 1 (`false` if out of range when `bounds_check` is enabled) |
| `set(i)` / `set(i, bool value)` | Set to 1 or a boolean value |
| `reset(i)` | Clear to 0 |
| `flip(i)` | Toggle |
| `set_range(begin, end)` / `reset_range(begin, end)` / `flip_range(begin, end)` | Set / clear / toggle `[begin, end)` |
| `count_range(begin, end)` | Count set bits in `[begin, end)` |
| `any_range(begin, end)` / `all_range(begin, end)` / `none_range(begin, end)` | Any / all / none set in `[begin, end)` |

## Count, search, iteration

| API | Description |
|------|-------------|
| `count()` | Total number of set bits |
| `any()` / `none()` / `all()` | Any set / none set / all set |
| `find_first()` / `find_next(i)` | First set bit index or next set bit at `i` (inclusive); returns `bitmap_npos` (`size_t(-1)`) if none |
| `find_first_zero()` / `find_next_zero(i)` | Same for zero bits |
| `for_each_set_bit(Fn&& fn)` | Call `fn(index)` for every set bit in ascending order |

```cpp
bitmap b(256);
b.set_range(5, 12);
b.for_each_set_bit([](std::size_t index) { /* 5, 6, ..., 11 */ });

std::size_t pos = b.find_first();
while (pos != bitmap_npos) {
    pos = b.find_next(pos + 1);
}
```

## Bitwise operations and comparison

| API | Description |
|------|-------------|
| `and_with(other)` / `or_with(other)` / `xor_with(other)` / `and_not_with(other)` | In-place `&=`, `|=`, `^=`, and `&= ~` |
| `equals(other)` | Whether both bitmaps have identical bits |
| `intersects(other)` | Whether both share at least one set bit |

## Views

Call `bitmap.view()` for a view over an existing bitmap, or construct directly from a word pointer and bit count:

| Interface | Description |
|------|------|
| `view()` | Returns `bitmap_view` on a mutable object and `const_bitmap_view` on a const one |
| `const_view()` | Always returns the read-only view of the whole bitmap |
| `subview(begin, end)` | On a `bitmap` returns a new `bitmap` copy with bits renumbered to `[begin, end)`; on a `bitmap_view` it offsets by whole words, so `begin` must be a multiple of the word width (64 by default) |

```cpp
std::uint64_t words[4] = {0, 0, 0, 0};
bitmap_view<bitmap_default_config> v(words, 256);
v.set(70);
v.set_range(0, 8);
```

```cpp
bitmap b(200);
b.set(1);
b.set(65);
bitmap part = b.subview(1, 67);   // new bitmap: old bit 1 becomes bit 0
bool first = part.test(0);        // true
bool read_only = b.const_view().test(1);   // true
```

## Optional configuration

Derive from `bitmap_default_config` and use `basic_bitmap<MyConfig>` to customize:

| Field | Default | Effect |
|------|---------|--------|
| `word_type` | `std::uint64_t` | Underlying word type |
| `inline_words` | `1` | Inline words stored inside `basic_bitmap` (`0` = always heap) |
| `bounds_check` | `false` | When `true`, bounds-check `test` / `set` / `reset` / `flip` |

> With `bounds_check` enabled, out-of-range `test` returns `false` and out-of-range writes are no-ops. With the default (`false`), callers must pass `i < bit_count()`.
