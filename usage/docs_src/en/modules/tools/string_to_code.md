---
id: string_to_code
title: "string_to_code — String numeric code"
band: modules
group: tools
group_title: "通用工具"
group_title_en: "Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 5
icon:
header: "part/string_to_code.hpp"
---
Namespace `string_to_code`. `noexcept`.

Reversible, collision-free encoding from strings to numeric codes. Short strings (≤8 bytes) inline a `uint64_t`; long strings (>8 bytes) use a `uint64_t` array. `utf8_view` is the unified input/output interface (`utf8_view` can be implicitly constructed from `const char*`/`string_view`/`string`).

When heap allocation for a long string fails, the program does not terminate and no diagnostic is printed: it reports `out_of_memory`, notifies any registered OOM hook (`memory::set_oom_hook`) and global error hook (`::set_om_error_hook`), and updates `last_om_error()`; the assignment ends with an empty string.

## code_value — Numeric code

| Interface | Description |
|------|------|
| `code_value()` | Default construction, empty state |
| `code_value(const utf8_view& s)` | Encode a `utf8_view` into a numeric code (`const char*`/`string_view`/`string` implicitly convert to `utf8_view`) |
| `code_value(code_value&&)` | Move construction |
| `operator=(code_value&&)` | Move assignment |
| `decode()` | Decode back to the original string, returns `utf8_view` (does not own memory) |
| `is_inline()` | Whether it is in inline mode (short string ≤8 bytes) |
| `inline_value()` | Inline value (valid only when `is_inline()=true`) |
| `string_size()` | Byte length of the original string |
| `empty()` | Whether it is empty |
| `equals(const code_value&)` | Collision-free equivalence comparison |
| `equals_strict(const code_value&)` | Strict comparison (same semantics as `equals`, for scenarios that need explicit intent) |
| `encode_equals(const char* data, size_t n)` | Encode and compare: avoids constructing an intermediate `code_value`, compares the string with this directly |
| `encode_inline(const char* data, size_t n)` | Lightweight encoding (short strings only): returns `uint64_t`, constructs no object; returns 0 (rejected, does not read data) when `n == 0` or `n > 8` |
| `encode_inline_n<N>(const char* data)` | Compile-time fixed-length encoding: `N` is a compile-time constant (1~8), returns `uint64_t` |

> Note: copying is forbidden; the `utf8_view` returned by `decode()` does not own memory, so the caller must keep the `code_value` alive.

## Free functions

| Interface | Description |
|------|------|
| `encode(const utf8_view& s)` | Encode into a `code_value` (accepts implicit conversion from `const char*`/`string_view`/`string`) |
| `equals(const code_value& a, const code_value& b)` | Equivalence comparison |

## Usage

```cpp
using namespace string_to_code;

// Short string: inline uint64_t
code_value v1("player");                 // const char* → utf8_view → code_value
bool inline1 = v1.is_inline();           // true
uint64_t key = v1.inline_value();        // can be used directly as a map key
utf8_view s1 = v1.decode();              // "player" (also implicitly convertible to string_view)

// Long string: uint64_t array
code_value v2("this_is_long_string");
bool inline2 = v2.is_inline();           // false
utf8_view s2 = v2.decode();             // "this_is_long_string"

// Equivalence comparison
code_value a("test");
code_value b("test");
bool same = a.equals(b);                 // true

// encode_equals: avoid constructing an intermediate code_value
code_value c("my_key");
bool match = c.encode_equals("my_key", 6);  // true, no code_value construction needed

// encode_inline: lightweight encoding, constructs no object
uint64_t id = code_value::encode_inline("abc", 3);  // returns uint64_t directly

// encode_inline_n: compile-time fixed length
constexpr uint64_t id2 = code_value::encode_inline_n<3>("abc");

// Free functions
auto code = encode("hello");
bool eq = equals(code, code_value("hello"));  // true

// Various sources implicitly convert to utf8_view
code_value v3(std::string_view("from_sv"));    // string_view → utf8_view
code_value v4{utf8_view(std::string("x"))};   // std::string → utf8_view
// Chinese UTF-8 case
utf8_view cn("你好世界");
code_value v5(cn);                      // 12 bytes, heap allocation
```

## Restrictions

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Copying a `code_value` | Copying is forbidden | Use move semantics |
| Destroying the `code_value` after `decode()` | The `utf8_view` dangles | Keep the `code_value` alive |
| Using `inline_value()` to compare an instance with `is_inline()=false` | The returned value is a cache of the first 8 bytes, not the full data | Use `equals()` for uniform comparison |
| Passing `n > 8` or `n == 0` to `encode_inline` | Returns 0 (rejected, does not read data) | Keep 1 ≤ `n` ≤8 for short-string encoding |
| `code_value v(utf8_view(s))` (parentheses) | Most Vexing Parse, parsed as a function declaration | Use list initialization `code_value v{utf8_view(s)}` |
