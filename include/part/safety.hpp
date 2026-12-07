// safety.hpp - 安全限制 + 字节序处理 + Base64 编解码
#pragma once

#include "dense.hpp"
#include <bit>
#include <cstring>
#include <string>
#include <string_view>
#include <cstdint>
#include <type_traits>

// ============================================================================
// 安全限制
// ============================================================================
struct safety_limits {
    size_t   max_file_size       = 256 * 1024 * 1024;
    size_t   max_string_length    = 16 * 1024 * 1024;
    size_t   max_array_elements   = 10 * 1000 * 1000;
    size_t   max_object_fields    = 65536;
    uint32_t max_depth            = 64;
    // RLE 解压输出上限 (防解压炸弹); 公开 rle_decompress 的默认 max_out
    size_t   max_decompressed_size = 256ull * 1024 * 1024;
};

// 编解码函数的 noexcept 与 std::string 分配冲突: OOM 会直接 terminate.
// 禁异常约束下的取舍: 入口做尺寸闸门, 超限直接返回空串/失败, 不进入分配路径;
// 闸门之内的极端 OOM 仍会 terminate.
namespace detail {

[[nodiscard]] constexpr bool is_little_endian() noexcept {
    return std::endian::native == std::endian::little;
}

template<typename T>
void write_le(T value, char* out) noexcept {
    static_assert(std::is_trivially_copyable_v<T>);
    if constexpr (is_little_endian())
    {
        std::memcpy(out, &value, sizeof(T));
    }
    else
    {
        auto* bytes = reinterpret_cast<const unsigned char*>(&value);
        for (size_t i = 0; i < sizeof(T); ++i)
        {
            out[i] = static_cast<char>(bytes[sizeof(T) - 1 - i]);
        }
    }
}

template<typename T>
[[nodiscard]] T read_le(const char* src) noexcept {
    static_assert(std::is_trivially_copyable_v<T>);
    if constexpr (is_little_endian())
    {
        T v;
        std::memcpy(&v, src, sizeof(T));
        return v;
    }
    else
    {
        T v;
        auto* bytes = reinterpret_cast<unsigned char*>(&v);
        for (size_t i = 0; i < sizeof(T); ++i)
        {
            bytes[i] = static_cast<unsigned char>(src[sizeof(T) - 1 - i]);
        }
        return v;
    }
}

// ============================================================================
// Base64 编解码 (RFC 4648, 无换行)
// ============================================================================
inline constexpr char b64_table[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

inline std::string base64_encode(const void* data, size_t len) noexcept
{
    // 入口尺寸闸门: 超限不分配, 直接返回空串 (见 detail 处 noexcept 取舍说明)
    if (len > safety_limits{}.max_string_length)
    {
        return {};
    }
    const auto* p = static_cast<const unsigned char*>(data);
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (size_t i = 0; i < len; i += 3)
    {
        uint32_t n = static_cast<uint32_t>(p[i]) << 16;
        if (i + 1 < len)
        {
            n |= static_cast<uint32_t>(p[i + 1]) << 8;
        }
        if (i + 2 < len)
        {
            n |= static_cast<uint32_t>(p[i + 2]);
        }
        out.push_back(b64_table[(n >> 18) & 0x3F]);
        out.push_back(b64_table[(n >> 12) & 0x3F]);
        out.push_back(i + 1 < len ? b64_table[(n >> 6) & 0x3F] : '=');
        out.push_back(i + 2 < len ? b64_table[n & 0x3F] : '=');
    }
    return out;
}

inline int b64_decode_char(char c) noexcept
{
    if (c >= 'A' && c <= 'Z')
    {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z')
    {
        return c - 'a' + 26;
    }
    if (c >= '0' && c <= '9')
    {
        return c - '0' + 52;
    }
    if (c == '+')
    {
        return 62;
    }
    if (c == '/')
    {
        return 63;
    }
    return -1;
}

// 宽进语义 (有意保留): 非法字符 ('=' / 换行 / 空格 / 其他) 一律被跳过,
// 不报错, 可能返回不完整数据; 存档路径请用 base64_decode_strict
inline std::string base64_decode(std::string_view s) noexcept
{
    // 入口尺寸闸门: 超限不分配, 直接返回空串
    if (s.size() > safety_limits{}.max_string_length)
    {
        return {};
    }
    std::string out;
    out.reserve((s.size() / 4) * 3);
    uint32_t buf = 0;
    int bits = 0;
    for (char c : s)
    {
        if (c == '=' || c == '\n' || c == '\r' || c == ' ')
        {
            continue;
        }
        int v = b64_decode_char(c);
        if (v < 0)
        {
            continue;
        }
        buf = (buf << 6) | static_cast<uint32_t>(v);
        bits += 6;
        if (bits >= 8)
        {
            bits -= 8;
            out.push_back(static_cast<char>((buf >> bits) & 0xFF));
        }
    }
    return out;
}

// 严格解码: 长度非 4 的倍数 / 非法字符 / 填充位置错误 一律返回 false;
// 失败时 out 被清空, 不留脏前缀
inline bool base64_decode_strict(std::string_view s, std::string& out) noexcept
{
    out.clear();
    // 入口尺寸闸门: 超限不分配, 直接失败
    if (s.size() > safety_limits{}.max_string_length)
    {
        return false;
    }
    if (s.size() % 4 != 0)
    {
        return false;
    }
    out.reserve((s.size() / 4) * 3);
    size_t pad = 0;
    uint32_t buf = 0;
    int bits = 0;
    for (size_t i = 0; i < s.size(); ++i)
    {
        char c = s[i];
        if (c == '=')
        {
            if (i + 2 < s.size())
            {
                out.clear();
                return false;
            }
            ++pad;
            if (pad > 2)
            {
                out.clear();
                return false;
            }
            continue;
        }
        if (pad != 0)
        {
            out.clear();
            return false;
        }
        int v = b64_decode_char(c);
        if (v < 0)
        {
            out.clear();
            return false;
        }
        buf = (buf << 6) | static_cast<uint32_t>(v);
        bits += 6;
        if (bits >= 8)
        {
            bits -= 8;
            out.push_back(static_cast<char>((buf >> bits) & 0xFF));
        }
    }
    return true;
}

} // namespace detail

// ============================================================================
// RLE 压缩 (Run-Length Encoding)
// 适用于含大量重复字节的二进制数据 (如 trivial 组件数组)
// 格式: 魔术字 "RLE1" + [count | byte] 对
//   count=0:   字面量 (输出单个 byte)
//   count=1+:  重复 (输出 count+1 个 byte)
// ============================================================================
namespace detail {

inline std::string rle_compress(const std::string& data) noexcept
{
    // 入口尺寸闸门: 超限不分配, 直接返回空串
    if (data.size() > safety_limits{}.max_string_length)
    {
        return {};
    }
    if (data.empty())
    {
        return "RLE1";
    }
    std::string out;
    out.reserve(data.size() / 2 + 4);
    out.append("RLE1", 4);
    size_t i = 0;
    while (i < data.size())
    {
        unsigned char cur = static_cast<unsigned char>(data[i]);
        uint32_t run = 1;
        while (i + run < data.size() && run < 256 &&
               static_cast<unsigned char>(data[i + run]) == cur)
        {
            ++run;
        }
        if (run >= 3)
        {
            // 重复序列: [run-1 | byte] (输出 run 个 byte)
            out.push_back(static_cast<char>(run - 1));
            out.push_back(static_cast<char>(cur));
            i += run;
        }
        else
        {
            // 字面量: [0 | byte] (输出 1 个 byte)
            for (uint32_t k = 0; k < run; ++k)
            {
                out.push_back('\0');
                out.push_back(static_cast<char>(data[i + k]));
            }
            i += run;
        }
    }
    return out;
}

// 解压: 魔术字不匹配时原样返回 (未压缩 passthrough, 有意保留);
//   奇数尾字节 / 展开后超过 max_out 一律返回空串 (拒绝), 调用方用 rle_is_compressed 区分两者
inline std::string rle_decompress(const std::string& data, size_t max_out) noexcept
{
    // 入口尺寸闸门: 超限不分配, 直接返回空串
    if (data.size() > safety_limits{}.max_string_length)
    {
        return {};
    }
    // 检查魔术字节
    if (data.size() < 4 || data[0] != 'R' || data[1] != 'L' ||
        data[2] != 'E' || data[3] != '1')
    {
        return data; // 未压缩, 原样返回
    }
    // 尾部半个 [count|byte] 对无法解释: 拒绝, 不再静默丢弃
    if (data.size() % 2 != 0)
    {
        return {};
    }
    std::string out;
    // 预留不超过 max_out, 避免小上限时先按输入尺寸分配再被拒
    out.reserve(max_out < data.size() * 2 ? max_out : data.size() * 2);
    size_t i = 4;
    while (i + 1 < data.size())
    {
        uint8_t count = static_cast<uint8_t>(data[i]);
        unsigned char byte = static_cast<unsigned char>(data[i + 1]);
        if (count == 0)
        {
            // 字面量
            if (out.size() + 1 > max_out)
            {
                return {};
            }
            out.push_back(static_cast<char>(byte));
            i += 2;
        }
        else
        {
            // 重复 count+1 次; 展开前先判上限 (防解压炸弹)
            uint32_t reps = static_cast<uint32_t>(count) + 1;
            if (reps > max_out - out.size())
            {
                return {};
            }
            for (uint32_t k = 0; k < reps; ++k)
            {
                out.push_back(static_cast<char>(byte));
            }
            i += 2;
        }
    }
    return out;
}

inline std::string rle_decompress(const std::string& data) noexcept
{
    return rle_decompress(data, safety_limits{}.max_decompressed_size);
}

} // namespace detail

// 公开接口
[[nodiscard]] inline std::string rle_compress(const std::string& data) noexcept
{
    return detail::rle_compress(data);
}

[[nodiscard]] inline std::string rle_decompress(const std::string& data) noexcept
{
    return detail::rle_decompress(data);
}

// 带输出上限的解压: 超过 max_out 返回空串 (拒绝)
// 与单参重载并存, 保证 rle_decompress 仍可转换为 decompress_fn 函数指针
[[nodiscard]] inline std::string rle_decompress(const std::string& data, size_t max_out) noexcept
{
    return detail::rle_decompress(data, max_out);
}

// 区分「RLE 压缩流」与「未压缩 passthrough」: 魔术字匹配即视为压缩流
[[nodiscard]] inline bool rle_is_compressed(const std::string& data) noexcept
{
    return data.size() >= 4 && data[0] == 'R' && data[1] == 'L' &&
           data[2] == 'E' && data[3] == '1';
}
