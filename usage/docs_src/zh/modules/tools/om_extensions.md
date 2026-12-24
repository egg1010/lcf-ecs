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
头文件：`part/om_extensions.hpp`。全局命名空间。目录是编译期常量，历史与记录器实例由调用方持有。

## 错误码目录

目录由 `operating_message.hpp` 的错误码列表展开，与 `om_err_*` 常量同源。

| 接口 | 说明 |
|------|------|
| `om_error_entry` | 目录行：`code` / `name` / `description` |
| `om_error_catalog` | 编译期目录数组 |
| `om_error_catalog_count` | 目录条目数 |
| `om_catalog_codes_unique()` | 目录内错误码是否互不重复（`constexpr`） |
| `om_catalog_names_unique()` | 目录内名称是否互不重复（`constexpr`） |

## 历史环形记录

| 接口 | 说明 |
|------|------|
| `om_record` | 单条记录：`level` / `code` / `msg_len` / `msg_buf[64]` |
| `om_history` | `ring_buffer<om_record, 1024>` |
| `om_history_push(hist, om, lv)` | 追加一条记录，`lv` 缺省为 `msg_level::info` |
| `om_history_visit(hist, handler)` | 只读遍历，依次调用 `handler(level, code, text)`，返回访问条数 |
| `om_history_flush(hist, handler)` | 逐段弹出并交给 `handler`，返回弹出条数 |
| `om_history_dropped(hist)` | 因环形覆盖而丢弃的条数 |

## 消息记录器

| 接口 | 说明 |
|------|------|
| `om_sink_fn` | 回调类型 `void(msg_level, uint32_t, std::string_view)` |
| `om_logger(sink, cb)` | 构造，可选绑定历史与回调 |
| `write(lv, sw, args...)` | 组装一条消息并发布；`sw` 为成功标志，`false` 时按 `msg::code_tag` 记录错误码 |
| `code()` / `inner()` / `take()` | 读取错误码 / 访问内部 `operating_message` / 取走消息 |
| `operator bool` | 内部消息是否成功 |

```cpp
om_history hist;
om_logger logger(&hist, [](msg_level, uint32_t code, std::string_view) {
    std::printf("code=%u\n", code);
});

logger.write(msg_level::error, false, om_err_not_found);   // 记录一次失败
std::printf("history=%zu\n", hist.size());
```

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 把 `om_history` 当无限日志 | 容量固定 1024，写满后覆盖最旧记录 | 定期用 `om_history_flush` 取走 |
| 依赖记录里的文本 | 文本功能已移除，`text()` 恒为空 | 只用 `level` 与 `code` |
| 多个线程共用一个 `om_logger` | 实例本身不加锁 | 每个线程各持一份 |
