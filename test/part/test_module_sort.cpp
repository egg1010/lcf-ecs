// test_module_sort.cpp - 模块功能测试: tiered_sort / pdqsort
#include "test_common.hpp"
#include "include/part/tiered_sort.hpp"
#include "include/part/dense.hpp"
#include <functional>

static bool is_ascending(const dense<int>& v)
{
    for (size_t i = 1; i < v.size(); ++i)
    {
        if (v[i - 1] > v[i]) { return false; }
    }
    return true;
}

static bool is_descending(const dense<int>& v)
{
    for (size_t i = 1; i < v.size(); ++i)
    {
        if (v[i - 1] < v[i]) { return false; }
    }
    return true;
}

// xorshift 填充 [0, mod)
static void fill_random(dense<int>& v, size_t n, uint64_t seed, int mod)
{
    v.increase_capacity(n);
    uint64_t state = seed;
    for (size_t i = 0; i < n; ++i)
    {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        v.emplace_back(static_cast<int>(state % static_cast<uint64_t>(mod)));
    }
}

int main()
{
    t_begin("test_module_sort — 模块功能测试: 分级排序");

    t_section(1, "sort 升序");
    {
        dense<int> v{5, 3, 8, 1, 9, 2, 7, 4, 6, 0};
        sort(v.data(), v.size());
        t_check("sort 升序", is_ascending(v));
        t_check("首尾元素", v.front() == 0 && v.back() == 9);
    }

    t_section(2, "自定义比较器");
    {
        dense<int> v{5, 3, 8, 1, 9, 2};
        sort(v.data(), v.size(), [](int a, int b) { return a > b; });
        bool desc = true;
        for (size_t i = 1; i < v.size(); ++i)
        {
            if (v[i - 1] < v[i]) { desc = false; }
        }
        t_check("降序比较器", desc);
        t_check("降序首尾", v.front() == 9 && v.back() == 1);
    }

    t_section(3, "pdqsort / tiered_sort");
    {
        dense<int> a{9, 4, 7, 1, 5};
        pdqsort(a.data(), a.size(), [](int x, int y) { return x < y; });
        t_check("pdqsort 升序", is_ascending(a));

        dense<int> b{3, 6, 1, 8, 2};
        tiered_sort(b.data(), b.size(), [](int x, int y) { return x < y; });
        t_check("tiered_sort 升序", is_ascending(b));
    }

    t_section(4, "已排序与重复元素");
    {
        dense<int> sorted{1, 2, 3, 4, 5};
        sort(sorted.data(), sorted.size());
        t_check("已排序保持", is_ascending(sorted) && sorted.front() == 1);

        dense<int> dup{3, 1, 3, 1, 3, 1};
        sort(dup.data(), dup.size());
        t_check("重复元素排序", is_ascending(dup) && dup.front() == 1 && dup.back() == 3);
    }

    t_section(5, "sort_indices 间接排序");
    {
        dense<int> vals{30, 10, 20, 50, 40};
        dense<size_t> idx;
        for (size_t i = 0; i < vals.size(); ++i)
        {
            idx.emplace_back(i);
        }
        sort_indices(idx.data(), vals.data(), idx.size());
        bool ok = vals[idx[0]] == 10 && vals[idx[1]] == 20 && vals[idx[2]] == 30
               && vals[idx[3]] == 40 && vals[idx[4]] == 50;
        t_check("sort_indices 间接有序", ok);
    }

    t_section(6, "大数组");
    {
        dense<int> v;
        v.increase_capacity(2000);
        uint64_t state = 12345;
        for (int i = 0; i < 2000; ++i)
        {
            state ^= state << 13;
            state ^= state >> 7;
            state ^= state << 17;
            v.emplace_back(static_cast<int>(state % 10000));
        }
        sort(v.data(), v.size());
        t_check("2000 元素有序", is_ascending(v));
    }

    t_section(7, "大数组自定义比较器（n>=1024 不得忽略 cmp）");
    {
        // n=2000 std::greater 降序
        dense<int> v;
        fill_random(v, 2000, 777, 100000);
        sort(v.data(), v.size(), std::greater<int>{});
        t_check("2000 greater 降序", is_descending(v));

        // n=5000 std::greater 降序
        dense<int> w;
        fill_random(w, 5000, 888, 1000000);
        sort(w.data(), w.size(), std::greater<int>{});
        t_check("5000 greater 降序", is_descending(w));

        // n=2000 显式 std::less 仍走基数路径且正确
        dense<int> u;
        fill_random(u, 2000, 999, 100000);
        sort(u.data(), u.size(), std::less<int>{});
        t_check("2000 less 升序", is_ascending(u));

        // n=1500 按绝对值排序
        dense<int> a;
        a.increase_capacity(1500);
        uint64_t state = 4242;
        for (int i = 0; i < 1500; ++i)
        {
            state ^= state << 13;
            state ^= state >> 7;
            state ^= state << 17;
            int mag = static_cast<int>(state % 5000u);
            a.emplace_back((state & 1u) ? -mag : mag);
        }
        auto abs_less = [](int x, int y)
        {
            unsigned mx = x < 0 ? static_cast<unsigned>(-(static_cast<long long>(x))) : static_cast<unsigned>(x);
            unsigned my = y < 0 ? static_cast<unsigned>(-(static_cast<long long>(y))) : static_cast<unsigned>(y);
            return mx < my;
        };
        sort(a.data(), a.size(), abs_less);
        bool abs_ok = true;
        for (size_t i = 1; i < a.size(); ++i)
        {
            if (abs_less(a[i], a[i - 1])) { abs_ok = false; }
        }
        t_check("1500 绝对值有序", abs_ok);
    }

    t_section(8, "long double 可编译可排序");
    {
        static_assert(!is_radix_sortable_v<long double>, "long double 不应走基数路径");
        dense<long double> v;
        v.increase_capacity(2000);
        for (int i = 0; i < 2000; ++i)
        {
            v.emplace_back(static_cast<long double>((i * 37) % 101) * 0.25L - 12.5L);
        }
        sort(v.data(), v.size());
        bool ok = true;
        for (size_t i = 1; i < v.size(); ++i)
        {
            if (v[i - 1] > v[i]) { ok = false; }
        }
        t_check("long double 2000 升序", ok);

        dense<long double> s{3.5L, -1.25L, 0.0L, 2.75L};
        sort(s.data(), s.size());
        t_check("long double 小数组", s[0] == -1.25L && s[3] == 3.5L);
    }

    t_section(9, "sort_indices 大数组（n>=1024，降序输入）");
    {
        constexpr size_t n = 1500;
        dense<int> vals;
        vals.increase_capacity(n);
        for (size_t i = 0; i < n; ++i)
        {
            vals.emplace_back(static_cast<int>(n - i) + static_cast<int>(i % 7));
        }
        dense<size_t> idx;
        idx.increase_capacity(n);
        for (size_t i = 0; i < n; ++i)
        {
            idx.emplace_back(i);
        }
        sort_indices(idx.data(), vals.data(), n);
        bool ordered = true;
        size_t sum = 0;
        for (size_t i = 0; i < n; ++i)
        {
            sum += idx[i];
            if (i > 0 && vals[idx[i - 1]] > vals[idx[i]]) { ordered = false; }
        }
        t_check("indices 1500 间接有序", ordered);
        t_check("indices 置换完整", sum == n * (n - 1) / 2);
    }

    return t_end("sort ");
}
