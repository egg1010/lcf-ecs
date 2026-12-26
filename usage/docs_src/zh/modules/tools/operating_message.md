---
id: operating_message
title: "operating_message — 错误对象"
band: modules
group: tools
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 0
icon: O
header: "part/operating_message.hpp"
---
一次调用一个对象，只描述最近一次失败；统一错误上报、错误码字符串查询与反射错误码都通过它对接。

- 2 字节（内部 `uint16_t bits_`），可平凡复制，写入与查询路径不做堆分配。
- 低 14 位是错误码（`code_mask = 0x3FFFu`），`code()` 返回，0 表示成功；高 2 位是级别（`level_shift = 14u`），`level()` 返回 debug / info / warn / error。
- 对象本身不保存任何文本：`text()` 恒返回空 `std::string_view`。错误字符串集中存放在编译期错误目录和用户错误码登记表中，需要时用 `om_error_name` / `om_error_desc` 按码查出，因此对象拷贝开销固定、失败路径不分配内存。

## msg_level

```cpp
enum class msg_level : uint8_t {
    debug = 0,
    info  = 1,
    warn  = 2,
    error = 3
};
```

## 对象接口

| 接口 | 说明 |
|------|------|
| `ok()` / `operator bool()` | 是否成功（`ok()` 要求整个内部位值为 0） |
| `code()` | 14 位错误码，成功为 0 |
| `is_code(c)` | 判断错误码（按 14 位掩码比较） |
| `level()` | 失败级别 |
| `write_failure(code, level, loc = ...)` | 写入失败码与级别，**首错不覆盖**（已失败时不改动）；`loc` 参数不存入对象 |
| `write_failure_text(code, level, loc, text)` | 兼容接口，忽略 `text`，等价于 `write_failure(code, level, loc)` |
| `write(success, args...)` / `write(args...)` | 从实参中提取 `msg::code_tag`（`om_err_*` 常量）与 `msg::level_tag` 标签；`success == true` 或对象已失败时不写入；`write(false, ...)` 未给有效非零码时回退写 `om_err_internal_invariant`；不保存字符串文本 |
| `check(cond, args...)` | `cond` 为 false 时执行 `write(false, args...)` 并返回 false，否则返回 true |
| `operator+=(other)` | 合并另一个 `operating_message`，仅当自身成功且对方失败时复制对方，保留首错 |
| `operator+=(std::string_view)` / `clear_message()` | 空操作（文本已移除），不清除错误码 |
| `reset()` | 恢复成功状态（`bits_ = 0`） |
| `text()` / `truncated()` / `message_size()` | 恒返回空字符串 / false / 0 |
| `set_text_mode(m)` / `text_mode()` / `set_min_level(l)` / `get_min_level()` | 空操作兼容接口：`text_mode()` 恒为 `om_text_mode::off`，`get_min_level()` 恒为 `msg_level::debug` |
| `operator<<(ostream, om)` | 成功输出 `ok`；失败输出 `code=<数字码> level=<0..3>`，不输出文字描述 |

> `write_failure`、`write`、`operator+=` 只修改当前对象，**不会**写 `last_om_error()` 或调用全局钩子；需要上报时显式调用 `report_error`。`code` 0 保留给成功，请勿用 `write_failure` 写 0 码（写 0 码但非零级别会使 `code()==0` 而 `ok()==false`）。

构造失败的便捷函数（定义于 `part/operating_message.hpp`，不触发上报）：

```cpp
operating_message om_failure(msg::code_tag code, msg_level level,
                             std::source_location site = std::source_location::current()) noexcept;
```

## 错误码与池

- `om_err_*` 常量的类型是 `msg::code_tag`（含 `.code` 字段，可隐式转为 `uint32_t`，也可直接用 `om.write(om_err_xxx)`）。
- 库错误码由唯一清单宏 `LCF_OM_ERROR_LIST` 生成，共 **33 个**（23 个通用码 + 10 个 `reflect_*` 码），落在库池（bit13 = 0，`om_pool_of` 返回 `0`），编译期保证两两不同。`om_err_none` 为 0，仅供空码占位，不在 `om_error_catalog` 中。
- 用户错误码落在用户池（bit13 = 1，即 `om_user_pool_flag = 0x2000u`），`om_pool_of(code)` / `om_pool_of(om)` 返回 `1`。`constexpr uint32_t om_user_error_code(const char* name)` 可按名称在编译期算出用户池码；`constexpr uint32_t om_error_code(const char* name)` 同理算出库池码。

通用库错误码（23 个）：

| 常量 | `om_error_name` 返回值 | 中文说明 |
|------|------------------------|----------|
| `om_err_type_mismatch` | `type_mismatch` | 类型不匹配 |
| `om_err_invalid_entity` | `invalid_entity` | 实体无效 |
| `om_err_version_mismatch` | `version_mismatch` | 版本不匹配 |
| `om_err_out_of_range` | `out_of_range` | 索引越界 |
| `om_err_null_pointer` | `null_pointer` | 空指针 |
| `om_err_capacity_exceeded` | `capacity_exceeded` | 容量超限 |
| `om_err_not_found` | `not_found` | 未找到 |
| `om_err_already_exists` | `already_exists` | 已存在 |
| `om_err_out_of_memory` | `out_of_memory` | 内存分配失败 |
| `om_err_invalid_argument` | `invalid_argument` | 参数非法 |
| `om_err_unsupported_operation` | `unsupported_operation` | 当前模式不支持 |
| `om_err_cancelled` | `cancelled` | 已取消 |
| `om_err_timeout` | `timeout` | 等待超时 |
| `om_err_not_running` | `not_running` | 目标未启动 |
| `om_err_shutting_down` | `shutting_down` | 正在关闭 |
| `om_err_queue_full` | `queue_full` | 队列已满 |
| `om_err_decode_failed` | `decode_failed` | 解码失败 |
| `om_err_io_failed` | `io_failed` | IO 失败 |
| `om_err_checksum_failed` | `checksum_failed` | 校验失败 |
| `om_err_spawn_failed` | `spawn_failed` | 执行体创建失败 |
| `om_err_internal_invariant` | `internal_invariant` | 内部不变量破坏 |
| `om_err_task_body_faulted` | `thread_task_body_faulted` | 任务体执行异常 |
| `om_err_busy` | `thread_busy` | 资源繁忙 |

反射模块错误码（10 个，已直接收入统一目录，与通用码同方式查询）：

| 常量 | `om_error_name` 返回值 | 中文说明（`om_error_desc`） |
|------|------------------------|------------------------------|
| `om_err_reflect_type_not_found` | `reflect_type_not_found` | 反射类型未找到 |
| `om_err_reflect_field_not_found` | `reflect_field_not_found` | 反射字段未找到 |
| `om_err_reflect_method_not_found` | `reflect_method_not_found` | 反射方法未找到 |
| `om_err_reflect_enum_not_found` | `reflect_enum_not_found` | 反射枚举未找到 |
| `om_err_reflect_duplicate` | `reflect_duplicate` | 反射定义重复 |
| `om_err_reflect_frozen` | `reflect_frozen` | 反射已冻结不可写 |
| `om_err_reflect_busy` | `reflect_busy` | 反射类型正在使用 |
| `om_err_reflect_limit` | `reflect_limit` | 反射数量超限（保留码；常规显式注册不设数量上限） |
| `om_err_reflect_invalid_name` | `reflect_invalid_name` | 反射名称非法 |
| `om_err_reflect_aggregate_unsupported` | `reflect_aggregate_unsupported` | 聚合类型含不支持自动反射的成员 |

## 错误码名称与中文说明查询

以下函数都定义在 **`part/operating_message.hpp`**，位于**全局命名空间**，均为 `inline ... noexcept`（非 `constexpr`，可运行期调用）。只包含 `part/operating_message.hpp`（或包含反射头文件 `reflection/manager.hpp`）即可使用，不需要 `om_extensions.hpp`。

| 接口 | 返回类型 | 说明 |
|------|----------|------|
| `om_error_name(uint32_t code)` / `om_error_name(const operating_message& om)` | `std::string_view` | 英文名称字符串 |
| `om_error_desc(uint32_t code)` / `om_error_desc(const operating_message& om)` | `std::string_view` | 中文说明字符串 |
| `om_error_name_cstr(uint32_t code)` | `const char*` | 英文名称 C 字符串 |
| `om_error_desc_cstr(uint32_t code)` / `om_error_desc_cstr(const operating_message& om)` | `const char*` | 中文说明 C 字符串（需要 `const char*` 的 om 名称可用 `om_error_name_cstr(om.code())`） |

返回值规则（按 `bit13` 分流到库目录与用户登记表，互不跨池）：

| 输入情况 | `om_error_name` | `om_error_desc` |
|----------|-----------------|-----------------|
| 成功（`code == 0` 或 `om.ok()`） | `"ok"` | `"成功"` |
| 库池码命中 `om_error_catalog`（含 33 个库码与全部 `reflect_*` 码） | 目录中的英文名 | 目录中的中文说明 |
| 用户池码（bit13=1）且已在用户表登记 | 登记的名字（按码补描述的重载登记为 `"user_error"`） | 已登记的描述；描述为空时 `"用户自定义错误"` |
| 用户池码（bit13=1）但未登记 | `"user_error"` | `"用户自定义错误"` |
| 其余未收录码（bit13=0 且不在目录中） | `"unknown"` | `"未知错误"` |

返回的 `string_view` / `const char*` 指向静态目录字符串或用户表持有的字符串，调用方不需要释放；但注销用户错误码后，指向该用户表项的视图会失效，请不要跨注销继续使用。

反射模块另提供等价包装 `reflect::error_name(...)` / `reflect::error_desc(...)`（`reflection/base/foundation.hpp`），内部直接转调全局 `::om_error_name` / `::om_error_desc`。新代码推荐统一使用 `::om_error_name` / `::om_error_desc`。

## 用户错误码创建与登记

不登记也能创建并传递用户错误对象（只是查询时落入上表的“未登记”分支）：

```cpp
// 强制置 bit13 落入用户池，不碰库码
operating_message om = make_user_error(7, msg_level::warn);
```

如需 `om_error_desc` 能查到自定义中文说明，使用登记接口（均 `noexcept`，自身不加锁）：

| 接口 | 说明 |
|------|------|
| `om_register_user_error(const operating_message& om, std::string_view description, uint32_t* out_code = nullptr)` → `operating_message` | 按已有 `om.code()` 登记/更新中文描述（强制 bit13=1）；名称存为 `"user_error"` |
| `om_register_user_error(uint32_t code, std::string_view description, uint32_t* out_code = nullptr)` → `operating_message` | 同上，按数值码位（强制 bit13=1）登记/更新中文描述；同码重复调用更新描述 |
| `om_register_user_error(std::string_view name, std::string_view description, uint32_t* out_code)` → `operating_message` | 按名称分配（或复用同名已有码位）用户码，并同时登记英文名与中文描述；同名重复登记复用原码并更新描述；`name` 为空或 `out_code == nullptr` 返回 `om_err_invalid_argument` |
| `om_alloc_user_error_code(std::string_view name, std::string_view description)` → `uint32_t` | 一步分配/复用用户码并返回完整码值（含 `0x2000` 位）；失败返回 `0` |
| `om_unregister_user_error(uint32_t code)` → `bool` | 注销已登记的用户码；码不在用户池或未登记返回 false |
| `om_is_user_error_registered(uint32_t code)` → `bool` | 该用户码是否已登记 |
| `om_user_error_count()` → `size_t` | 当前已登记用户码数量 |

- 用户码低 13 位在 `1..0x1FFF`（8191）内自动避让碰撞；池满返回 `om_err_capacity_exceeded`，登记表扩容或复制字符串失败返回 `om_err_out_of_memory`（全程使用不抛异常的分配方式）。这些登记失败只体现在返回值 `operating_message` 中，不调用 `report_error`、不写 `last_om_error()`。
- 线程约定：用户错误表**内部不加锁**。请在单线程初始化阶段完成注册/注销，运行期只做 `om_error_name` / `om_error_desc` / `om_is_user_error_registered` 等只读查询。

## 统一错误上报（`report_error`、钩子与 `last_om_error`）

均在 `part/operating_message.hpp` 中定义，全局命名空间：

```cpp
struct om_error_site
{
    const char* subject{nullptr};  // 上下文主体（如类型名、分配器名）
    const char* item{nullptr};     // 上下文条目（如字段名）
    size_t index{0};               // 附加数值（下标、期望码或请求字节数）
    std::source_location loc{std::source_location::current()};
};

using om_error_hook = void (*)(const operating_message& om,
                               const om_error_site& site, void* user) noexcept;

struct om_error_record
{
    operating_message om{};
    om_error_site site{};
};
```

| 接口 | 说明 |
|------|------|
| `report_error(msg::code_tag code, const om_error_site& site = {}, msg_level level = msg_level::error)` → `operating_message`（`noexcept`） | 构造失败 `om`（码 + 级别）→ 无条件写入全局 `last_om_error()` → 若已设置钩子则同步调用 `hook(om, site, user)` → 返回该失败 `om` |
| `report_error(const operating_message& om, const om_error_site& site = {})` → `operating_message`（`noexcept`） | **若 `om.ok()` 为真：原样返回，不修改 `last_om_error()`、不触发钩子**；否则写入 `last_om_error()`、同步调用钩子并返回 `om`（保留传入 `om` 原有级别与码） |
| `set_om_error_hook(om_error_hook hook, void* user = nullptr)`（`noexcept`） | 设置全局上报钩子与用户指针；`hook` 传 `nullptr` 关闭钩子通知（`last_om_error` 仍会写入） |
| `get_om_error_hook()` → `om_error_hook`（`noexcept`） | 读取当前全局钩子函数指针 |
| `last_om_error()` → `const om_error_record&`（`noexcept`） | 读取最近一次上报记录（字段 `.om`、`.site`；初始 `.om` 为成功） |
| `om_print_chinese_hook(om, site, user)`（`noexcept`） | 现成的中文打印钩子：向 `stderr` 输出 `[OM] 中文说明 (英文名, code=..., level=...)` 及非空的 `subject`/`item`、非零的 `index` 与源码位置；可用 `set_om_error_hook(&om_print_chinese_hook)` 挂载 |

> **现场字符串生命周期**：`site.subject`、`site.item` 以裸指针形式保存在 `last_om_error()` 并传给钩子，必须指向长生命周期字符串（如字符串字面量、类型名静态缓冲），不要传临时 `std::string` 的 `c_str()`。

> **线程安全**：钩子函数指针、`user` 指针与 `last_om_error()` 记录都是**进程级共享的普通静态变量**（非 `thread_local`，存储非原子，内部无锁）。请在单线程阶段调用 `set_om_error_hook` 完成设置。多线程环境下若多个线程并发调用 `report_error`，对 `last_om_error()` 的读写存在数据竞争、记录也会互相覆盖；需要多线程上报或读取 `last_om_error()` 时请自行加锁保护（例如锁内调用 `report_error` 并拷贝记录），而函数按值返回的 `operating_message` 本身不受其他线程影响。

## 非致命断言工具（`msg` 命名空间）

`part/operating_message.hpp` 中提供，`noexcept`：

| 接口 | 返回值 | 行为 |
|------|--------|------|
| `msg::fail_(std::string_view what, std::source_location loc)` | `void` | **不再 `std::abort`、不再触发 `LCF_TRAP`**：调用 `report_error(om_err_internal_invariant, {nullptr, nullptr, 0, loc})`（`error` 级）后正常返回；`what` 仅作兼容参数，不存入对象 |
| `[[nodiscard]] msg::expect_ok(om, loc = ...)` | `bool` | `om` 失败时调用 `report_error(om, {"expect_ok", nullptr, 0, loc})` 并返回 false；成功返回 true |
| `[[nodiscard]] msg::expect_code(om, expected, loc = ...)` | `bool` | `om.is_code(expected)` 为真返回 true；否则调用 `report_error(om, {"expect_code", nullptr, expected, loc})` 并返回 false（注意：若 `om` 本身是成功态而 `expected != 0`，因 `report_error` 对成功 `om` 不上报，故不写 `last_om_error`、不触发钩子） |
| `[[nodiscard]] msg::expect_fail(om, loc = ...)` | `bool` | `om` 已是失败态返回 true；若 `om` 意外成功，调用 `report_error(om_err_internal_invariant, {"expect_fail", nullptr, 0, loc})` 并返回 false |
| `msg::debug_break()` | `void` | **不触发调试中断、不终止程序**：内部调用 `report_error(om_err_internal_invariant, ...)` 走统一上报钩子（含用户通过 `set_om_error_hook` 设置的回调断点）后正常返回 |

已弃用接口（`[[deprecated]]`，仅兼容保留，新代码不要使用）：`min_level_guard`、`message_snapshot`、`snapshot_of`、`appended_since`、`om_clear_if_over`。它们都是空操作或恒返回空。

## 使用

```cpp
#include "part/operating_message.hpp"
#include <cstdio>

// 全局钩子（可选；不挂载时 report_error 只更新 last_om_error）
static void on_error(const operating_message& om, const om_error_site& site, void*) noexcept
{
    if (site.subject != nullptr && site.item != nullptr)
    {
        std::fprintf(stderr, "err %u on %s.%s\n", om.code(), site.subject, site.item);
    }
}

void demo()
{
    set_om_error_hook(&on_error);

    operating_message result;
    result.write(om_err_reflect_type_not_found, msg::warn); // 首错不覆盖，不触发钩子
    result.write(om_err_out_of_memory, msg::error);          // 忽略：仍是首错码

    // 显式上报一个失败码
    const operating_message reported =
        report_error(om_err_reflect_frozen, om_error_site{"MyType", "value", 0, std::source_location::current()},
                     msg_level::error);
    std::printf("%s / %s\n", om_error_name(reported).data(), om_error_desc(reported).data());
    std::printf("last_om_error = %s\n", om_error_name(last_om_error().om).data());

    // 断言式检查返回 bool 而非终止程序
    if (!msg::expect_ok(result))
    {
        std::printf("expect_ok reported: %s\n", om_error_desc(last_om_error().om).data());
    }
}
```

## 首错合并工具（定义于 `part/om_extensions.hpp`）

`om_write_first_failure` 与 `om_merge_first_failure` 在 `part/om_extensions.hpp` 中提供（详见 [om_extensions](om_extensions)）：它们只写入目标 `operating_message`，同样遵循首错不覆盖，不主动调用全局钩子。

## 使用注意

| 注意点 | 说明 |
|--------|------|
| 同一对象不并发写 | 单个 `operating_message` 对象只在一个线程内读写 |
| 首错不覆盖与上报是两步 | `write*` / `operator+=` 保留首错且不上报；要触发钩子或更新 `last_om_error` 请调 `report_error` |
| 对象内无现场与文本 | 现场信息只在 `report_error` 时写入 `last_om_error().site` 并传给钩子；`text()` 恒空 |
| 字符串查表无需 `reflect::` 前缀 | 全局 `om_error_name` / `om_error_desc` 已覆盖通用码、10 个反射码与用户码 |
