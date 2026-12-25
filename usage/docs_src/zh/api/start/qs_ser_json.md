---
id: qs_ser_json
title: "序列化示例 1：JSON 对象与错误处理"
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

本例演示使用全局反射表登记类型字段、配置 `serialize::manager` 格式与校验开关、保存/加载单个对象，以及损坏载荷下的错误码返回与目标对象保护。

## 接口速览

| 接口 | 作用 |
|---|---|
| `reflect::global()` | 返回全局共享反射注册表，序列化默认从其中查找字段信息。 |
| `register_type_only<T>(name)` / `register_member_runtime<T>(...)` | 在全局注册表登记类型名称与成员字段。 |
| `ser.set_format(fmt)` / `ser.set_checksum(on)` | 链式设置输出格式（`json`、`protobuf`、`flatbuffer`）与是否写入校验。 |
| `ser.save_object(out, obj)` | 把对象序列化到字符串 `out`，返回 `operating_message`。 |
| `ser.load_object(data, obj)` | 从字符串 `data` 加载对象（自动识别格式），返回 `operating_message`。 |

## 完整示例

头文件：`serialization/manager.hpp`。以下程序为完整示例，已在本机编译并运行通过：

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
        std::printf("失败: %s\n", label);
        std::exit(1);
    }
}

int main()
{
    // 序列化读取全局反射表 reflect::global()
    reflect::global().register_type_only<item_data>("item_data");
    reflect::global().register_member_runtime<item_data>("item_data", "id", &item_data::id);
    reflect::global().register_member_runtime<item_data>("item_data", "price", &item_data::price);
    reflect::global().register_member_runtime<item_data>("item_data", "title", &item_data::title);

    serialize::manager ser;
    ser.set_format(serialize::archive_format::json).set_checksum(true);

    item_data sword{1001, 19.5f, "iron_sword"};
    std::string buffer;

    check(ser.save_object(buffer, sword).ok(), "对象保存为 JSON");
    check(!buffer.empty(), "JSON 文本非空");
    std::printf("JSON 文本: %s\n", buffer.c_str());

    // 加载接口自动识别格式
    item_data loaded{0, 0.0f, ""};
    check(ser.load_object(buffer, loaded).ok(), "从 JSON 文本加载对象");
    check(loaded.id == 1001, "id 还原一致");
    check(loaded.price == 19.5f, "price 还原一致");
    check(loaded.title == "iron_sword", "title 还原一致");

    // 损坏数据返回错误码，不会抛出异常或崩溃
    item_data untouched{77, 1.0f, "keep"};
    operating_message bad = ser.load_object("this is not a valid archive", untouched);
    check(!bad.ok(), "损坏载荷返回失败");
    std::printf("损坏载荷错误码: %d\n", bad.code());
    check(untouched.id == 77 && untouched.title == "keep", "失败后目标对象未被破坏");

    std::printf("对象序列化示例通过\n");
    return 0;
}
```

## 使用要点

- 序列化模块不抛异常，失败一律通过返回的 `operating_message` 报告，`.code()` 可获取具体错误码。
- 保存开启 `set_checksum(true)` 后，载荷损坏或内容被篡改时 `load_object` 直接失败返回错误码。
- 反序列化失败时目标对象保持调用前的值，不会被写入半截数据。

## 相关页面

[快速上手](quickstart)、[序列化示例 2：多格式、数组与文件](qs_ser_fmt)、[序列化示例 3：ECS 整世界存档](qs_ser_world)、[Serialization 序列化](serialization)、[Reflection 使用](reflection_usage)、[operating_message](operating_message)。
