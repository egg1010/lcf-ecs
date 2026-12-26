---
id: om_extensions
title: "om_extensions — 错误码目录与诊断记录"
band: modules
group: tools
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 7
icon: O
header: "part/om_extensions.hpp"
---
头文件：`part/om_extensions.hpp`（内部已包含 `part/operating_message.hpp`）。本页接口位于全局命名空间。目录是编译期常量；历史与记录器实例由调用方持有。

## 头文件归属速查

为避免只引用部分头文件时找不到符号，相关接口的真实所在头文件如下：

| 接口 | 所在头文件 |
|------|------------|
| `om_error_entry`、`om_error_catalog`、`om_error_catalog_count`、`om_catalog_codes_unique()`、`om_catalog_names_unique()` | `part/operating_message.hpp` |
| `om_error_name` / `om_error_desc`（`uint32_t` 与 `const operating_message&` 重载）及 `om_error_name_cstr` / `om_error_desc_cstr` | `part/operating_message.hpp` |
| `om_error_site`、`om_error_record`、`om_error_hook`、`set_om_error_hook`、`get_om_error_hook`、`report_error`、`last_om_error`、`om_print_chinese_hook` | `part/operating_message.hpp` |
| `om_write_first_failure`、`om_merge_first_failure` | `part/om_extensions.hpp` |
| `om_record`、`om_history`、`om_history_*`、`om_logger`、`om_sink_fn` | `part/om_extensions.hpp` |

> 只需要查错误码字符串、上报错误或读目录时，包含 `part/operating_message.hpp` 即可；只有使用首错指针工具、环形历史或 `om_logger` 时才需要 `part/om_extensions.hpp`。反射模块内的 `reflect::error_name` / `reflect::error_desc`（`reflection/base/foundation.hpp`）只是对全局 `::om_error_name` / `::om_error_desc` 的内联转发，统一推荐直接用全局接口。

## 错误码目录

目录由 `part/operating_message.hpp` 中的唯一清单 `LCF_OM_ERROR_LIST` 展开，与 `om_err_*` 常量同源，共 **33 项**（23 个通用码 + 10 个 `reflect_*` 码），只包含 bit13=0 的库码（`om_err_none` 不在其中）。目录本身为编译期常量；`om_error_name` / `om_error_desc` 是非 `constexpr` 的运行期查询函数，还会额外查询用户错误码登记表。

| 接口 | 说明 |
|------|------|
| `om_error_entry` | 目录行结构：`uint32_t code`、`std::string_view name`、`std::string_view description` |
| `inline constexpr om_error_entry om_error_catalog[]` | 编译期目录数组（33 项，含全部 `reflect_*` 码） |
| `inline constexpr size_t om_error_catalog_count` | 目录条目数（33） |
| `om_catalog_codes_unique()` → `bool`（`constexpr`） | 目录内错误码是否互不重复 |
| `om_catalog_names_unique()` → `bool`（`constexpr`） | 目录内名称是否互不重复 |

字符串查询用法（`part/operating_message.hpp`，全局命名空间）：

```cpp
std::string_view en = om_error_name(om);        // 成功返回 "ok"，库码/反射码返回目录名，用户码返回登记名或 "user_error"
std::string_view zh = om_error_desc(om);        // 成功返回 "成功"，库码/反射码返回中文说明，用户码返回登记描述或 "用户自定义错误"
// 也可传裸 uint32_t 码：om_error_name(code)、om_error_desc(code)
```

## 首错合并工具

只写目标 `operating_message`（遵循首错不覆盖），不触发 `report_error` 钩子：

| 接口 | 说明 |
|------|------|
| `om_write_first_failure(operating_message* dst, bool failed, msg_level level, msg::code_tag code, std::source_location site, std::string_view text = {})` → `bool`（`noexcept`） | `failed == true` 且 `dst != nullptr` 且 `*dst` 当前成功时写入 `code` 与 `level` 并返回 true；否则返回 false。`text` 参数不存入对象（`text` 非空时内部也只是调 `write_failure_text`，同样只写码与级别） |
| `om_merge_first_failure(operating_message& dst, const operating_message& src)` → `bool`（`noexcept`） | `dst` 当前成功且 `src` 失败时把 `src` 拷贝到 `dst` 并返回 true；否则不修改 `dst` 并返回 false |

## 历史环形记录

| 接口 | 说明 |
|------|------|
| `om_record` | 单条记录：`msg_level level` / `uint32_t code` / `uint16_t msg_len` / `char msg_buf[64]` |
| `om_history` | `ring_buffer<om_record, 1024>`（固定容量 1024 条，写满覆盖最旧记录） |
| `om_history_push(hist, om, lv = msg_level::info)` → `void`（`noexcept`） | 追加一条记录，`level` 字段存传入的 `lv`，`code` 存 `om.code()`；因 `text()` 恒空，`msg_len` 为 0 |
| `om_history_visit(hist, handler)` → `size_t`（`noexcept`） | 只读遍历，依次调用 `handler(level, code, text)`（`text` 恒为空 `string_view`），返回访问条数 |
| `om_history_flush(hist, handler)` → `size_t`（`noexcept`） | 逐段弹出并交给 `handler(level, code, text)`，返回弹出条数 |
| `om_history_dropped(hist)` → `uint64_t`（`noexcept`） | 因环形覆盖而丢弃的条数 |

## 消息记录器

| 接口 | 说明 |
|------|------|
| `om_sink_fn` | 回调类型 `void(msg_level, uint32_t, std::string_view)` |
| `om_logger(om_history* sink = nullptr, om_sink_fn cb = nullptr)` | 构造，可选绑定外部历史缓冲与回调；二者都可为空 |
| `write(lv, sw, args...)` → `void`（`noexcept`） | 清空文本（空操作）后向内部 `operating_message` 写入 `msg::level_tag{lv}` 及 `args`（如 `om_err_*`），`sw` 为成功标志（`false` 时按标签写码，且仍遵循内部 `operating_message` 的首错不覆盖规则）；随后触发回调与历史推送，回调收到 `(lv, om_.code(), om_.text())` |
| `code()` / `inner()` / `take()` | 读取当前错误码 / 访问内部 `operating_message&` / 按值取走当前 `operating_message` |
| `text()` / `operator bool` | 恒为空字符串 / 内部消息是否成功 |

注意：`write` 不会自动 `reset()` 内部错误码（`clear_message()` 为空操作）。若同一 `om_logger` 先写失败再写成功或换码，内部错误码仍保留首错；需要清掉旧状态再写新码时，先调 `logger.inner().reset()`。

```cpp
#include "part/om_extensions.hpp"
#include <cstdio>

om_history hist;
om_logger logger(&hist, [](msg_level, uint32_t code, std::string_view) {
    std::printf("code=%u name=%.*s\n", code,
                static_cast<int>(om_error_name(code).size()), om_error_name(code).data());
});

logger.write(msg_level::error, false, om_err_not_found);   // 记录一次失败
std::printf("history=%zu\n", hist.size());                 // 1
```

## 兼容弃用接口

以下接口标有 `[[deprecated]]`、只为兼容保留且内部不修改错误码（空操作），新代码不要使用：`om_scope_timer`、`om_scope_cycles`、`om_logger::write_fmt`。

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 以为 `om_error_catalog` 在 `om_extensions.hpp` 或 `om_error_name` 是 `constexpr` | 引错头文件或在常量表达式里调用会编译失败 | 目录与 `om_error_name`/`om_error_desc` 都在 `part/operating_message.hpp`；后者在运行期调用 |
| 期待目录直接包含用户自定义码 | `om_error_catalog` 只收 33 个库码 | 用户码同样用 `om_error_name(om)` / `om_error_desc(om)` 查询（按 `bit13` 分流：bit13=1 查用户表，bit13=0 查目录） |
| 把 `om_history` 当无限日志或指望其中的文本 | 容量固定 1024；记录文本恒空 | 定期 `om_history_flush`；只依赖 `code` 与 `level`，用 `om_error_desc(code)` 查中文说明 |
| 多个线程共用一个 `om_logger` 或并发改用户错误登记表 | 实例与用户表内部均不加锁 | 每个线程各持一份 `om_logger`；用户码在单线程初始化期注册 |
