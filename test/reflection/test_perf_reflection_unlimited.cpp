// test_perf_reflection_unlimited.cpp - 性能测试: 反射模块无上限 (百万为单位)
#include "test_common.hpp"
#include "include/part/dense.hpp"

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Walloc-size-larger-than="
#endif
#include "include/reflection/manager.hpp"
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

static volatile uint64_t g_sink = 0;

// 编译器内存屏障: 不生成机器指令, 防止编译器将循环内纯读折叠提升
static inline void clobber_memory() noexcept
{
#if defined(__GNUC__) || defined(__clang__)
    __asm__ volatile("" ::: "memory");
#endif
}

struct perf_wide
{
    alignas(64) int buf[200000];
};

struct perf_small
{
    int value = 0;
    int add(int lhs, int rhs) { return lhs + rhs; }
};

struct perf_inherit_a
{
    int buf_a[10]{};
    int add(int lhs, int rhs) { return lhs + rhs; }
};

struct perf_inherit_b : perf_inherit_a
{
    int buf_b[10]{};
};

struct perf_inherit_c : perf_inherit_b
{
    int buf_c[10]{};
};

// 非标准布局继承类型用成员地址差计算真实偏移, 避免 offsetof 告警
static size_t member_byte_offset(const void* obj_ptr, const void* member_ptr) noexcept
{
    return static_cast<size_t>(reinterpret_cast<const char*>(member_ptr) - reinterpret_cast<const char*>(obj_ptr));
}

// 预生成字段名字池并返回指向内部字符串的稳定 const char* 池
static void build_name_pool(const char* prefix, size_t count,
                            dense<std::string>& owned_names, dense<const char*>& name_ptrs)
{
    owned_names.increase_capacity(count);
    name_ptrs.increase_capacity(count);
    for (size_t i = 0; i < count; ++i)
    {
        char name_buf[32];
        std::snprintf(name_buf, sizeof(name_buf), "%s_%zu", prefix, i);
        owned_names.emplace_back(name_buf);
    }
    for (size_t i = 0; i < count; ++i)
    {
        name_ptrs.emplace_back(owned_names[i].c_str());
    }
}

static size_t register_wide_fields(reflect::manager& m, const dense<const char*>& field_ptrs, size_t count)
{
    size_t ok_cnt = 0;
    for (size_t i = 0; i < count; ++i)
    {
        if (m.add_field_raw<perf_wide>(field_ptrs[i], i * sizeof(int),
                static_cast<int>(type_id::get_type_id<int>()),
                static_cast<uint32_t>(sizeof(int)), true).ok())
        {
            ++ok_cnt;
        }
    }
    return ok_cnt;
}

static size_t register_small_methods(reflect::manager& m, const dense<const char*>& method_ptrs, size_t count)
{
    size_t ok_cnt = 0;
    for (size_t i = 0; i < count; ++i)
    {
        if (m.add_method(method_ptrs[i], &perf_small::add).ok())
        {
            ++ok_cnt;
        }
    }
    return ok_cnt;
}

static size_t add_inherit_fields_a(reflect::manager& m, const char* const* names, size_t base_off)
{
    size_t ok_cnt = 0;
    for (size_t i = 0; i < 10; ++i)
    {
        if (m.add_field_raw<perf_inherit_a>(names[i], base_off + i * sizeof(int),
                static_cast<int>(type_id::get_type_id<int>()),
                static_cast<uint32_t>(sizeof(int)), true).ok())
        {
            ++ok_cnt;
        }
    }
    return ok_cnt;
}

int main()
{
    t_begin("反射模块无上限性能测试 (百万为单位)");
    constexpr uint64_t N = 1'000'000;

    dense<std::string> field_names_own;
    dense<const char*> field_ptrs;
    build_name_pool("field", 100000, field_names_own, field_ptrs);

    dense<std::string> method_names_own;
    dense<const char*> method_ptrs;
    build_name_pool("m", 100000, method_names_own, method_ptrs);

    t_section(1, "元数据注册吞吐");
    {
        std::unique_ptr<reflect::manager> reg_slot;
        double ms = t_bench_best_ms([&]() {
            reg_slot.reset(new reflect::manager());
        }, [&]() {
            g_sink += register_wide_fields(*reg_slot, field_ptrs, 10000);
        }, 5);
        t_perf("add_field_raw 注册 10k 字段 (10k ops)", 10000, ms);
        t_check("10k 字段注册后 field_count 正确", reg_slot->get<perf_wide>().field_count() == 10000u);

        ms = t_bench_best_ms([&]() {
            reg_slot.reset(new reflect::manager());
        }, [&]() {
            g_sink += register_wide_fields(*reg_slot, field_ptrs, 100000);
        }, 5);
        t_perf("add_field_raw 注册 100k 字段 (100k ops)", 100000, ms);
        t_check("100k 字段注册后 field_count 正确", reg_slot->get<perf_wide>().field_count() == 100000u);

        std::unique_ptr<reflect::manager> mreg_slot;
        ms = t_bench_best_ms([&]() {
            mreg_slot.reset(new reflect::manager());
        }, [&]() {
            g_sink += register_small_methods(*mreg_slot, method_ptrs, 1000);
        }, 5);
        t_perf("add_method 注册 1k 方法 (1k ops)", 1000, ms);
        t_check("1k 方法注册后 method_count 正确", mreg_slot->get<perf_small>().method_count() == 1000u);

        ms = t_bench_best_ms([&]() {
            mreg_slot.reset(new reflect::manager());
        }, [&]() {
            g_sink += register_small_methods(*mreg_slot, method_ptrs, 10000);
        }, 3);
        t_perf("add_method 注册 10k 方法 (10k ops)", 10000, ms);
        t_check("10k 方法注册后 method_count 正确", mreg_slot->get<perf_small>().method_count() == 10000u);
    }

    // 预先构建查找基准用的各规模管理器; 100k 方法管理器在下方计时创建并复用
    reflect::manager m_f1k;
    reflect::manager m_f10k;
    reflect::manager m_f100k;
    g_sink += register_wide_fields(m_f1k, field_ptrs, 1000);
    g_sink += register_wide_fields(m_f10k, field_ptrs, 10000);
    g_sink += register_wide_fields(m_f100k, field_ptrs, 100000);

    reflect::manager m_m1k;
    reflect::manager m_m10k;
    g_sink += register_small_methods(m_m1k, method_ptrs, 1000);
    g_sink += register_small_methods(m_m10k, method_ptrs, 10000);

    reflect::manager m_m100k;
    {
        timer reg_timer;
        const size_t ok_cnt = register_small_methods(m_m100k, method_ptrs, 100000);
        const double reg_ms = reg_timer.elapsed_milliseconds();
        g_sink += ok_cnt;
        t_perf("add_method 注册 100k 方法 (100k ops 单轮)", 100000, reg_ms);
        t_check("100k 方法注册后 method_count 达 100000", m_m100k.get<perf_small>().method_count() == 100000u);
        std::printf("    [诊断] 100k 方法时 method_names 哈希条目 = %zu, method_count = %zu\n",
                    m_m100k.get<perf_small>().meta()->method_names.size(),
                    m_m100k.get<perf_small>().method_count());
    }

    t_section(2, "field_by_name 按名哈希查找复杂度验证");
    {
        const auto q1k = m_f1k.get<perf_wide>();
        const auto q10k = m_f10k.get<perf_wide>();
        const auto q100k = m_f100k.get<perf_wide>();

        double ms = t_bench_best_ms([&]() {
            ptrdiff_t acc = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                const size_t idx = static_cast<size_t>((i * 131u) % 1000u);
                acc += reinterpret_cast<size_t>(q1k.field_by_name(field_ptrs[idx]));
            }
            g_sink += static_cast<uint64_t>(acc);
        });
        t_perf("field_by_name (1k fields, 1M)", N, ms);

        ms = t_bench_best_ms([&]() {
            ptrdiff_t acc = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                const size_t idx = static_cast<size_t>((i * 131u) % 10000u);
                acc += reinterpret_cast<size_t>(q10k.field_by_name(field_ptrs[idx]));
            }
            g_sink += static_cast<uint64_t>(acc);
        });
        t_perf("field_by_name (10k fields, 1M)", N, ms);

        ms = t_bench_best_ms([&]() {
            ptrdiff_t acc = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                const size_t idx = static_cast<size_t>((i * 131u) % 100000u);
                acc += reinterpret_cast<size_t>(q100k.field_by_name(field_ptrs[idx]));
            }
            g_sink += static_cast<uint64_t>(acc);
        });
        t_perf("field_by_name (100k fields, 1M)", N, ms);

        t_check("100k 规模按名查找命中正确偏移",
                q100k.field_by_name(field_ptrs[99999]) != nullptr
                && q100k.field_by_name(field_ptrs[99999])->offset == 99999u * sizeof(int));
    }

    t_section(3, "field(i) 下标访问与 method_by_name 查找");
    {
        const auto q10k = m_f10k.get<perf_wide>();
        double ms = t_bench_best_ms([&]() {
            ptrdiff_t acc = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                const size_t idx = static_cast<size_t>((i * 7u) % 10000u);
                acc += q10k.field(idx).offset;
            }
            g_sink += static_cast<uint64_t>(acc);
        });
        t_perf("field(i) 按下标访问 10k 字段 (1M)", N, ms);

        const auto qm1k = m_m1k.get<perf_small>();
        const auto qm10k = m_m10k.get<perf_small>();
        const auto qm100k = m_m100k.get<perf_small>();
        t_check("method_by_name 能查到首项与末项方法",
                qm100k.method_by_name(method_ptrs[0]) != nullptr
                && qm100k.method_by_name(method_ptrs[99999]) != nullptr);

        // 方法查找为 O(N) 线性扫描, 用真实小规模 ops 防止单项超时
        ms = t_bench_best_ms([&]() {
            ptrdiff_t acc = 0;
            for (uint64_t i = 0; i < 50000u; ++i)
            {
                const size_t idx = static_cast<size_t>((i * 997u) % 1000u);
                acc += reinterpret_cast<size_t>(qm1k.method_by_name(method_ptrs[idx]));
            }
            g_sink += static_cast<uint64_t>(acc);
        });
        t_perf("method_by_name (1k methods, 50k iters)", 50000u, ms);

        ms = t_bench_best_ms([&]() {
            ptrdiff_t acc = 0;
            for (uint64_t i = 0; i < 5000u; ++i)
            {
                const size_t idx = static_cast<size_t>((i * 997u) % 10000u);
                acc += reinterpret_cast<size_t>(qm10k.method_by_name(method_ptrs[idx]));
            }
            g_sink += static_cast<uint64_t>(acc);
        });
        t_perf("method_by_name (10k methods, 5k iters)", 5000u, ms);

        ms = t_bench_best_ms([&]() {
            ptrdiff_t acc = 0;
            for (uint64_t i = 0; i < 500u; ++i)
            {
                const size_t idx = static_cast<size_t>((i * 997u) % 100000u);
                acc += reinterpret_cast<size_t>(qm100k.method_by_name(method_ptrs[idx]));
            }
            g_sink += static_cast<uint64_t>(acc);
        });
        t_perf("method_by_name (100k methods, 500 iters)", 500u, ms);

        // 首项即命中的对照项用于区分哈希/首项短路与深位置线性扫描
        ms = t_bench_best_ms([&]() {
            size_t hit_cnt = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                clobber_memory();
                if (qm100k.method_by_name(method_ptrs[0]) != nullptr)
                {
                    ++hit_cnt;
                }
            }
            g_sink += hit_cnt;
        });
        t_perf("method_by_name (100k methods 首项, 1M)", N, ms);
    }

    t_section(4, "反射字段读写热路径");
    {
        perf_wide obj{};
        const auto q10k = m_f10k.get<perf_wide>();
        t_check("10k 字段按名读写指针非空", q10k.get_ptr(&obj, field_ptrs[0]) != nullptr);

        double ms = t_bench_best_ms([&]() {
            uint64_t sum_val = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                const size_t idx = static_cast<size_t>((i * 131u) % 10000u);
                sum_val += static_cast<uint64_t>(q10k.get_by_name<int>(&obj, field_ptrs[idx]));
            }
            g_sink += sum_val;
        });
        t_perf("get_by_name<int> 反射读 10k 字段 (1M)", N, ms);

        ms = t_bench_best_ms([&]() {
            for (uint64_t i = 0; i < N; ++i)
            {
                const size_t idx = static_cast<size_t>((i * 131u) % 10000u);
                q10k.get_by_name<int>(&obj, field_ptrs[idx]) = static_cast<int>(i & 1023u);
            }
            uint64_t verify_sum = 0;
            for (size_t j = 0; j < 10000u; ++j)
            {
                verify_sum += static_cast<uint64_t>(obj.buf[j]);
            }
            g_sink += verify_sum;
        });
        t_perf("get_by_name<int> 反射写 10k 字段 (1M)", N, ms);

        ms = t_bench_best_ms([&]() {
            uint64_t sum_val = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                const size_t idx = static_cast<size_t>((i * 131u) % 10000u);
                void* p = q10k.get_ptr(&obj, field_ptrs[idx]);
                if (p != nullptr)
                {
                    sum_val += static_cast<uint64_t>(*static_cast<int*>(p));
                }
            }
            g_sink += sum_val;
        });
        t_perf("get_ptr 反射读 10k 字段 (1M)", N, ms);

        ms = t_bench_best_ms([&]() {
            for (uint64_t i = 0; i < N; ++i)
            {
                const size_t idx = static_cast<size_t>((i * 131u) % 10000u);
                void* p = q10k.get_ptr(&obj, field_ptrs[idx]);
                if (p != nullptr)
                {
                    *static_cast<int*>(p) = static_cast<int>((i >> 3u) & 1023u);
                }
            }
            uint64_t verify_sum = 0;
            for (size_t j = 0; j < 10000u; ++j)
            {
                verify_sum += static_cast<uint64_t>(obj.buf[j]);
            }
            g_sink += verify_sum;
        });
        t_perf("get_ptr 反射写 10k 字段 (1M)", N, ms);
    }

    t_section(5, "反射方法调用吞吐 (2参 add)");
    {
        reflect::manager m_small;
        (void)m_small.add_method("add", &perf_small::add);
        const auto qs = m_small.get<perf_small>();
        perf_small s_obj{};
        int out_val = 0;

        double ms = t_bench_best_ms([&]() {
            int acc = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                acc += qs.try_invoke<int>(&s_obj, "add", 3, 4).value_or(0);
            }
            g_sink += static_cast<uint64_t>(acc);
        });
        t_perf("query_view::try_invoke<int> add (2参, 1M)", N, ms);

        ms = t_bench_best_ms([&]() {
            uint32_t acc = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                out_val = 0;
                const operating_message st = m_small.invoke(out_val, s_obj, "add", 3, 4);
                acc += st.ok() ? static_cast<uint32_t>(out_val) : 0u;
            }
            g_sink += static_cast<uint64_t>(acc);
        });
        t_perf("manager::invoke add (2参, 1M)", N, ms);
    }

    t_section(6, "继承链 A->B->C 跨层查找与调用");
    {
        reflect::manager m_inherit;
        (void)m_inherit.add_type<perf_inherit_a>();
        (void)m_inherit.add_type<perf_inherit_b>();
        (void)m_inherit.add_type<perf_inherit_c>();
        const bool base_ab_ok = static_cast<bool>(m_inherit.add_base<perf_inherit_b, perf_inherit_a>());
        const bool base_bc_ok = static_cast<bool>(m_inherit.add_base<perf_inherit_c, perf_inherit_b>());

        perf_inherit_a sample_a{};
        perf_inherit_b sample_b{};
        perf_inherit_c sample_c{};
        dense<std::string> fa_own;
        dense<const char*> fa_ptrs;
        build_name_pool("fa", 10, fa_own, fa_ptrs);
        const char* fb_names[10];
        const char* fc_names[10];
        char fb_storage[10][16];
        char fc_storage[10][16];
        for (size_t i = 0; i < 10; ++i)
        {
            std::snprintf(fb_storage[i], sizeof(fb_storage[i]), "fb_%zu", i);
            std::snprintf(fc_storage[i], sizeof(fc_storage[i]), "fc_%zu", i);
            fb_names[i] = fb_storage[i];
            fc_names[i] = fc_storage[i];
        }
        const char* fa_cstr[10];
        for (size_t i = 0; i < 10; ++i)
        {
            fa_cstr[i] = fa_ptrs[i];
        }
        const size_t base_off_a = member_byte_offset(&sample_a, &sample_a.buf_a);
        const size_t base_off_b = member_byte_offset(&sample_b, &sample_b.buf_b);
        const size_t base_off_c = member_byte_offset(&sample_c, &sample_c.buf_c);
        const size_t reg_a = add_inherit_fields_a(m_inherit, fa_cstr, base_off_a);
        size_t reg_b = 0;
        size_t reg_c = 0;
        for (size_t i = 0; i < 10; ++i)
        {
            if (m_inherit.add_field_raw<perf_inherit_b>(fb_names[i], base_off_b + i * sizeof(int),
                    static_cast<int>(type_id::get_type_id<int>()),
                    static_cast<uint32_t>(sizeof(int)), true).ok())
            {
                ++reg_b;
            }
            if (m_inherit.add_field_raw<perf_inherit_c>(fc_names[i], base_off_c + i * sizeof(int),
                    static_cast<int>(type_id::get_type_id<int>()),
                    static_cast<uint32_t>(sizeof(int)), true).ok())
            {
                ++reg_c;
            }
        }
        (void)m_inherit.add_method("add", &perf_inherit_a::add);

        const auto qc = m_inherit.get<perf_inherit_c>();
        perf_inherit_c c_obj{};
        t_check("继承链 add_base 与 30 字段注册成功",
                base_ab_ok && base_bc_ok && reg_a == 10u && reg_b == 10u && reg_c == 10u);
        qc.get_by_name<int>(&c_obj, fa_ptrs[5]) = 77;
        t_check("C 视图写顶层 A 字段落到真实内存", c_obj.buf_a[5] == 77);

        double ms = t_bench_best_ms([&]() {
            uint64_t sum_val = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                const size_t idx = static_cast<size_t>(i % 10u);
                sum_val += static_cast<uint64_t>(qc.get_by_name<int>(&c_obj, fa_ptrs[idx]));
            }
            g_sink += sum_val;
        });
        t_perf("继承链 C 视图 get_by_name A字段 (1M)", N, ms);

        ms = t_bench_best_ms([&]() {
            int acc = 0;
            for (uint64_t i = 0; i < N; ++i)
            {
                acc += qc.try_invoke<int>(&c_obj, "add", 3, 4).value_or(0);
            }
            g_sink += static_cast<uint64_t>(acc);
        });
        t_perf("继承链 C 视图 try_invoke A方法 (1M)", N, ms);
    }

    t_section(7, "strcmp 线性扫描基线对照");
    {
        const auto q100k = m_f100k.get<perf_wide>();
        const char* target_name = field_ptrs[99999];
        const double ms = t_bench_best_ms([&]() {
            ptrdiff_t off_sum = 0;
            for (uint64_t it = 0; it < 1000u; ++it)
            {
                ptrdiff_t found_off = 0;
                for (size_t j = 0; j < 100000u; ++j)
                {
                    const auto& fm = q100k.field(j);
                    if (fm.name != nullptr && std::strcmp(fm.name, target_name) == 0)
                    {
                        found_off = fm.offset;
                        break;
                    }
                }
                off_sum += found_off;
            }
            g_sink += static_cast<uint64_t>(off_sum);
        }, 3);
        t_perf("strcmp 线性扫描找末尾字段 (100k fields, 1k iters)", 1000u, ms);
    }

    std::printf("  g_sink = %llu (非零防优化校验)\n", static_cast<unsigned long long>(g_sink));
    t_check("g_sink 非零累加校验", g_sink != 0u);
    return t_end("反射模块无上限性能测试");
}
