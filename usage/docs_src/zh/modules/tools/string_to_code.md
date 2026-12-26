---
id: string_to_code
title: "string_to_code — 字符串数字码"
band: modules
group: tools
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 5
icon: C
header: "part/string_to_code.hpp"
---
命名空间 `string_to_code`。`noexcept`。

字符串到数字码的可逆无冲突编码。短串（≤8 字节）内联 `uint64_t`，长串（>8 字节）用 `uint64_t` 数组。统一以 `utf8_view` 为输入输出接口 (`utf8_view` 可从 `const char*`/`string_view`/`string` 隐式构造)。

长串堆分配失败不会终止程序：统一上报错误码 `out_of_memory`，通知已注册的 OOM 钩子（`memory::set_oom_hook`）与全局错误钩子（`::set_om_error_hook`）并更新 `last_om_error()`，本次赋值以空串结束。

## code_value — 数字码

| 接口 | 说明 |
|------|------|
| `code_value()` | 默认构造，空状态 |
| `code_value(const utf8_view& s)` | 编码 `utf8_view` 为数字码 (`const char*`/`string_view`/`string` 隐式转 `utf8_view`) |
| `code_value(code_value&&)` | 移动构造 |
| `operator=(code_value&&)` | 移动赋值 |
| `decode()` | 解码为原字符串，返回 `utf8_view` (不持有内存) |
| `is_inline()` | 是否为内联模式（短串 ≤8 字节） |
| `inline_value()` | 内联值（仅 `is_inline()=true` 时有效） |
| `string_size()` | 原始字符串字节长度 |
| `empty()` | 是否为空 |
| `equals(const code_value&)` | 无冲突等价比较 |
| `equals_strict(const code_value&)` | 严格比较 (与 `equals` 语义相同，供语义明确场景使用) |
| `encode_equals(const char* data, size_t n)` | 编码并比较: 避免构造中间 `code_value`，直接比较字符串与 this |
| `encode_inline(const char* data, size_t n)` | 轻量编码 (短串专用): 返回 `uint64_t`，不构造对象；`n == 0` 或 `n > 8` 返回 0（拒绝，不读 data） |
| `encode_inline_n<N>(const char* data)` | 编译期定长编码: `N` 为编译期常量 (1~8)，返回 `uint64_t` |

> 注：禁止拷贝；`decode()` 返回的 `utf8_view` 不持有内存，调用方需保证 `code_value` 生命周期。

## 自由函数

| 接口 | 说明 |
|------|------|
| `encode(const utf8_view& s)` | 编码为 `code_value` (接受 `const char*`/`string_view`/`string` 隐式转换) |
| `equals(const code_value& a, const code_value& b)` | 等价比较 |

## 使用

```cpp
using namespace string_to_code;

// 短串: 内联 uint64_t
code_value v1("player");                 // const char* → utf8_view → code_value
bool inline1 = v1.is_inline();           // true
uint64_t key = v1.inline_value();        // 可直接做 map key
utf8_view s1 = v1.decode();              // "player" (也可隐式转 string_view)

// 长串: uint64_t 数组
code_value v2("this_is_long_string");
bool inline2 = v2.is_inline();           // false
utf8_view s2 = v2.decode();             // "this_is_long_string"

// 等价比较
code_value a("test");
code_value b("test");
bool same = a.equals(b);                 // true

// encode_equals: 避免构造中间 code_value
code_value c("my_key");
bool match = c.encode_equals("my_key", 6);  // true, 无需构造 code_value

// encode_inline: 轻量编码, 不构造对象
uint64_t id = code_value::encode_inline("abc", 3);  // 直接返回 uint64_t

// encode_inline_n: 编译期定长
constexpr uint64_t id2 = code_value::encode_inline_n<3>("abc");

// 自由函数
auto code = encode("hello");
bool eq = equals(code, code_value("hello"));  // true

// 各种来源隐式转 utf8_view
code_value v3(std::string_view("from_sv"));    // string_view → utf8_view
code_value v4{utf8_view(std::string("x"))};   // std::string → utf8_view
// 中文 UTF-8 场景
utf8_view cn("你好世界");
code_value v5(cn);                      // 12 字节, 走堆分配
```

## 使用限制

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 拷贝 `code_value` | 禁止拷贝 | 使用移动语义 |
| `decode()` 后销毁 `code_value` | `utf8_view` 悬空 | 保证 `code_value` 生命周期 |
| 用 `inline_value()` 比较 `is_inline()=false` 的实例 | 返回值为前8字节缓存，非完整数据 | 用 `equals()` 统一比较 |
| `encode_inline` 传 `n > 8` 或 `n == 0` | 返回 0（拒绝，不读 data） | 短串编码确保 1 ≤ `n` ≤8 |
| `code_value v(utf8_view(s))` (圆括号) | Most Vexing Parse，被解析为函数声明 | 用列表初始化 `code_value v{utf8_view(s)}` |
