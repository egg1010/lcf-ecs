---
id: void_any
title: "void_any — Type-erased value"
band: modules
group: type
group_title: "类型工具"
group_title_en: "Type Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 0
icon:
header: "part/type/void_any.hpp"
---
No namespace. All interfaces are `noexcept`. A type-erased container that can store objects of any type; at runtime values are retrieved type-safely via `get_ptr<T>()`.

`void_any` is a preset alias of the class template `define_void_any<SsoSize, SsoAlign>`; the SSO buffer size and alignment are determined at compile time by the template parameters. When larger inline storage is needed, the template can be instantiated directly.

**Template parameters:**

| Parameter | Type | Constraint | Description |
|------|------|------|------|
| `SsoSize` | `size_t` | multiple of 8 | SSO buffer size in bytes; determines the inline storage limit |
| `SsoAlign` | `size_t` | ≥ 8 | SSO buffer alignment |

**Preset alias:**

| Alias | Template arguments | Description |
|------|---------|------|
| `void_any` | `define_void_any<56, 8>` | Default general-purpose alias |

**`SsoSize` reference values (`SsoAlign` stays 8):**

| `SsoSize` | `sizeof` | Inline storage limit | Use case |
|-----------|----------|------------|---------|
| `8` | 16B | ≤ 8B | Small scalars only (int/double/pointer) |
| `24` | 32B | ≤ 24B | Small objects, memory-sensitive scenarios |
| `56` | 64B | ≤ 56B | Default, general purpose |
| `120` | 128B | ≤ 120B | When larger objects must be stored inline (e.g. `std::string`) |
| `248` | 256B | ≤ 248B | Inline storage of large objects |

> Note: `sizeof` = `SsoSize` + 8 (type tag field). Objects exceeding the inline limit are automatically moved to heap allocation; functionality is unaffected.

**`SsoAlign` reference values:**

| `SsoAlign` | Description |
|------------|------|
| `8` | Default, suitable for most types |
| `16` | Types requiring 16-byte alignment (e.g. some SIMD types) |
| `32` | Types requiring 32-byte alignment (e.g. AVX vectors) |

> Note: A large `SsoAlign` may increase `sizeof` (padding). Keep it at `8` unless special alignment is required.

## Construction and assignment

| Interface | Description |
|------|------|
| `void_any()` | Default constructor, empty value |
| `void_any(T&&)` | Construct from any type (excluding `void_any` itself) |
| `void_any(const void_any&)` | Copy constructor |
| `void_any(void_any&&)` | Move constructor |
| `operator=(const void_any&)` | Copy assignment |
| `operator=(void_any&&)` | Move assignment |

## Access and operations

| Interface | Description |
|------|------|
| `set(T&&)` | Set a new value (same type: overwrite directly; different type: destruct the old value, then construct the new one) |
| `type_id()` | Get the type ID (returns -1 when empty; used only for same-type consistency comparison, and is not equal to `type_id::get_type_id<T>()`) |
| `get_ptr<T>()` | Get pointer (with type check, returns nullptr on mismatch) |
| `get_ptr<T>() const` | const version |
| `fast_get_ptr<T>()` | Get pointer (skips the type_id check) |
| `fast_get_ptr<T>() const` | const version |
| `get_ptr_unchecked<T>()` | Get pointer (does not verify has_value or type_id) |
| `get_ptr_unchecked<T>() const` | const version |
| `get<T>()` | Get a copy of the value (returns a default-constructed value when empty or on type mismatch) |
| `get_void()` | Get `void*` (returns nullptr when empty) |
| `get_void() const` | const version |
| `copy_from<T>(const T&)` | Copy assign (T known at compile time) |
| `move_from<T>(T&&)` | Move assign (T known at compile time) |
| `has_value()` | Whether a value is held |
| `reset()` | Clear (destruct and leave empty) |
| `swap(void_any&)` | Same-layout swap (exchanges contents of two `void_any` with the same `SsoSize`/`SsoAlign`) |
| `cross_layout_swap(define_void_any<SsoSize2, SsoAlign2>&)` | Cross-layout swap (exchanges contents of `void_any` with different `SsoSize`/`SsoAlign`; the empty side takes over the other side's value) |

> Note: To check whether the stored type is T, use `get_ptr<T>() != nullptr`, not `type_id() == type_id::get_type_id<T>()`.

## Usage

```cpp

// basic construction
void_any a(42);                     // stores int
void_any b(std::string("hello"));   // stores std::string
void_any c;                         // empty value

// state queries
a.has_value();                      // true
c.has_value();                      // false
a.type_id();                        // type identifier (returns -1 when empty)

// value retrieval (with type check)
int* pi = a.get_ptr<int>();         // match, returns pointer
double* pd = a.get_ptr<double>();   // mismatch, returns nullptr
int val = a.get<int>();             // value copy (default-constructed if empty or type mismatch)

// void* access
void* vp = a.get_void();            // returns void* (nullptr when empty)

// set a new value (same type: overwrite; different type: destruct old, then construct new)
a.set(99);                          // int 42 → 99 (same-type overwrite)
a.set(std::string("world"));        // int 99 → std::string (different type, destruct + construct)

// clear
a.reset();                          // destruct and leave empty
a.has_value();                      // false

// copy and move
void_any src(std::string("data"));
void_any cp(src);                   // copy construction
void_any mv(std::move(src));        // move construction (src becomes empty)

void_any dst;
dst = cp;                           // copy assignment
dst = std::move(mv);                // move assignment (mv becomes empty)
```

## Interfaces with compile-time known types

```cpp
void_any a;

// copy_from / move_from: T known at compile time, no runtime type deduction needed
a.copy_from(42);                    // copy int
a.move_from(std::string("x"));      // move string

// fast_get_ptr: skips the type_id check (caller must ensure the type is correct)
int* p = a.fast_get_ptr<int>();

// get_ptr_unchecked: does not verify has_value and type_id (caller must ensure the value exists)
int* pu = a.get_ptr_unchecked<int>();
```

## Storing custom types

```cpp
struct player {
    int hp;
    int mp;
};

void_any a(player{100, 50});
player* p = a.get_ptr<player>();
if (p) {
    p->hp -= 10;
}
```

## Storing in containers

```cpp

dense<void_any> bag;
bag.emplace_back(42);
bag.emplace_back(std::string("item"));
bag.emplace_back(3.14);

// iterate and retrieve by type
for (size_t i = 0; i < bag.size(); ++i) {
    if (auto* p = bag[i].get_ptr<int>()) {
        // handle int
    } else if (auto* p = bag[i].get_ptr<std::string>()) {
        // handle string
    } else if (auto* p = bag[i].get_ptr<double>()) {
        // handle double
    }
}
```

## Type consistency comparison

```cpp
void_any x(1), y(2), z(std::string("a"));
x.type_id() == y.type_id();        // true, both int
x.type_id() == z.type_id();        // false, int differs from string
```

> Note: `type_id()` is used only for same-type consistency comparison and is not equal to `type_id::get_type_id<T>()`. To check whether the stored type is T, use `get_ptr<T>() != nullptr`.

## Custom SSO configuration

```cpp

// default void_any: 56B SSO, can store objects ≤56B inline
void_any a(42);

// custom larger SSO buffer, store larger objects inline to avoid heap allocation
// for example, a 100B struct needs inline storage
struct big_data { char buf[100]; };

using my_void_any = define_void_any<120, 8>;   // 120B SSO
my_void_any b(big_data{});

// custom alignment value (must be ≥ 8)
using aligned_any = define_void_any<56, 16>;   // 16-byte alignment
aligned_any c(3.14);

// note: types instantiated with different template arguments are incompatible and cannot be assigned to each other
// my_void_any x = a;   // compile error
```

## Cross-layout swap

```cpp

// exchange contents between void_any with different SsoSize
void_any a(42);                              // define_void_any<56, 8>
define_void_any<120, 8> b(std::string("hi")); // 120B SSO

// cross-layout swap: a receives string, b receives int
a.cross_layout_swap(b);

// both types and values have been exchanged
auto* pa = a.get_ptr<std::string>();   // match
auto* pb = b.get_ptr<int>();           // match

// empty value involved: the empty side takes over the other side's value
void_any empty;
void_any has_val(99);
empty.cross_layout_swap(has_val);     // empty holds 99, has_val becomes empty

// same-layout swap
void_any x(1), y(2);
x.swap(y);                             // x=2, y=1
```

> Note: `cross_layout_swap` exchanges contents between `void_any` instantiated with different `SsoSize`/`SsoAlign`. When either side is empty, the empty side takes over the other side's value.

## Restrictions

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Using `get_ptr_unchecked` without first checking `has_value()` and the type | Returns a dangling pointer, undefined behavior | Use it only when the type and value are known to exist; otherwise use `get_ptr<T>()` |
| Relying on the value returned by `get<T>()` being a default value to detect the type | A default-constructed value may equal the actual value | First check whether the pointer from `get_ptr<T>()` is null |
| Continuing to use the object after moving | The source object is empty after the move | After a move only `reset()` or reassignment is valid |
| Accessing before `set()` | `has_value()` is false, get_ptr returns nullptr | Call `set()` first, or pass a value at construction |
| Using `type_id() == type_id::get_type_id<T>()` to detect the type | The two are not equal | Use `get_ptr<T>() != nullptr` to detect the type |
| `SsoSize` not a multiple of 8 | `static_assert` fails to compile | `SsoSize` must be a multiple of 8 |
| `SsoAlign` smaller than 8 | `static_assert` fails to compile | `SsoAlign` must be ≥ 8 |
| Assigning between `define_void_any` with different template arguments | Types are incompatible, compile error | Assign between the same type, or exchange contents via `cross_layout_swap` |
