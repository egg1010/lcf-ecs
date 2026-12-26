// test_perf_om_unify.cpp - 性能测试: OM 统一接口 (百万为单位)
#include "test_common.hpp"
#include "include/part/dense.hpp"
#include "include/part/operating_message.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>

static volatile uint64_t g_sink = 0;

// 编译器内存屏障: 不生成机器指令, 防止跨迭代死存储消除和常量折叠
static inline void clobber_memory() noexcept
{
#if defined(__GNUC__) || defined(__clang__)
    __asm__ volatile("" ::: "memory");
#endif
}

// 让下标在编译器眼中成为未知运行时值, 强制每次循环真实访存
static inline size_t opaque_index(size_t idx) noexcept
{
#if defined(__GNUC__) || defined(__clang__)
    __asm__ volatile("" : "+r"(idx));
#endif
    return idx;
}

// 极轻量计数钩子
static void om_count_hook(const operating_message& om, const om_error_site& site, void* user) noexcept
{
    (void)om;
    (void)site;
    if (user != nullptr)
    {
        uint64_t* counter = static_cast<uint64_t*>(user);
        ++(*counter);
    }
}

int main()
{
    t_begin("OM 模块统一性能测试 (百万为单位)");
    constexpr uint64_t N = 1'000'000;

    t_section(1, "operating_message 构造与状态判断");
    {
        operating_message om_pool[16];
        uint32_t mix_codes[8] = {
            om_err_out_of_range.code, om_err_type_mismatch.code,
            om_err_not_found.code, om_err_invalid_argument.code,
            om_err_null_pointer.code, om_err_capacity_exceeded.code,
            om_err_timeout.code, om_err_busy.code
        };
        for (size_t i = 0; i < 16; ++i)
        {
            if ((i & 1u) != 0u)
            {
                (void)om_pool[i].write_failure(mix_codes[(i >> 1u) & 7u], msg_level::error);
            }
        }
        uint32_t is_code_pool[8] = {
            0u, mix_codes[0], mix_codes[1], mix_codes[2],
            mix_codes[3], mix_codes[4], mix_codes[5], mix_codes[7]
        };

        double ms = t_bench_best_ms([&]() {
            uint32_t acc = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                const size_t idx = opaque_index(static_cast<size_t>(i) & 15u);
                const operating_message om = om_pool[idx];
                acc += om.ok() ? 1u : 0u;
            }
            g_sink += acc;
        });
        t_perf("om.ok() 状态判断 (1M)", N, ms);

        ms = t_bench_best_ms([&]() {
            uint32_t acc = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                const size_t idx = opaque_index(static_cast<size_t>(i) & 15u);
                const operating_message om = om_pool[idx];
                acc += static_cast<bool>(om) ? 1u : 0u;
            }
            g_sink += acc;
        });
        t_perf("om operator bool 状态判断 (1M)", N, ms);

        ms = t_bench_best_ms([&]() {
            uint32_t acc = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                const size_t idx = opaque_index(static_cast<size_t>(i) & 15u);
                const operating_message om = om_pool[idx];
                acc += om.is_code(is_code_pool[(static_cast<size_t>(i) >> 4u) & 7u]) ? 1u : 0u;
            }
            g_sink += acc;
        });
        t_perf("om.is_code 判断 (1M)", N, ms);
    }

    t_section(2, "write_failure 首错写入与覆盖忽略");
    {
        dense<operating_message> failed_pool;
        failed_pool.increase_capacity(4096);
        for (size_t i = 0; i < 4096; ++i)
        {
            operating_message om;
            (void)om.write_failure(om_err_type_mismatch.code, msg_level::error);
            failed_pool.emplace_back(om);
        }

        double ms = t_bench_best_ms([&]() {
            uint32_t acc = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                const size_t idx = opaque_index(static_cast<size_t>(i) & 4095u);
                failed_pool[idx].write_failure(om_err_out_of_range.code, msg_level::warn);
                acc += failed_pool[idx].code();
            }
            g_sink += acc;
        });
        t_perf("write_failure 覆盖忽略热路径 (1M)", N, ms);

        uint32_t first_codes[8] = {
            om_err_out_of_range.code, om_err_type_mismatch.code,
            om_err_not_found.code, om_err_invalid_argument.code,
            om_err_null_pointer.code, om_err_capacity_exceeded.code,
            om_err_timeout.code, om_err_busy.code
        };
        ms = t_bench_best_ms([&]() {
            uint32_t acc = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                operating_message om;
                om.write_failure(first_codes[static_cast<size_t>(i) & 7u], msg_level::error);
                acc += om.code();
            }
            g_sink += acc;
        });
        t_perf("write_failure 首错写入 (1M)", N, ms);
    }

    t_section(3, "om_error_name 与 om_error_desc 按码查表");
    {
        uint32_t gen_codes[4] = {
            om_err_out_of_range.code, om_err_type_mismatch.code,
            om_err_not_found.code, om_err_invalid_argument.code
        };
        uint32_t ref_codes[4] = {
            om_err_reflect_limit.code, om_err_reflect_duplicate.code,
            om_err_reflect_type_not_found.code, om_err_reflect_field_not_found.code
        };
        uint32_t all_codes[32];
        for (size_t i = 0; i < 32; ++i)
        {
            all_codes[i] = om_error_codes[i + 1u].code;
        }

        double ms = t_bench_best_ms([&]() {
            size_t len_sum = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                len_sum += om_error_name(gen_codes[static_cast<size_t>(i) & 3u]).size();
            }
            g_sink += len_sum;
        });
        t_perf("om_error_name 通用码 (1M)", N, ms);

        ms = t_bench_best_ms([&]() {
            size_t len_sum = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                len_sum += om_error_desc(gen_codes[static_cast<size_t>(i) & 3u]).size();
            }
            g_sink += len_sum;
        });
        t_perf("om_error_desc 通用码 (1M)", N, ms);

        ms = t_bench_best_ms([&]() {
            size_t len_sum = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                len_sum += om_error_name(ref_codes[static_cast<size_t>(i) & 3u]).size();
            }
            g_sink += len_sum;
        });
        t_perf("om_error_name 反射错误码 (1M)", N, ms);

        ms = t_bench_best_ms([&]() {
            size_t len_sum = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                len_sum += om_error_desc(ref_codes[static_cast<size_t>(i) & 3u]).size();
            }
            g_sink += len_sum;
        });
        t_perf("om_error_desc 反射错误码 (1M)", N, ms);

        ms = t_bench_best_ms([&]() {
            size_t len_sum = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                len_sum += om_error_name(all_codes[static_cast<size_t>(i) & 31u]).size();
            }
            g_sink += len_sum;
        });
        t_perf("om_error_name 混合32码 (1M)", N, ms);

        ms = t_bench_best_ms([&]() {
            size_t len_sum = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                len_sum += om_error_desc(all_codes[static_cast<size_t>(i) & 31u]).size();
            }
            g_sink += len_sum;
        });
        t_perf("om_error_desc 混合32码 (1M)", N, ms);
    }

    t_section(4, "report_error 无钩子路径");
    {
        set_om_error_hook(nullptr);
        const om_error_site site{ "om_perf", "op", 1u, std::source_location::current() };
        double ms = t_bench_best_ms([&]() {
            uint32_t acc = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                clobber_memory();
                const operating_message r = report_error(om_err_out_of_range, site);
                acc += r.code();
            }
            g_sink += acc;
        });
        t_perf("report_error 无钩子 (1M)", N, ms);
        t_check("无钩子写入 last_om_error 生效", last_om_error().om.code() == om_err_out_of_range.code);
    }

    t_section(5, "report_error 带钩子路径");
    {
        uint64_t hook_counter = 0;
        set_om_error_hook(om_count_hook, &hook_counter);
        const om_error_site site{ "om_perf", "op", 1u, std::source_location::current() };
        double ms = t_bench_best_ms([&]() {
            uint32_t acc = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                const operating_message r = report_error(om_err_out_of_range, site);
                acc += r.code();
            }
            g_sink += acc;
        });
        t_perf("report_error 带计数钩子 (1M)", N, ms);
        set_om_error_hook(nullptr);
        g_sink += hook_counter;
        t_check("计数钩子触发次数为 5 倍百万次", hook_counter == 5u * N);
    }

    t_section(6, "user_error 注册与按码查字符串");
    {
        uint32_t user_codes[8]{};
        size_t reg_ok_cnt = 0;
        for (size_t i = 0; i < 8; ++i)
        {
            char name_buf[32];
            std::snprintf(name_buf, sizeof(name_buf), "perf_user_%zu", i);
            if (om_register_user_error(name_buf, "用户性能测试错误描述", &user_codes[i]).ok())
            {
                ++reg_ok_cnt;
            }
        }
        t_check("8 个用户错误码注册成功且已登记", reg_ok_cnt == 8u
            && om_is_user_error_registered(user_codes[0])
            && (user_codes[0] & 0x2000u) != 0u);

        double ms = t_bench_best_ms([&]() {
            size_t len_sum = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                len_sum += om_error_name(user_codes[static_cast<size_t>(i) & 7u]).size();
            }
            g_sink += len_sum;
        });
        t_perf("om_error_name 已注册8个用户码 (1M)", N, ms);

        ms = t_bench_best_ms([&]() {
            size_t len_sum = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                len_sum += om_error_desc(user_codes[static_cast<size_t>(i) & 7u]).size();
            }
            g_sink += len_sum;
        });
        t_perf("om_error_desc 已注册8个用户码 (1M)", N, ms);

        // 新码注册吞吐: 每轮前注销上一轮注册的码保证都是新码
        constexpr size_t REG_BATCH = 2000;
        dense<std::string> batch_names;
        dense<const char*> batch_ptrs;
        batch_names.increase_capacity(REG_BATCH);
        batch_ptrs.increase_capacity(REG_BATCH);
        for (size_t i = 0; i < REG_BATCH; ++i)
        {
            char name_buf[32];
            std::snprintf(name_buf, sizeof(name_buf), "perf_batch_user_%zu", i);
            batch_names.emplace_back(name_buf);
        }
        for (size_t i = 0; i < REG_BATCH; ++i)
        {
            batch_ptrs.emplace_back(batch_names[i].c_str());
        }
        uint32_t batch_codes[REG_BATCH]{};

        const double reg_ms = t_bench_best_ms([&]() {
            for (size_t i = 0; i < REG_BATCH; ++i)
            {
                if (batch_codes[i] != 0u)
                {
                    (void)om_unregister_user_error(batch_codes[i]);
                    batch_codes[i] = 0u;
                }
            }
        }, [&]() {
            size_t ok_cnt = 0;
            for (size_t i = 0; i < REG_BATCH; ++i)
            {
                uint32_t code = 0;
                if (om_register_user_error(batch_ptrs[i], "批量注册用户错误描述", &code).ok())
                {
                    ++ok_cnt;
                }
                batch_codes[i] = code;
            }
            g_sink += ok_cnt;
        }, 3);
        t_perf("user_error 注册新码 (2k ops)", REG_BATCH, reg_ms);
        t_check("末轮 2000 个新用户码全部注册成功", om_user_error_count() == 2008u);
        for (size_t i = 0; i < REG_BATCH; ++i)
        {
            (void)om_unregister_user_error(batch_codes[i]);
        }

        // 已注册 1024 个用户码时按名查字符串: 验证用户表线性扫描开销
        constexpr size_t BIG_UCOUNT = 1024;
        uint32_t big_user_codes[BIG_UCOUNT]{};
        for (size_t i = 0; i < BIG_UCOUNT; ++i)
        {
            char name_buf[32];
            std::snprintf(name_buf, sizeof(name_buf), "perf_big_user_%zu", i);
            (void)om_register_user_error(name_buf, "用户性能测试错误描述", &big_user_codes[i]);
        }
        ms = t_bench_best_ms([&]() {
            size_t len_sum = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                const size_t idx = (static_cast<size_t>(i) * 131u) & (BIG_UCOUNT - 1u);
                len_sum += om_error_name(big_user_codes[idx]).size();
            }
            g_sink += len_sum;
        });
        t_perf("om_error_name 已注册1024个用户码 (1M)", N, ms);
        for (size_t i = 0; i < BIG_UCOUNT; ++i)
        {
            (void)om_unregister_user_error(big_user_codes[i]);
        }
    }

    std::printf("  g_sink = %llu (非零防优化校验)\n", static_cast<unsigned long long>(g_sink));
    t_check("g_sink 非零累加校验", g_sink != 0u);
    return t_end("OM 模块统一性能测试");
}
