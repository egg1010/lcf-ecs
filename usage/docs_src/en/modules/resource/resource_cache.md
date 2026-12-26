---
id: resource_cache
title: "resource_cache<T> — Handle-based resource cache"
band: modules
group: resource
group_title: "资源管理"
group_title_en: "Resources"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 0
icon:
header: "part/resource/resource_cache.hpp"
---
No namespace. All interfaces are `noexcept`. A general-purpose handle-based resource cache: `acquire` constructs a resource and returns a generational handle, `get` accesses it through the handle, and `release` destroys it and recycles the slot. Independent of the ECS; usable for textures, audio, scripts, or any resource type. Single-threaded component.

**Generation safety**: every slot carries a generation number that is incremented on `release`/`clear`, so old handles become invalid immediately — `get` returns `nullptr` and can never reach a new resource that reused the same slot; a double `release` is safely rejected (returns false).

> Note: allocation/growth failure never terminates the program or prints a diagnostic. It reports error code `out_of_memory`, notifies any registered OOM hook (`memory::set_oom_hook`) and global error hook (`::set_om_error_hook`), and updates `last_om_error()`. A failed insert/growth operation takes no effect and previously stored valid data stays usable.

## resource_handle — Resource handle

A trivially copyable aggregate; store and compare it by value.

| Interface | Description |
|------|------|
| `uint32_t index` | Slot index |
| `uint32_t generation` | Generation number distinguishing successive occupancies of the slot |
| `static constexpr uint32_t invalid_index` | Invalid-index sentinel (`UINT32_MAX`) |
| `valid()` | Only checks `index != invalid_index`; whether the handle still refers to a live resource is decided by `resource_cache::contains` |
| `operator==` / `operator!=` | Compares both index and generation |
| `invalid_resource_handle` | Global invalid-handle constant `{invalid_index, 0}` |

## resource_cache interfaces

### Construction and configuration

| Interface | Description |
|------|------|
| `resource_cache()` | Default construction (empty) |
| `explicit resource_cache(operating_message& message)` | Injects an external error-reporting object; without injection, failures go to an internal object readable via `message()` |
| `reserve(size_t slot_count)` | Reserves slot capacity (live count unchanged) |
| `set_slot_limit(size_t limit)` | Upper bound on total slots (including free ones); values above `invalid_index` are clamped to `invalid_index`; the limit only restricts opening new slots and never affects existing handles |
| `slot_limit()` | Current slot limit |

### Resource management

| Interface | Description |
|------|------|
| `acquire(Args&&... args)` | Constructs `T` in place in a free or new slot and returns a generational handle; returns `invalid_resource_handle` and reports when the limit is reached with no free slot |
| `get(resource_handle)` | Returns `T*` (const overload returns `const T*`); returns `nullptr` and reports when the handle is invalid / out of range / generation-mismatched / the slot is unconstructed |
| `contains(resource_handle) const` | Liveness check (including generation validation); a query, never reports errors |
| `release(resource_handle)` | Destroys the resource and recycles the slot; the generation increment invalidates old handles immediately; invalid / stale / repeated release returns false and reports |
| `clear()` | Destroys all live resources; slot capacity and generation history are retained, all old handles become invalid |

### State and traversal

| Interface | Description |
|------|------|
| `size()` | Number of live resources |
| `empty()` | Whether there are no live resources |
| `capacity()` | Storage capacity |
| `slot_count()` | High-water mark of opened slots (including free ones) |
| `for_each(F&& f)` / `for_each(F&& f) const` | Traverses live resources, calling `f(T&)` (`f(const T&)` for the const version) |
| `for_each_with_handle(F&& f)` / const overload | Traversal with handles, calling `f(resource_handle, T&)` by real slot index, skipping holes |
| `message()` / `message() const` | Current error-reporting object (the injected external object or the internal one) |

Type aliases: `value_type = T`, `handle_type = resource_handle`.

## Error reporting

Failures are reported through the operating_message returned by `message()` (error level, first failure sticky, call `reset()` to continue); the success path writes nothing:

| Error code | Trigger |
|--------|---------|
| `om_err_capacity_exceeded` | `acquire` reached the slot limit with no free slot |
| `om_err_invalid_argument` | `get`/`release` received an invalid handle (sentinel index) |
| `om_err_out_of_range` | Handle index beyond the opened slots |
| `om_err_version_mismatch` | Generation mismatch (resource released, or slot reused by a new resource) |
| `om_err_not_found` | Generation matches but the slot is unconstructed |

`contains` and `resource_handle::valid` are pure queries and never report errors.

## Usage

```cpp
struct texture { int w; int h; };

resource_cache<texture> cache;
cache.reserve(64);                     // reserve slots
cache.set_slot_limit(1024);            // at most 1024 slots

// acquire a resource
resource_handle h = cache.acquire(texture{256, 256});
if (h.valid())
{
    texture* t = cache.get(h);
    t->w = 512;
}

// liveness check (never reports errors)
bool alive = cache.contains(h);

// release: the old handle becomes invalid immediately
cache.release(h);
cache.get(h);                          // nullptr (generation mismatch)
cache.release(h);                      // false, double release safely rejected

// slot reuse does not affect old handles
resource_handle h2 = cache.acquire(texture{64, 64});
cache.get(h);                          // still nullptr, never reaches h2's resource
cache.contains(h2);                    // true

// traversal
cache.for_each([](texture& t) { t.w *= 2; });
cache.for_each_with_handle([](resource_handle rh, texture& t) {
    // rh is the real handle of the current live resource
});

// inject an external error object
operating_message om;
resource_cache<texture> shared_cache(om);
resource_handle bad = shared_cache.acquire(texture{1, 1});
shared_cache.release(bad);
shared_cache.get(bad);                 // nullptr
if (!om) { /* om.code() == om_err_version_mismatch.code */ om.reset(); }

// state
size_t n = cache.size();               // live count
size_t slots = cache.slot_count();     // opened slots (including free)
cache.clear();                         // all old handles become invalid
```

## Restrictions

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Using `handle.valid()` as a liveness test | Only checks the sentinel index, not the generation | Use `cache.contains(handle)` |
| Accessing through an old handle after `release` | The generation was incremented; `get` returns nullptr | Drop the handle after release or set it to `invalid_resource_handle` |
| Caching the pointer from `get` across `release`/`clear` | The resource was destroyed; the pointer dangles | Call `get` again before each use, or guarantee no release within the lifetime |
| Expecting a repeated `release` to crash or throw | Safely rejected: returns false and reports | Check the return value, or `contains` first |
| Judging later errors without `reset()` after a failed query | The first failure is sticky; later codes are not updated | Call `message().reset()` after handling the error |
| Expecting `set_slot_limit` to evict existing resources | The limit only restricts opening new slots | `release`/`clear` explicitly |
| Operating one cache from multiple threads | Single-threaded component, no internal synchronization | One cache per thread, or serialize through the thread module |
| Calling `acquire`/`release` on this cache inside a traversal callback | Slot state changes during traversal | Collect handles first, modify after the traversal |
