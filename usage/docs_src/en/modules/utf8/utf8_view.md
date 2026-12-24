---
id: utf8_view
title: "utf8_view — UTF-8 string view"
band: modules
group: utf8
group_title: "UTF-8 文本"
group_title_en: "UTF-8 Text"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 1
icon:
header: "part/utf8pp/utf8_view.hpp"
---
Global namespace. All interfaces are `noexcept`.

A non-owning lightweight UTF-8 string view, similar to `std::string_view`, but with code point-level interfaces. It holds only a `const char*` and a byte count, and does not copy data.

Byte-level interfaces operate directly on the pointer; code point-level interfaces must traverse and decode. Conversion with `utf8pp`: `utf8pp` can be constructed from `utf8_view` via `std::string_view` (`utf8_view` implicitly converts to `std::string_view`, and `utf8pp` accepts `std::string_view`); `utf8_view` can be explicitly constructed from `utf8pp`'s `data()` + `byte_size()`.

## Construction and assignment

| Interface | Description |
|------|------|
| `utf8_view()` | Default constructor, empty view |
| `utf8_view(const char* s)` / `utf8_view(const char* s, size_t byte_len)` | Construct from a C string |
| `utf8_view(const char8_t* s)` / `utf8_view(const char8_t* s, size_t byte_len)` | Construct from `char8_t` |
| `utf8_view(std::string_view sv)` | Construct from `string_view` |
| `utf8_view(std::u8string_view sv)` | Construct from `u8string_view` |
| `utf8_view(const std::string& s)` / `utf8_view(const std::u8string& s)` | Construct from std strings |
| `operator=(const char*)` / `operator=(std::string_view)` | Assignment |

## Capacity

| Interface | Description |
|------|------|
| `byte_size()` / `size_bytes()` / `length_bytes()` | Number of bytes |
| `size()` / `length()` | Number of code points |
| `empty()` | Whether empty |
| `max_size()` | Theoretical maximum (`size_t(-1)`) |

## Data access

| Interface | Description |
|------|------|
| `data()` / `c_str()` | Raw byte pointer (`data()` returns `nullptr` for an empty view, `c_str()` returns `""`) |
| `byte_view()` / `operator std::string_view()` | Convert to `std::string_view` (implicit conversion) |
| `byte_at(i)` | Byte-level access (out of range returns `'\0'`) |
| `at(cp_idx)` / `operator[](cp_idx)` | Code point-level access (out of range returns U+FFFD) |
| `front()` / `back()` | First/last code point (empty view returns U+FFFD) |

## Iterators

| Interface | Description |
|------|------|
| `begin()` / `end()` / `cbegin()` / `cend()` | Code point-level forward iterator (`forward_iterator_tag`, supports only `++`) |
| `rbegin()` / `rend()` / `crbegin()` / `crend()` | Code point-level reverse iterator (`bidirectional_iterator_tag`, supports `++`/`--`) |
| `iterator` / `reverse_iterator` | Type aliases (equivalent to `const_iterator` / `const_reverse_iterator`) |
| `const_iterator::ptr()` | Expose `const char*` (for interacting with C APIs) |

> Note: the forward iterator is forward-only (no `--`), and the reverse iterator is bidirectional (supports `--`). Both dereference to `char32_t` by value (no `->` operator).

## Substring and modification

| Interface | Description |
|------|------|
| `substr_bytes(byte_pos, byte_len=npos)` | Byte-level substring |
| `substr(cp_pos, cp_count=npos)` | Code point-level substring |
| `remove_prefix(byte_n)` | Remove a prefix (STL semantics, byte-level) |
| `remove_suffix(byte_n)` | Remove a suffix (byte-level) |
| `copy(char* buf, size_t byte_n, byte_pos=0)` | Copy to an external buffer |
| `swap(utf8_view&)` / `swap(utf8_view&, utf8_view&)` | Swap |

## Lookup

| Interface | Description |
|------|------|
| `find_byte(char c, byte_pos=0)` | Byte-level forward search |
| `rfind_byte(char c, byte_pos=npos)` | Byte-level reverse search |
| `find_bytes(std::string_view str, byte_pos=0)` | Byte-level substring forward search |
| `rfind_bytes(std::string_view str, byte_pos=npos)` | Byte-level substring reverse search |
| `find(char32_t cp, cp_pos=0)` / `find(const utf8_view&, cp_pos=0)` | Code point-level forward search |
| `rfind(char32_t cp, cp_pos=npos)` / `rfind(const utf8_view&, cp_pos=npos)` | Code point-level reverse search |
| `find_first_of(char32_t, cp_pos=0)` / `find_first_of(const utf8_view&, cp_pos=0)` | First match |
| `find_last_of(char32_t, cp_pos=npos)` / `find_last_of(const utf8_view&, cp_pos=npos)` | Last match |
| `find_first_not_of(char32_t, cp_pos=0)` / `find_first_not_of(const utf8_view&, cp_pos=0)` | First non-match |
| `find_last_not_of(char32_t, cp_pos=npos)` / `find_last_not_of(const utf8_view&, cp_pos=npos)` | Last non-match |
| `contains(char32_t)` / `contains(const utf8_view&)` | Contains check |
| `starts_with(char32_t)` | Code point-level prefix check |
| `starts_with(const utf8_view&)` | Byte-level prefix check |
| `ends_with(char32_t)` | Code point-level suffix check |
| `ends_with(const utf8_view&)` | Byte-level suffix check |

## Comparison

| Interface | Description |
|------|------|
| `compare(const utf8_view&)` / `compare(std::string_view)` / `compare(const char*)` | Three-way comparison (byte order) |
| `operator==` / `!=` / `<` / `>` / `<=` / `>=` | Compare with `utf8_view` / `std::string_view` / `const char*` |
| `operator<=>(const utf8_view&)` / `operator<=>(std::string_view)` / `operator<=>(const char*)` | Three-way comparison operators |

## Read-only queries

| Interface | Description |
|------|------|
| `display_width()` | Display width (East Asian Width: CJK/fullwidth = 2, zero width = 0, others = 1) |
| `to_lower_into(out, cap)` | Convert to lowercase into an external buffer, returns bytes written (if cap is insufficient, returns the required byte count) |
| `to_upper_into(out, cap)` | Convert to uppercase into an external buffer, returns bytes written (as above) |
| `trimmed()` / `trimmed_left()` / `trimmed_right()` | Return a sub-view with whitespace stripped (moves the pointer only) |
| `is_ascii()` | Whether all ASCII |
| `is_valid()` | Valid UTF-8 validation (code point range + shortest form) |
| `count(char32_t)` | Count occurrences of a code point |

```cpp
// Display width (for alignment/layout)
size_t w = utf8_view("顺序访问").display_width();  // 8 (4 CJK × 2)

// Case conversion (writes into a user buffer)
char buf[64];
size_t n = utf8_view("ABC").to_lower_into(buf, sizeof(buf));  // n=3, buf="abc"

// trim (returns a sub-view, no allocation)
utf8_view t = utf8_view("  hello  ").trimmed();  // "hello"

// Validation
bool ok = utf8_view("Hello你好").is_valid();   // true
bool ascii = utf8_view("Hello").is_ascii();    // true

// Count
size_t n = utf8_view("a,b,c").count(U',');     // 2
```

## Non-member interfaces

| Interface | Description |
|------|------|
| `operator<<(std::ostream&, const utf8_view&)` | Stream output |
| `std::hash<utf8_view>` | hash specialization (byte-wise hash) |
| `utf8_display_width(const char*)` / `utf8_display_width(string_view)` | Compute display width directly, without constructing a view |
| `utf8_cp_count(const char*)` / `utf8_cp_count(string_view)` | Compute the code point count directly |
| `utf8_byte_offset(s, cp_idx)` | Byte offset of the cp_idx-th code point (out of range returns `npos`) |
| `utf8_is_valid(const char*)` / `utf8_is_valid(string_view)` | Valid UTF-8 validation |
| `utf8_is_ascii(const char*)` / `utf8_is_ascii(string_view)` | Pure ASCII check |
| `utf8_next_cp(p, end, *consumed=nullptr)` | Cursor-style decoding of one code point |
| `utf8_prev_cp(begin, p, *consumed=nullptr)` | Cursor-style step back one code point |
| `utf8_next_line(*p, end, *out, delim='\n')` | Cursor-style line reading (produces a zero-copy sub-view, advances `*p` to the start of the next line; splitting semantics match a `getline` loop) |

```cpp
// Operate directly on const char* / string_view, no need to construct a view
size_t w = utf8_display_width("顺序访问");      // 8
size_t n = utf8_cp_count("Hello你好");          // 7
bool ok = utf8_is_valid("Hello你好");           // true
bool ascii = utf8_is_ascii("Hello");            // true

// Code point index to byte offset
size_t off = utf8_byte_offset("Hello你好", 5);  // 5 (byte start of the 5th code point)

// Cursor-style iteration (suits hand-written loops)
const char* s = "Hello你好";
const char* p = s;
const char* end = s + std::strlen(s);
while (p < end) {
    size_t len = 0;
    char32_t cp = utf8_next_cp(p, end, &len);
    use(cp);
    p += len;
}

// Cursor-style line-by-line reading (zero-copy, no utf8pp constructed)
const char* text = "one\ntwo\nlast";
const char* lp = text;
const char* lend = text + std::strlen(text);
utf8_view line;
while (utf8_next_line(&lp, lend, &line)) {
    use(line);   // yields "one" "two" "last" in turn (without delimiters)
}
```

## Usage

```cpp

// === Construction ===
utf8_view v1("Hello你好");          // C string
utf8_view v2("Hello你好", 11);      // explicit byte length
utf8_view v3(std::string_view("abc"));
utf8_view v4(u8"中文");

// === Capacity ===
v1.byte_size();                  // 11
v1.size();                       // 7 (code points)
v1.empty();                      // false

// === Access ===
v1.byte_at(0);                   // 'H'
v1.get(0);                       // 'H'
v1.get(5);                       // '你' (U+4F60)
v1.front();                      // 'H'
v1.back();                       // '好'

// === Iterators ===
for (char32_t cp : v1) { /* code point-level traversal */ }
for (auto it = v1.rbegin(); it != v1.rend(); ++it) { /* reverse */ }

// === Substring ===
utf8_view b1 = v1.substr_bytes(0, 5);   // "Hello"
utf8_view b2 = v1.substr(0, 5);         // "Hello你" (take 5 code points)
v1.remove_prefix(6);                    // remove the first 6 bytes → "你好"
v1.remove_suffix(3);                    // remove the last 3 bytes

// === Lookup ===
v1.find_byte('l');                      // 2
v1.rfind_byte('l');                     // 3
v1.find_bytes("ll");                    // byte substring search
v1.find(U'好');                         // code point-level search
v1.rfind(U'好');
v1.find_first_of(utf8_view("aeiou"));
v1.find_last_not_of(U' ');
v1.contains(U'好');
v1.starts_with(U'H');
v1.ends_with(U'好');

// === Comparison ===
v1 == utf8_view("Hello你好");
v1 < utf8_view("World");
auto cmp = v1 <=> utf8_view("Hello");

// === Copy ===
char buf[32];
size_t n = v1.copy(buf, sizeof(buf));

// === Conversion with utf8pp ===
utf8pp owned(v1.byte_view());          // construct utf8pp via a string_view
utf8_view from_owned = utf8_view(owned.data(), owned.byte_size());

// === Stream output ===
std::cout << v1;

// === Note: the view does not own memory; the source must outlive it ===
utf8_view dangling;
{
    std::string temp = "hello";
    dangling = utf8_view(temp);    // dangling becomes invalid after temp is destroyed
}
// dangling.data() is now a dangling pointer
```

## Restrictions

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Assuming the view owns memory | `utf8_view` does not own memory; the view dangles after the source object is destroyed | Ensure the source object outlives the view's use |
| Using `size()` for byte operations | `size()` is the code point count, not the byte count | Use `byte_size()` for the byte count |
| Calling `size()` / `at()` frequently | Each call must traverse and decode | Convert to `utf8pp` in hot paths |
| Passing a code point count to `remove_prefix(n)` | `remove_prefix` is byte-level | Use `substr(cp_pos, cp_count)` for code point level |
| Calling `to_lower()` / `split()` on a view | The view is read-only and has no mutating methods | Use `utf8pp` or convert yourself |
| Mixing byte-level `find_byte` with code point-level `find` | Byte search returns a byte position; code point search returns a code point index | Distinguish by the interface prefix (`find_byte` vs `find`) |
| Mixing `starts_with(char32_t)` and `starts_with(utf8_view)` | The former is code point-level and must traverse; the latter is byte-level and compares directly | Choose per case and mind the parameter type |
| `--it` on a forward iterator | The forward iterator is `forward_iterator_tag` and does not support `--` | Use the reverse iterators `rbegin()`/`rend()` |
| Out-of-range `at()` / `front()` / `back()` | Returns U+FFFD, not a crash | Check the index or use `operator[]` |
| Out-of-range `byte_at()` | Returns `'\0'`, not a crash | Check the index |
| `data()` and `c_str()` return different values for an empty view | `data()` returns `nullptr`, `c_str()` returns `""` | Use `c_str()` when C string semantics are needed |
| Expecting BOM / validation interfaces | `utf8_view` provides no BOM / validation | Use `utf8pp::has_bom()` / `utf8pp::valid()` |
| Expecting `operator>>` / literals / `to_string` | `utf8_view` does not provide these interfaces | Use `utf8pp` or go through `std::string_view` |
| Expecting comparison in code point order | Comparison is based on byte order (consistent with `std::string_view`) | Byte order = code point order (a UTF-8 property), but be aware of it |
