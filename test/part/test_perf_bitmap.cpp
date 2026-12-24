// test_perf_bitmap.cpp - 性能测试: bitmap
#include "test_common.hpp"
#include "include/part/bitmap.hpp"

static volatile std::uint64_t g_sink = 0;

int main()
{
    t_begin("test_perf_bitmap — 性能测试: bitmap (百万为单位)");

    constexpr std::uint64_t N = 1'000'000;

    t_section(1, "单比特访问 (1e6)");
    {
        bitmap b(N);
        double ms = t_bench_best_ms([&]() {
            for (std::uint64_t i = 0; i < N; ++i) b.set(i);
            g_sink += b.count();
        }, 5);
        t_perf("set", N, ms);

        ms = t_bench_best_ms([&]() {
            std::uint64_t s = 0;
            for (std::uint64_t i = 0; i < N; ++i) s += b.test(i) ? 1u : 0u;
            g_sink += s;
        }, 5);
        t_perf("test", N, ms);

        ms = t_bench_best_ms([&]() { g_sink += b.count(); }, 5);
        t_perf("count", N, ms);
    }

    t_section(2, "区间与查找 (1e6)");
    {
        bitmap b(N);
        double ms = t_bench_best_ms([&]() {
            b.set_range(0, N);
            g_sink += b.count();
        }, 5);
        t_perf("set_range", N, ms);

        ms = t_bench_best_ms([&]() { g_sink += b.count_range(0, N); }, 5);
        t_perf("count_range", N, ms);

        bitmap sparse(N);
        for (std::uint64_t i = 0; i < N; i += 64) sparse.set(i);
        ms = t_bench_best_ms([&]() {
            std::uint64_t s = 0;
            sparse.for_each_set_bit([&s](std::size_t i) { s += i; });
            g_sink += s;
        }, 5);
        t_perf("for_each_set_bit (稀疏)", N / 64, ms);

        ms = t_bench_best_ms([&]() { g_sink += sparse.find_first(); }, 5);
        t_perf("find_first", N, ms);
    }

    t_section(3, "位运算 (1e6)");
    {
        bitmap a(N), c(N);
        a.set_range(0, N / 2);
        c.set_range(N / 4, N);
        double ms = t_bench_best_ms([&]() {
            bitmap d = a;
            d.and_with(c);
            g_sink += d.count();
        }, 5);
        t_perf("copy + and_with", N, ms);
    }

    t_section(4, "fixed_bitmap 单字访问 (1e6)");
    {
        fixed_bitmap<64> f;
        double ms = t_bench_best_ms([&]() {
            for (std::uint64_t i = 0; i < N; ++i) f.set(i & 63);
            g_sink += f.count();
        }, 5);
        t_perf("fixed_bitmap set", N, ms);
    }

    return t_end("test_perf_bitmap");
}
