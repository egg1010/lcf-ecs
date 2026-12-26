#pragma once

// 字符串类: 拥有内存, SSO + 码点偏移缓存, 实现拆分到 detail/*.hpp

#include <new>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <cstdarg>
#include <cerrno>
#include <compare>
#include <string_view>
#include <string>
#include <array>
#include <vector>
#include <span>
#include <type_traits>
#include <iterator>
#include <iostream>
#include <limits>
#include "../force_inline.hpp"
#include "../bitmap.hpp"
#include "../dense.hpp"
#include "utf8_codec.hpp"
#include "utf8_view.hpp"
#include "unicode_data.hpp"
#include "../../config/utf8pp_config.hpp"
// OOM 统一漏斗: 分配失败一律 memory::handle_oom (诊断 + om_err_out_of_memory + 钩子)
#include "../memory/oom_handler.hpp"

// 内存分配层: 启用时接入 layered_allocator, 否则回退 malloc/free
#if defined(UTF8PP_USE_LAYERED_ALLOCATOR)
#include "../memory/layered_allocator.hpp"

inline memory::layered_allocator utf8pp_pool_{};

[[nodiscard]] LCF_FORCE_INLINE void* utf8pp_alloc(size_t n) noexcept { return utf8pp_pool_.acquire(n); }

LCF_FORCE_INLINE void utf8pp_free(void* p, size_t /*n*/) noexcept { (void)utf8pp_pool_.soft_delete(p); }

LCF_FORCE_INLINE void utf8pp_free(void* p) noexcept { (void)utf8pp_pool_.soft_delete(p); }
#else
[[nodiscard]] LCF_FORCE_INLINE void* utf8pp_alloc(size_t n) noexcept { return std::malloc(n); }
LCF_FORCE_INLINE void utf8pp_free(void* p) noexcept { return std::free(p); }
LCF_FORCE_INLINE void utf8pp_free(void* p, size_t /*n*/) noexcept { return std::free(p); }
#endif

class utf8pp
{
public:
    #include "detail/iterators.hpp"
    #include "detail/construct.hpp"
    #include "detail/capacity.hpp"
    #include "detail/modify.hpp"
    #include "detail/search.hpp"
    #include "detail/predicates.hpp"
    #include "detail/convert.hpp"
    #include "detail/string_ops.hpp"
    #include "detail/unicode.hpp"
    #include "detail/private.hpp"
    #include "detail/getline.hpp"
};

// 非成员函数与运算符（原 nonmember.hpp）
// 通用模块不依赖 ecs 配置头, 宏未定义时按默认栈策略
#ifndef LCF_MINIMAL_STACK
#define LCF_MINIMAL_STACK 0
#endif

// === 非成员 operator+ 系列 ===
[[nodiscard]] inline utf8pp operator+(const utf8pp& lhs, const utf8pp& rhs)
{
    utf8pp r;
    r.reserve(lhs.byte_size() + rhs.byte_size());
    r.append(lhs);
    r.append(rhs);
    return r;
}

[[nodiscard]] inline utf8pp operator+(const utf8pp& lhs, char32_t rhs)
{
    utf8pp r(lhs);
    r.push_back(rhs);
    return r;
}

[[nodiscard]] inline utf8pp operator+(char32_t lhs, const utf8pp& rhs)
{
    utf8pp r;
    r.push_back(lhs);
    r.append(rhs);
    return r;
}

[[nodiscard]] inline utf8pp operator+(const utf8pp& lhs, const char* rhs)
{
    utf8pp r;
    r.reserve(lhs.byte_size() + (rhs ? std::strlen(rhs) : 0));
    r.append(lhs);
    r.append(rhs);
    return r;
}

[[nodiscard]] inline utf8pp operator+(const char* lhs, const utf8pp& rhs)
{
    utf8pp r;
    r.reserve((lhs ? std::strlen(lhs) : 0) + rhs.byte_size());
    r.append(lhs);
    r.append(rhs);
    return r;
}

[[nodiscard]] inline utf8pp operator+(const utf8pp& lhs, std::string_view rhs)
{
    utf8pp r;
    r.reserve(lhs.byte_size() + rhs.size());
    r.append(lhs);
    r.append(rhs);
    return r;
}

[[nodiscard]] inline utf8pp operator+(std::string_view lhs, const utf8pp& rhs)
{
    utf8pp r;
    r.reserve(lhs.size() + rhs.byte_size());
    r.append(lhs);
    r.append(rhs);
    return r;
}

[[nodiscard]] inline utf8pp operator+(const utf8pp& lhs, const char8_t* rhs)
{
    utf8pp r(lhs);
    r.append(rhs);
    return r;
}

[[nodiscard]] inline utf8pp operator+(const char8_t* lhs, const utf8pp& rhs)
{
    utf8pp r(lhs);
    r.append(rhs);
    return r;
}

// === 与 std::string / u8string / u32string 互操作的 operator+ ===
[[nodiscard]] inline utf8pp operator+(const utf8pp& lhs, const std::string& rhs)
{
    utf8pp r(lhs);
    r.append(rhs.data(), rhs.size());
    return r;
}
[[nodiscard]] inline utf8pp operator+(const std::string& lhs, const utf8pp& rhs)
{
    utf8pp r(lhs.data(), lhs.size());
    r.append(rhs);
    return r;
}
[[nodiscard]] inline utf8pp operator+(const utf8pp& lhs, const std::u8string& rhs)
{
    utf8pp r(lhs);
    r.append(reinterpret_cast<const char*>(rhs.data()), rhs.size());
    return r;
}
[[nodiscard]] inline utf8pp operator+(const std::u8string& lhs, const utf8pp& rhs)
{
    utf8pp r(reinterpret_cast<const char*>(lhs.data()), lhs.size());
    r.append(rhs);
    return r;
}
[[nodiscard]] inline utf8pp operator+(const utf8pp& lhs, const std::u32string& rhs)
{
    utf8pp r(lhs);
    for (char32_t c : rhs) r.push_back(c);
    return r;
}
[[nodiscard]] inline utf8pp operator+(const std::u32string& lhs, const utf8pp& rhs)
{
    utf8pp r(lhs.data(), lhs.size());
    r.append(rhs);
    return r;
}

// === 流操作符 ===
inline std::ostream& operator<<(std::ostream& os, const utf8pp& s)
{
    os.write(s.data(), static_cast<std::streamsize>(s.byte_size()));
    return os;
}

inline std::istream& operator>>(std::istream& is, utf8pp& s)
{
    s.clear();
#if LCF_MINIMAL_STACK
    char* buf = static_cast<char*>(::operator new(4096, std::nothrow));
    if (buf) [[likely]]
    {
        while (is.read(buf, 4096) || is.gcount() > 0)
        {
            s.append(buf, static_cast<size_t>(is.gcount()));
        }
        ::operator delete(buf);
        return is;
    }
    char small[256];
    while (is.read(small, sizeof(small)) || is.gcount() > 0)
    {
        s.append(small, static_cast<size_t>(is.gcount()));
    }
#else
    char buf[4096];
    while (is.read(buf, sizeof(buf)) || is.gcount() > 0)
    {
        s.append(buf, static_cast<size_t>(is.gcount()));
    }
#endif
    return is;
}

// === getline: 从流读取一行 (分隔符默认 '\n', 遇到 EOF 或分隔符停止) ===
// 语义与 std::getline 对齐: 命中分隔符流状态不变; 读尽无分隔符设 eofbit;
// 一字节未读到设 failbit; 空行有效
inline std::istream& getline(std::istream& is, utf8pp& s, char delim = '\n')
{
    s.clear();
    if (is)
    {
        s.getline_read_core(is, delim);
    }
    return is;
}

// === 非成员 swap ===
inline void swap(utf8pp& lhs, utf8pp& rhs) noexcept { lhs.swap(rhs); }

// === 数字 → utf8pp (类似 std::to_string, 无异常) ===
[[nodiscard]] inline utf8pp to_utf8pp(int v)
{
    char buf[16];
    int n = std::snprintf(buf, sizeof(buf), "%d", v);
    return (n > 0) ? utf8pp(buf, static_cast<size_t>(n)) : utf8pp();
}

[[nodiscard]] inline utf8pp to_utf8pp(long v)
{
    char buf[24];
    int n = std::snprintf(buf, sizeof(buf), "%ld", v);
    return (n > 0) ? utf8pp(buf, static_cast<size_t>(n)) : utf8pp();
}

[[nodiscard]] inline utf8pp to_utf8pp(long long v)
{
    char buf[24];
    int n = std::snprintf(buf, sizeof(buf), "%lld", v);
    return (n > 0) ? utf8pp(buf, static_cast<size_t>(n)) : utf8pp();
}

[[nodiscard]] inline utf8pp to_utf8pp(unsigned v)
{
    char buf[16];
    int n = std::snprintf(buf, sizeof(buf), "%u", v);
    return (n > 0) ? utf8pp(buf, static_cast<size_t>(n)) : utf8pp();
}

[[nodiscard]] inline utf8pp to_utf8pp(unsigned long v)
{
    char buf[24];
    int n = std::snprintf(buf, sizeof(buf), "%lu", v);
    return (n > 0) ? utf8pp(buf, static_cast<size_t>(n)) : utf8pp();
}

[[nodiscard]] inline utf8pp to_utf8pp(unsigned long long v)
{
    char buf[24];
    int n = std::snprintf(buf, sizeof(buf), "%llu", v);
    return (n > 0) ? utf8pp(buf, static_cast<size_t>(n)) : utf8pp();
}

[[nodiscard]] inline utf8pp to_utf8pp(float v)
{
    char buf[32];
    int n = std::snprintf(buf, sizeof(buf), "%g", static_cast<double>(v));
    return (n > 0) ? utf8pp(buf, static_cast<size_t>(n)) : utf8pp();
}

[[nodiscard]] inline utf8pp to_utf8pp(double v)
{
    char buf[32];
    int n = std::snprintf(buf, sizeof(buf), "%g", v);
    return (n > 0) ? utf8pp(buf, static_cast<size_t>(n)) : utf8pp();
}

[[nodiscard]] inline utf8pp to_utf8pp(long double v)
{
    char buf[48];
    int n = std::snprintf(buf, sizeof(buf), "%Lg", v);
    return (n > 0) ? utf8pp(buf, static_cast<size_t>(n)) : utf8pp();
}

// === utf8pp::format (printf 风格, 内部 vsnprintf; 不抛异常, 失败返回空串) ===
[[nodiscard]] inline utf8pp utf8pp_format(const char* fmt, ...)
{
    if (!fmt) return utf8pp();
    std::va_list ap;
    va_start(ap, fmt);
#if LCF_MINIMAL_STACK
    std::va_list probe;
    va_copy(probe, ap);
    int n = std::vsnprintf(nullptr, 0, fmt, probe);
    va_end(probe);
    if (n < 0) { va_end(ap); return utf8pp(); }
    std::string tmp(static_cast<size_t>(n), '\0');
    int n2 = std::vsnprintf(tmp.data(), tmp.size() + 1, fmt, ap);
    va_end(ap);
    if (n2 < 0) return utf8pp();
    return utf8pp(tmp.data(), static_cast<size_t>(n2));
#else
    char buf[1024];
    int n = std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n < 0) return utf8pp();
    if (static_cast<size_t>(n) < sizeof(buf)) return utf8pp(buf, static_cast<size_t>(n));
    // 大于栈缓冲: 动态分配
    std::string tmp(static_cast<size_t>(n), '\0');
    va_start(ap, fmt);
    int n2 = std::vsnprintf(tmp.data(), tmp.size() + 1, fmt, ap);
    va_end(ap);
    if (n2 < 0) return utf8pp();
    return utf8pp(tmp.data(), static_cast<size_t>(n2));
#endif
}

// 静态成员版本 format (与 std::format 风格统一, 但用 printf 格式串)
// 用法: utf8pp::format("x=%d y=%s", 42, "hi")
[[nodiscard]] inline utf8pp utf8pp_vformat(const char* fmt, std::va_list ap)
{
    if (!fmt) return utf8pp();
#if LCF_MINIMAL_STACK
    std::va_list probe;
    va_copy(probe, ap);
    int n = std::vsnprintf(nullptr, 0, fmt, probe);
    va_end(probe);
    if (n < 0) return utf8pp();
    std::string tmp(static_cast<size_t>(n), '\0');
    std::va_list ap2;
    va_copy(ap2, ap);
    int n2 = std::vsnprintf(tmp.data(), tmp.size() + 1, fmt, ap2);
    va_end(ap2);
    if (n2 < 0) return utf8pp();
    return utf8pp(tmp.data(), static_cast<size_t>(n2));
#else
    char buf[1024];
    int n = std::vsnprintf(buf, sizeof(buf), fmt, ap);
    if (n < 0) return utf8pp();
    if (static_cast<size_t>(n) < sizeof(buf)) return utf8pp(buf, static_cast<size_t>(n));
    std::string tmp(static_cast<size_t>(n), '\0');
    std::va_list ap2;
    va_copy(ap2, ap);
    int n2 = std::vsnprintf(tmp.data(), tmp.size() + 1, fmt, ap2);
    va_end(ap2);
    if (n2 < 0) return utf8pp();
    return utf8pp(tmp.data(), static_cast<size_t>(n2));
#endif
}

// 类内静态方法的定义 (前向声明的 format/vformat)
[[nodiscard]] inline utf8pp utf8pp::format(const char* fmt, ...)
{
    if (!fmt) return utf8pp();
    std::va_list ap;
    va_start(ap, fmt);
#if LCF_MINIMAL_STACK
    std::va_list probe;
    va_copy(probe, ap);
    int n = std::vsnprintf(nullptr, 0, fmt, probe);
    va_end(probe);
    if (n < 0) { va_end(ap); return utf8pp(); }
    std::string tmp(static_cast<size_t>(n), '\0');
    int n2 = std::vsnprintf(tmp.data(), tmp.size() + 1, fmt, ap);
    va_end(ap);
    if (n2 < 0) return utf8pp();
    return utf8pp(tmp.data(), static_cast<size_t>(n2));
#else
    char buf[1024];
    int n = std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n < 0) return utf8pp();
    if (static_cast<size_t>(n) < sizeof(buf)) return utf8pp(buf, static_cast<size_t>(n));
    std::string tmp(static_cast<size_t>(n), '\0');
    va_start(ap, fmt);
    int n2 = std::vsnprintf(tmp.data(), tmp.size() + 1, fmt, ap);
    va_end(ap);
    if (n2 < 0) return utf8pp();
    return utf8pp(tmp.data(), static_cast<size_t>(n2));
#endif
}

[[nodiscard]] inline utf8pp utf8pp::vformat(const char* fmt, std::va_list ap)
{
    return utf8pp_vformat(fmt, ap);
}

// === 字面量运算符 ===
[[nodiscard]] inline utf8pp operator""_u8(const char* s, size_t len)
{
    return utf8pp(s, len);
}

[[nodiscard]] inline utf8pp operator""_u8(const char8_t* s, size_t len)
{
    return utf8pp(reinterpret_cast<const char*>(s), len);
}

[[nodiscard]] inline utf8pp operator""_utf8(const char* s, size_t len)
{
    return utf8pp(s, len);
}

[[nodiscard]] inline utf8pp operator""_utf8(const char8_t* s, size_t len)
{
    return utf8pp(reinterpret_cast<const char*>(s), len);
}

// === std::hash 特化 ===
namespace std {
template <>
struct hash<utf8pp>
{
    size_t operator()(const utf8pp& s) const noexcept
    {
        const char* p = s.data();
        size_t n = s.byte_size();
        size_t h = 14695981039346656037ULL;
        while (n >= 8)
        {
            uint64_t chunk;
            std::memcpy(&chunk, p, 8);
            h = (h ^ chunk) * 1099511628211ULL;
            p += 8;
            n -= 8;
        }
        while (n > 0)
        {
            h ^= static_cast<size_t>(static_cast<unsigned char>(*p));
            h *= 1099511628211ULL;
            ++p;
            --n;
        }
        // 终结混淆
        h ^= h >> 33;
        h *= 0xFF51AFD7ED558CCDULL;
        h ^= h >> 33;
        return h;
    }
};

// === std::swap 特化 (与 std::swap(std::string&, std::string&) 对齐) ===
template <>
inline void swap<utf8pp>(utf8pp& a, utf8pp& b) noexcept(noexcept(a.swap(b)))
{
    a.swap(b);
}
} // namespace std

// === 非成员对称比较运算符 (避免 const char*/std::string lhs 时构造临时 utf8pp) ===
[[nodiscard]] inline bool operator==(const char* lhs, const utf8pp& rhs) noexcept { return rhs == lhs; }
[[nodiscard]] inline bool operator==(std::string_view lhs, const utf8pp& rhs) noexcept { return rhs == lhs; }
[[nodiscard]] inline bool operator==(const std::string& lhs, const utf8pp& rhs) noexcept { return rhs == lhs; }
[[nodiscard]] inline bool operator==(char32_t lhs, const utf8pp& rhs) noexcept { return rhs == lhs; }

[[nodiscard]] inline bool operator!=(const char* lhs, const utf8pp& rhs) noexcept { return !(rhs == lhs); }
[[nodiscard]] inline bool operator!=(std::string_view lhs, const utf8pp& rhs) noexcept { return !(rhs == lhs); }
[[nodiscard]] inline bool operator!=(const std::string& lhs, const utf8pp& rhs) noexcept { return !(rhs == lhs); }
[[nodiscard]] inline bool operator!=(char32_t lhs, const utf8pp& rhs) noexcept { return !(rhs == lhs); }

[[nodiscard]] inline std::strong_ordering operator<=>(const char* lhs, const utf8pp& rhs) noexcept
{
    int c = rhs.compare(lhs);
    if (c < 0) return std::strong_ordering::greater;
    if (c > 0) return std::strong_ordering::less;
    return std::strong_ordering::equal;
}
[[nodiscard]] inline std::strong_ordering operator<=>(std::string_view lhs, const utf8pp& rhs) noexcept
{
    int c = rhs.compare(lhs);
    if (c < 0) return std::strong_ordering::greater;
    if (c > 0) return std::strong_ordering::less;
    return std::strong_ordering::equal;
}
[[nodiscard]] inline std::strong_ordering operator<=>(const std::string& lhs, const utf8pp& rhs) noexcept
{
    int c = rhs.compare(lhs);
    if (c < 0) return std::strong_ordering::greater;
    if (c > 0) return std::strong_ordering::less;
    return std::strong_ordering::equal;
}

// === C++20 std::erase / std::erase_if 自由函数 (与 std::erase(std::string, value) 对齐) ===
// 注意: utf8pp 的 erase(cp_idx, n) 是码点级; 这里提供单码点 erase 和谓词 erase_if
// 放在全局命名空间 (utf8pp 非 std 容器, 不放入 std; 但与 std::erase 用法一致)
[[nodiscard]] inline size_t erase(utf8pp& s, char32_t cp)
{
    size_t removed = 0;
    size_t pos = s.find(cp);
    while (pos != utf8pp::npos)
    {
        s.erase(pos, 1);
        ++removed;
        pos = s.find(cp, pos);
    }
    return removed;
}

template <typename Pred>
[[nodiscard]] inline size_t erase_if(utf8pp& s, Pred pred)
{
    size_t removed = 0;
    size_t i = 0;
    while (i < s.size())
    {
        if (pred(s[i])) { s.erase(i, 1); ++removed; }
        else ++i;
    }
    return removed;
}

// === std::formatter 特化 (C++20 std::format 支持, 可选) ===
// 支持: 原始输出 / width / fill / align / 大小写转换 / display_width 对齐
#if __cpp_lib_format >= 201907L
#include <format>
template <>
struct std::formatter<utf8pp>
{
    char fill_{' '};
    char align_{0};     // 0 = 默认 (字符串左对齐), '<' '>' '^'
    int width_{-1};
    bool upper_{false}; // U: 大写
    bool lower_{false}; // L: 小写
    bool title_{false}; // T: 标题大小写
    bool disp_w_{false};// C: 按 display_width 对齐 (East Asian Width 感知)

    constexpr auto parse(std::format_parse_context& ctx)
    {
        auto it = ctx.begin();
        auto end = ctx.end();
        // [[fill]align][width][type]
        if (it != end && (*it == '<' || *it == '>' || *it == '^'))
        {
            align_ = *it;
            ++it;
        }
        else if (it + 1 != end &&
                 *it != '<' && *it != '>' && *it != '^' && *it != '{' &&
                 (it[1] == '<' || it[1] == '>' || it[1] == '^'))
        {
            fill_ = *it;
            align_ = it[1];
            it += 2;
        }
        // 宽度 width (数字)
        if (it != end && (*it >= '0' && *it <= '9'))
        {
            int w = 0;
            constexpr int max_w = 2147483647;
            while (it != end && *it >= '0' && *it <= '9')
            {
                const int digit = *it - '0';
                if (w > (max_w - digit) / 10) { w = max_w; }
                else { w = w * 10 + digit; }
                ++it;
            }
            width_ = w;
        }
        // 类型标志 type (大小写 / display_width)
        while (it != end && *it != '}')
        {
            if (*it == 'U') upper_ = true;
            else if (*it == 'L') lower_ = true;
            else if (*it == 'T') title_ = true;
            else if (*it == 'C') disp_w_ = true;
            else if (*it == 's') { /* default */ }
            else
            {
                // 未知格式字符: 上报后忽略并继续解析 (++it 保证不死循环)
                if (!std::is_constant_evaluated())
                {
                    (void)::report_error(om_err_invalid_argument, ::om_error_site{"utf8pp::formatter", "format_spec", static_cast<unsigned char>(*it), std::source_location::current()});
                }
            }
            ++it;
        }
        return it;
    }

    auto format(const utf8pp& s, std::format_context& ctx) const
    {
        utf8pp tmp;
        if (upper_)      tmp = utf8pp(s).to_upper();
        else if (lower_) tmp = utf8pp(s).to_lower();
        else if (title_) tmp = utf8pp(s).to_title();
        else             tmp = s;
        const utf8pp& out = tmp;

        if (width_ < 0)
        {
            return std::format_to(ctx.out(), "{}",
                std::string_view(out.data(), out.byte_size()));
        }

        size_t cur_w = disp_w_ ? out.display_width() : out.size();
        size_t target_w = static_cast<size_t>(width_);
        if (cur_w >= target_w)
        {
            return std::format_to(ctx.out(), "{}",
                std::string_view(out.data(), out.byte_size()));
        }

        char fill_buf[1] = {fill_};
        size_t fill_len = 1;
        size_t total_pad = target_w - cur_w;
        size_t left_pad = 0, right_pad = 0;
        char eff_align = (align_ == 0) ? '<' : align_; // 字符串默认左对齐
        if (eff_align == '<') right_pad = total_pad;
        else if (eff_align == '>') left_pad = total_pad;
        else { left_pad = total_pad / 2; right_pad = total_pad - left_pad; }

        auto out_it = ctx.out();
        for (size_t i = 0; i < left_pad; ++i)
            out_it = std::format_to(out_it, "{}", std::string_view(fill_buf, fill_len));
        out_it = std::format_to(out_it, "{}",
            std::string_view(out.data(), out.byte_size()));
        for (size_t i = 0; i < right_pad; ++i)
            out_it = std::format_to(out_it, "{}", std::string_view(fill_buf, fill_len));
        return out_it;
    }
};
#endif
