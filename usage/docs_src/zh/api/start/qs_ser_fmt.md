---
id: qs_ser_fmt
title: "序列化示例 2：多格式、数组与文件"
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

本例演示三种序列化格式之间的切换与自动识别加载、`dense<T>` 连续容器数组的批量存取，以及对象直接写入与读取磁盘文件的接口。

## 接口速览

| 接口 | 作用 |
|---|---|
| `serialize::archive_format` | 枚举取值 `json`、`protobuf`、`flatbuffer`，传给 `set_format` 切换。 |
| `ser.save_array(out, ptr, count)` | 把指针 `ptr` 起始的 `count` 个元素序列化为数组载荷。 |
| `ser.load_array(data, dense)` | 从载荷加载数组到 `dense<T>` 容器（`include/part/dense.hpp`）。 |
| `ser.save_object_to_file(path, obj)` | 把对象按当前格式保存到文件 `path`，返回 `operating_message`。 |
| `ser.load_object_from_file(path, obj)` | 读取文件内容并自动识别格式恢复到 `obj`。 |

## 完整示例

头文件：`serialization/manager.hpp`。以下程序为完整示例，已在本机编译并运行通过：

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
        std::printf("失败: %s\n", label);
        std::exit(1);
    }
}

int main()
{
    reflect::global().register_type_only<point_record>("point_record");
    reflect::global().register_member_runtime<point_record>("point_record", "x", &point_record::x);
    reflect::global().register_member_runtime<point_record>("point_record", "y", &point_record::y);

    serialize::manager ser;

    // 同一份代码在三种格式之间切换，加载端自动识别格式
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
        check(ser.save_object(data, src).ok(), "按当前格式保存");

        point_record dst{0, 0};
        check(ser.load_object(data, dst).ok(), "自动识别格式加载");
        check(dst.x == 12 && dst.y == -34, "字段值完整还原");
        std::printf("格式 %d 字节数 %zu\n", static_cast<int>(fmt), data.size());
    }

    // 数组序列化与文件落盘
    ser.set_format(serialize::archive_format::protobuf).set_checksum(true);

    dense<point_record> points{{1, 2}, {3, 4}, {5, 6}};

    std::string arr_bin;
    check(ser.save_array(arr_bin, points.data(), points.size()).ok(), "保存数组载荷");

    dense<point_record> loaded_arr;
    check(ser.load_array(arr_bin, loaded_arr).ok(), "加载数组载荷");
    check(loaded_arr.size() == 3, "数组长度正确");
    check(loaded_arr[2].x == 5 && loaded_arr[2].y == 6, "末元素内容正确");

    const std::string path = "lcf_quickstart_point.bin";
    point_record disk_src{88, 99};
    check(ser.save_object_to_file(path, disk_src).ok(), "对象写入文件");

    point_record disk_dst{0, 0};
    check(ser.load_object_from_file(path, disk_dst).ok(), "从文件读取对象");
    check(disk_dst.x == 88 && disk_dst.y == 99, "文件往返内容一致");
    std::remove(path.c_str());

    std::printf("多格式与数组序列化示例通过\n");
    return 0;
}
```

## 使用要点

- 文件接口接收 `std::string` 路径，示例结束后用标准库 `std::remove` 清理临时文件。
- `dense<T>` 支持初始化列表构造，`.data()` 与 `.size()` 可直接传给 `save_array`。
- 只要字段类型一致，`json`、`protobuf`、`flatbuffer` 三种格式保存的对象都能被 `load_object` 正确读回。

## 相关页面

[快速上手](quickstart)、[序列化示例 1：JSON 对象与错误处理](qs_ser_json)、[序列化示例 3：ECS 整世界存档](qs_ser_world)、[Serialization 序列化](serialization)、[dense](dense)。
