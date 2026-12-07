// test_perf_sort.cpp - 性能测试: 分级排序
#include "test_common.hpp"
#include "include/part/tiered_sort.hpp"
#include "include/part/dense.hpp"

static volatile uint64_t g_sink = 0;

static bool is_asc(const dense<int>& v)
{
    for (size_t i = 1; i < v.size(); ++i)
    {
        if (v[i - 1] > v[i]) { return false; }
    }
    return true;
}

static void fill_random(dense<int>& v, uint64_t n, uint64_t seed)
{
    v.clear();
    v.increase_capacity(n);
    uint64_t state = seed;
    for (uint64_t i = 0; i < n; ++i)
    {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        v.emplace_back(static_cast<int>(state % 1000000));
    }
}

int main()
{
    t_begin("test_perf_sort — 性能测试: 分级排序 (百万为单位)");

    // N 必须 >= large_scale_threshold(1<<20) 才能覆盖 scatter_large 流式写路径
    constexpr uint64_t N = 1'200'000;

    t_section(1, "随机数据");
    {
        dense<int> v;
        double ms = t_bench_best_ms([&]() {
            fill_random(v, N, 0x12345);
            sort(v.data(), v.size());
            g_sink += static_cast<uint64_t>(v.front());
        }, 3);
        t_perf("sort 随机 1.2e6", N, ms);
        t_check("sort 1.2M 有序（scatter_large 不崩）", is_asc(v));

        ms = t_bench_best_ms([&]() {
            fill_random(v, N, 0x12345);
            pdqsort(v.data(), v.size(), [](int a, int b) { return a < b; });
            g_sink += static_cast<uint64_t>(v.front());
        }, 3);
        t_perf("pdqsort 随机 1.2e6", N, ms);
        t_check("pdqsort 1.2M 有序", is_asc(v));
    }

    t_section(2, "有序数据");
    {
        dense<int> v;
        v.increase_capacity(N);
        for (uint64_t i = 0; i < N; ++i)
        {
            v.emplace_back(static_cast<int>(i));
        }
        double ms = t_bench_best_ms([&]() {
            dense<int> copy = v;
            sort(copy.data(), copy.size());
            g_sink += static_cast<uint64_t>(copy.front());
        }, 3);
        t_perf("sort 已有序 1.2e6", N, ms);
        dense<int> chk = v;
        sort(chk.data(), chk.size());
        t_check("已有序 1.2M 保持", is_asc(chk) && chk.front() == 0);
    }

    t_section(3, "小规模");
    {
        dense<int> v;
        constexpr uint64_t M = 10'000;
        double ms = t_bench_best_ms([&]() {
            v.clear();
            uint64_t state = 777;
            for (uint64_t i = 0; i < M; ++i)
            {
                state ^= state << 13;
                state ^= state >> 7;
                state ^= state << 17;
                v.emplace_back(static_cast<int>(state % 1000));
            }
            sort(v.data(), v.size());
            g_sink += static_cast<uint64_t>(v.front());
        }, 20);
        t_perf("sort 1e4 (多轮)", M, ms);
    }

    t_section(4, "间接排序");
    {
        dense<int> vals;
        dense<size_t> idx;
        double ms = t_bench_best_ms([&]() {
            fill_random(vals, N, 0xABC);
            idx.clear();
            idx.increase_capacity(N);
            for (uint64_t i = 0; i < N; ++i) { idx.emplace_back(static_cast<size_t>(i)); }
            sort_indices(idx.data(), vals.data(), N);
            g_sink += static_cast<uint64_t>(vals[idx[0]]);
        }, 3);
        t_perf("sort_indices 1.2e6", N, ms);
        bool ordered = true;
        for (uint64_t i = 1; i < N; ++i)
        {
            if (vals[idx[i - 1]] > vals[idx[i]]) { ordered = false; break; }
        }
        t_check("indices 1.2M 间接有序", ordered);
    }

    return t_end("sort 性能 ");
}
