---
id: qs_ser_fmt
title: "Serialization Example 2: Formats, Arrays & Files"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 8
icon: S
header: serialization/manager.hpp
---

This example switches among all three serialization formats with auto-detected loading, serializes `dense<T>` contiguous arrays, and persists objects directly to and from disk files.

## API Overview

| Interface | Purpose |
|---|---|
| `serialize::archive_format` | Enum values `json`, `protobuf`, `flatbuffer` passed to `set_format`. |
| `ser.save_array(out, ptr, count)` | Serialize `count` elements starting at `ptr` as an array payload. |
| `ser.load_array(data, dense)` | Load an array payload into a `dense<T>` container (`include/part/dense.hpp`). |
| `ser.save_object_to_file(path, obj)` | Save an object in the current format to file `path`; returns `operating_message`. |
| `ser.load_object_from_file(path, obj)` | Read a file and restore `obj` with automatic format detection. |

## Complete Example

Header: `serialization/manager.hpp`. The following complete program was compiled and run locally:

```cpp
#include "serialization/manager.hpp"
#include "part/dense.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>

struct point_record
{
    int x;
    int y;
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
    reflect::global().register_type_only<point_record>("point_record");
    reflect::global().register_member_runtime<point_record>("point_record", "x", &point_record::x);
    reflect::global().register_member_runtime<point_record>("point_record", "y", &point_record::y);

    serialize::manager ser;

    // Switch between three archive formats; loading auto-detects the format
    const serialize::archive_format formats[] =
    {
        serialize::archive_format::json,
        serialize::archive_format::protobuf,
        serialize::archive_format::flatbuffer
    };

    for (serialize::archive_format fmt : formats)
    {
        ser.set_format(fmt);
        std::string data;
        point_record src{12, -34};
        check(ser.save_object(data, src).ok(), "save in selected format");

        point_record dst{0, 0};
        check(ser.load_object(data, dst).ok(), "load with format auto-detection");
        check(dst.x == 12 && dst.y == -34, "fields restored intact");
        std::printf("format %d size %zu bytes\n", static_cast<int>(fmt), data.size());
    }

    // Array serialization and file persistence
    ser.set_format(serialize::archive_format::protobuf).set_checksum(true);

    dense<point_record> points{{1, 2}, {3, 4}, {5, 6}};

    std::string arr_bin;
    check(ser.save_array(arr_bin, points.data(), points.size()).ok(), "save array payload");

    dense<point_record> loaded_arr;
    check(ser.load_array(arr_bin, loaded_arr).ok(), "load array payload");
    check(loaded_arr.size() == 3, "array length is 3");
    check(loaded_arr[2].x == 5 && loaded_arr[2].y == 6, "last element matches");

    const std::string path = "lcf_quickstart_point.bin";
    point_record disk_src{88, 99};
    check(ser.save_object_to_file(path, disk_src).ok(), "save object to file");

    point_record disk_dst{0, 0};
    check(ser.load_object_from_file(path, disk_dst).ok(), "load object from file");
    check(disk_dst.x == 88 && disk_dst.y == 99, "file round-trip matches");
    std::remove(path.c_str());

    std::printf("Multi-format and array serialization example passed\n");
    return 0;
}
```

## Usage Notes

- File APIs take `std::string` paths; the example cleans up temporary files with `std::remove`.
- `dense<T>` supports initializer-list construction, and `.data()` with `.size()` plugs directly into `save_array`.
- `load_object` reads objects saved in `json`, `protobuf`, or `flatbuffer` as long as field layouts match.

## See Also

[Quick Start](quickstart), [Serialization Example 1: JSON Objects & Error Handling](qs_ser_json), [Serialization Example 3: ECS World Archive](qs_ser_world), [serialization](serialization), [dense](dense).
