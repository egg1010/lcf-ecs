---
id: serialization
title: "Serialization — Objects & ECS Archives"
band: api
group: serialization
group_title: "Serialization — Objects & ECS Archives"
group_title_en: "Serialization"
band_title: "Serialization — Objects & ECS Archives"
band_title_en: "Library API"
order: 0
icon: S
header: "serialization/manager.hpp serialization/archive/full_archive.hpp serialization/archive/payload_codec.hpp serialization/base/model.hpp serialization/codec/type_registry.hpp"
---
Namespace `serialize` (type and field registration lives in `reflect`). Fallible APIs return `operating_message` (`true` when converted to `bool`).

The module has two parts. **Object and array serialization** does not depend on ECS and can serialize arbitrary data types; **full archives** enumerate entities and components after binding `ecs::manager`. Both share the same field layer and codec primitives, and are called uniformly through `serialize::manager`.

| Capability | Description |
|------|------|
| Unified entry | Pulls in serialization together with all sub-capabilities |
| Generic object serialization | Single object / object array, independent of ECS |
| Full ECS archive | Facade for saving / loading entities and components |
| Archive model | header / metadata / entity remapping / safety limits / format and mode enums |
| Field layer | reflected fields ↔ encoders, format dispatch and transform chain |
| Type registration | stable type names, type factory table, enum and entity-reference field registration |
| Entity enumeration and rebuild | runtime entity enumeration, index-order-preserving rebuild |
| Selective filtering | filter archive contents by condition |
| Statistics and export | statistics, cross-language schema export |
| Encoders | abstract interface + JSON / Protobuf / FlatBuffers |
| Safety utilities | safety limits, base64 / RLE / CRC32C |

> Threading contract: the module is single-threaded and performs no internal synchronization. Call type registration, saving, and loading from a single thread; for cross-thread access, lock externally or serialize through the thread module.

## Quick start

```cpp
#include "serialization/manager.hpp"
#include "reflection/core/storage.hpp"
#include <string>

struct item { int id; float weight; };

int main()
{
    // Register types and fields in the global reflection table
    reflect::global().register_type_only<item>("item");
    reflect::global().register_member_runtime<item>("item", "id", &item::id);
    reflect::global().register_member_runtime<item>("item", "weight", &item::weight);

    serialize::manager m;
    m.set_format(serialize::archive_format::json);

    item one{7, 1.5f};
    std::string out;
    if (!m.save_object(out, one)) { return 1; }

    item back{};
    if (!m.load_object(out, back)) { return 1; }
    return (back.id == 7) ? 0 : 2;
}
```

A full archive binds `ecs::manager` at construction time and then uses `save_world` / `load_world`; see the "Full Archives" section below.

## Generic Object Serialization (no ECS required)

### Payload conventions

| Data type | Serialization method | Requirement |
|---------|-----------|------|
| Provides `to_json()` / `from_json()` | Native JSON value | Both methods provided as a pair |
| Registered reflection (`add_field` / `add_fields`) | Traverse fields to produce an object / array | Fields are primitive types, `std::string`, nested objects, arrays, or registered enums |
| trivially copyable and not reflected | Raw bytes (base64 string in JSON format) | None |
| Other | Empty payload (skipped on load) | — |

Byte payload loading (base64 strings in JSON format): base64 is decoded strictly — invalid characters set an error instead of being silently skipped; when the decoded byte count does not match the expected size, an empty view is returned and handled by the load policy (`strict` / `best_effort`, see "Load Policy" below) without setting a parse error; when the expected size is greater than 0 and the value is not a string, the read is rejected.

### manager interface

Namespace `serialize`. The unified serialization entry; failable interfaces return `operating_message` (an empty object means success). At construction an `ecs::manager` may optionally be injected to enable full archives.

| Interface | Description |
|------|------|
| `manager()` | Construct, for object and array serialization |
| `manager(ecs::manager& world)` | Construct and bind an ECS world, enabling full archives |
| `set_format(fmt)` | Output format, default `json` |
| `set_checksum(on)` | CRC32C checksum switch |
| `set_checksum_required(required)` | Require a checksum; also applied to the bound world |
| `has_world()` | Whether an ECS world is bound |
| `set_compression(c, d)` / `set_encryption(e, d)` | Compression / encryption function pair |
| `set_save_transform(cb)` / `set_load_transform(cb)` | Save / load transform hook |
| `save_object(out, obj)` / `load_object(data, obj)` | Single-object string read/write |
| `save_array(out, items, count)` / `load_array(data, dense<T>&)` | Object array read/write, `items` is `const T*` |
| `save_object_to_file(path, obj)` / `load_object_from_file(path, obj)` | Single-object file read/write |
| `save_array_to_file(path, items, count)` / `load_array_from_file(path, dense<T>&)` | Object array file read/write |
| `save_world(out)` / `save_world_to_file(path)` | Full archive save, requires a bound world |
| `load_world(data)` / `load_world_from_file(path)` | Full archive load, detects format automatically |
| `set_world_metadata(key, value)` | Full archive metadata; rejects `nullptr` key/value (`om_err_null_pointer`) and empty key (`om_err_invalid_argument`) |
| `world_schema_proto()` / `world_schema_fbs()` | Generate `.proto` / `.fbs` from the registry |
| `last_stats()` | Statistics of the last archive, returns nullptr when no world is bound |
| `world()` / `objects()` | Accessors for the underlying `full_archive` / `object_archive` |

`fmt` is `serialize::archive_format::json` (default) / `protobuf` / `flatbuffer`; loading detects the format automatically. Object and array loading performs a structural validation (`codec->validate`) after format detection and before decoding; structurally corrupted payloads are rejected as a whole with error code `om_err_decode_failed`. String loading (`load_object` / `load_array` / `load_world`) validates the payload size before decoding and rejects anything exceeding `max_file_size` with `om_err_capacity_exceeded`, consistent with file loading.

### Usage example

Serialization reads the registration information of `reflect::global()`. Types and fields that need to participate in serialization must be registered in the global registry; registration only into a separate `reflect::manager` instance will not be read by serialization.

```cpp
#include "serialization/manager.hpp"
#include "part/safety.hpp"
#include <cstdio>
#include <string>

struct item_record { int id; float weight; std::string name; };

int main()
{
    reflect::global().register_type_only<item_record>("item_record");
    reflect::global().register_member_runtime<item_record>("item_record", "id", &item_record::id);
    reflect::global().register_member_runtime<item_record>("item_record", "weight", &item_record::weight);
    reflect::global().register_member_runtime<item_record>("item_record", "name", &item_record::name);

    serialize::manager m;
    m.set_format(serialize::archive_format::json);

    item_record one{7, 1.5f, "alpha"};
    std::string js;
    if (auto e = m.save_object(js, one); !e)
    {
        std::fprintf(stderr, "save failed: %u\n", e.code());
        return 1;
    }
    item_record back{};
    if (auto e = m.load_object(js, back); !e)
    {
        std::fprintf(stderr, "load failed: %u\n", e.code());
        return 1;
    }

    dense<item_record> items;
    items.emplace_back(item_record{1, 1.0f, "a"});
    items.emplace_back(item_record{2, 2.0f, "b"});
    std::string bin;
    m.set_format(serialize::archive_format::protobuf).save_array(bin, items.data(), items.size());

    dense<item_record> loaded;
    if (auto e = m.load_array(bin, loaded); !e)
    {
        std::fprintf(stderr, "load array failed: %u\n", e.code());
        return 1;
    }

    // Transform chain: CRC32C checksum + RLE compression
    m.set_checksum(true).set_compression(rle_compress, rle_decompress);
    return loaded.size() == 2 ? 0 : 3;
}
```

### Object archive representation

Root structure of the JSON format:

```json
{
  "v": 1,
  "items": [
    {"id": 7, "weight": 1.5, "name": "alpha"}
  ]
}
```

- `v`: format version
- `items`: object array; a single object is an array of length 1
- Element contents are produced as described in "Payload Rules" section (reflected types become objects, raw bytes become base64 strings)

Object/array archives carry no type tag: `load_object<U>` / `load_array<U>` reinterpret the data as the caller-specified type `U`; type consistency is the caller's responsibility. Different types with identical layout (e.g. `save_array<meters>` then `load_array<seconds>`) are silently reinterpreted without error; enforce type safety on the caller side if needed.

### Encoder abstract interface

Codec types below are defined in `part/codec/` headers in the **global namespace** (not inside `serialize::`). All codecs implement the same interface, independent of format.

Each encoder implements the following interfaces, independent of format.

`archive_writer`:

| Interface | Description |
|------|------|
| `begin_object()` / `end_object()` | Start / end of an object |
| `begin_array(count)` / `end_array()` | Start / end of an array |
| `key(k)` | Field key |
| `write_bool(v)` / `write_i32(v)` / `write_u32(v)` / `write_i64(v)` / `write_u64(v)` | Write integers |
| `write_f32(v)` / `write_f64(v)` | Write floating point |
| `write_string(v)` | Write a string |
| `write_bytes(data, len)` | Write raw bytes |
| `write_raw(fragment)` | Embed an already-formatted fragment |
| `take()` / `size()` | Take the result / current length |

`archive_reader`:

| Interface | Description |
|------|------|
| `enter_object()` / `leave_object()` | Enter / leave an object |
| `enter_array()` / `leave_array()` | Enter / leave an array |
| `next_element()` / `end_element()` | Array iteration |
| `next_key()` | Next field key (empty means end) |
| `read_bool()` / `read_i32()` / `read_u32()` / `read_i64()` / `read_u64()` | Read integers |
| `read_f32()` / `read_f64()` | Read floating point |
| `read_string_view()` / `read_string()` | Read a string (view / copy) |
| `read_bytes_view(len)` | Read a byte view |
| `set_element_size(size)` | Declare the encoded width of array elements |
| `skip_value()` | Skip the current value |
| `has_error()` / `last_error()` / `peek_type()` | State queries |

`archive_codec`:

| Interface | Description |
|------|------|
| `magic[4]` | Format identifier (override `matches` for custom detection) |
| `create_writer()` / `create_reader(data)` | Create a writer / reader |
| `destroy_writer(w)` / `destroy_reader(r)` | Destroy |
| `matches(data)` / `validate(data)` | Format detection / structural validation; the default validation failure code is `om_err_decode_failed` |

### Encoder registry

| Interface | Description |
|------|------|
| `codec_registry::instance()` | Singleton |
| `register_codec(c)` | Register a custom encoder; rejects nullptr, and re-registering the same pointer is idempotent (`count()` unchanged) |
| `detect(data)` | Detect format via each encoder's `matches` |
| `get(idx)` / `count()` | Get encoder by index / count |
| `get_codec(fmt_idx)` | Get encoder by `codec_index` |
| `detect_codec(data)` | Detect automatically and return the encoder |

`codec_index`: `json=0` / `protobuf=1` / `flatbuffer=2`.

### The three built-in encoders

| Encoder | Format identifier | Field identification |
|--------|---------|------------|
| `json_codec` | first character `{` | Field name |
| `protobuf_codec` | none (determined by wire structure) | Field number = write order |
| `flatbuffer_codec` | file_identifier `LCFB` | Field number = write order |

JSON reads and writes by field name; Protobuf / FlatBuffers do not rely on key names — they assign field numbers by write order and advance in the same order when reading, so any key names (including non-ECS data) round-trip correctly. For long-term archives, do not reorder or delete existing fields; new fields should be appended at the end.

FlatBuffers have a nesting depth limit of 64 (exceeding it sets an error); `skip_value` skips the current value (including nested objects / arrays); the encoded width of array elements can be declared explicitly with `set_element_size`, defaulting to the maximum scalar width among the elements so mixed-width scalar vectors are not truncated.

### json_writer interface

Global namespace.

| Interface | Description |
|------|------|
| `json_writer(reserve, pretty)` | Construct, preallocates the buffer, optional pretty output |
| `begin_object()` / `end_object()` | Object |
| `begin_array()` / `end_array()` | Array |
| `key(k)` | Key |
| `value(v)` | Value (string / int / uint / float / double / bool) |
| `null()` | null value |
| `raw_value(json)` | Embed a raw JSON fragment |
| `string()` / `take()` | Take the result |

### json_reader interface

Global namespace.

| Interface | Description |
|------|------|
| `json_reader(src)` | Construct, pass in a JSON string |
| `enter_object()` / `exit_object()` | Enter / exit an object |
| `enter_array()` / `exit_array()` | Enter / exit an array |
| `next_key()` | Next key (empty means end) |
| `next_element()` / `end_element()` | Array iteration |
| `read_int32()` / `read_uint32()` / `read_int64()` / `read_uint64()` | Read integers |
| `read_double()` / `read_bool()` / `read_string()` | Read other scalars |
| `read_raw_value()` | Read a raw JSON fragment |
| `skip_value()` | Skip the current value |
| `has_error()` / `last_error()` / `clear_error()` | Error state |

### Tolerance for deviations in hand-written JSON

`json_reader` accepts common non-standard forms, but structural errors are always rejected:

| Deviation | Example | Supported |
|------|------|------|
| Extra whitespace | `{ "a" : 1 }` | ✓ |
| Single-quoted strings | `{'a':'x'}` | ✓ |
| Block comments | `{"a":1/* c */}` | ✓ |
| Line comments | `{"a":1}` followed by `// c` | ✓ |
| Leading `+` on numbers | `{"a":+1}` | ✓ |
| Trailing decimal point on numbers | `{"a":1.}` | ✓ |
| Trailing commas | `{"a":1,}` / `[1,2,]` | ✗ |
| Missing commas between values | `{"a":1 "b":2}` / `[1 2]` | ✗ |
| Unclosed objects / arrays | `{"a":1` / `[1,2` | ✗ |
| Partially parsed numbers | `1e` / `1e+` / `1.2.3` | ✗ |
| Other characters following a keyword | `trueX` / `nullary` | ✗ |

Numbers must be consumed completely — a partial parse sets an error; object / array values must be separated by commas; `true` / `false` / `null` must be followed by a delimiter (`,` `]` `}` space `\t` `\r` `\n`) or the end of the string. The existing tolerances — comments, single quotes, leading `+`, `1.` — are unchanged.

### Reflection field layer (field_codec)

The three formats share the same reflection field implementation.

| Field type | Handling |
|---------|---------|
| Primitive types (int / float / bool / string) | Read and write directly |
| Nested object | Recursively enter the sub-object |
| Array field | Read and write element by element |
| Registered enum | Read and write as the underlying integer |

| Interface | Description |
|------|------|
| `to_archive(w, obj)` / `from_archive(r, obj)` | Reflected object ↔ encoder read/write |
| `has_json_serialize<T>` / `has_json_deserialize<T>` | Concept: the type provides `to_json` / `from_json` |
| `is_reflected<T>()` / `is_type_reflected(tid)` | Reflection registration queries |

Narrow integer fields (`int8` / `uint8` / `int16` / `uint16`) are range-checked on load; out-of-range values are rejected with `om_err_decode_failed` (not truncated); registered enums are checked the same way as their underlying integer. Field matching first matches literal names exactly, then falls back to `f1` / `f2` number aliases, so reordered fields and literal `fN` names both land correctly.

### Cross-language schema export

| Interface | Description |
|------|------|
| `serialize::schema_export::to_proto<Ts...>()` | proto3 schema text |
| `serialize::schema_export::to_fbs<Ts...>()` | FlatBuffers schema text (file_identifier `LCFB`) |

Field numbering convention: root `version` / `engine` / `meta` / `cv` / `entities` / `components` = f1..f6; entity `i` / `v` / `f` / `t` / `l` / `g` = f1..f6; component entry `i` / `v` / `d` = f1..f3; component tables are numbered in registration order.

Exported field names are sanitized and deduplicated, with a numeric suffix appended on collision (e.g. `a_b` / `a_b_2`). FlatBuffers scalars map by actual width: `int8`→`byte`, `int16`→`short`, `int32`→`int`, `uint8`→`ubyte`, `uint16`→`ushort`, `uint32`→`uint`, `int64`→`long`, `uint64`→`ulong`; unknown types are explicitly marked rather than silently defaulted.

### Primitive usage example

```cpp
#include "serialization/manager.hpp"
#include <string>
#include <string_view>

void codec_demo()
{
    // Use encoders directly
    protobuf_codec pc;
    archive_writer* w = pc.create_writer();
    w->begin_object();
    w->key("version"); w->write_u32(42);
    w->key("name");    w->write_string("hello");
    w->end_object();
    std::string data = w->take();
    pc.destroy_writer(w);

    archive_reader* r = pc.create_reader(data);
    if (r->enter_object()) {
        std::string decoded;
        std::string_view k;
        while (!(k = r->next_key()).empty()) {
            if (k == "f1") { decoded += std::to_string(r->read_u32()); }
            else if (k == "f2") { decoded.append(r->read_string_view()); }
            else { r->skip_value(); }
        }
    }
    pc.destroy_reader(r);

    // Detect format automatically
    const archive_codec* codec = detect_codec(data);
    (void)codec;

    // Register a custom codec implementing archive_codec
    // codec_registry::instance().register_codec(my_codec_ptr);
}
```

## Full Archives (ECS World)

### Component payload conventions

| Component type | Serialization method | Requirement |
|---------|-----------|------|
| Provides `to_json()` / `from_json()` | Native JSON value | Both methods provided as a pair |
| Registered reflection | Write typed fields in reflected field order | Field number = declaration order |
| trivially copyable and not reflected | Raw bytes | None |
| Other | Empty payload (skipped on load) | — |

### Full archive interface

After binding `ecs::manager`, save / load through the manager; advanced configuration such as version, filters, and load strategy is accessed via `world()` on the underlying `full_archive`.

| Interface | Description |
|------|------|
| `manager(ecs::manager& world)` | Bind an ECS world |
| `world()->register_components<Ts...>()` | Register component types (idempotent); the order must match on the saving and loading sides |
| `save_world(out)` / `save_world_to_file(path)` | Full save |
| `load_world(data)` / `load_world_from_file(path)` | Full load, detects format automatically |
| `set_world_metadata(key, value)` | Write metadata |
| `world_schema_proto()` / `world_schema_fbs()` | Generate `.proto` / `.fbs` from the registry |
| `world()` | Advanced configuration: `set_archive_version` / `set_engine_version` / `set_filter` / `set_load_mode` / `set_load_policy` / `set_progress_callback` / `component_schema()` / `limits()` / `last_stats()` |

Full-archive loading likewise performs a structural validation (`codec->validate`) after format detection and before decoding; structurally corrupted payloads are rejected as a whole before decoding, with error code `om_err_decode_failed`.

### Usage example

```cpp
#include "serialization/manager.hpp"
#include "ecs/manager.hpp"
#include <cstdio>
#include <string>

struct Position { float x, y, z; };
struct Velocity { float dx, dy, dz; };

void world_demo()
{
    ecs::manager mgr;
    auto e1 = mgr.create_entity();
    mgr.add(e1, Position{1.0f, 2.0f, 3.0f});
    mgr.get_entity_state_by_index(e1.index()).tag = 5;

    serialize::manager saver(mgr);
    saver.world()->register_components<Position, Velocity>();
    saver.set_world_metadata("author", "dev");
    saver.set_checksum(false).set_format(serialize::archive_format::protobuf);

    std::string data;
    if (auto e = saver.save_world(data); !e)
    {
        std::fprintf(stderr, "save failed: %u\n", e.code());
        return;
    }

    ecs::manager mgr2;
    serialize::manager loader(mgr2);
    loader.world()->register_components<Position, Velocity>();
    if (auto e = loader.load_world(data); !e)
    {
        std::fprintf(stderr, "load failed: %u\n", e.code());
        return;
    }

    std::string proto = loader.world_schema_proto();
    std::string fbs   = loader.world_schema_fbs();
    (void)proto; (void)fbs;
}
```

### Archive representation

Root structure of the JSON format:

```json
{
  "version": 1,
  "engine": 0,
  "meta": {"author": "dev"},
  "cv": {"Hp": 2},
  "entities": [{"i": 1, "v": 1, "f": 0, "t": 5, "l": 0, "g": 0}],
  "components": {"Hp": [{"i": 1, "v": 1, "d": {"c": 42, "m": 100}}]}
}
```

- `version` / `engine`: archive / engine version; a higher version is rejected on load
- `meta` / `cv`: metadata / component version table (nested objects); `cv` only records versions and does not migrate fields or reject component-version mismatches automatically; applications migrate old data after loading
- `entities`: entity table; `i` index, `v` version, `f` / `t` / `l` / `g` are flags / tag / layer / group_id
- `components`: component table, keys are type names, elements are `i` / `v` / `d`
- `d`: component payload (same as "Component Payload Rules" section)
- Official JSON values: `NaN` / `Infinity` are mapped to `null` and read back as default values

Component blocks in JSON archives are dispatched by type name, so reordering blocks still lands them correctly; unknown or duplicate component keys are rejected under `strict` and skipped (counted in `skipped_count`) under `best_effort`. Protobuf / FlatBuffers dispatch by field number in write order.

Coverage: live entities (including entities without components), all entity state fields, all registered template components, trivially-destructible runtime def components, metadata and component version tables; transient queues and system tables are out of scope. The object representation of non-trivially-destructible def components cannot be persisted directly as bytes; saving explicitly returns an unsupported error.

### Safety limits

`safety_limits` controls load limits, modified via `m.world()->limits()` or `m.objects().limits`.

| Field | Default value | Description |
|------|--------|------|
| `max_file_size` | 256 MB | Maximum bytes per file |
| `max_string_length` | 16 MB | Maximum length of a single string |
| `max_array_elements` | 10,000,000 | Maximum number of array elements |
| `max_object_fields` | 65536 | Maximum number of object fields |
| `max_depth` | 64 | Maximum JSON nesting depth |
| `max_entity_count` | 10,000,000 | Maximum number of entities |

`max_file_size` constrains both string and file loading entries, rejecting excess with `om_err_capacity_exceeded`; `max_array_elements` constrains the element count of object arrays and component arrays, rejecting excess with `om_err_capacity_exceeded`.

### Type names and reference field registration

Across compilers `typeid(T).name()` is not consistent; use stable names to guarantee portability.

| Interface | Description |
|------|------|
| `register_type_name<T>(stable_name)` | Register a stable name for type T (`nullptr` safely ignored) |
| `register_type_name_checked<T>(stable_name)` | Same, returns an `operating_message`: `nullptr` → `om_err_null_pointer`, same-name-different-type conflict → `om_err_invalid_argument` |
| `register_type_alias<T>(old_name)` | Register an old-name alias (old name → T, `nullptr` safely ignored) |
| `register_type_alias_checked<T>(old_name)` | Same, returns an `operating_message` (error codes as for checked name registration) |
| `lookup_type_name(type_id)` / `lookup_type_id(name)` | Name ↔ id lookup |
| `register_entity_field<T>(field_name)` | Register an entity reference field (entity scalar or entity array; remapped automatically on load), returns an `operating_message`: `nullptr` → `om_err_null_pointer`, field not found → `om_err_not_found`, field not of `ecs::entity` or a valid entity array type → `om_err_invalid_argument` |
| `register_enum<T>()` / `lookup_enum_underlying(type_id)` | Enum underlying type registration / lookup |

Types without a registered stable name and without reflection fall back to `typeid(T).name()`, which is unstable across compilers/platforms and is only a fallback; always register a stable name for cross-platform archives.

### Selective filtering and single-entity save

| Interface | Description |
|------|------|
| `serialize::serialize_filter::by_layer(l)` | Keep only the specified layer |
| `serialize::serialize_filter::by_tag(t)` | Keep only the specified tag |
| `serialize::serialize_filter::by_group(g)` | Keep only the specified group |
| `serialize::serialize_filter::by_flags(mask, value)` | `(flags & mask) == value` |
| `serialize::serialize_filter::by_entities(ids)` | Keep only whitelisted indices; narrowing to a single entity is a single-entity save |

Multiple conditions are combined with AND, applied via `m.world()->set_filter(&filter)`.

### Load modes

| Mode | Behavior |
|------|------|
| `serialize::load_mode::replace` | Calls `manager::clear()` first, then rebuilds in archive index order; restores the original world on failure (default) |
| `serialize::load_mode::append` | Keeps existing entities and appends the load (order not preserved) |
If `append` loading fails, entities and components created by that attempt are rolled back while existing entities remain unchanged; side effects of external callbacks are outside the rollback scope. `replace` preserves the original world on failure (restored to its pre-load state); this requires every component in the original world to be serializable, otherwise the load is rejected with `om_err_unsupported_operation` before clearing and the world is unchanged.

### Archive metadata

`set_metadata(key, value)` stores custom key-value pairs, written into `meta` on save and restored after a fully successful load; `get_metadata(key)` / `all_metadata()` read them back. `set_metadata` returns an `operating_message` and rejects an empty key with `om_err_invalid_argument`. `set_world_metadata(key, value)` rejects a `nullptr` key or value with `om_err_null_pointer` and an empty key with `om_err_invalid_argument`.

### Load policy

`strict` (default) fails on the first error; `best_effort` skips corrupted components and continues, with the skip count recorded in `last_stats().skipped_count`. When a user `from_json` returns a bool-convertible value, `false` is treated as a load failure (`strict` rejects, `best_effort` skips and counts); a `void` return is treated as success. Under `strict`, a component referencing an unknown entity (remap failure) is rejected, consistent with def components. `best_effort` supports JSON only; other formats are rejected at the load entry with `om_err_unsupported_operation`.

### Checksum and encryption

Saving applies transforms in the order `checksum → compression → encryption → on_save`; loading applies them in strict reverse order.

| Interface | Description |
|------|------|
| `manager::set_checksum(b)` (`set_checksum_enabled(b)` on `full_archive`) | Enable (default) / disable CRC32C checksum; when enabled, an 8-byte `LCCS` prefix is prepended to the data |
| `set_encryption(encrypt_fn, decrypt_fn)` | Encryption / decryption function pair, `std::string(*)(const std::string&)` |

Compatible with data that has no checksum enabled: data without the `LCCS` prefix is processed as-is. To have an external tool read the format identifier, call `set_checksum_enabled(false)` first.

### Compression and transform hooks

| Interface | Description |
|------|------|
| `set_compression(compress_fn, decompress_fn)` | Compress after saving, decompress before loading |
| `manager::set_save_transform(cb)` / `manager::set_load_transform(cb)` | Custom transform after save / before load, `void(*)(std::string&)` |

Safety utilities provide `rle_compress` / `rle_decompress`.

Compression is symmetric: once a decompression callback (`decompress_fn`) is configured, the load side always decompresses before validating/decoding, without sniffing the payload's leading bytes; the checksum sits inside the compression envelope. Compressed output beginning with magic such as `LCCS` still round-trips correctly.

### Progress callback and statistics

| Interface | Description |
|------|------|
| `set_progress_callback(cb)` | `void(*)(size_t current, size_t total)` |
| `last_stats()` | `serialize_stats`: `entity_count` / `total_bytes` / `archive_version` / `skipped_count` / `per_type` (component count and bytes per type) |

Statistics are reset on a failed save; `archive_version` is reset to zero on a failed load. `per_type.bytes` records the actual payload byte count for that type.

## Notes

| Incorrect practice | Problem | Correct practice |
|---------|------|---------|
| No `to_json` / `from_json` provided, and not reflected, not trivially copyable | Payload is empty, loading is skipped | Provide both methods, register reflection, or ensure trivially copyable |
| `to_json` and `from_json` fields inconsistent | Data loss | Keep fields consistent on both sides |
| Component types or order registered for save and load differ (Protobuf / FlatBuffers) | Component table fields misaligned | `register_components` consistent on both sides; JSON dispatches by name and is unaffected by order |
| Loading across compilers without registering a stable name | Type names do not match | Register a stable name with `register_type_name` |
| `load_array<U>` after `save_array<T>` (T/U identical layout, different types) | Silently reinterpreted as U, no error | Caller keeps save/load types consistent |
| Component contains an entity reference field that is not registered | The reference points to an old index | Register with `register_entity_field<T>(field_name)` |
| Calling `register_entity_field` on a non-`ecs::entity` field | Registration rejected (`om_err_invalid_argument`) | Register only entity-typed fields |
| Loading an archive newer than the current version | Version check fails | Raise `set_archive_version` or downgrade the archive |
| Version mismatch | Load fails | Keep `set_archive_version` consistent on the saving and loading sides |
| Reading the format identifier directly with checksum enabled | The first 8 bytes are `LCCS` | Call `set_checksum_enabled(false)` first, or use `detect_codec` |
| `replace` loading into a manager that has signals | Old entities are destroyed and trigger signals | Expected behavior; take care to clean up signal slots |
| `create_writer` / `create_reader` without `destroy_*` | Memory leak | Destroy immediately after use |
| Reading Protobuf / FlatBuffers by field name | Reads return numbered keys | Iterate with `f1` / `f2` / ... |
| `read_string_view` view outlives the source buffer | Dangling pointer | Keep the source buffer alive |