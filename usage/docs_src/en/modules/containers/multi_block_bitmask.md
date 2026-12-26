---
id: multi_block_bitmask
title: "multi_block_bitmask — Multi-block bitmask storage"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 7
icon:
header: "part/multi_block_bitmask.hpp"
---
No namespace. A multi-block bitmask container, suitable for bloom filters, sparse sets, component tags, attribute bitmaps, and similar scenarios.

> Note: allocation/growth failure never terminates the program or prints a diagnostic. It reports error code `out_of_memory`, notifies any registered OOM hook (`memory::set_oom_hook`) and global error hook (`::set_om_error_hook`), and updates `last_om_error()`. A failed insert/growth operation takes no effect and previously stored valid data stays usable.

## Interfaces

### Static helpers

| Interface | Description |
|------|------|
| `static constexpr uint32_t bits_per_block` | Bits per block (64) |
| `static constexpr uint32_t block_count_for_bits(size_t bit_count)` | Computes the required block count for a given bit count |

### Block management

| Interface | Description |
|------|------|
| `reserve_blocks(uint32_t num_blocks)` | Pre-allocates the number of mask blocks (grow only, never shrink) |
| `num_blocks() const` | Current number of mask blocks per slot (= 1 + overflow_block_count_) |
| `overflow_entity_count() const` | Number of slots with overflow allocated |

### Capacity management

| Interface | Description |
|------|------|
| `ensure_entity(uint32_t slot)` | Ensures slot capacity (grows automatically when needed) |
| `resize_entities(uint32_t new_count)` | Bulk-grows to `new_count` slots |
| `increase_capacity(size_t new_slot_capacity)` | Grows to the specified slot capacity (grow only, never shrink, `size` unchanged) |
| `reduce_capacity(size_t new_slot_capacity)` | Shrinks to the specified capacity (excess is truncated) |
| `clear()` | Clears all data (`size=0`, `capacity`/`num_blocks` retained) |
| `size() const` | Current number of slots |
| `capacity() const` | Slot capacity |
| `empty() const` | Whether empty |
| `size_bytes() const` | Used memory (bytes) |
| `capacity_bytes() const` | Capacity memory (bytes) |

### Single-bit writes (with bounds checking)

| Interface | Description |
|------|------|
| `set_bit(slot, block_idx, bit_offset)` | Sets a bit (grows the slot automatically when needed) |
| `clear_bit(slot, block_idx, bit_offset)` | Clears a bit |
| `clear_entity(slot)` | Clears all blocks of this slot |

### Single-bit writes (no bounds checking)

The caller guarantees `slot < size()` and `block_idx < num_blocks()`.

| Interface | Description |
|------|------|
| `set_bit_no_check(slot, block_idx, bit_offset)` | Sets a bit |
| `clear_bit_no_check(slot, block_idx, bit_offset)` | Clears a bit |

### Whole-block writes

Replacing read-modify-write by writing the whole block value directly.

| Interface | Description |
|------|------|
| `set_block_value(slot, block_idx, uint64_t value)` | Assigns the whole block |
| `or_block_value(slot, block_idx, uint64_t mask)` | In-place OR |
| `and_block_value(slot, block_idx, uint64_t mask)` | In-place AND |
| `xor_block_value(slot, block_idx, uint64_t mask)` | In-place XOR |

### Batch bit operations (multiple bits in the same block)

| Interface | Description |
|------|------|
| `set_bits_at(slot, block_idx, std::span<const uint32_t> offsets)` | Sets multiple bits in batch |
| `clear_bits_at(slot, block_idx, std::span<const uint32_t> offsets)` | Clears multiple bits in batch |
| `toggle_bits_at(slot, block_idx, std::span<const uint32_t> offsets)` | Toggles multiple bits in batch |

### Whole-slot multi-block read/write

| Interface | Description |
|------|------|
| `assign_slot(slot, std::span<const uint64_t> data)` | Writes all blocks of the whole slot (`data[0]`→block 0, `data[1]`→block 1, …; automatically calls `reserve_blocks` if `data.size() > num_blocks()`) |
| `copy_slot_to(slot, std::span<uint64_t> dst) const` | Reads all blocks of the whole slot into `dst` (`dst.size()` determines the number of blocks read, the rest is zero-filled) |

### Query interfaces

| Interface | Description |
|------|------|
| `get_block(slot, block_idx) const` | Gets the block value (returns 0 when out of range) |
| `test_bit(slot, block_idx, bit_offset) const` | Tests whether the bit is set |
| `any_set_in_block(slot, block_idx) const` | Whether the block is non-zero |
| `any_set(slot) const` | Whether any bit in the slot is set (including overflow) |
| `is_zero(slot) const` | Whether the slot is all zeros |
| `count_set_bits(slot) const` | Number of set bits in the slot (including overflow, based on `std::popcount`) |
| `slot_satisfies(slot, req, exc, block_count) const` | Whether the slot mask satisfies: contains all set bits of `req` and has no intersection with `exc`; `req`/`exc` are mask arrays expanded by block, `block_count` is the number of blocks involved in the comparison |
| `find_first_set(slot, out_block, out_offset) const` | Finds the first set bit, writes `out_block`/`out_offset`, returns whether one was found |
| `find_last_set(slot, out_block, out_offset) const` | Finds the last set bit |
| `find_next_set(slot, after_block, after_offset, out_block, out_offset) const` | Finds the next set bit after the specified position |

### Traversal interfaces

Callbacks are constrained by `std::invocable` concepts, catching signature errors at compile time.

| Interface | Callback signature | Description |
|------|---------|------|
| `for_each_set_bit(slot, func) const` | `func(uint32_t block_idx, uint32_t bit_offset)` | Traverses all set bits of this slot |
| `for_each_set_slot(func) const` | `func(uint32_t slot)` | Traverses all non-empty slots |
| `for_each_set_bit_global(func) const` | `func(uint32_t slot, uint32_t block_idx, uint32_t bit_offset)` | Globally traverses all set bits |
| `count_set_bits_global() const` | — | Total number of set bits globally |

### View interfaces

| Interface | Description |
|------|------|
| `inline_span() noexcept` / `inline_span() const noexcept` | Returns the global view of block 0: `std::span<uint64_t>` / `std::span<const uint64_t>` |
| `overflow_span(slot) noexcept` / `overflow_span(slot) const noexcept` | Returns the overflow block view of a slot (block 1+), or an empty span if not allocated |

### Copy and swap

| Interface | Description |
|------|------|
| `multi_block_bitmask(const multi_block_bitmask&)` | Deep-copy constructor |
| `operator=(const multi_block_bitmask&)` | Deep-copy assignment |
| `multi_block_bitmask(multi_block_bitmask&&)` | Move constructor |
| `operator=(multi_block_bitmask&&)` | Move assignment |
| `swap(multi_block_bitmask&) noexcept` | Member swap |
| `clone() const` | Explicit deep-copy factory |
| Free function `swap(a, b) noexcept` | Free swap |

### Set operations (in place, handling common slots and common blocks)

| Interface | Description |
|------|------|
| `and_with(const multi_block_bitmask& o)` | `this &= o` (slots absent in `o` are cleared in `this`) |
| `or_with(const multi_block_bitmask& o)` | `this \|= o` (only common slots are processed, no growth) |
| `xor_with(const multi_block_bitmask& o)` | `this ^= o` |
| `subtract(const multi_block_bitmask& o)` | `this &= ~o` (difference set) |
| `overlaps(const multi_block_bitmask& o) const` | Whether there is any common set bit with `o` |
| `equals(const multi_block_bitmask& o) const` | Whether equal |

### Memory compaction

| Interface | Description |
|------|------|
| `compact_slot(slot)` | Releases this slot's overflow if it is all zeros |
| `compact_all()` | Globally compacts all all-zero overflow blocks |

## Usage

```cpp
multi_block_bitmask masks;
masks.reserve_blocks(2);                    // pre-allocate 2 blocks = supports 128 bits
masks.ensure_entity(0);
masks.set_bit(0, 0, 5);                     // slot 0, block 0, bit 5
masks.set_bit(0, 1, 10);                    // slot 0, block 1, bit 10
uint64_t b0 = masks.get_block(0, 0);
uint64_t b1 = masks.get_block(0, 1);
masks.clear_entity(0);                      // clear the whole slot

// queries
bool has = masks.test_bit(0, 0, 5);
bool any = masks.any_set(0);
uint32_t cnt = masks.count_set_bits(0);
uint32_t blk, off;
if (masks.find_first_set(0, blk, off)) { /* ... */ }

// batch bit operations
uint32_t offsets[] = {1, 3, 5, 7};
masks.set_bits_at(0, 0, offsets);

// whole-block writes
masks.set_block_value(0, 0, 0xFFFFFFFFULL);
masks.or_block_value(0, 0, 0x1ULL << 10);

// whole-slot read/write
uint64_t data[] = {0xFF, 0xAA};
masks.assign_slot(0, data);
uint64_t out[2];
masks.copy_slot_to(0, out);

// views
std::span<const uint64_t> inline_view = masks.inline_span();
std::span<const uint64_t> ovf_view = masks.overflow_span(0);

// traversal
masks.for_each_set_bit(0, [](uint32_t blk, uint32_t off) { /* ... */ });
masks.for_each_set_slot([](uint32_t slot) { /* ... */ });
masks.for_each_set_bit_global([](uint32_t slot, uint32_t blk, uint32_t off) { /* ... */ });
size_t total = masks.count_set_bits_global();

// set operations
multi_block_bitmask a, b;
a.reserve_blocks(2); b.reserve_blocks(2);
a.ensure_entity(0); b.ensure_entity(0);
a.set_bit(0, 0, 1); b.set_bit(0, 0, 2);
a.or_with(b);                             // a is now = {1, 2}
bool inter = a.overlaps(b);
bool sup = a.contains_all(b);
bool eq = a.equals(b);

// copy and swap
multi_block_bitmask c = a.clone();
multi_block_bitmask d = std::move(c);
d.swap(a);
swap(d, a);                               // free swap

// memory compaction
masks.clear_bit(0, 1, 10);
masks.compact_slot(0);                     // release if overflow is all zeros
masks.compact_all();                       // global compaction

// grow / shrink / state queries (naming consistent with class_pool / dense)
masks.increase_capacity(50000);
size_t cap = masks.capacity();
size_t n   = masks.size();
masks.reduce_capacity(masks.size());
masks.reduce_capacity(1000);
masks.clear();
bool isEmpty = masks.empty();
size_t used  = masks.size_bytes();
size_t total_cap = masks.capacity_bytes();
size_t ovf_count = masks.overflow_entity_count();

// static helpers
constexpr uint32_t blk = multi_block_bitmask::block_count_for_bits(200);  // = 4
```

## Recommended usage for bulk registration

Calling `ensure_entity` one by one performs bounds checking + size reads + possible growth every time. Use the three-step approach for bulk registration to reduce repeated checks:

```cpp
multi_block_bitmask masks;
masks.reserve_blocks(2);                   // step 0: pre-allocate block count (must precede step 1)

// three-step bulk registration of N slots
masks.increase_capacity(N);                // step 1: grow capacity
masks.resize_entities(N);                  // step 2: extend size
for (uint32_t i = 0; i < N; ++i)
{
    masks.set_bit_no_check(i, 0, i & 63);  // step 3: write without bounds checking
}
```

| Step | Effect | Consequence of skipping |
|------|------|----------|
| `increase_capacity(N)` | Reserves capacity | Grows on demand when not reserved |
| `resize_entities(N)` | Extends `size()` to N, making `set_bit_no_check` accesses valid | Out-of-bounds write crash in `set_bit_no_check` |
| `set_bit_no_check(...)` | Write that skips bounds checking | Falls back to the checked path of `set_bit` |

> Note: `increase_capacity` only grows capacity and does not touch size, while `set_bit_no_check` requires `slot < size()`.
> Therefore steps 1 and 2 **are both indispensable**, otherwise `set_bit_no_check` is out of bounds.

## Restrictions

| Wrong usage | Problem | Correct usage |
|---------|------|---------|
| Calling `reserve_blocks` after registering components | Triggers growth of existing overflow slots | Estimate the type count at startup and call `reserve_blocks` before registration |
| Calling `set_bit_no_check` on a slot not passed through `ensure_entity` | Out-of-bounds write crash | `ensure_entity` first, or use the `increase_capacity` + `resize_entities` three-step approach for bulk scenarios |
| Calling `set_bit_no_check` directly after `increase_capacity(N)` | Capacity grew but size was not extended, out-of-bounds write crash | `resize_entities(N)` must also be called to extend size |
| Calling `set_bit` with `block_idx >= num_blocks()` | Silently dropped (block count is not grown) | `reserve_blocks` first to grow |
| Assuming `get_block(slot, b)` is stable across processes | Layout may change | Only valid within the current process |
| Passing a value smaller than the current `size` to `reduce_capacity(n)` | Excess elements are truncated and lost | Confirm `n >= size()` before shrinking, or call `reduce_capacity(size())` first |
| Assuming `num_blocks()` resets to 1 after `clear()` | `clear` only clears data, it does not reset the block count | Reconstruct the instance to reset the block count |
| Assuming `this`'s `num_blocks()` matches `o`'s after set operations | Set operations do not grow the block count and handle common blocks only | Call `reserve_blocks` first when growth is needed |
| Using the span returned by `overflow_span(slot)` across `reserve_blocks` | `reserve_blocks` reallocates overflow memory, invalidating the span | Use the view immediately, do not hold it across write operations |
