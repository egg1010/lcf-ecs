---
id: utf8_view
title: "utf8_view — UTF-8 字符串视图"
band: modules
group: utf8
group_title: "UTF-8 文本"
group_title_en: "UTF-8 Text"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 1
icon: W
header: "part/utf8pp/utf8_view.hpp"
---
全局命名空间。所有接口 `noexcept`。

非拥有型轻量级 UTF-8 字符串视图，类似 `std::string_view`，但提供码点级接口。只持有 `const char*` 与字节数，不复制数据。

字节级接口直接操作指针，码点级接口需遍历解码。与 `utf8pp` 互转：`utf8pp` 可经 `std::string_view` 中转构造自 `utf8_view`（`utf8_view` 隐式转 `std::string_view`，`utf8pp` 接收 `std::string_view`）；`utf8_view` 可由 `utf8pp` 的 `data()` + `byte_size()` 显式构造。

## 构造与赋值

| 接口 | 说明 |
|------|------|
| `utf8_view()` | 默认构造，空视图 |
| `utf8_view(const char* s)` / `utf8_view(const char* s, size_t byte_len)` | 从 C 字符串构造 |
| `utf8_view(const char8_t* s)` / `utf8_view(const char8_t* s, size_t byte_len)` | 从 `char8_t` 构造 |
| `utf8_view(std::string_view sv)` | 从 `string_view` 构造 |
| `utf8_view(std::u8string_view sv)` | 从 `u8string_view` 构造 |
| `utf8_view(const std::string& s)` / `utf8_view(const std::u8string& s)` | 从 std 字符串构造 |
| `operator=(const char*)` / `operator=(std::string_view)` | 赋值 |

## 容量

| 接口 | 说明 |
|------|------|
| `byte_size()` / `size_bytes()` / `length_bytes()` | 字节数 |
| `size()` / `length()` | 码点数 |
| `empty()` | 是否为空 |
| `max_size()` | 理论最大值（`size_t(-1)`） |

## 数据访问

| 接口 | 说明 |
|------|------|
| `data()` / `c_str()` | 原始字节指针（`data()` 空视图返回 `nullptr`，`c_str()` 返回 `""`） |
| `byte_view()` / `operator std::string_view()` | 转 `std::string_view`（隐式转换） |
| `byte_at(i)` | 字节级访问（越界返回 `'\0'`） |
| `at(cp_idx)` / `operator[](cp_idx)` | 码点级访问（越界返回 U+FFFD） |
| `front()` / `back()` | 首/尾码点（空视图返回 U+FFFD） |

## 迭代器

| 接口 | 说明 |
|------|------|
| `begin()` / `end()` / `cbegin()` / `cend()` | 码点级前向迭代器（`forward_iterator_tag`，仅支持 `++`） |
| `rbegin()` / `rend()` / `crbegin()` / `crend()` | 码点级反向迭代器（`bidirectional_iterator_tag`，支持 `++`/`--`） |
| `iterator` / `reverse_iterator` | 类型别名（等价 `const_iterator` / `const_reverse_iterator`） |
| `const_iterator::ptr()` | 暴露 `const char*`（用于与 C API 交互） |

> 注：正向迭代器为 forward（不支持 `--`），反向迭代器为 bidirectional（支持 `--`）。两者解引用均按值返回 `char32_t`（无 `->` 运算符）。

## 子串与修改

| 接口 | 说明 |
|------|------|
| `substr_bytes(byte_pos, byte_len=npos)` | 字节级子串 |
| `substr(cp_pos, cp_count=npos)` | 码点级子串 |
| `remove_prefix(byte_n)` | 移除前缀（STL 语义，字节级） |
| `remove_suffix(byte_n)` | 移除后缀（字节级） |
| `copy(char* buf, size_t byte_n, byte_pos=0)` | 拷贝到外部缓冲区 |
| `swap(utf8_view&)` / `swap(utf8_view&, utf8_view&)` | 交换 |

## 查找

| 接口 | 说明 |
|------|------|
| `find_byte(char c, byte_pos=0)` | 字节正向查找 |
| `rfind_byte(char c, byte_pos=npos)` | 字节逆向查找 |
| `find_bytes(std::string_view str, byte_pos=0)` | 字节子串正向查找 |
| `rfind_bytes(std::string_view str, byte_pos=npos)` | 字节子串逆向查找 |
| `find(char32_t cp, cp_pos=0)` / `find(const utf8_view&, cp_pos=0)` | 码点级正向查找 |
| `rfind(char32_t cp, cp_pos=npos)` / `rfind(const utf8_view&, cp_pos=npos)` | 码点级逆向查找 |
| `find_first_of(char32_t, cp_pos=0)` / `find_first_of(const utf8_view&, cp_pos=0)` | 首个匹配 |
| `find_last_of(char32_t, cp_pos=npos)` / `find_last_of(const utf8_view&, cp_pos=npos)` | 末个匹配 |
| `find_first_not_of(char32_t, cp_pos=0)` / `find_first_not_of(const utf8_view&, cp_pos=0)` | 首个不匹配 |
| `find_last_not_of(char32_t, cp_pos=npos)` / `find_last_not_of(const utf8_view&, cp_pos=npos)` | 末个不匹配 |
| `contains(char32_t)` / `contains(const utf8_view&)` | 包含判断 |
| `starts_with(char32_t)` | 码点级前缀判断 |
| `starts_with(const utf8_view&)` | 字节级前缀判断 |
| `ends_with(char32_t)` | 码点级后缀判断 |
| `ends_with(const utf8_view&)` | 字节级后缀判断 |

## 比较

| 接口 | 说明 |
|------|------|
| `compare(const utf8_view&)` / `compare(std::string_view)` / `compare(const char*)` | 三态比较（字节序） |
| `operator==` / `!=` / `<` / `>` / `<=` / `>=` | 与 `utf8_view` / `std::string_view` / `const char*` 比较 |
| `operator<=>(const utf8_view&)` / `operator<=>(std::string_view)` / `operator<=>(const char*)` | 三态比较运算符 |

## 只读查询

| 接口 | 说明 |
|------|------|
| `display_width()` | 显示宽度（East Asian Width: CJK/全角=2, 零宽=0, 其他=1） |
| `to_lower_into(out, cap)` | 小写转换写入外部缓冲，返回写入字节数（cap 不足返回所需字节数） |
| `to_upper_into(out, cap)` | 大写转换写入外部缓冲，返回写入字节数（同上） |
| `trimmed()` / `trimmed_left()` / `trimmed_right()` | 返回去除空白后的子视图（仅移动指针） |
| `is_ascii()` | 全 ASCII 判断 |
| `is_valid()` | 合法 UTF-8 校验（码点范围 + 最短形式） |
| `count(char32_t)` | 统计码点出现次数 |

```cpp
// 显示宽度 (对齐布局用)
size_t w = utf8_view("顺序访问").display_width();  // 8 (4 CJK × 2)

// 大小写转换 (写入用户缓冲)
char buf[64];
size_t n = utf8_view("ABC").to_lower_into(buf, sizeof(buf));  // n=3, buf="abc"

// trim (返回子 view, 不分配)
utf8_view t = utf8_view("  hello  ").trimmed();  // "hello"

// 校验
bool ok = utf8_view("Hello你好").is_valid();   // true
bool ascii = utf8_view("Hello").is_ascii();    // true

// 计数
size_t n = utf8_view("a,b,c").count(U',');     // 2
```

## 非成员接口

| 接口 | 说明 |
|------|------|
| `operator<<(std::ostream&, const utf8_view&)` | 流输出 |
| `std::hash<utf8_view>` | hash 特化（按字节 hash） |
| `utf8_display_width(const char*)` / `utf8_display_width(string_view)` | 直接算显示宽度，免构造 view |
| `utf8_cp_count(const char*)` / `utf8_cp_count(string_view)` | 直接算码点数 |
| `utf8_byte_offset(s, cp_idx)` | 第 cp_idx 个码点的字节偏移（越界返回 `npos`） |
| `utf8_is_valid(const char*)` / `utf8_is_valid(string_view)` | 合法 UTF-8 校验 |
| `utf8_is_ascii(const char*)` / `utf8_is_ascii(string_view)` | 纯 ASCII 判断 |
| `utf8_next_cp(p, end, *consumed=nullptr)` | 游标式解码一个码点 |
| `utf8_prev_cp(begin, p, *consumed=nullptr)` | 游标式回溯一个码点 |
| `utf8_next_line(*p, end, *out, delim='\n')` | 游标式读取一行（产出零拷贝子视图，`*p` 推进到下一行起点；切分语义与 `getline` 循环一致） |

```cpp
// 直接对 const char* / string_view 操作, 不必构造 view
size_t w = utf8_display_width("顺序访问");      // 8
size_t n = utf8_cp_count("Hello你好");          // 7
bool ok = utf8_is_valid("Hello你好");           // true
bool ascii = utf8_is_ascii("Hello");            // true

// 码点索引转字节偏移
size_t off = utf8_byte_offset("Hello你好", 5);  // 5 (第 5 个码点的字节起点)

// 游标式迭代 (适合手写循环)
const char* s = "Hello你好";
const char* p = s;
const char* end = s + std::strlen(s);
while (p < end) {
    size_t len = 0;
    char32_t cp = utf8_next_cp(p, end, &len);
    use(cp);
    p += len;
}

// 游标式逐行读取 (零拷贝, 不构造 utf8pp)
const char* text = "one\ntwo\nlast";
const char* lp = text;
const char* lend = text + std::strlen(text);
utf8_view line;
while (utf8_next_line(&lp, lend, &line)) {
    use(line);   // 依次得到 "one" "two" "last" (不含分隔符)
}
```

## 使用

```cpp

// === 构造 ===
utf8_view v1("Hello你好");          // C 字符串
utf8_view v2("Hello你好", 11);      // 显式字节长度
utf8_view v3(std::string_view("abc"));
utf8_view v4(u8"中文");

// === 容量 ===
v1.byte_size();                  // 11
v1.size();                       // 7 (码点数)
v1.empty();                      // false

// === 访问 ===
v1.byte_at(0);                   // 'H'
v1.get(0);                       // 'H'
v1.get(5);                       // '你' (U+4F60)
v1.front();                      // 'H'
v1.back();                       // '好'

// === 迭代器 ===
for (char32_t cp : v1) { /* 码点级遍历 */ }
for (auto it = v1.rbegin(); it != v1.rend(); ++it) { /* 反向 */ }

// === 子串 ===
utf8_view b1 = v1.substr_bytes(0, 5);   // "Hello"
utf8_view b2 = v1.substr(0, 5);         // "Hello你" (取 5 个码点)
v1.remove_prefix(6);                    // 移除前 6 字节 → "你好"
v1.remove_suffix(3);                    // 移除后 3 字节

// === 查找 ===
v1.find_byte('l');                      // 2
v1.rfind_byte('l');                     // 3
v1.find_bytes("ll");                    // 字节子串查找
v1.find(U'好');                         // 码点级查找
v1.rfind(U'好');
v1.find_first_of(utf8_view("aeiou"));
v1.find_last_not_of(U' ');
v1.contains(U'好');
v1.starts_with(U'H');
v1.ends_with(U'好');

// === 比较 ===
v1 == utf8_view("Hello你好");
v1 < utf8_view("World");
auto cmp = v1 <=> utf8_view("Hello");

// === 拷贝 ===
char buf[32];
size_t n = v1.copy(buf, sizeof(buf));

// === 与 utf8pp 互转 ===
utf8pp owned(v1.byte_view());          // 经 string_view 中转构造 utf8pp
utf8_view from_owned = utf8_view(owned.data(), owned.byte_size());

// === 流输出 ===
std::cout << v1;

// === 注意: 视图不持有内存, 源生命周期需保证 ===
utf8_view dangling;
{
    std::string temp = "hello";
    dangling = utf8_view(temp);    // temp 析构后 dangling 失效
}
// dangling.data() 已是悬垂指针
```

## 注意事项

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 视图持有内存的假设 | `utf8_view` 不拥有内存，源对象析构后视图悬垂 | 确保源对象生命周期覆盖视图使用范围 |
| 用 `size()` 做字节操作 | `size()` 是码点数，非字节数 | 用 `byte_size()` 取字节数 |
| 高频调用 `size()` / `at()` | 每次需遍历解码 | 高频场景转 `utf8pp` |
| `remove_prefix(n)` 传码点数 | `remove_prefix` 是字节级 | 码点级用 `substr(cp_pos, cp_count)` |
| 对视图调用 `to_lower()` / `split()` | 视图只读，无修改方法 | 用 `utf8pp` 或自行转换 |
| 字节级 `find_byte` 与码点级 `find` 混用 | 字节查找返回字节位置，码点查找返回码点索引 | 阅读接口前缀区分（`find_byte` vs `find`） |
| `starts_with(char32_t)` 与 `starts_with(utf8_view)` 混用 | 前者码点级需遍历，后者字节级直接比较 | 按场景选择，注意参数类型 |
| 正向迭代器 `--it` | 正向迭代器为 `forward_iterator_tag`，不支持 `--` | 用反向迭代器 `rbegin()`/`rend()` |
| 越界 `at()` / `front()` / `back()` | 返回 U+FFFD，非崩溃 | 检查索引或用 `operator[]` |
| 越界 `byte_at()` | 返回 `'\0'`，非崩溃 | 检查索引 |
| `data()` 与 `c_str()` 空视图返回值不同 | `data()` 返回 `nullptr`，`c_str()` 返回 `""` | 需要 C 字符串语义时用 `c_str()` |
| 期望 BOM / 校验接口 | `utf8_view` 不提供 BOM / 校验 | 用 `utf8pp::has_bom()` / `utf8pp::valid()` |
| 期望 `operator>>` / 字面量 / `to_string` | `utf8_view` 不提供这些接口 | 用 `utf8pp` 或经 `std::string_view` 中转 |
| 比较运算期望码点序 | 比较基于字节序（与 `std::string_view` 一致） | 字节序 = 码点序（UTF-8 特性），但需注意 |
