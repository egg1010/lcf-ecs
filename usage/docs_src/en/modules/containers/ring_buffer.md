---
id: ring_buffer
title: "ring_buffer — Ring buffer"
band: modules
group: containers
group_title: "容器"
group_title_en: "Containers"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 5
icon:
header: "part/ring_buffer.hpp"
---
Global namespace. `noexcept`.

Template parameters `T` (element type) and `N` (capacity, rounded up to a power of two for the real capacity). Fixed capacity; when full, behavior depends on the writing interface: the `try_*` family rejects, the `*_overwrite` family overwrites the oldest. Not copyable, movable (the source is empty after a move).

## Interfaces

| Interface | Description |
|------|------|
| `ring_buffer()` | Default constructor; on allocation failure an OOM diagnostic (error code `out_of_memory`) is printed and the program terminates |
| `explicit ring_buffer(operating_message& error, std::source_location site = std::source_location::current())` | Recoverable construction: with an OOM hook registered, allocation failure writes `om_err_out_of_memory` (error level) and keeps an empty buffer; without a hook registered, allocation failure terminates just like the default constructor |
| `ring_buffer(ring_buffer&&)` / `operator=(ring_buffer&&)` | Move construction/assignment; the source object is empty after a move |
| `try_push(const T&)` / `try_push(T&&)` | Enqueue, rejects when full (returns false, queue unchanged) |
| `try_emplace(args...)` | Construct in place and enqueue, rejects when full (returns nullptr) |
| `push_overwrite(const T&)` / `push_overwrite(T&&)` | Enqueue, overwrites the oldest when full; returns the number of items overwritten this time (0 or 1) |
| `emplace_overwrite(args...)` | Construct in place and enqueue, overwrites the oldest when full; returns the new slot pointer, or nullptr for an empty buffer |
| `front()` | Peeks at the queue head, returns nullptr when empty (`const` overload returns `const T*`) |
| `pop()` | Pops and destroys the queue head, returns false when empty |
| `try_pop(T& out)` | Pops the queue head and move-assigns it to `out`, returns false when empty |
| `drain(handler)` | Consumes one by one until empty, callback signature `void(T&)`, returns the number consumed |
| `drain_with_budget(budget, handler)` | Consumes at most `budget` items, keeps the rest, returns the number consumed |
| `visit(handler) const` | Read-only traversal (no consumption), callback signature `void(const T&)`, returns the number visited |
| `front_run(T*& out_ptr, size_t& out_len)` | Returns the contiguous run at the queue head (from the read position to the end of the run) for batch processing; returns 0 when empty |
| `pop_run(size_t n)` | Batch pops the first `n` items and destroys them, returns the actual number popped (excess is truncated) |
| `size()` / `empty()` | Number of elements / whether empty |
| `capacity()` | Real capacity (static constexpr) |
| `dropped_count()` | Cumulative number of items evicted by overwriting |
| `clear()` | Clears and destroys all elements (buffer retained) |

> Empty-buffer contract: after a failed recoverable construction (or for the source object after a move) the buffer is empty and the object remains safe to use — all writing interfaces (`try_push`/`try_emplace`/`push_overwrite`/`emplace_overwrite`) return their failure sentinels (false/0/nullptr) without writing, and reading interfaces return empty results.

## Usage

```cpp

struct event { int type; int data; };
ring_buffer<event, 1024> buf;

// reject when full
if (!buf.try_push({1, 100})) { /* queue is full */ }

// overwrite the oldest when full (keep the latest N semantics)
buf.push_overwrite({2, 200});
event* slot = buf.emplace_overwrite();
slot->type = 3;

// consume
event out;
if (buf.try_pop(out)) { /* out is the queue head */ }

size_t n = buf.drain([](event& e) {
    std::cout << "type=" << e.type << " data=" << e.data << "\n";
});

// read-only peek (no consumption)
buf.visit([](const event& e) { std::cout << e.type << "\n"; });

// batch run processing
event* run = nullptr;
size_t len = 0;
while (buf.front_run(run, len) > 0)
{
    for (size_t i = 0; i < len; ++i) { /* process run[i] in batch */ }
    buf.pop_run(len);
}

// move semantics
ring_buffer<event, 1024> buf2(std::move(buf));
// buf is now empty

// recoverable construction (requires a registered OOM hook): on failure writes om and keeps an empty buffer
operating_message om;
ring_buffer<event, 1024> safe_buf(om);
if (!om) { /* allocation failed, safe_buf is an empty buffer */ }

// capacity and statistics
size_t cap = ring_buffer<event, 1024>::capacity();  // 1024
uint64_t dropped = buf2.dropped_count();
```

## Notes

| Wrong usage | Problem | Correct usage |
|---------|------|---------|
| Expecting "fail when full" after using `push_overwrite` | Evicts the oldest element when full | Use `try_push`/`try_emplace` when failure-on-full is needed |
| Calling `*_overwrite` inside the `drain` handler to enqueue into this queue | Overwriting evicts the oldest not-yet-consumed element | Use only `try_push`/`try_emplace` inside the handler, or control manually with `pop()` first |
| Modifying this queue inside the `visit` handler | The traversal state is corrupted | Separate viewing from modification: `visit` first, then modify |
| Relying on the `front()` pointer being valid after `pop` | `pop` advances the read position, invalidating the pointer | Copy first or move out with `try_pop` |
| Copy-constructing a `ring_buffer` | Not copyable | Use a move or refill |
| Using the default constructor when allocation failure must be recoverable | The default constructor terminates the program on allocation failure | Construct with `ring_buffer(om)` and check om (register an OOM hook first) |
