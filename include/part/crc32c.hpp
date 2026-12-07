// crc32c.hpp - CRC32C (Castagnoli) 校验: SSE4.2 硬件加速 + 软件回退
// 运行时派发: CPU 支持 SSE4.2 才走硬件指令, 否则软件实现, 两条路径结果一致
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include "force_inline.hpp"

#if LCF_HAS_X86_SIMD
#define LCF_HAS_HW_CRC32C 1
#include <immintrin.h>
#else
#define LCF_HAS_HW_CRC32C 0
#endif

// 软件实现 (逐位, 全平台可用)
[[nodiscard]] inline uint32_t crc32c_software(const char* data, size_t len) noexcept
{
    constexpr uint32_t CRC32C_POLY = 0x82F63B78u;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i)
    {
        crc ^= static_cast<uint8_t>(data[i]);
        for (int j = 0; j < 8; ++j)
        {
            crc = (crc >> 1) ^ (CRC32C_POLY & (0u - (crc & 1)));
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

#if LCF_HAS_X86_SIMD
// 硬件实现: 函数级 SSE4.2 定向, 仅在运行时检测通过后进入
LCF_TARGET_SSE42 [[nodiscard]] inline uint32_t crc32c_hw(const char* data, size_t len) noexcept
{
    uint64_t crc = 0xFFFFFFFFFFFFFFFFULL;
    size_t i = 0;
    for (; i + 8 <= len; i += 8)
    {
        uint64_t v;
        std::memcpy(&v, data + i, 8);
        crc = _mm_crc32_u64(crc, v);
    }
    if (i + 4 <= len)
    {
        uint32_t v;
        std::memcpy(&v, data + i, 4);
        crc = _mm_crc32_u32(static_cast<uint32_t>(crc), v);
        i += 4;
    }
    for (; i < len; ++i)
    {
        crc = _mm_crc32_u8(static_cast<uint32_t>(crc), static_cast<uint8_t>(data[i]));
    }
    return static_cast<uint32_t>(crc ^ 0xFFFFFFFFFFFFFFFFULL);
}
#endif

// 派发器: 每进程只检测一次 (magic static 线程安全)
[[nodiscard]] inline uint32_t compute_crc32c(const char* data, size_t len) noexcept
{
#if LCF_HAS_X86_SIMD
    static const bool has_hw = LCF_CPU_HAS_SSE42();
    if (has_hw)
    {
        return crc32c_hw(data, len);
    }
#endif
    return crc32c_software(data, len);
}

[[nodiscard]] inline uint32_t compute_crc32c(const std::string& s) noexcept
{
    return compute_crc32c(s.data(), s.size());
}
