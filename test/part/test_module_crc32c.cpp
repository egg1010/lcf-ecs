// test_module_crc32c.cpp - 模块功能测试: CRC32C (运行时派发 + 软件回退)
#include "test_common.hpp"
#include "include/part/crc32c.hpp"

#include <cstring>
#include <string>

int main()
{
    t_begin("test_module_crc32c — 模块功能测试: crc32c");

    t_section(1, "已知向量");
    {
        t_check("123456789 → E3069283", compute_crc32c("123456789", 9) == 0xE3069283u);
        t_check("空 → 0", compute_crc32c("", 0) == 0u);

        char zeros[32];
        std::memset(zeros, 0, sizeof(zeros));
        t_check("32×00 → 8A9136AA", compute_crc32c(zeros, 32) == 0x8A9136AAu);

        char ones[32];
        std::memset(ones, 0xFF, sizeof(ones));
        t_check("32×FF → 62A8AB43", compute_crc32c(ones, 32) == 0x62A8AB43u);

        t_check("string 重载一致", compute_crc32c(std::string("123456789")) == 0xE3069283u);
    }

    t_section(2, "派发器与软件路径一致");
    {
        char buf[64];
        for (int i = 0; i < 64; ++i)
        {
            buf[i] = static_cast<char>(i * 7 + 3);
        }
        bool all_match = true;
        for (size_t n = 0; n <= 64; ++n)
        {
            if (compute_crc32c(buf, n) != crc32c_software(buf, n))
            {
                all_match = false;
            }
        }
        t_check("n=0..64 派发==软件", all_match);
    }

    t_section(3, "硬件路径与软件路径一致");
    {
#if LCF_HAS_X86_SIMD
        if (LCF_CPU_HAS_SSE42())
        {
            char buf[64];
            for (int i = 0; i < 64; ++i)
            {
                buf[i] = static_cast<char>(i * 13 + 5);
            }
            bool hw_match = true;
            for (size_t n = 0; n <= 64; ++n)
            {
                if (crc32c_hw(buf, n) != crc32c_software(buf, n))
                {
                    hw_match = false;
                }
            }
            t_check("本机 SSE4.2 硬件==软件", hw_match);
            t_check("硬件==派发器", crc32c_hw("123456789", 9) == compute_crc32c("123456789", 9));
        }
        else
        {
            t_check("无 SSE4.2 时派发走软件", compute_crc32c("123456789", 9) == crc32c_software("123456789", 9));
        }
#else
        t_check("非 x86 派发走软件", compute_crc32c("123456789", 9) == crc32c_software("123456789", 9));
#endif
    }

    return t_end("test_module_crc32c");
}
