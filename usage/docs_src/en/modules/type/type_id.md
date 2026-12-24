---
id: type_id
title: "type_id — Runtime type registry"
band: modules
group: type
group_title: "类型工具"
group_title_en: "Type Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 1
icon:
header: "part/type/type_id.hpp"
---
Assigns each type a process-unique integer ID (determined on first query, thread-safe).
Custom types can also be registered by name at runtime; registered IDs and template type IDs never conflict.

## Interfaces

| Interface | Description |
|------|------|
| `type_id::get_type_id<T>()` | Get the unique ID of type T (static function, thread-safe) |
| `type_id::current_max_id()` | Return the largest type_id allocated so far (static function) |
| `type_id::mask_block_of(tid)` | Index of the entity mask block containing type_id, `(tid-1)/64` (constexpr) |
| `type_id::mask_offset_of(tid)` | Bit offset of type_id within the mask block, `(tid-1)%64` (constexpr) |
| `type_id::mask_type_of(block, offset)` | Reverse lookup of type_id from mask block/offset (inverse of the two above, constexpr) |
| `type_id::register_type_def(name, def)` | Register a custom type by name, returns the type ID; registering the same name again returns the existing ID |
| `type_id::get_def_type_id(name)` | Look up a type ID by name (including registered types and bound names); returns -1 if not registered |
| `type_id::bind_def_name(name, id)` | Bind a name to an existing type ID (stable name/alias of a template type); idempotent for the same name and same ID, returns false for the same name with a different ID |
| `type_id::get_type_def(id)` | Look up the storage semantics of a custom type by ID; returns nullptr for non-registered IDs or pure bound names |
| `type_id::get_def_type_name(id)` | Reverse lookup of the name by ID; returns an empty string for non-registered IDs |

## type_def fields

| Field | Description |
|------|------|
| `size` | Element size in bytes (must be > 0 and an integer multiple of `alignment`) |
| `alignment` | Alignment requirement (must be a power of 2) |
| `trivially_copyable` | When true, data is moved via memcpy |
| `construct` | Default construction for non-trivial types (optional, `void(*)(void*) noexcept`) |
| `copy_construct` / `destruct` | Required for non-trivial types; copy constructor signature is `void(*)(void*, const void*) noexcept`, destructor signature is `void(*)(void*) noexcept` |

## Usage

```cpp
// template type IDs
int id1 = type_id::get_type_id<int>();
int id2 = type_id::get_type_id<double>();
assert(type_id::get_type_id<int>() == id1);  // same type, same ID

int max_id = type_id::current_max_id();  // the largest ID allocated so far
```

```cpp
// register a trivially copyable custom type
type_def def;
def.size = 12;
def.alignment = 4;
def.trivially_copyable = true;

int id = type_id::register_type_def("Velocity", def);
assert(type_id::get_def_type_id("Velocity") == id);        // lookup by name
assert(type_id::register_type_def("Velocity", def) == id); // repeated registration is idempotent

// non-trivial types must provide copy construction/destruction
type_def nontrivial;
nontrivial.size = 16;
nontrivial.alignment = 8;
nontrivial.trivially_copyable = false;
nontrivial.construct = my_construct;            // optional
nontrivial.copy_construct = my_copy_construct;  // required for non-trivial
nontrivial.destruct = my_destruct;              // required for non-trivial
int id2x = type_id::register_type_def("Matrix", nontrivial);

// reverse lookup by ID
const type_def* q = type_id::get_type_def(id);
std::string_view name = type_id::get_def_type_name(id);  // "Velocity"
```
