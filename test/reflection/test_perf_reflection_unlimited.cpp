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

struct perf_unrelated
{
    int data[1024]{};
};

struct perf_overload_cls
{
    int add(int lhs, int rhs) { return lhs + rhs; }
    int ov(int a) { return 100 + a; }
    int ov(int a, int b) { return a + b; }
    int ov(int a, int b, int c) { return a + b + c; }
    int ov(double a) { return 200 + static_cast<int>(a * 10.0); }
    int ov(int a, double b) { return 300 + a + static_cast<int>(b); }
    int ov(double a, int b) { return 400 + static_cast<int>(a) + b; }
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

template<int N> struct perf_slot_tag { int value; };
template<int N> int perf_slot_call() noexcept { return type_id::get_type_id<perf_slot_tag<N>>(); }
using perf_slot_fn_t = int (*)() noexcept;
template<size_t... Is>
void init_perf_slot_table(perf_slot_fn_t* fns, std::index_sequence<Is...>) noexcept
{
    ((fns[Is] = &perf_slot_call<static_cast<int>(Is)>), ...);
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

        // 保持与基线一致的采样次数, 便于逐项对比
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

    t_section(8, "扁平索引与本地缓存热路径 (百万次)");
    {
        perf_wide obj_wide{};
        const auto q1k = m_f1k.get<perf_wide>();
        double ms = t_bench_best_ms(
            []()
            {
            },
            [&]()
            {
                uint64_t acc = 0;
                for (uint64_t i = 0; i < N; ++i)
                {
                    clobber_memory();
                    const size_t idx = static_cast<size_t>(i % 1000u);
                    reflect::resolved_field rf = q1k.find_field(field_ptrs[idx]);
                    void* addr = rf.address(&obj_wide);
                    if (addr != nullptr)
                    {
                        acc += static_cast<uint64_t>(reinterpret_cast<uintptr_t>(addr));
                    }
                }
                g_sink += acc;
            }, 5);
        t_perf("find_field 本类字段寻址 (1k fields, 1M)", N, ms);

        reflect::manager m_inh;
        (void)m_inh.add_type<perf_inherit_a>();
        (void)m_inh.add_type<perf_inherit_b>();
        (void)m_inh.add_type<perf_inherit_c>();
        const bool base_ab_ok = static_cast<bool>(m_inh.add_base<perf_inherit_b, perf_inherit_a>());
        const bool base_bc_ok = static_cast<bool>(m_inh.add_base<perf_inherit_c, perf_inherit_b>());
        perf_inherit_a sample_a{};
        perf_inherit_b sample_b{};
        dense<std::string> fa_own;
        dense<const char*> fa_ptrs;
        build_name_pool("cfa", 10, fa_own, fa_ptrs);
        const char* fa_cstr[10];
        const char* fb_cstr[10];
        char fb_storage[10][16];
        for (size_t i = 0; i < 10; ++i)
        {
            fa_cstr[i] = fa_ptrs[i];
            std::snprintf(fb_storage[i], sizeof(fb_storage[i]), "cfb_%zu", i);
            fb_cstr[i] = fb_storage[i];
        }
        const size_t off_a = member_byte_offset(&sample_a, &sample_a.buf_a);
        const size_t off_b = member_byte_offset(&sample_b, &sample_b.buf_b);
        const size_t reg_a = add_inherit_fields_a(m_inh, fa_cstr, off_a);
        size_t reg_b = 0;
        for (size_t i = 0; i < 10; ++i)
        {
            if (m_inh.add_field_raw<perf_inherit_b>(fb_cstr[i], off_b + i * sizeof(int),
                    static_cast<int>(type_id::get_type_id<int>()),
                    static_cast<uint32_t>(sizeof(int)), true).ok())
            {
                ++reg_b;
            }
        }
        const auto qc_inh = m_inh.get<perf_inherit_c>();
        perf_inherit_c obj_c{};
        void* expect_a5 = static_cast<void*>(&obj_c.buf_a[5]);
        t_check("跨层 find_field 命中 A 基类字段真实地址",
                base_ab_ok && base_bc_ok && reg_a == 10u && reg_b == 10u
                && qc_inh.find_field(fa_ptrs[5]).address(&obj_c) == expect_a5);

        ms = t_bench_best_ms(
            []()
            {
            },
            [&]()
            {
                uint64_t acc = 0;
                for (uint64_t i = 0; i < N; ++i)
                {
                    clobber_memory();
                    const size_t idx = static_cast<size_t>(i % 10u);
                    reflect::resolved_field rf = qc_inh.find_field(fa_ptrs[idx]);
                    void* addr = rf.address(&obj_c);
                    if (addr != nullptr)
                    {
                        acc += static_cast<uint64_t>(reinterpret_cast<uintptr_t>(addr));
                    }
                }
                g_sink += acc;
            }, 5);
        t_perf("find_field 跨层继承寻址 (1M)", N, ms);

        const auto q10k = m_f10k.get<perf_wide>();
        ms = t_bench_best_ms(
            []()
            {
            },
            [&]()
            {
                uint64_t acc = 0;
                for (uint64_t i = 0; i < N; ++i)
                {
                    clobber_memory();
                    const size_t idx = static_cast<size_t>((i * 131u) % 10000u);
                    const reflect::field_meta* fm = q10k.local_field_by_name(field_ptrs[idx]);
                    if (fm != nullptr)
                    {
                        acc += static_cast<uint64_t>(fm->offset);
                    }
                }
                g_sink += acc;
            }, 5);
        t_perf("local_field_by_name (10k fields, 1M)", N, ms);

        // 缓存失效粒度: 无关类型连加 1000 个不同名 raw 字段, 被查询大类型扁平缓存 epoch 不变
        dense<std::string> extra_own;
        dense<const char*> extra_ptrs;
        build_name_pool("extra", 1000, extra_own, extra_ptrs);
        std::unique_ptr<reflect::manager> cache_slot;
        uint64_t epoch_before = 0;
        size_t last_unrelated_ok = 0;
        ms = t_bench_best_ms(
            [&]()
            {
                cache_slot.reset(new reflect::manager());
                (void)cache_slot->add_type<perf_unrelated>();
                g_sink += register_wide_fields(*cache_slot, field_ptrs, 1000);
                const auto qw = cache_slot->get<perf_wide>();
                (void)qw.find_field(field_ptrs[0]);
                epoch_before = qw.meta()->flat_built_epoch;
            },
            [&]()
            {
                size_t ok_cnt = 0;
                for (size_t j = 0; j < 1000u; ++j)
                {
                    if (cache_slot->add_field_raw<perf_unrelated>(extra_ptrs[j], j * sizeof(int),
                            static_cast<int>(type_id::get_type_id<int>()),
                            static_cast<uint32_t>(sizeof(int)), true).ok())
                    {
                        ++ok_cnt;
                    }
                }
                last_unrelated_ok = ok_cnt;
                g_sink += static_cast<uint64_t>(ok_cnt);
            }, 3);
        t_perf("缓存失效粒度 无关类型注册千次 (1000 ops)", 1000u, ms);
        const auto qw_after = cache_slot->get<perf_wide>();
        perf_wide obj_after{};
        void* addr_after = qw_after.find_field(field_ptrs[999]).address(&obj_after);
        t_check("无关类型改千次后大类型扁平缓存未重建仍命中",
                last_unrelated_ok == 1000u && epoch_before != 0u
                && qw_after.meta()->flat_built_epoch == epoch_before
                && addr_after == static_cast<void*>(&obj_after.buf[999]));
    }

    t_section(9, "同名重载链与句柄直调 (百万次)");
    {
        reflect::manager m_ov;
        size_t ov_ok = 0;
        if (m_ov.add_method("ov", static_cast<int (perf_overload_cls::*)(int)>(&perf_overload_cls::ov)).ok()) { ++ov_ok; }
        if (m_ov.add_method("ov", static_cast<int (perf_overload_cls::*)(int, int)>(&perf_overload_cls::ov)).ok()) { ++ov_ok; }
        if (m_ov.add_method("ov", static_cast<int (perf_overload_cls::*)(int, int, int)>(&perf_overload_cls::ov)).ok()) { ++ov_ok; }
        if (m_ov.add_method("ov", static_cast<int (perf_overload_cls::*)(int, double)>(&perf_overload_cls::ov)).ok()) { ++ov_ok; }
        if (m_ov.add_method("ov", static_cast<int (perf_overload_cls::*)(double, int)>(&perf_overload_cls::ov)).ok()) { ++ov_ok; }
        // ov(double) 最后注册, 位于同名重载链末位
        if (m_ov.add_method("ov", static_cast<int (perf_overload_cls::*)(double)>(&perf_overload_cls::ov)).ok()) { ++ov_ok; }

        dense<std::string> filler_own;
        dense<const char*> filler_ptrs;
        build_name_pool("filler", 500, filler_own, filler_ptrs);
        size_t filler_ok = 0;
        for (size_t i = 0; i < 500u; ++i)
        {
            if (m_ov.add_method(filler_ptrs[i], &perf_overload_cls::add).ok()) { ++filler_ok; }
        }
        const auto qo = m_ov.get<perf_overload_cls>();
        perf_overload_cls obj_ov{};
        t_check("重载类 6 个 ov 与 500 填充方法注册成功",
                ov_ok == 6u && filler_ok == 500u && qo.method_count() == 506u);
        t_check("重载链末位 ov(double) 预检结果正确",
                qo.try_invoke<int>(&obj_ov, "ov", 1.5).value_or(0) == 215);

        double ms = t_bench_best_ms(
            []()
            {
            },
            [&]()
            {
                int acc = 0;
                for (uint64_t i = 0; i < N; ++i)
                {
                    clobber_memory();
                    acc += qo.try_invoke<int>(&obj_ov, "ov", 1.5).value_or(0);
                }
                g_sink += static_cast<uint64_t>(acc);
            }, 5);
        t_perf("重载链末位精确匹配 (1M)", N, ms);

        const reflect::method_meta* mm2 = nullptr;
        for (size_t i = 0; i < qo.method_count(); ++i)
        {
            const reflect::method_meta* cand = qo.method_ptr(i);
            if (cand != nullptr && cand->arg_count == 2 && cand->name != nullptr
                && std::strcmp(cand->name, "ov") == 0 && cand->arg_type_ids != nullptr
                && cand->arg_type_ids[0] == type_id::get_type_id<int>()
                && cand->arg_type_ids[1] == type_id::get_type_id<int>())
            {
                mm2 = cand;
                break;
            }
        }
        int pre_out = 0;
        const bool pre_ok = mm2 != nullptr && qo.invoke_method_into<int>(pre_out, &obj_ov, mm2, 3, 4).ok();
        t_check("method_ptr 找到 ov(int,int) 且直调结果为 7", pre_ok && pre_out == 7);

        ms = t_bench_best_ms(
            []()
            {
            },
            [&]()
            {
                int acc = 0;
                for (uint64_t i = 0; i < N; ++i)
                {
                    int out = 0;
                    (void)qo.invoke_method_into<int>(out, &obj_ov, mm2, 3, 4);
                    acc += out;
                }
                g_sink += static_cast<uint64_t>(acc);
            }, 5);
        t_perf("method_meta 句柄直调 invoke_method_into (1M)", N, ms);
    }

    t_section(10, "预留容量与名字索引维护");
    {
        std::unique_ptr<reflect::manager> reg_slot;
        bool reserve_ok = false;
        size_t reg_ok = 0;
        double ms = t_bench_best_ms(
            [&]()
            {
                reg_slot.reset(new reflect::manager());
            },
            [&]()
            {
                reserve_ok = reg_slot->reserve_fields<perf_wide>(100000u).ok();
                reg_ok = register_wide_fields(*reg_slot, field_ptrs, 100000u);
                g_sink += static_cast<uint64_t>(reg_ok);
            }, 5);
        t_perf("reserve_fields 预分配后注册 100k 字段 (100k ops)", 100000u, ms);
        t_check("reserve_fields 后 100k 字段全部注册成功",
                reserve_ok && reg_ok == 100000u && reg_slot->get<perf_wide>().field_count() == 100000u);

        dense<std::string> tmp_own;
        dense<const char*> tmp_ptrs;
        build_name_pool("tmp_rename", 100, tmp_own, tmp_ptrs);
        std::unique_ptr<reflect::manager> ren_slot;
        constexpr uint64_t ren_rounds = 500u; // 500 轮 * 100 字段 * 2 次改名 = 100k 次调用
        size_t ren_calls = 0;
        size_t ren_ok = 0;
        ms = t_bench_best_ms(
            [&]()
            {
                ren_slot.reset(new reflect::manager());
                g_sink += register_wide_fields(*ren_slot, field_ptrs, 10000u);
            },
            [&]()
            {
                size_t calls = 0;
                size_t ok_cnt = 0;
                for (uint64_t r = 0; r < ren_rounds; ++r)
                {
                    for (size_t j = 0; j < 100u; ++j)
                    {
                        calls += 2u;
                        if (ren_slot->rename_field<perf_wide>(field_ptrs[j], tmp_ptrs[j]).ok()) { ++ok_cnt; }
                        if (ren_slot->rename_field<perf_wide>(tmp_ptrs[j], field_ptrs[j]).ok()) { ++ok_cnt; }
                    }
                }
                ren_calls = calls;
                ren_ok = ok_cnt;
                g_sink += static_cast<uint64_t>(ok_cnt);
            }, 3);
        t_perf("重命名索引一致抽查 (100k ops)", 100000u, ms);

        const auto qr = ren_slot->get<perf_wide>();
        bool all_intact = (qr.field_count() == 10000u);
        for (size_t i = 0; i < 10000u && all_intact; ++i)
        {
            const reflect::field_meta* fm = qr.field_by_name(field_ptrs[i]);
            if (fm == nullptr || fm->offset != static_cast<ptrdiff_t>(i * sizeof(int)))
            {
                all_intact = false;
            }
        }
        t_check("改名调用数与成功次数均为 100k", ren_calls == 100000u && ren_ok == 100000u);
        t_check("十万次改名后 10k 字段全部可查且无丢失重复",
                all_intact && qr.field_by_name(tmp_ptrs[0]) == nullptr && qr.field_by_name(tmp_ptrs[99]) == nullptr);
    }

    t_section(11, "56B 热元数据扫描与 type_id 原子槽热路径 (百万次)");
    {
        reflect::manager m;
        t_check("性能第 11 节类型与 10k 字段准备成功", m.add_type<perf_wide>().ok()
                && register_wide_fields(m, field_ptrs, 10000) == 10000);
        reflect::query_view q = m.get<perf_wide>();

        uint64_t scan_sink = 0;
        double ms_scan = t_bench_best_ms([&]() {
            const reflect::field_meta* fbase = q.field_ptr(0);
            uint64_t acc = 0;
            const size_t n_fields = q.field_count();
            for (size_t round = 0; round < 100; ++round)
            {
                for (size_t i = 0; i < n_fields; ++i)
                {
                    const reflect::field_meta& fm = fbase[i];
                    acc += static_cast<uint64_t>(fm.offset) ^ static_cast<uint64_t>(fm.type_id)
                        ^ static_cast<uint64_t>(fm.total_elements) ^ static_cast<uint64_t>(fm.array_rank);
                }
            }
            scan_sink = acc;
        }, 5);
        g_sink += scan_sink;
        t_check("56B 字段元数据热字段扫描结果非零且字段数 10000", q.field_count() == 10000 && scan_sink != 0);
        t_perf("field_meta 56B 热字段扫描 10k (1M ops)", 1000000, ms_scan);

        static perf_slot_fn_t fn_table[64]{};
        init_perf_slot_table(fn_table, std::make_index_sequence<64>{});
        volatile int single_sink = 0;
        double ms_single = t_bench_best_ms([&]() {
            for (uint64_t i = 0; i < 1000000ULL; ++i) { single_sink = single_sink + type_id::get_type_id<perf_wide>(); }
        }, 5);
        (void)single_sink;
        t_perf("type_id 原子槽单类型热路径 (1M)", 1000000, ms_single);

        volatile int rot_sink = 0;
        double ms_rot = t_bench_best_ms([&]() {
            int acc = 0;
            for (uint64_t i = 0; i < 1000000ULL; ++i) { acc += fn_table[i & 63u](); }
            rot_sink = rot_sink + acc;
        }, 5);
        (void)rot_sink;
        t_perf("type_id 原子槽 64 类型轮转 (1M)", 1000000, ms_rot);
    }

    std::printf("  g_sink = %llu (非零防优化校验)\n", static_cast<unsigned long long>(g_sink));
    t_check("g_sink 非零累加校验", g_sink != 0u);
    return t_end("反射模块无上限性能测试");
}
