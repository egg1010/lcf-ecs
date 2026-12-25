---
id: qs_ser_json
title: "Serialization Example 1: JSON Objects & Error Handling"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 7
icon: S
header: serialization/manager.hpp
---

This example registers fields in the global reflection table, configures `serialize::manager` format and checksums, saves and loads an object, and verifies error-code handling on corrupted input.

## API Overview

| Interface | Purpose |
|---|---|
| `reflect::global()` | Return the shared global reflection registry, which serialization reads by default. |
| `register_type_only<T>(name)` / `register_member_runtime<T>(...)` | Register a type name and its member fields in the global registry. |
| `ser.set_format(fmt)` / `ser.set_checksum(on)` | Chain-configure the output format (`json`, `protobuf`, `flatbuffer`) and checksum flag. |
| `ser.save_object(out, obj)` | Serialize an object into string `out`; returns `operating_message`. |
| `ser.load_object(data, obj)` | Load an object from string `data` (format auto-detected); returns `operating_message`. |

## Complete Example

Header: `serialization/manager.hpp`. The following complete program was compiled and run locally:

```cpp
#include "serialization/manager.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>

struct item_data
{
    int id;
    float price;
    std::string title;
};

void check(bool ok, const char* label)
{
    if (!ok)
    {
        std::printf("failed: %s\n", label);
        std::exit(1);
    }
}

int main()
{
    // Serialization reads the global reflection table reflect::global()
    reflect::global().register_type_only<item_data>("item_data");
    reflect::global().register_member_runtime<item_data>("item_data", "id", &item_data::id);
    reflect::global().register_member_runtime<item_data>("item_data", "price", &item_data::price);
    reflect::global().register_member_runtime<item_data>("item_data", "title", &item_data::title);

    serialize::manager ser;
    ser.set_format(serialize::archive_format::json).set_checksum(true);

    item_data sword{1001, 19.5f, "iron_sword"};
    std::string buffer;

    check(ser.save_object(buffer, sword).ok(), "save object to JSON");
    check(!buffer.empty(), "JSON text is non-empty");
    std::printf("JSON: %s\n", buffer.c_str());

    // Load auto-detects the archive format
    item_data loaded{0, 0.0f, ""};
    check(ser.load_object(buffer, loaded).ok(), "load object from JSON");
    check(loaded.id == 1001, "id restored");
    check(loaded.price == 19.5f, "price restored");
    check(loaded.title == "iron_sword", "title restored");

    // Corrupted input returns an error code instead of throwing or crashing
    item_data untouched{77, 1.0f, "keep"};
    operating_message bad = ser.load_object("this is not a valid archive", untouched);
    check(!bad.ok(), "corrupted payload returns failure");
    std::printf("corrupted payload error code: %d\n", bad.code());
    check(untouched.id == 77 && untouched.title == "keep", "target object stays untouched on failure");

    std::printf("Object serialization example passed\n");
    return 0;
}
```

## Usage Notes

- Serialization does not throw exceptions; failures are reported via `operating_message` with details in `.code()`.
- With `set_checksum(true)` enabled, corrupted or altered payloads are rejected by `load_object` with an error code.
- When deserialization fails, the destination object keeps its prior values instead of partial data.

## See Also

[Quick Start](quickstart), [Serialization Example 2: Formats, Arrays & Files](qs_ser_fmt), [Serialization Example 3: ECS World Archive](qs_ser_world), [serialization](serialization), [reflection_usage](reflection_usage), [operating_message](operating_message).
