---
id: serialization
title: "序列化 — 对象与 ECS 世界存档"
band: api
group: serialization
group_title: "Serialization 序列化"
group_title_en: "Serialization"
band_title: "库接口"
band_title_en: "Library API"
order: 0
icon: S
header: "serialization/manager.hpp serialization/archive/full_archive.hpp serialization/archive/payload_codec.hpp serialization/base/model.hpp serialization/codec/type_registry.hpp"
---
命名空间 `serialize`（类型与字段注册在 `reflect` 命名空间）。可失败接口返回 `operating_message`，空对象表示成功（可隐式转 `bool` 判断）。

模块分两部分。**对象与数组序列化**不依赖 ECS，可序列化任意数据类型；**整存档**在绑定 `ecs::manager` 后枚举实体与组件。两者共用同一份字段层与编解码原语，统一经 `serialize::manager` 调用。

| 能力 | 说明 |
|------|------|
| 统一入口 | 一次引入序列化与全部子能力 |
| 通用对象序列化 | 单对象 / 对象数组，不依赖 ECS |
| 完整 ECS 存档 | 实体与组件的保存 / 加载门面 |
| 存档模型 | header / metadata / 实体重映射 / 安全限制 / 格式与模式枚举 |
| 字段层 | 反射字段 ↔ 编码器，格式分派与变换链 |
| 类型登记 | 稳定类型名、类型工厂表、枚举与实体引用字段注册 |
| 实体枚举与重建 | 运行期枚举实体、索引保序重建 |
| 选择性过滤 | 按条件筛选存档内容 |
| 统计与导出 | 统计信息、跨语言 schema 导出 |
| 编码器 | 抽象接口 + JSON / Protobuf / FlatBuffers |
| 安全工具 | 安全限制、base64 / RLE / CRC32C |

> 线程契约：模块本身单线程，不做内部同步；类型登记与存档读写须在同一线程内调用。跨线程访问时由调用方自行加锁，或经 thread 模块串行化。

## 快速上手

```cpp
#include "serialization/manager.hpp"
#include "reflection/core/storage.hpp"
#include <string>

struct item { int id; float weight; };

int main()
{
    // 参与序列化的类型与字段需注册到全局反射表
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

整存档在构造时绑定 `ecs::manager`，随后 `save_world` / `load_world`；详细用法见下文「整存档」一节。

## 通用对象序列化（不依赖 ECS）

### 载荷约定

| 数据类型 | 序列化方式 | 要求 |
|---------|-----------|------|
| 提供 `to_json()` / `from_json()` | 原生 JSON 值 | 两方法成对提供 |
| 已注册反射（`add_field` / `add_fields`） | 遍历字段生成对象 / 数组 | 字段为基本类型、`std::string`、嵌套对象、数组或已注册枚举 |
| trivially copyable 且未反射 | 原始字节（JSON 格式下为 base64 字符串） | 无 |
| 其他 | 空载荷（加载时跳过） | — |

字节载荷加载（JSON 格式下为 base64 字符串）：base64 严格解码，含非法字符即置错，不再静默跳过；解码字节数与期望尺寸不符时返回空视图，由加载策略（`strict` / `best_effort`，见下文「加载策略」）处置，不置解析错误；期望尺寸大于 0 而值不是字符串时拒绝读取。

### manager 接口

命名空间 `serialize`。序列化统一入口，可失败接口返回 `operating_message`（空对象表示成功）。构造时可选注入 `ecs::manager` 以启用整存档。

| 接口 | 说明 |
|------|------|
| `manager()` | 构造，用于对象与数组序列化 |
| `manager(ecs::manager& world)` | 构造并绑定 ECS 世界，可整存档 |
| `set_format(fmt)` | 输出格式，默认 `json` |
| `set_checksum(on)` | CRC32C 校验开关 |
| `set_checksum_required(required)` | 强制要求校验；已绑定 world 时同步到 world |
| `has_world()` | 是否已绑定 ECS world |
| `set_compression(c, d)` / `set_encryption(e, d)` | 压缩 / 加密函数对 |
| `set_save_transform(cb)` / `set_load_transform(cb)` | 保存 / 加载变换钩子 |
| `save_object(out, obj)` / `load_object(data, obj)` | 单对象字符串读写 |
| `save_array(out, items, count)` / `load_array(data, dense<T>&)` | 对象数组读写，`items` 为 `const T*` |
| `save_object_to_file(path, obj)` / `load_object_from_file(path, obj)` | 单对象文件读写 |
| `save_array_to_file(path, items, count)` / `load_array_from_file(path, dense<T>&)` | 对象数组文件读写 |
| `save_world(out)` / `save_world_to_file(path)` | 整存档保存，需绑定 world |
| `load_world(data)` / `load_world_from_file(path)` | 整存档加载，自动检测格式 |
| `set_world_metadata(key, value)` | 整存档元数据；`nullptr` 键/值拒绝（`om_err_null_pointer`），空键拒绝（`om_err_invalid_argument`） |
| `world_schema_proto()` / `world_schema_fbs()` | 按注册表生成 `.proto` / `.fbs` |
| `last_stats()` | 上一次存档统计，未绑定 world 返回 nullptr |
| `world()` / `objects()` | 底层 `full_archive` / `object_archive` 访问器 |

`fmt` 为 `serialize::archive_format::json`（默认）/ `protobuf` / `flatbuffer`；加载自动检测格式。对象与数组加载在检测格式后、解码前先做结构校验（`codec->validate`），结构损坏的载荷整体拒绝，错误码 `om_err_decode_failed`。字符串加载（`load_object` / `load_array` / `load_world`）在解码前先校验载荷尺寸，超过 `max_file_size` 以 `om_err_capacity_exceeded` 拒绝，与文件加载一致。

### 使用示例

序列化读取 `reflect::global()` 的注册信息。需要参与序列化的类型和字段必须注册到全局注册表；仅注册到独立的 `reflect::manager` 实例不会被序列化读取。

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

    // 变换链：CRC32C 校验 + RLE 压缩（rle_compress / rle_decompress 位于全局命名空间）
    m.set_checksum(true).set_compression(rle_compress, rle_decompress);
    return loaded.size() == 2 ? 0 : 3;
}
```

### 对象存档表示

JSON 格式的根结构：

```json
{
  "v": 1,
  "items": [
    {"id": 7, "weight": 1.5, "name": "alpha"}
  ]
}
```

- `v`：格式版本
- `items`：对象数组；单对象即长度为 1
- 元素内容按上文「载荷约定」生成（反射类型为对象，原始字节为 base64 字符串）

对象/数组存档不含类型标签：`load_object<U>` / `load_array<U>` 按调用方指定的类型 `U` 重解释数据，类型一致性由调用方保证。布局相同的不同类型（如 `save_array<meters>` 后 `load_array<seconds>`）会被静默重解释而不报错；需要类型安全时由调用方自行校验。

### 编码器抽象接口

以下编码器类型定义在 `part/codec/` 各头文件中，位于**全局命名空间**（不在 `serialize::` 内）。各编码器实现下列接口，与格式无关。

`archive_writer`：

| 接口 | 说明 |
|------|------|
| `begin_object()` / `end_object()` | 对象起止 |
| `begin_array(count)` / `end_array()` | 数组起止 |
| `key(k)` | 字段键 |
| `write_bool(v)` / `write_i32(v)` / `write_u32(v)` / `write_i64(v)` / `write_u64(v)` | 写入整数 |
| `write_f32(v)` / `write_f64(v)` | 写入浮点 |
| `write_string(v)` | 写入字符串 |
| `write_bytes(data, len)` | 写入原始字节 |
| `write_raw(fragment)` | 嵌入已格式化片段 |
| `take()` / `size()` | 取走结果 / 当前长度 |

`archive_reader`：

| 接口 | 说明 |
|------|------|
| `enter_object()` / `leave_object()` | 进入 / 退出对象 |
| `enter_array()` / `leave_array()` | 进入 / 退出数组 |
| `next_element()` / `end_element()` | 数组迭代 |
| `next_key()` | 下一字段键（空表示结束） |
| `read_bool()` / `read_i32()` / `read_u32()` / `read_i64()` / `read_u64()` | 读取整数 |
| `read_f32()` / `read_f64()` | 读取浮点 |
| `read_string_view()` / `read_string()` | 读取字符串（视图 / 拷贝） |
| `read_bytes_view(len)` | 读取字节视图 |
| `set_element_size(size)` | 声明数组元素编码宽度 |
| `skip_value()` | 跳过当前值 |
| `has_error()` / `last_error()` / `peek_type()` | 状态查询 |

`archive_codec`：

| 接口 | 说明 |
|------|------|
| `magic[4]` | 格式标识（可覆写 `matches` 自定义检测） |
| `create_writer()` / `create_reader(data)` | 创建读写器 |
| `destroy_writer(w)` / `destroy_reader(r)` | 销毁 |
| `matches(data)` / `validate(data)` | 格式检测 / 结构校验；默认校验失败码为 `om_err_decode_failed` |

### 编码器注册表

| 接口 | 说明 |
|------|------|
| `codec_registry::instance()` | 单例 |
| `register_codec(c)` | 注册自定义编码器；拒绝 nullptr，同一指针重复注册幂等（`count()` 不变） |
| `detect(data)` | 按各编码器 `matches` 检测格式 |
| `get(idx)` / `count()` | 按索引取编码器 / 数量 |
| `get_codec(fmt_idx)` | 按 `codec_index` 取编码器 |
| `detect_codec(data)` | 自动检测并返回编码器 |

`codec_index`：`json=0` / `protobuf=1` / `flatbuffer=2`。

### 三种内置编码器

| 编码器 | 格式标识 | 字段标识方式 |
|--------|---------|------------|
| `json_codec` | 首字符 `{` | 字段名 |
| `protobuf_codec` | 无（按 wire 结构判定） | 字段编号 = 写入顺序 |
| `flatbuffer_codec` | file_identifier `LCFB` | 字段编号 = 写入顺序 |

JSON 按字段名读写；Protobuf / FlatBuffers 不依赖键名，按写入顺序分配字段编号，读取按同样顺序推进，因此任意键名（含非 ECS 数据）均可正确往返。用于长期存档时不要重排或删除既有字段，新增字段应追加在末尾。

FlatBuffers 嵌套深度上限 64，超限置错；`skip_value` 跳过当前值（含嵌套对象 / 数组）；数组元素宽度可通过 `set_element_size` 显式声明，未声明时取元素中最大标量宽度，混合宽度标量向量不会截断。

### json_writer 接口

全局命名空间。

| 接口 | 说明 |
|------|------|
| `json_writer(reserve, pretty)` | 构造，预分配缓冲、可选美化输出 |
| `begin_object()` / `end_object()` | 对象 |
| `begin_array()` / `end_array()` | 数组 |
| `key(k)` | 键 |
| `value(v)` | 值（string / int / uint / float / double / bool） |
| `null()` | null 值 |
| `raw_value(json)` | 嵌入原始 JSON 片段 |
| `string()` / `take()` | 取结果 |

### json_reader 接口

全局命名空间。

| 接口 | 说明 |
|------|------|
| `json_reader(src)` | 构造，传入 JSON 字符串 |
| `enter_object()` / `exit_object()` | 进入 / 退出对象 |
| `enter_array()` / `exit_array()` | 进入 / 退出数组 |
| `next_key()` | 下一键（空表示结束） |
| `next_element()` / `end_element()` | 数组迭代 |
| `read_int32()` / `read_uint32()` / `read_int64()` / `read_uint64()` | 读取整数 |
| `read_double()` / `read_bool()` / `read_string()` | 读取其他标量 |
| `read_raw_value()` | 读取原始 JSON 片段 |
| `skip_value()` | 跳过当前值 |
| `has_error()` / `last_error()` / `clear_error()` | 错误状态 |

### 用户手写 JSON 偏差容忍

`json_reader` 兼容常见非标准写法，但结构性错误一律拒绝：

| 偏差 | 示例 | 支持 |
|------|------|------|
| 多余空白 | `{ "a" : 1 }` | ✓ |
| 单引号字符串 | `{'a':'x'}` | ✓ |
| 块注释 | `{"a":1/* c */}` | ✓ |
| 行注释 | `{"a":1}` 后跟 `// c` | ✓ |
| 数字前导 `+` | `{"a":+1}` | ✓ |
| 数字尾部小数点 | `{"a":1.}` | ✓ |
| 尾随逗号 | `{"a":1,}` / `[1,2,]` | ✗ |
| 值之间缺少逗号 | `{"a":1 "b":2}` / `[1 2]` | ✗ |
| 未闭合对象 / 数组 | `{"a":1` / `[1,2` | ✗ |
| 部分解析数字 | `1e` / `1e+` / `1.2.3` | ✗ |
| 关键字后接其他字符 | `trueX` / `nullary` | ✗ |

数字必须被完整消费，部分解析置错；对象 / 数组的值之间必须有逗号分隔；`true` / `false` / `null` 之后必须是分隔符（`,` `]` `}` 空格 `\t` `\r` `\n`）或字符串结尾。注释、单引号、前导 `+`、`1.` 等既有宽容保持不变。

### 反射字段层（field_codec）

三种格式共用同一份反射字段实现。

| 字段类型 | 处理方式 |
|---------|---------|
| 基本类型（int / float / bool / string） | 直接读写 |
| 嵌套对象 | 递归进入子对象 |
| 数组字段 | 逐元素读写 |
| 已注册枚举 | 按底层整数读写 |

| 接口 | 说明 |
|------|------|
| `to_archive(w, obj)` / `from_archive(r, obj)` | 反射对象 ↔ 编码器读写 |
| `has_json_serialize<T>` / `has_json_deserialize<T>` | 概念：类型提供 `to_json` / `from_json` |
| `is_reflected<T>()` / `is_type_reflected(tid)` | 反射注册查询 |

窄整型字段（`int8` / `uint8` / `int16` / `uint16`）加载时校验数值范围，越界以 `om_err_decode_failed` 拒绝（不截断）；已注册枚举按底层整型同样校验。字段匹配先按字面名精确匹配，再回退 `f1` / `f2` 编号别名，乱序字段与字面名 `fN` 均正确归位。

### 跨语言 schema 导出

| 接口 | 说明 |
|------|------|
| `serialize::schema_export::to_proto<Ts...>()` | proto3 schema 文本 |
| `serialize::schema_export::to_fbs<Ts...>()` | FlatBuffers schema 文本（file_identifier `LCFB`） |

字段编号约定：根 `version` / `engine` / `meta` / `cv` / `entities` / `components` = f1..f6；实体 `i` / `v` / `f` / `t` / `l` / `g` = f1..f6；组件条目 `i` / `v` / `d` = f1..f3；组件表按注册顺序编号。

导出字段名经标识符清洗后去重，重名追加序号后缀（如 `a_b` / `a_b_2`）。FlatBuffers 标量按实际宽度映射：`int8`→`byte`、`int16`→`short`、`int32`→`int`、`uint8`→`ubyte`、`uint16`→`ushort`、`uint32`→`uint`、`int64`→`long`、`uint64`→`ulong`；未知类型显式标记而非静默兜底。

### 原语使用示例

```cpp
#include "serialization/manager.hpp"
#include <string>
#include <string_view>

void codec_demo()
{
    // 直接使用编码器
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

    // 自动检测格式
    const archive_codec* codec = detect_codec(data);
    (void)codec;

    // 注册自定义编码器（实现 archive_codec 接口的对象指针）
    // codec_registry::instance().register_codec(my_codec_ptr);
}
```

## 整存档（ECS 世界）

### 组件载荷约定

| 组件类型 | 序列化方式 | 要求 |
|---------|-----------|------|
| 提供 `to_json()` / `from_json()` | 原生 JSON 值 | 两方法成对提供 |
| 已注册反射 | 按反射字段顺序写入类型化字段 | 字段编号 = 声明顺序 |
| trivially copyable 且未反射 | 原始字节 | 无 |
| 其他 | 空载荷（加载时跳过） | — |

### 整存档接口

绑定 `ecs::manager` 后经 manager 保存 / 加载；版本、过滤器、加载策略等高级配置经 `world()` 访问底层 `full_archive`。

| 接口 | 说明 |
|------|------|
| `manager(ecs::manager& world)` | 绑定 ECS 世界 |
| `world()->register_components<Ts...>()` | 注册组件类型（幂等），保存与加载两端次序须一致 |
| `save_world(out)` / `save_world_to_file(path)` | 全量保存 |
| `load_world(data)` / `load_world_from_file(path)` | 全量加载，自动检测格式 |
| `set_world_metadata(key, value)` | 写入元数据 |
| `world_schema_proto()` / `world_schema_fbs()` | 按注册表生成 `.proto` / `.fbs` |
| `world()` | 高级配置：`set_archive_version` / `set_engine_version` / `set_filter` / `set_load_mode` / `set_load_policy` / `set_progress_callback` / `component_schema()` / `limits()` / `last_stats()` |

整存档加载同样在检测格式后、解码前先做结构校验（`codec->validate`），结构损坏的载荷在解码前整体拒绝，错误码 `om_err_decode_failed`。

### 使用示例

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

### 存档表示

JSON 格式的根结构：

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

- `version` / `engine`：存档 / 引擎版本，加载时高版本拒绝
- `meta` / `cv`：元数据 / 组件版本表（嵌套对象）；`cv` 仅记录版本，不自动迁移字段或拒绝组件版本差异，旧数据迁移由业务在加载后处理
- `entities`：实体表；`i` 索引、`v` 版本、`f` / `t` / `l` / `g` 为 flags / tag / layer / group_id
- `components`：组件表，键为类型名，元素为 `i` / `v` / `d`
- `d`：组件载荷（格式见上文「组件载荷约定」）
- 官方 JSON 值：`NaN` / `Infinity` 映射为 `null`，读回取默认值

JSON 存档的组件块按类型名分派，重排块顺序仍正确归位；未知或重复的组件键在 `strict` 下拒载、`best_effort` 下跳过并计入 `skipped_count`。Protobuf / FlatBuffers 按写入顺序的字段编号分派。

覆盖范围：存活实体（含无组件实体）、实体状态全部字段、全部已注册模板组件、平凡运行期 def 组件、元数据与组件版本表；瞬态队列与系统表不在范围内。非平凡 def 组件的对象表示不可直接按字节持久化，保存时会显式返回不支持错误。

### 安全限制

`serialize::serialize_limits`（继承全局 `safety_limits`，增加实体数上限）控制加载上限，经 `m.world()->limits()` 或 `m.objects().limits` 修改。

| 字段 | 默认值 | 说明 |
|------|--------|------|
| `max_file_size` | 256 MB | 单文件最大字节数 |
| `max_string_length` | 16 MB | 单字符串最大长度 |
| `max_array_elements` | 10,000,000 | 数组最大元素数 |
| `max_object_fields` | 65536 | 对象最大字段数 |
| `max_depth` | 64 | JSON 最大嵌套深度 |
| `max_entity_count` | 10,000,000 | 最大实体数 |

`max_file_size` 同时约束字符串与文件加载入口，超限以 `om_err_capacity_exceeded` 拒绝；`max_array_elements` 约束对象数组与组件数组的元素数，超限以 `om_err_capacity_exceeded` 拒绝。

### 类型名与引用字段注册

跨编译器时 `typeid(T).name()` 不一致，用稳定名保证可移植。

| 接口 | 说明 |
|------|------|
| `register_type_name<T>(stable_name)` | 注册类型 T 的稳定名（`nullptr` 安全忽略） |
| `register_type_name_checked<T>(stable_name)` | 同上，返回 `operating_message`：`nullptr` → `om_err_null_pointer`，同名异类型冲突 → `om_err_invalid_argument` |
| `register_type_alias<T>(old_name)` | 注册旧名别名（旧名 → T，`nullptr` 安全忽略） |
| `register_type_alias_checked<T>(old_name)` | 同上，返回 `operating_message`（错误码同 checked 名注册） |
| `lookup_type_name(type_id)` / `lookup_type_id(name)` | 名字 ↔ id 查询 |
| `register_entity_field<T>(field_name)` | 注册 entity 引用字段（支持 entity 标量或 entity 数组，加载时自动重映射），返回 `operating_message`：`nullptr` → `om_err_null_pointer`，字段不存在 → `om_err_not_found`，字段非 `ecs::entity` 或合法 entity 数组 → `om_err_invalid_argument` |
| `register_enum<T>()` / `lookup_enum_underlying(type_id)` | 枚举底层类型注册 / 查询 |

未注册稳定名且未反射的类型回退 `typeid(T).name()`，跨编译器/平台不稳定，仅作兜底；跨平台存档务必注册稳定名。

### 选择性过滤与单实体保存

| 接口 | 说明 |
|------|------|
| `serialize::serialize_filter::by_layer(l)` | 仅保留指定 layer |
| `serialize::serialize_filter::by_tag(t)` | 仅保留指定 tag |
| `serialize::serialize_filter::by_group(g)` | 仅保留指定 group |
| `serialize::serialize_filter::by_flags(mask, value)` | `(flags & mask) == value` |
| `serialize::serialize_filter::by_entities(ids)` | 仅保留白名单索引；收窄到单个实体即单实体保存 |

多条件为 AND 关系，经 `m.world()->set_filter(&filter)` 应用。

### 加载模式

| 模式 | 行为 |
|------|------|
| `serialize::load_mode::replace` | 先 `manager::clear()`，再按存档索引保序重建；失败时恢复原 world（默认） |
| `serialize::load_mode::append` | 保留现有实体，追加加载（不保序） |
`append` 加载失败时，本次新建的实体及其组件会回滚，既有实体保持不变；外部回调产生的副作用不属于回滚范围。`replace` 加载失败时原 world 完整保留（恢复至加载前状态）；前提是原 world 全部组件可序列化，否则在清空前以 `om_err_unsupported_operation` 拒绝、world 不变。

### 存档元数据

`set_metadata(key, value)` 存入自定义键值对，保存写入 `meta`，完整加载成功后回填；`get_metadata(key)` / `all_metadata()` 读取。`set_metadata` 返回 `operating_message`，空键以 `om_err_invalid_argument` 拒绝。`set_world_metadata(key, value)` 对 `nullptr` 键或值以 `om_err_null_pointer` 拒绝、空键以 `om_err_invalid_argument` 拒绝。

### 加载策略

`strict`（默认）遇错即失败；`best_effort` 跳过损坏组件继续加载，跳过数记入 `last_stats().skipped_count`。用户 `from_json` 返回可转 `bool` 的值时，`false` 视为加载失败（`strict` 拒载、`best_effort` 跳过计数）；返回 `void` 时按成功处理。`strict` 下组件引用未知实体（重映射失败）即拒载，与 def 组件一致。`best_effort` 仅支持 JSON 格式；其他格式在加载入口以 `om_err_unsupported_operation` 拒绝。

### 校验与加密

保存按 `校验 → 压缩 → 加密 → on_save` 依次变换，加载严格逆序。

| 接口 | 说明 |
|------|------|
| `manager::set_checksum(b)`（`full_archive` 上为 `set_checksum_enabled(b)`） | 启用（默认）/ 关闭 CRC32C 校验，启用后数据前加 8 字节 `LCCS` 前缀 |
| `set_encryption(encrypt_fn, decrypt_fn)` | 加密 / 解密函数对，`std::string(*)(const std::string&)` |

兼容未启用校验的数据：无 `LCCS` 前缀时原样处理。需外部工具读取格式标识时，先 `set_checksum_enabled(false)`。

### 压缩与变换钩子

| 接口 | 说明 |
|------|------|
| `set_compression(compress_fn, decompress_fn)` | 保存后压缩、加载前解压 |
| `manager::set_save_transform(cb)` / `manager::set_load_transform(cb)` | 保存后 / 加载前自定义变换，`void(*)(std::string&) noexcept` |

安全工具提供 `rle_compress` / `rle_decompress`。

压缩对称：配置解压回调（`decompress_fn`）后，加载侧无条件先解压再校验/解码，不依赖载荷首字节嗅探；校验和位于压缩信封之内。压缩输出以 `LCCS` 等魔数开头时仍正确往返。

### 进度回调与统计

| 接口 | 说明 |
|------|------|
| `set_progress_callback(cb)` | `void(*)(size_t current, size_t total)` |
| `last_stats()` | `serialize_stats`：`entity_count` / `total_bytes` / `archive_version` / `skipped_count` / `per_type`（每类型组件数与字节数） |

保存失败时统计清零；加载失败时 `archive_version` 归零。`per_type.bytes` 记录该类型实际载荷字节数。

## 注意事项

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 未提供 `to_json` / `from_json`，且未反射、非 trivially copyable | 载荷为空，加载被跳过 | 提供两方法、注册反射或确保 trivially copyable |
| `to_json` 与 `from_json` 字段不一致 | 数据丢失 | 两端字段保持一致 |
| 保存与加载注册的组件类型或次序不一致（Protobuf / FlatBuffers） | 组件表字段错位 | 两端 `register_components` 一致；JSON 按名分派不受次序影响 |
| 跨编译器加载未注册稳定名 | 类型名不匹配 | 用 `register_type_name` 注册稳定名 |
| `save_array<T>` 后 `load_array<U>`（T/U 布局相同、类型不同） | 静默重解释为 U，不报错 | 调用方保证 save/load 类型一致 |
| 组件含 entity 引用字段未注册 | 引用指向旧索引 | 用 `register_entity_field<T>(field_name)` 注册 |
| 对非 `ecs::entity` 字段调用 `register_entity_field` | 注册被拒（`om_err_invalid_argument`） | 仅对 entity 类型字段注册 |
| 加载高于当前版本的存档 | 版本检查失败 | 提高 `set_archive_version` 或降级存档 |
| 版本不匹配 | 加载失败 | 保存端与加载端 `set_archive_version` 保持一致 |
| 启用校验后直接读格式标识 | 前 8 字节为 `LCCS` | 先 `set_checksum_enabled(false)`，或用 `detect_codec` |
| `replace` 加载到含信号的 manager | 旧实体销毁触发信号 | 属预期行为，注意信号槽清理 |
| `create_writer` / `create_reader` 后未 `destroy_*` | 内存泄漏 | 用完立即销毁 |
| Protobuf / FlatBuffers 按字段名读取 | 读取返回编号键 | 用 `f1` / `f2` / ... 迭代 |
| `read_string_view` 视图超出源缓冲生命周期 | 悬空指针 | 保留源缓冲区 |