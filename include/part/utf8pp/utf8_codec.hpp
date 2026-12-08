#pragma once

// 模块 UTF-8 编解码核心 (无依赖, 供 utf8pp / utf8_view 共享)

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <bit>
#include "../force_inline.hpp"

// 指令集 SSE2 检测: x86/x64 启用, ARM64 标量回退
#if defined(__SSE2__) || (defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64)))
#include <emmintrin.h>
#define LCF_UTF8_HAS_SSE2 1
#else
#define LCF_UTF8_HAS_SSE2 0
#endif

namespace detail_utf8 {

// 序列长度查表: 0=非法首字节, 1=ASCII, 2/3/4=多字节序列
inline constexpr uint8_t k_utf8_seq_len[256] = {
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,
    2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2, 2,2,2,2,2,2,2,2,2,2,2,2,2,2,
    3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,
    4,4,4,4,4,4,4,4,
    0,0,0,0,0,0,0,0
};

[[nodiscard]] constexpr bool is_valid_codepoint(uint32_t cp) noexcept
{
    if (cp > 0x10FFFF) return false;
    if (cp >= 0xD800 && cp <= 0xDFFF) return false;
    return true;
}

[[nodiscard]] constexpr bool is_shortest_form(uint32_t cp, uint8_t seq_len) noexcept
{
    if (seq_len == 2 && cp < 0x80)   return false;
    if (seq_len == 3 && cp < 0x800)  return false;
    if (seq_len == 4 && cp < 0x10000) return false;
    return true;
}

// 单码点解码
[[nodiscard]] LCF_FORCE_INLINE
bool utf8_decode_one(const uint8_t* p, const uint8_t* end,
                     uint32_t* out_cp, size_t* out_len) noexcept
{
    if (out_cp == nullptr || out_len == nullptr) [[unlikely]]
    {
        return false;
    }
    *out_cp = 0xFFFD;
    *out_len = 0;
    if (p == nullptr || end == nullptr || p >= end) [[unlikely]]
    {
        return false;
    }

    uint8_t lead = *p;
    *out_len = 1;

    // ASCII 快速路径
    if (lead < 0x80) [[likely]]
    {
        *out_cp = lead;
        return true;
    }

    uint8_t seq_len = k_utf8_seq_len[lead];
    if (seq_len == 0) return false;

    if (p + seq_len > end)
    {
        *out_len = static_cast<size_t>(end - p);
        return false;
    }

    // 校验 continuation 字节并解码
    uint32_t cp = 0;
    if (seq_len == 2)
    {
        uint32_t b1 = p[1];
        if (((b1 ^ 0x80) & 0xC0) != 0) return false;
        cp = (static_cast<uint32_t>(lead & 0x1F) << 6) | (b1 & 0x3F);
    }
    else if (seq_len == 3)
    {
        uint32_t b1 = p[1], b2 = p[2];
        if ((((b1 ^ 0x80) | (b2 ^ 0x80)) & 0xC0) != 0) return false;
        cp = (static_cast<uint32_t>(lead & 0x0F) << 12)
           | (static_cast<uint32_t>(b1 & 0x3F) << 6)
           | (b2 & 0x3F);
    }
    else
    {
        uint32_t b1 = p[1], b2 = p[2], b3 = p[3];
        if ((((b1 ^ 0x80) | (b2 ^ 0x80) | (b3 ^ 0x80)) & 0xC0) != 0) return false;
        cp = (static_cast<uint32_t>(lead & 0x07) << 18)
           | (static_cast<uint32_t>(b1 & 0x3F) << 12)
           | (static_cast<uint32_t>(b2 & 0x3F) << 6)
           | (b3 & 0x3F);
    }

    if (!is_valid_codepoint(cp)) { *out_len = seq_len; return false; }
    if (!is_shortest_form(cp, seq_len)) { *out_len = seq_len; return false; }

    *out_cp = cp;
    *out_len = seq_len;
    return true;
}

// 无校验快速解码: 仅查表+位移, 不校验 continuation/codepoint/shortest_form
// 用于已确认合法 UTF-8 的遍历路径
[[nodiscard]] LCF_FORCE_INLINE
char32_t utf8_decode_unchecked(const uint8_t* p) noexcept
{
    uint8_t lead = *p;
    if (lead < 0x80) return static_cast<char32_t>(lead);
    uint8_t seq_len = k_utf8_seq_len[lead];
    if (seq_len == 2)
    {
        return static_cast<char32_t>(
            (static_cast<uint32_t>(lead & 0x1F) << 6) | (p[1] & 0x3F));
    }
    if (seq_len == 3)
    {
        return static_cast<char32_t>(
            (static_cast<uint32_t>(lead & 0x0F) << 12)
            | (static_cast<uint32_t>(p[1] & 0x3F) << 6)
            | (p[2] & 0x3F));
    }
    if (seq_len == 4)
    {
        return static_cast<char32_t>(
            (static_cast<uint32_t>(lead & 0x07) << 18)
            | (static_cast<uint32_t>(p[1] & 0x3F) << 12)
            | (static_cast<uint32_t>(p[2] & 0x3F) << 6)
            | (p[3] & 0x3F));
    }
    return 0xFFFD;
}

// 有界无校验解码: 与 utf8_decode_unchecked 相同的查表快速路径,
// 但序列超出 end (截断尾序列) 或非法 lead 时返回 U+FFFD, 绝不越 end 读取。
// 用于未确认 UTF-8 合法性的遍历路径 (utf8pp/utf8_view 构造不校验合法性)。
[[nodiscard]] LCF_FORCE_INLINE
char32_t utf8_decode_unchecked_bounded(const uint8_t* p, const uint8_t* end) noexcept
{
    if (p >= end) return 0xFFFD;
    uint8_t lead = *p;
    if (lead < 0x80) return static_cast<char32_t>(lead);
    uint8_t seq_len = k_utf8_seq_len[lead];
    if (seq_len == 0 || static_cast<size_t>(end - p) < seq_len) return 0xFFFD;
    return utf8_decode_unchecked(p);
}

// 单码点编码
[[nodiscard]] LCF_FORCE_INLINE
bool utf8_encode_one(uint32_t cp, uint8_t* buf, size_t* out_len) noexcept
{
    if (cp >= 0x80) [[unlikely]]
    {
        if (!is_valid_codepoint(cp)) return false;
        if (cp < 0x800)
        {
            buf[0] = static_cast<uint8_t>(0xC0 | (cp >> 6));
            buf[1] = static_cast<uint8_t>(0x80 | (cp & 0x3F));
            *out_len = 2;
        }
        else if (cp < 0x10000)
        {
            buf[0] = static_cast<uint8_t>(0xE0 | (cp >> 12));
            buf[1] = static_cast<uint8_t>(0x80 | ((cp >> 6) & 0x3F));
            buf[2] = static_cast<uint8_t>(0x80 | (cp & 0x3F));
            *out_len = 3;
        }
        else
        {
            buf[0] = static_cast<uint8_t>(0xF0 | (cp >> 18));
            buf[1] = static_cast<uint8_t>(0x80 | ((cp >> 12) & 0x3F));
            buf[2] = static_cast<uint8_t>(0x80 | ((cp >> 6) & 0x3F));
            buf[3] = static_cast<uint8_t>(0x80 | (cp & 0x3F));
            *out_len = 4;
        }
        return true;
    }
    // ASCII 快速路径
    buf[0] = static_cast<uint8_t>(cp);
    *out_len = 1;
    return true;
}

// 指令集 SSE2 码点计数: 统计非 continuation 字节 (= 码点数)
#if LCF_UTF8_HAS_SSE2
[[nodiscard]] LCF_FORCE_INLINE
size_t count_codepoints(const uint8_t* p, const uint8_t* end) noexcept
{
    size_t count = 0;
    if (p == nullptr) return 0;   // 空串: 避免 null+偏移 的指针算术 UB
    const __m128i mask_C0 = _mm_set1_epi8(static_cast<char>(0xC0));
    const __m128i mask_80 = _mm_set1_epi8(static_cast<char>(0x80));
    while (p + 32 <= end)
    {
        __m128i v0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        __m128i v1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p + 16));
        uint32_t hi_mask = (static_cast<uint32_t>(_mm_movemask_epi8(v1)) << 16)
                         | static_cast<uint16_t>(_mm_movemask_epi8(v0));
        if (hi_mask == 0)
        {
            count += 32;
        }
        else
        {
            __m128i m0 = _mm_and_si128(v0, mask_C0);
            __m128i m1 = _mm_and_si128(v1, mask_C0);
            __m128i cont0 = _mm_cmpeq_epi8(m0, mask_80);
            __m128i cont1 = _mm_cmpeq_epi8(m1, mask_80);
            uint32_t cont_mask = (static_cast<uint32_t>(_mm_movemask_epi8(cont1)) << 16)
                               | static_cast<uint16_t>(_mm_movemask_epi8(cont0));
            count += 32 - static_cast<size_t>(std::popcount(cont_mask));
        }
        p += 32;
    }
    if (p + 16 <= end)
    {
        __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        uint16_t hi_mask = static_cast<uint16_t>(_mm_movemask_epi8(v));
        if (hi_mask == 0)
        {
            count += 16;
        }
        else
        {
            __m128i m = _mm_and_si128(v, mask_C0);
            __m128i cont = _mm_cmpeq_epi8(m, mask_80);
            uint16_t cont_mask = static_cast<uint16_t>(_mm_movemask_epi8(cont));
            count += 16 - static_cast<size_t>(std::popcount(cont_mask));
        }
        p += 16;
    }
    while (p < end)
    {
        if ((*p & 0xC0) != 0x80) ++count;
        ++p;
    }
    return count;
}
#else
// 算法 SWAR 码点计数 (ARM64 标量回退): 统计非 continuation 字节
[[nodiscard]] LCF_FORCE_INLINE
size_t count_codepoints(const uint8_t* p, const uint8_t* end) noexcept
{
    size_t count = 0;
    if (p == nullptr) return 0;   // 空串: 避免 null+偏移 的指针算术 UB
    while (p + 32 <= end)
    {
        uint64_t c0, c1, c2, c3;
        std::memcpy(&c0, p,      8);
        std::memcpy(&c1, p + 8,  8);
        std::memcpy(&c2, p + 16, 8);
        std::memcpy(&c3, p + 24, 8);
        uint64_t x0 = c0 ^ 0x8080808080808080ULL;
        uint64_t x1 = c1 ^ 0x8080808080808080ULL;
        uint64_t x2 = c2 ^ 0x8080808080808080ULL;
        uint64_t x3 = c3 ^ 0x8080808080808080ULL;
        uint64_t nc0 = (x0 | (x0 << 1)) & 0x8080808080808080ULL;
        uint64_t nc1 = (x1 | (x1 << 1)) & 0x8080808080808080ULL;
        uint64_t nc2 = (x2 | (x2 << 1)) & 0x8080808080808080ULL;
        uint64_t nc3 = (x3 | (x3 << 1)) & 0x8080808080808080ULL;
        count += static_cast<size_t>(std::popcount(nc0))
              + static_cast<size_t>(std::popcount(nc1))
              + static_cast<size_t>(std::popcount(nc2))
              + static_cast<size_t>(std::popcount(nc3));
        p += 32;
    }
    while (p + 8 <= end)
    {
        uint64_t chunk;
        std::memcpy(&chunk, p, 8);
        uint64_t x = chunk ^ 0x8080808080808080ULL;
        uint64_t non_cont = (x | (x << 1)) & 0x8080808080808080ULL;
        count += static_cast<size_t>(std::popcount(non_cont));
        p += 8;
    }
    while (p < end)
    {
        if ((*p & 0xC0) != 0x80) ++count;
        ++p;
    }
    return count;
}
#endif

// 指令集 SSE2 码点计数 + ASCII 检测
#if LCF_UTF8_HAS_SSE2
[[nodiscard]] LCF_FORCE_INLINE
size_t count_codepoints_and_ascii(const uint8_t* p, const uint8_t* end, bool& all_ascii) noexcept
{
    size_t count = 0;
    all_ascii = true;
    const __m128i mask_C0 = _mm_set1_epi8(static_cast<char>(0xC0));
    const __m128i mask_80 = _mm_set1_epi8(static_cast<char>(0x80));
    // 阶段 1: ASCII 检测 + 计数 (首个非 ASCII 块后退出)
    while (p + 32 <= end)
    {
        __m128i v0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        __m128i v1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p + 16));
        uint32_t hi_mask = (static_cast<uint32_t>(_mm_movemask_epi8(v1)) << 16)
                         | static_cast<uint16_t>(_mm_movemask_epi8(v0));
        if (hi_mask == 0)
        {
            count += 32;
            p += 32;
            continue;
        }
        all_ascii = false;
        __m128i m0 = _mm_and_si128(v0, mask_C0);
        __m128i m1 = _mm_and_si128(v1, mask_C0);
        __m128i cont0 = _mm_cmpeq_epi8(m0, mask_80);
        __m128i cont1 = _mm_cmpeq_epi8(m1, mask_80);
        uint32_t cont_mask = (static_cast<uint32_t>(_mm_movemask_epi8(cont1)) << 16)
                           | static_cast<uint16_t>(_mm_movemask_epi8(cont0));
        count += 32 - static_cast<size_t>(std::popcount(cont_mask));
        p += 32;
        break;
    }
    // 阶段 2: 非 ASCII 计数
    while (p + 32 <= end)
    {
        __m128i v0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        __m128i v1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p + 16));
        __m128i m0 = _mm_and_si128(v0, mask_C0);
        __m128i m1 = _mm_and_si128(v1, mask_C0);
        __m128i cont0 = _mm_cmpeq_epi8(m0, mask_80);
        __m128i cont1 = _mm_cmpeq_epi8(m1, mask_80);
        uint32_t cont_mask = (static_cast<uint32_t>(_mm_movemask_epi8(cont1)) << 16)
                           | static_cast<uint16_t>(_mm_movemask_epi8(cont0));
        count += 32 - static_cast<size_t>(std::popcount(cont_mask));
        p += 32;
    }
    if (p + 16 <= end)
    {
        __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        uint16_t hi_mask = static_cast<uint16_t>(_mm_movemask_epi8(v));
        if (hi_mask == 0)
        {
            count += 16;
        }
        else
        {
            all_ascii = false;
            __m128i m = _mm_and_si128(v, mask_C0);
            __m128i cont = _mm_cmpeq_epi8(m, mask_80);
            uint16_t cont_mask = static_cast<uint16_t>(_mm_movemask_epi8(cont));
            count += 16 - static_cast<size_t>(std::popcount(cont_mask));
        }
        p += 16;
    }
    while (p < end)
    {
        if ((*p & 0xC0) != 0x80) ++count;
        if (*p & 0x80) all_ascii = false;
        ++p;
    }
    return count;
}

// 融合扫描+拷贝: 单次遍历完成码点计数 + ASCII 检测 + 拷贝
#if LCF_UTF8_HAS_SSE2
[[nodiscard]] LCF_FORCE_INLINE
size_t fused_count_copy_and_ascii(const uint8_t* src, uint8_t* dst, size_t len, bool& all_ascii) noexcept
{
    size_t count = 0;
    all_ascii = true;
    const uint8_t* p = src;
    const uint8_t* end = src + len;
    uint8_t* d = dst;
    const __m128i mask_C0 = _mm_set1_epi8(static_cast<char>(0xC0));
    const __m128i mask_80 = _mm_set1_epi8(static_cast<char>(0x80));
    // 阶段 1: ASCII 检测 + 计数 + 拷贝
    while (p + 32 <= end)
    {
        __m128i v0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        __m128i v1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p + 16));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(d), v0);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(d + 16), v1);
        uint32_t hi_mask = (static_cast<uint32_t>(_mm_movemask_epi8(v1)) << 16)
                         | static_cast<uint16_t>(_mm_movemask_epi8(v0));
        if (hi_mask == 0)
        {
            count += 32;
            p += 32;
            d += 32;
            continue;
        }
        all_ascii = false;
        __m128i m0 = _mm_and_si128(v0, mask_C0);
        __m128i m1 = _mm_and_si128(v1, mask_C0);
        __m128i cont0 = _mm_cmpeq_epi8(m0, mask_80);
        __m128i cont1 = _mm_cmpeq_epi8(m1, mask_80);
        uint32_t cont_mask = (static_cast<uint32_t>(_mm_movemask_epi8(cont1)) << 16)
                           | static_cast<uint16_t>(_mm_movemask_epi8(cont0));
        count += 32 - static_cast<size_t>(std::popcount(cont_mask));
        p += 32;
        d += 32;
        // 阶段 2: 非 ASCII 计数 + 拷贝
        while (p + 32 <= end)
        {
            __m128i v0b = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
            __m128i v1b = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p + 16));
            _mm_storeu_si128(reinterpret_cast<__m128i*>(d), v0b);
            _mm_storeu_si128(reinterpret_cast<__m128i*>(d + 16), v1b);
            __m128i m0b = _mm_and_si128(v0b, mask_C0);
            __m128i m1b = _mm_and_si128(v1b, mask_C0);
            __m128i cont0b = _mm_cmpeq_epi8(m0b, mask_80);
            __m128i cont1b = _mm_cmpeq_epi8(m1b, mask_80);
            uint32_t cont_maskb = (static_cast<uint32_t>(_mm_movemask_epi8(cont1b)) << 16)
                                 | static_cast<uint16_t>(_mm_movemask_epi8(cont0b));
            count += 32 - static_cast<size_t>(std::popcount(cont_maskb));
            p += 32;
            d += 32;
        }
        break;
    }
    // 尾部 16 字节
    if (p + 16 <= end)
    {
        __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(d), v);
        uint16_t hi_mask = static_cast<uint16_t>(_mm_movemask_epi8(v));
        if (hi_mask == 0)
        {
            count += 16;
        }
        else
        {
            all_ascii = false;
            __m128i m = _mm_and_si128(v, mask_C0);
            __m128i cont = _mm_cmpeq_epi8(m, mask_80);
            uint16_t cont_mask = static_cast<uint16_t>(_mm_movemask_epi8(cont));
            count += 16 - static_cast<size_t>(std::popcount(cont_mask));
        }
        p += 16;
        d += 16;
    }
    // 尾部逐字节
    while (p < end)
    {
        *d = *p;
        if ((*p & 0xC0) != 0x80) ++count;
        if (*p & 0x80) all_ascii = false;
        ++p;
        ++d;
    }
    return count;
}
#else
[[nodiscard]] LCF_FORCE_INLINE
size_t fused_count_copy_and_ascii(const uint8_t* src, uint8_t* dst, size_t len, bool& all_ascii) noexcept
{
    size_t count = 0;
    all_ascii = true;
    const uint8_t* p = src;
    const uint8_t* end = src + len;
    uint8_t* d = dst;
    while (p + 32 <= end)
    {
        uint64_t c0, c1, c2, c3;
        std::memcpy(&c0, p, 8);
        std::memcpy(&c1, p + 8, 8);
        std::memcpy(&c2, p + 16, 8);
        std::memcpy(&c3, p + 24, 8);
        std::memcpy(d, p, 32);
        uint64_t or_hi = (c0 | c1 | c2 | c3) & 0x8080808080808080ULL;
        if (or_hi)
        {
            all_ascii = false;
            uint64_t x0 = c0 ^ 0x8080808080808080ULL;
            uint64_t x1 = c1 ^ 0x8080808080808080ULL;
            uint64_t x2 = c2 ^ 0x8080808080808080ULL;
            uint64_t x3 = c3 ^ 0x8080808080808080ULL;
            uint64_t nc0 = (x0 | (x0 << 1)) & 0x8080808080808080ULL;
            uint64_t nc1 = (x1 | (x1 << 1)) & 0x8080808080808080ULL;
            uint64_t nc2 = (x2 | (x2 << 1)) & 0x8080808080808080ULL;
            uint64_t nc3 = (x3 | (x3 << 1)) & 0x8080808080808080ULL;
            count += static_cast<size_t>(std::popcount(nc0))
                  + static_cast<size_t>(std::popcount(nc1))
                  + static_cast<size_t>(std::popcount(nc2))
                  + static_cast<size_t>(std::popcount(nc3));
        }
        else
        {
            count += 32;
        }
        p += 32;
        d += 32;
    }
    while (p + 8 <= end)
    {
        uint64_t chunk;
        std::memcpy(&chunk, p, 8);
        std::memcpy(d, p, 8);
        uint64_t hi = chunk & 0x8080808080808080ULL;
        if (hi)
        {
            all_ascii = false;
            uint64_t x = chunk ^ 0x8080808080808080ULL;
            uint64_t non_cont = (x | (x << 1)) & 0x8080808080808080ULL;
            count += static_cast<size_t>(std::popcount(non_cont));
        }
        else
        {
            count += 8;
        }
        p += 8;
        d += 8;
    }
    while (p < end)
    {
        *d = *p;
        if ((*p & 0xC0) != 0x80) ++count;
        if (*p & 0x80) all_ascii = false;
        ++p;
        ++d;
    }
    return count;
}
#endif
#else
[[nodiscard]] LCF_FORCE_INLINE
size_t count_codepoints_and_ascii(const uint8_t* p, const uint8_t* end, bool& all_ascii) noexcept
{
    size_t count = 0;
    all_ascii = true;
    while (p + 32 <= end)
    {
        uint64_t c0, c1, c2, c3;
        std::memcpy(&c0, p,      8);
        std::memcpy(&c1, p + 8,  8);
        std::memcpy(&c2, p + 16, 8);
        std::memcpy(&c3, p + 24, 8);
        uint64_t or_hi = (c0 | c1 | c2 | c3) & 0x8080808080808080ULL;
        if (or_hi)
        {
            all_ascii = false;
            uint64_t x0 = c0 ^ 0x8080808080808080ULL;
            uint64_t x1 = c1 ^ 0x8080808080808080ULL;
            uint64_t x2 = c2 ^ 0x8080808080808080ULL;
            uint64_t x3 = c3 ^ 0x8080808080808080ULL;
            uint64_t nc0 = (x0 | (x0 << 1)) & 0x8080808080808080ULL;
            uint64_t nc1 = (x1 | (x1 << 1)) & 0x8080808080808080ULL;
            uint64_t nc2 = (x2 | (x2 << 1)) & 0x8080808080808080ULL;
            uint64_t nc3 = (x3 | (x3 << 1)) & 0x8080808080808080ULL;
            count += static_cast<size_t>(std::popcount(nc0))
                  + static_cast<size_t>(std::popcount(nc1))
                  + static_cast<size_t>(std::popcount(nc2))
                  + static_cast<size_t>(std::popcount(nc3));
        }
        else
        {
            count += 32;
        }
        p += 32;
    }
    while (p + 8 <= end)
    {
        uint64_t chunk;
        std::memcpy(&chunk, p, 8);
        uint64_t hi = chunk & 0x8080808080808080ULL;
        if (hi)
        {
            all_ascii = false;
            uint64_t x = chunk ^ 0x8080808080808080ULL;
            uint64_t non_cont = (x | (x << 1)) & 0x8080808080808080ULL;
            count += static_cast<size_t>(std::popcount(non_cont));
        }
        else
        {
            count += 8;
        }
        p += 8;
    }
    while (p < end)
    {
        if ((*p & 0xC0) != 0x80) ++count;
        if (*p & 0x80) all_ascii = false;
        ++p;
    }
    return count;
}

// 非 SSE 平台的融合扫描+拷贝: 逐字节完成计数 + ASCII 检测 + 拷贝
[[nodiscard]] LCF_FORCE_INLINE
size_t fused_count_copy_and_ascii(const uint8_t* src, uint8_t* dst, size_t len, bool& all_ascii) noexcept
{
    size_t count = 0;
    all_ascii = true;
    const uint8_t* p = src;
    uint8_t* d = dst;
    const uint8_t* end = src + len;
    while (p < end)
    {
        *d = *p;
        if ((*p & 0xC0) != 0x80) ++count;
        if (*p & 0x80) all_ascii = false;
        ++p;
        ++d;
    }
    return count;
}
#endif

[[nodiscard]] LCF_FORCE_INLINE
const uint8_t* advance_codepoint(const uint8_t* p, const uint8_t* end) noexcept
{
    if (p >= end) return end;
    uint8_t lead = *p;
    uint8_t seq = k_utf8_seq_len[lead];
    if (seq == 0) seq = 1;
    const uint8_t* next = p + seq;
    return next > end ? end : next;
}

// 批量前进 n 个码点
[[nodiscard]] LCF_FORCE_INLINE
const uint8_t* advance_codepoints(const uint8_t* p, const uint8_t* end, size_t n) noexcept
{
    while (n > 0 && p < end)
    {
        // ASCII 快速路径: SWAR 批量跳过连续 ASCII
        if (*p < 0x80) [[likely]]
        {
            while (n >= 8 && p + 8 <= end)
            {
                uint64_t chunk;
                std::memcpy(&chunk, p, 8);
                uint64_t hi = chunk & 0x8080808080808080ULL;
                if (hi != 0)
                {
                    int bit = std::countr_zero(hi);
                    size_t ascii_in_chunk = static_cast<size_t>(bit) >> 3;
                    p += ascii_in_chunk;
                    n -= ascii_in_chunk;
                    break;
                }
                p += 8;
                n -= 8;
            }
            while (n > 0 && p < end && *p < 0x80)
            {
                ++p;
                --n;
            }
            if (p == end || n == 0) return p;
            if (*p < 0x80)
            {
                continue;
            }
        }
        p = advance_codepoint(p, end);
        --n;
    }
    return p;
}

[[nodiscard]] LCF_FORCE_INLINE
const uint8_t* retreat_codepoint(const uint8_t* begin, const uint8_t* p) noexcept
{
    if (p <= begin) return begin;
    const uint8_t* q = p - 1;
    int n = 3;
    while (n > 0 && q > begin && (*q & 0xC0) == 0x80) { --q; --n; }
    return q;
}

} // 命名空间 detail_utf8

// === 编解码函数 (对外导出) ===

[[nodiscard]] constexpr LCF_FORCE_INLINE
char32_t to_char(uint32_t cp) noexcept
{
    return static_cast<char32_t>(cp);
}

[[nodiscard]] constexpr LCF_FORCE_INLINE
uint32_t to_int(char32_t ch) noexcept
{
    return static_cast<uint32_t>(ch);
}

// 解码 UTF-8 → 码点数组
[[nodiscard]] LCF_FORCE_INLINE
size_t utf8_to_codepoints(const char* __restrict src, size_t src_len,
                           uint32_t* __restrict out, size_t out_cap,
                           bool* out_has_err = nullptr) noexcept
{
    const uint8_t* p = reinterpret_cast<const uint8_t*>(src);
    const uint8_t* end = p + src_len;
    size_t count = 0;
    bool has_err = false;

    while (p < end)
    {
        // ASCII 快速路径: SWAR 批量扫描连续 ASCII 字节
        if (*p < 0x80) [[likely]]
        {
            const uint8_t* ascii_start = p;
            while (p + 8 <= end)
            {
                uint64_t chunk;
                std::memcpy(&chunk, p, 8);
                uint64_t hi = chunk & 0x8080808080808080ULL;
                if (hi == 0) { p += 8; continue; }
                int bit = std::countr_zero(hi);
                p += static_cast<size_t>(bit) >> 3;
                break;
            }
            while (p < end && *p < 0x80) ++p;
            size_t ascii_n = static_cast<size_t>(p - ascii_start);
            if (count + ascii_n <= out_cap)
            {
                for (size_t i = 0; i < ascii_n; ++i)
                {
                    out[count + i] = ascii_start[i];
                }
            }
            count += ascii_n;
            continue;
        }

        uint32_t cp = 0;
        size_t len = 0;
        bool ok = detail_utf8::utf8_decode_one(p, end, &cp, &len);
        if (!ok) has_err = true;
        if (count < out_cap) out[count] = cp;
        ++count;
        p += len;
    }

    if (out_has_err) *out_has_err = has_err;
    return count;
}

[[nodiscard]] LCF_FORCE_INLINE
size_t codepoints_to_char32(const uint32_t* cps, size_t cp_count,
                             char32_t* __restrict out, size_t out_cap,
                             bool* out_has_err = nullptr) noexcept
{
    bool has_err = false;
    for (size_t i = 0; i < cp_count; ++i)
    {
        uint32_t cp = cps[i];
        if (!detail_utf8::is_valid_codepoint(cp))
        {
            has_err = true;
            cp = 0xFFFD;
        }
        if (i < out_cap) out[i] = static_cast<char32_t>(cp);
    }
    if (out_has_err) *out_has_err = has_err;
    return cp_count;
}

// 码点数组 → UTF-8 (批量编码)
[[nodiscard]] LCF_FORCE_INLINE
size_t char32_to_utf8(const char32_t* src, size_t src_len,
                       char* __restrict out, size_t out_cap,
                       bool* out_has_err = nullptr) noexcept
{
    uint8_t* o = reinterpret_cast<uint8_t*>(out);
    size_t pos = 0;
    bool has_err = false;

    for (size_t i = 0; i < src_len; ++i)
    {
        uint32_t cp = static_cast<uint32_t>(src[i]);

        // ASCII 快速路径: 2 码点一组 SWAR 扫描
        if (cp < 0x80) [[likely]]
        {
            size_t j = i;
            while (j + 2 <= src_len)
            {
                uint64_t chunk;
                std::memcpy(&chunk, src + j, 8);
                if ((chunk & 0xFFFFFF80FFFFFF80ULL) != 0) break;
                j += 2;
            }
            while (j < src_len && static_cast<uint32_t>(src[j]) < 0x80) ++j;
            size_t ascii_n = j - i;
            if (pos + ascii_n <= out_cap)
            {
                for (size_t k = 0; k < ascii_n; ++k)
                {
                    o[pos + k] = static_cast<uint8_t>(src[i + k]);
                }
            }
            pos += ascii_n;
            i = j - 1;
            continue;
        }

        if (!detail_utf8::is_valid_codepoint(cp))
        {
            has_err = true;
            cp = 0xFFFD;
        }

        if (cp < 0x800)
        {
            if (pos + 2 <= out_cap)
            {
                o[pos]     = static_cast<uint8_t>(0xC0 | (cp >> 6));
                o[pos + 1] = static_cast<uint8_t>(0x80 | (cp & 0x3F));
            }
            pos += 2;
        }
        else if (cp < 0x10000)
        {
            if (pos + 3 <= out_cap)
            {
                o[pos]     = static_cast<uint8_t>(0xE0 | (cp >> 12));
                o[pos + 1] = static_cast<uint8_t>(0x80 | ((cp >> 6) & 0x3F));
                o[pos + 2] = static_cast<uint8_t>(0x80 | (cp & 0x3F));
            }
            pos += 3;
        }
        else
        {
            if (pos + 4 <= out_cap)
            {
                o[pos]     = static_cast<uint8_t>(0xF0 | (cp >> 18));
                o[pos + 1] = static_cast<uint8_t>(0x80 | ((cp >> 12) & 0x3F));
                o[pos + 2] = static_cast<uint8_t>(0x80 | ((cp >> 6) & 0x3F));
                o[pos + 3] = static_cast<uint8_t>(0x80 | (cp & 0x3F));
            }
            pos += 4;
        }
    }
    if (out_has_err) *out_has_err = has_err;
    return pos;
}
