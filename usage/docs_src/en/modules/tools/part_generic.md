---
id: part_generic
title: "part generic facilities — index pool / id table / callable / throttle / bit ops / clock"
band: modules
group: tools
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 6
icon:
header: "part/index_pool.hpp part/id_table.hpp part/type/inline_callable.hpp part/keyed_throttle.hpp part/bit_ops.hpp part/safety.hpp part/tool.hpp part/time/timer.hpp"
---
The following facilities live in `part/` and can be included directly by any module.

## index_pool — Index pool

Fixed-capacity index allocator that can be used across threads.

| Interface | Description |
|------|------|
| `create(capacity)` | Create with a fixed capacity; returns `false` if created twice |
| `destroy()` | Release; can be created again after destruction |
| `allocate(index)` | Allocate an index; returns `false` when exhausted |
| `release(index)` | Return an index; out-of-range values are ignored |
| `available()` / `capacity()` / `created()` | State queries |

```cpp
index_pool pool;
pool.create(1024);

std::uint32_t slot = index_pool::none;
if (pool.allocate(slot))
{
    // use the slot
    pool.release(slot);
}
```

This facility allows cross-thread calls; the other `part` containers have single-threaded semantics.

## inline_callable — Callable

Unified type-erased callable: bind, invoke and release.

| Interface | Description |
|------|------|
| `bind(fn)` | Bind a callable object, returns `true` on success |
| `operator()` | Invoke the bound object |
| `reset()` | Release the binding |
| `operator bool` | Whether something is bound |
| `heap_allocated()` | Whether the current binding uses heap storage |
| `callable_bind<Size, Align>(storage, fn, invoke, destroy)` | Bind into caller-provided storage |

```cpp
inline_callable<> callback;
callback.bind([]() noexcept { /* ... */ });
callback();
callback.reset();
```

## keyed_throttle — Keyed throttle

Counts per `(key, window)`; exceeding the limit within the same window returns `false`.

| Interface | Description |
|------|------|
| `keyed_throttle<SlotCount>` | Slot count template parameter, 64 by default |
| `allow(key, window, limit)` | Whether to allow; `limit == 0` always rejects |
| `clear()` | Clear all slots |

```cpp
keyed_throttle<64> throttle;
const bool allowed = throttle.allow(/*key*/ 7, /*window*/ 1, /*limit*/ 8);
```

## bit_ops — Bit operations and fast random

| Interface | Description |
|------|------|
| `mix_bits(value)` | 64-bit mixing hash |
| `count_trailing_zeros(value)` / `count_leading_zeros(value)` | Trailing / leading zeros |
| `popcount(value)` | Set-bit count |
| `align_up(value, alignment)` | Round up; returns the original value when `alignment` is 0 |
| `is_power_of_two(value)` | Whether it is a power of two |
| `round_up_power_of_two(value)` | Round up to the nearest power of two |
| `fast_rand` | Lightweight random: construct with a seed, get values with `next()` |

```cpp
const std::uint64_t seed = mix_bits(42);
fast_rand rng{seed};
const std::uint64_t value = rng.next();
```

## Monotonic clock

| Interface | Description |
|------|------|
| `monotonic_now_ns()` | Monotonically increasing nanosecond timestamp |

```cpp
const std::uint64_t begin = monotonic_now_ns();
// ...
const std::uint64_t elapsed = monotonic_now_ns() - begin;
```

## id_table — Dense id table

Stores and accesses entries by integer id.

| Interface | Description |
|------|------|
| `ensure(id, value)` | Insert or update by id, returns whether a new entry was created |
| `find(id)` | Return the entry pointer, `nullptr` if not registered |
| `index_of(id)` | Return the index, `-1` if not registered |
| `at(index)` / `id_at(index)` | Get the entry / id by index |
| `size()` / `empty()` / `clear()` | State and clearing |
| `for_each(f)` | Iterate with `f(id, value)` |
| `set_max_id(size_t v)` | Set the id upper bound; `ensure` rejects ids beyond it without growing the index (default `INT_MAX`) |

```cpp
id_table<field_info> table;
table.ensure(7, field_info{/* ... */});

const field_info* info = table.find(7);
table.for_each([](int id, const field_info& value) { /* ... */ });
```

## safety — Safety limits and encoding

| Interface | Description |
|------|------|
| `safety_limits` | Limit configuration: `max_file_size` / `max_string_length` / `max_array_elements` / `max_object_fields` / `max_depth` / `max_decompressed_size` (RLE decompression output cap, default 256MB) |
| `base64_encode(data, len)` | Base64 encoding, returns `std::string` |
| `base64_decode(s)` | Base64 lenient decoding; invalid characters are skipped and may yield incomplete data; use `base64_decode_strict` for archives |
| `base64_decode_strict(s, out)` | Strict decoding, returns `true` on success; returns `false` on failure and clears `out` |
| `rle_compress(s)` | RLE compression |
| `rle_decompress(s)` | RLE decompression; returns an empty string if the expansion exceeds the default cap (256MB) or the trailing byte count is odd; returns the input unchanged when the magic word does not match (uncompressed passthrough) |
| `rle_decompress(s, max_out)` | Decompression with an output cap; returns an empty string if the expansion exceeds `max_out` |
| `rle_is_compressed(s)` | Tells whether this is an RLE compressed stream (magic word matches), distinguishing compressed streams from passthrough |

```cpp
safety_limits limits;
limits.max_depth = 32;

const std::string encoded = base64_encode(data, len);
std::string decoded;
if (base64_decode_strict(encoded, decoded))
{
    // decode succeeded
}
```

## workspace_path — Workspace path

| Interface | Description |
|------|------|
| `workspace_path()` | Returns the current working directory (UTF-8); returns `nullptr` on failure; the result is written to a static buffer and must be copied immediately |

```cpp
char* path = workspace_path();
if (path != nullptr)
{
    const std::string current(path);
}
```

## Restrictions

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Treating `index_pool` as a general memory allocator | It only allocates indices, it does not manage object memory | Index + caller-owned slot array |
| Calling `release` again on an already released index | Index state is corrupted | Release each index only once |
| Binding a large object by value with `inline_callable` | Every binding incurs extra storage | Bind large objects by reference or pointer |
| Treating `keyed_throttle` as exact counting | Keys sharing a slot reset each other on collision | Maintain your own map when exact counting is needed |
| Passing 0 to `bit_ops` trailing-zero counting | The result is meaningless | Check for zero first or use the convention that returns 64 |
| Using `id_table` as a sparse map | It only suits dense, contiguous id scenarios | Compact the ids into a dense range first |
